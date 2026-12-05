#include "RendererShared.h"

using Microsoft::WRL::ComPtr;
using namespace DirectX;

namespace Engine {

Renderer* Renderer::instance_ = nullptr;
namespace {
std::filesystem::path GraphicsSettingsPath() {
	wchar_t path[32768]{};
	auto size = GetEnvironmentVariableW(L"LOCALAPPDATA", path, 32768);
	return size > 0 && size < 32768 ? std::filesystem::path(path) / L"LiquidTime" / L"graphics-v1.txt"
	                                : std::filesystem::path{};
}
} // namespace
void Renderer::ApplyGraphicsSettings(GraphicsSettings value) {
	for (float v :
	     {value.bloom, value.lensFlare, value.grading, value.ambientOcclusion, value.motionBlur, value.dof,
	      value.exposure})
		if (!std::isfinite(v))
			return;
	value.bloom = std::clamp(value.bloom, 0.f, .5f);
	value.lensFlare = std::clamp(value.lensFlare, 0.f, .1f);
	value.grading = std::clamp(value.grading, 0.f, 1.f);
	value.ambientOcclusion = std::clamp(value.ambientOcclusion, 0.f, 1.f);
	value.motionBlur = std::clamp(value.motionBlur, 0.f, 1.f);
	value.dof = std::clamp(value.dof, 0.f, 1.f);
	value.exposure = std::clamp(value.exposure, .6f, 1.6f);
	graphicsSettings_ = value;
}
void Renderer::SetDlssQuality(bool enabled) {
	graphicsSettings_.dlssQuality = enabled && SupportsDlss();
}
void Renderer::SetRtShadows(bool enabled) {
	graphicsSettings_.rtShadows = enabled && RtShadowsAvailable();
}
void Renderer::SetRtReflections(bool enabled) {
	graphicsSettings_.rtReflections = enabled && RtLightingAvailable();
}
void Renderer::SetRtIndirect(bool enabled) {
	graphicsSettings_.rtIndirect = enabled && RtLightingAvailable();
}

void Renderer::LoadGraphicsSettings() {
	std::ifstream file(GraphicsSettingsPath());
	GraphicsSettings value;
	if (!(file >> value.bloom >> value.lensFlare >> value.grading >> value.ambientOcclusion >> value.motionBlur >>
	      value.dof >> value.exposure))
		return;
	int quality = 0;
	if (file >> quality)
		value.dlssQuality = quality == 1;
	int rt = 0;
	if (file >> rt)
		value.rtShadows = rt == 1;
	int reflection = 0, indirect = 0;
	if (file >> reflection)
		value.rtReflections = reflection == 1;
	if (file >> indirect)
		value.rtIndirect = indirect == 1;
	ApplyGraphicsSettings(value);
}
bool Renderer::SaveGraphicsSettings() const {
	try {
		auto path = GraphicsSettingsPath();
		if (path.empty())
			return false;
		std::filesystem::create_directories(path.parent_path());
		std::ofstream file(path);
		const auto& s = graphicsSettings_;
		file << s.bloom << ' ' << s.lensFlare << ' ' << s.grading << ' ' << s.ambientOcclusion << ' ' << s.motionBlur
		     << ' ' << s.dof << ' ' << s.exposure << ' ' << int(s.dlssQuality) << ' ' << int(s.rtShadows) << ' '
		     << int(s.rtReflections) << ' ' << int(s.rtIndirect);
		return bool(file);
	} catch (...) {
		return false;
	}
}
bool Renderer::SupportsRayTracing() const {
	D3D12_FEATURE_DATA_D3D12_OPTIONS5 feature{};
	return dev_ && SUCCEEDED(dev_->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS5, &feature, sizeof(feature))) &&
	       feature.RaytracingTier != D3D12_RAYTRACING_TIER_NOT_SUPPORTED;
}
bool Renderer::SupportsDlss() const {
	return DlssRuntime::Get().Supported();
}
std::string Renderer::DlssStatus() const {
	return DlssRuntime::Get().Status();
}

static const float kCustomTargetClearColor[] = {0.1f, 0.1f, 0.12f, 1.0f};

static uint32_t AlignUp(uint32_t v, uint32_t a) {
	return (v + (a - 1)) & ~(a - 1);
}

thread_local ID3D12GraphicsCommandList* Renderer::tUiList_ = nullptr;
thread_local Renderer::UploadRing* Renderer::tUiUpload_ = nullptr;
thread_local bool Renderer::tUiThread_ = false;

uint32_t Renderer::UploadRing::Allocate(uint32_t bytes, uint32_t alignment) {
	const uint32_t aligned = AlignUp(offset, alignment);
	if (aligned + bytes > sizeBytes)
		return UINT32_MAX;
	offset = aligned + bytes;
	return aligned;
}

Renderer::~Renderer() {
	Shutdown();
}

bool Renderer::Initialize(WindowDX* window) {
	instance_ = this;
	LoadGraphicsSettings();
	postHistoryValid_ = dlssHistoryValid_ = false;
	if (wcsstr(GetCommandLineW(), L"--dlss-smoke"))
		graphicsSettings_.dlssQuality = true;
	const bool native = wcsstr(GetCommandLineW(), L"--native-smoke") != nullptr;
	if (native)
		graphicsSettings_.dlssQuality = false;
	// DLSS がオフでも、GPU が対応していれば DLAA (元の解像度) でギザギザをならす
	dlssActive_ = (graphicsSettings_.dlssQuality || !native) &&
	              DlssRuntime::Get().QualitySize(
	                  WindowDX::kW, WindowDX::kH, sceneWidth_, sceneHeight_, graphicsSettings_.dlssQuality);

	window_ = window;
	if (!window_)
		return false;

	dev_ = window_->Dev();
	list_ = window_->List();
	queue_ = window_->Queue();
	srvHeap_ = window_->SRV();
	srvInc_ = window_->SrvInc();

	if (!dev_ || !list_ || !queue_ || !srvHeap_)
		return false;

	srvDynamicCursor_ = kSrvStaticMax;
	srvDynamicEnd_ = srvDynamicCursor_ + WindowDX::kSrvDynamicCountPerFrame;
	// 確保し直さない: ロードが新しい項目を足している間も、ロード用スレッドが項目を読むため。
	textures_.reserve(16384);

	viewport_.TopLeftX = 0.0f;
	viewport_.TopLeftY = 0.0f;
	viewport_.Width = (float)Engine::WindowDX::kW;
	viewport_.Height = (float)Engine::WindowDX::kH;
	viewport_.MinDepth = 0.0f;
	viewport_.MaxDepth = 1.0f;

	scissor_.left = 0;
	scissor_.top = 0;
	scissor_.right = (LONG)Engine::WindowDX::kW;
	scissor_.bottom = (LONG)Engine::WindowDX::kH;

	textures_.clear();
	models_.clear();
	sceneryLods_.clear();

	// Index 0 に「白い1x1テクスチャ」をプログラムで生成して登録する
	// テクスチャ未指定の描画では、この白いテクスチャを使用する。
	{
		// 1. 一時的なコマンドリスト作成 (WindowDXのlist_は閉じられているため)
		ComPtr<ID3D12CommandAllocator> alloc;
		ComPtr<ID3D12GraphicsCommandList> cmd;
		dev_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&alloc));
		dev_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, alloc.Get(), nullptr, IID_PPV_ARGS(&cmd));

		// 2. リソース作成
		Texture t{};
		CD3DX12_RESOURCE_DESC texDesc = CD3DX12_RESOURCE_DESC::Tex2D(DXGI_FORMAT_R8G8B8A8_UNORM, 1, 1);
		CD3DX12_HEAP_PROPERTIES heapDefault(D3D12_HEAP_TYPE_DEFAULT);
		dev_->CreateCommittedResource(
		    &heapDefault, D3D12_HEAP_FLAG_NONE, &texDesc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
		    IID_PPV_ARGS(&t.res));

		// 3. データ転送 (白: 0xFFFFFFFF)
		const uint32_t pixel = 0xFFFFFFFF;
		const UINT64 uploadSize = GetRequiredIntermediateSize(t.res.Get(), 0, 1);
		ComPtr<ID3D12Resource> uploadBuf;
		CD3DX12_HEAP_PROPERTIES heapUpload(D3D12_HEAP_TYPE_UPLOAD);
		CD3DX12_RESOURCE_DESC bufDesc = CD3DX12_RESOURCE_DESC::Buffer(uploadSize);
		dev_->CreateCommittedResource(
		    &heapUpload, D3D12_HEAP_FLAG_NONE, &bufDesc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
		    IID_PPV_ARGS(&uploadBuf));

		D3D12_SUBRESOURCE_DATA subData{};
		subData.pData = &pixel;
		subData.RowPitch = 4;
		subData.SlicePitch = 4;
		UpdateSubresources(cmd.Get(), t.res.Get(), uploadBuf.Get(), 0, 0, 1, &subData);

		// 4. バリア変更
		CD3DX12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
		    t.res.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
		cmd->ResourceBarrier(1, &barrier);

		// 5. 実行と待機
		cmd->Close();
		ID3D12CommandList* ppLists[] = {cmd.Get()};
		queue_->ExecuteCommandLists(1, ppLists);
		WaitGPU(); // 完了待ち

		// 6. SRV作成
		const uint32_t srvIdx = AllocateSrvIndex();
		t.srvCpu = window_->SRV_CPU((int)srvIdx);
		t.srvCpuMaster = window_->SRV_CPU_Master((int)srvIdx);
		t.srvGpu = window_->SRV_GPU((int)srvIdx);

		D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
		srvDesc.Format = texDesc.Format;
		srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
		srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		srvDesc.Texture2D.MipLevels = 1;
		dev_->CreateShaderResourceView(t.res.Get(), &srvDesc, t.srvCpu);
		dev_->CreateShaderResourceView(t.res.Get(), &srvDesc, t.srvCpuMaster); // 二重化

		// textures_[0] として登録
		textures_.push_back(t);
	}

	// ダミーのモデル (Index 0)
	models_.push_back(std::make_shared<Model>());

	for (uint32_t i = 0; i < kFrameCount; ++i) {
		// 8MB -> 32MB に増量 (大量のインスタンシング描画に対応)
		upload_[i].sizeBytes = 32 * 1024 * 1024;
		CD3DX12_HEAP_PROPERTIES heap(D3D12_HEAP_TYPE_UPLOAD);
		CD3DX12_RESOURCE_DESC desc = CD3DX12_RESOURCE_DESC::Buffer(upload_[i].sizeBytes);

		if (FAILED(dev_->CreateCommittedResource(
		        &heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
		        IID_PPV_ARGS(&upload_[i].buffer)))) {
			return false;
		}
		if (FAILED(upload_[i].buffer->Map(0, nullptr, (void**)&upload_[i].mapped))) {
			return false;
		}
		upload_[i].offset = 0;
	}
	if (!InitSpritePipeline_())
		return false;
	LoadingScreen::Pump();

	lightCB_.ambientColor = Vector3{0.1f, 0.1f, 0.1f};

	// シャドウマップリソースの作成
	{
		D3D12_RESOURCE_DESC desc{};
		desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
		desc.Width = kShadowMapSize;
		desc.Height = kShadowMapSize;
		desc.DepthOrArraySize = 1;
		desc.MipLevels = 1;
		desc.Format = DXGI_FORMAT_R32_TYPELESS;
		desc.SampleDesc.Count = 1;
		desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;

		D3D12_CLEAR_VALUE clearVal{};
		clearVal.Format = DXGI_FORMAT_D32_FLOAT;
		clearVal.DepthStencil.Depth = 1.0f;
		clearVal.DepthStencil.Stencil = 0;

		CD3DX12_HEAP_PROPERTIES heapProp(D3D12_HEAP_TYPE_DEFAULT);
		dev_->CreateCommittedResource(
		    &heapProp, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &clearVal,
		    IID_PPV_ARGS(&shadowMap_));

		D3D12_DESCRIPTOR_HEAP_DESC dsvHeapDesc{};
		dsvHeapDesc.NumDescriptors = 16; // カスタムレンダーターゲットの深度ビューも格納する
		dsvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
		dev_->CreateDescriptorHeap(&dsvHeapDesc, IID_PPV_ARGS(&shadowDsvHeap_));

		D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc{};
		dsvDesc.Format = DXGI_FORMAT_D32_FLOAT;
		dsvDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
		shadowDsv_ = shadowDsvHeap_->GetCPUDescriptorHandleForHeapStart();
		dev_->CreateDepthStencilView(shadowMap_.Get(), &dsvDesc, shadowDsv_);

		D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
		srvDesc.Format = DXGI_FORMAT_R32_FLOAT;
		srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
		srvDesc.Texture2D.MipLevels = 1;
		srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		const uint32_t sIdx = AllocateSrvIndex();
		dev_->CreateShaderResourceView(shadowMap_.Get(), &srvDesc, window_->SRV_CPU((int)sIdx));
		dev_->CreateShaderResourceView(shadowMap_.Get(), &srvDesc, window_->SRV_CPU_Master((int)sIdx));
		shadowSrv_ = window_->SRV_GPU((int)sIdx);
	}

	if (!InitUIFrame_())
		return false;
	return true;
}

// 3D のワールドだけが必要とするものすべて。ワールドを描く最初のシーンのロード画面の裏で
// 一度だけ実行する (タイトル / セレクトは UI だけ)。
bool Renderer::InitializeDeferred() {
	LoadProfile::Scope profile("engine", "Renderer::InitializeDeferred");
	if (ready3D_)
		return true;
	if (!InitPipelines())
		return false;

	if (!InitPostProcess_())
		return false;

	// GPU流体初期化
	InitGPUFluid();
	fluidVolumeReady_ = InitFluidVolume();
	if (dlssActive_ && !InitTemporalInputs_())
		return false;
	InitRtShadows_();
	if (psoRtShadow_)
		InitRtLighting_();
	if (wcsstr(GetCommandLineW(), L"--rt-smoke"))
		graphicsSettings_.rtShadows = true;
	if (!fluidVolumeReady_)
		OutputDebugStringA("[Fluid] Volume initialization failed; using legacy fallback.\n");
#ifndef NDEBUG
	InitFluidProfiler();
#endif

	ppEnabled_ = true;

	// テキストシステム初期化
	// ※"msgothic.ttc" はWindows環境依存ですがテスト用に使用
	InitTextSystem("C:\\Windows\\Fonts\\msgothic.ttc", 64.0f);

	// 背景と環境の映り込みで共有する CC0 の HDR の空。
	{
		TextureHandle cubeHandle = LoadCubeMap("Resources/Textures/PolyHaven/kloppenheim_06_puresky_8k_cube.dds");
		if (cubeHandle == 0 || cubeHandle >= textures_.size()) {
			OutputDebugStringA("[Renderer] Proceeding without custom skybox\n");
		} else {
			SetSkyboxTexture(cubeHandle);
			OutputDebugStringA(
			    ("[Renderer] Loaded skybox from DDS, handle=" + std::to_string(cubeHandle) + "\n").c_str());
		}
	}

	ready3D_ = true;
	return true;
}

void Renderer::Shutdown() {
	pendingPaint_.clear();
	WaitGPU();
	fluidProfilerEnabled_ = false;
	fluidProfilerAvailable_ = false;
	fluidProfilerQueries_.Reset();
	for (auto& readback : fluidProfilerReadback_)
		readback.Reset();
	for (auto& readback : fluidBodyReadback_)
		readback.Reset();
	for (auto& pending : fluidBodyPending_)
		pending = false;
	fluidBodySnapshot_ = {};
	hydrantWaterSnapshot_ = {};
	hydrantWaterReadbackEnabled_ = false;
	for (auto& pending : hydrantWaterPending_)
		pending = false;
	fluidProfilerHistoryCount_ = 0;
	fluidProfileStats_ = FluidProfileStats{};
	fluidVolumeReady_ = false;
	volumeHistoryValid_ = false;
	farWaterFrameSettings_ = 0;
	psoFarWaterSplat_.Reset();
	farWaterAccum_.Reset();
	farWaterMomentum_.Reset();
	for (auto& resource : farWaterTextures_)
		resource.Reset();
	rootSigVolumeCompute_.Reset();
	rootSigVolumeDraw_.Reset();
	rootSigVolumeShadow_.Reset();
	psoVolumeShadow_.Reset();
	volumeFrameSettings_ = 0;
	psoVolumeClear_.Reset();
	psoVolumeShapes_.Reset();
	psoVolumeSplat_.Reset();
	psoVolumeResolve_.Reset();
	psoVolumeSmooth_.Reset();
	psoVolumeTemporal_.Reset();
	psoVolumeOccupancy_.Reset();
	psoVolumeRaymarch_.Reset();
	psoVolumeSpray_.Reset();
	volumeAccum_.Reset();
	volumeMomentum_.Reset();
	volumeShapes_.Reset();
	for (auto& texture : volumeTextures_)
		texture.Reset();
	volumeSurfaceDepth_.Reset();
	volumeRtvHeap_.Reset();
	for (auto& target : screenWaterTargets_)
		target.Reset();
	screenWaterRtvHeap_.Reset();
	rootSigScreenWater_.Reset();
	psoScreenWaterSprite_.Reset();
	psoScreenWaterSmooth_.Reset();
	psoScreenWaterComposite_.Reset();
	screenWaterReady_ = false;
	gpuFluidPreviousBuffer_.Reset();
	gpuFluidScratchBuffer_.Reset();
	psoFluidSavePrevious_.Reset();
	psoFluidDelta_.Reset();
	psoFluidApply_.Reset();
	psoFluidVelocity_.Reset();

	instance_ = nullptr;

	for (uint32_t i = 0; i < kFrameCount; ++i) {
		if (upload_[i].buffer)
			upload_[i].buffer->Unmap(0, nullptr);
		upload_[i] = UploadRing{};
	}

	rootSig3D_.Reset();
	pipelines_.clear();
	shaderNames_.clear();

	// Skyboxリソース解放
	rootSigSkybox_.Reset();
	psoSkybox_.Reset();
	skyboxVB_.Reset();
	skyboxIB_.Reset();
	skyboxCubeMapHandle_ = 0;
	envMapSrvGpu_ = {};

	rootSig2D_.Reset();
	pso2D_.Reset();

	psoPP_.Reset();
	rootSigPP_.Reset();
	ppSceneColor_.Reset();
	for (auto& target : bloomDown_)
		target.resource.Reset();
	for (auto& target : bloomUp_)
		target.resource.Reset();
	gtaoTarget_.resource.Reset();
	bloomRtvHeap_.Reset();
	psoBloomDown_.Reset();
	psoBloomUp_.Reset();
	psoGtao_.Reset();
	psoOcclusionComposite_.Reset();
	temporalMotion_.resource.Reset();
	temporalDepth_.resource.Reset();
	dlssOutput_.resource.Reset();
	temporalExposure_.resource.Reset();
	dlssHistoryValid_ = false;
	temporalRtvHeap_.Reset();
	rootSigTemporal_.Reset();
	psoTemporalPrepare_.Reset();
	psoTemporalObjects_.Reset();
	temporalWorlds_.clear();
	temporalJobs_.clear();
	rtGeometry_.clear();
	rtInstances_.clear();
	for (auto& slot : rtFrames_)
		slot = {};
	rtShadowTarget_.resource.Reset();
	rootSigRtShadow_.Reset();
	psoRtShadow_.Reset();
	rtReflectionTarget_.resource.Reset();
	rtIndirectTarget_.resource.Reset();
	rootSigRtLighting_.Reset();
	psoRtLighting_.Reset();
	rtTriangles_.clear();
	psoRtLightingComposite_.Reset();
	rtLightingHdr_.Reset();
	rtLightingRtvHeap_.Reset();
	for (auto& target : rtFilteredReflection_)
		target.resource.Reset();
	for (auto& target : rtFilteredIndirect_)
		target.resource.Reset();
	rootSigRtDenoise_.Reset();
	psoRtDenoise_.Reset();
	rtLightingHistoryValid_ = false;
	ppRtvHeap_.Reset();
	ppSrvGpu_ = {};
	ppRtv_ = {};
	ppSceneState_ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;

	ppSceneDepth_.Reset();
	ppDepthDsvHeap_.Reset();
	ppDepthSrvGpu_ = {};
	ppDepthDsv_ = {};
	ppDepthState_ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;

	// 最終描画先の解放
	finalSceneColor_.Reset();
	finalRtvHeap_.Reset();
	finalSrvGpu_ = {};
	finalRtv_ = {};
	finalSceneState_ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
	psoCopy_.Reset();

	for (uint32_t i = 0; i < kFrameCount; ++i) {
		if (collisionReadbackBuffer_[i] && collisionReadbackMapped_[i])
			collisionReadbackBuffer_[i]->Unmap(0, nullptr);
		collisionReadbackMapped_[i] = nullptr;
		collisionResultBuffer_[i].Reset();
		collisionReadbackBuffer_[i].Reset();
		collisionRequestBuffer_[i].Reset();
	}

	ppEnabled_ = true;
	ppParams_ = PostProcessParams{};

	models_.clear();
	textures_.clear();
	textureCache_.clear();
	meshCache_.clear();
	sceneryLods_.clear();

	window_ = nullptr;
	dev_ = nullptr;
	list_ = nullptr;
	queue_ = nullptr;
	srvHeap_ = nullptr;
	srvInc_ = 0;
	srvCursor_ = 10;

	cbFrameAddr_ = 0;
	cbLightAddr_ = 0;
}

void Renderer::WaitGPU() {
	if (!dev_ || !queue_)
		return;

	// メインループのフェンス番号と独立した一時フェンスで、キューの完了を待つ。
	// アセットのロード中や Update 中でも描画フレームの同期を維持する。
	Microsoft::WRL::ComPtr<ID3D12Fence> tempFence;
	if (FAILED(dev_->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&tempFence))))
		return;

	HANDLE tempEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
	if (!tempEvent)
		return;

	queue_->Signal(tempFence.Get(), 1);
	if (tempFence->GetCompletedValue() < 1) {
		tempFence->SetEventOnCompletion(1, tempEvent);
		WaitForSingleObject(tempEvent, INFINITE);
	}
	CloseHandle(tempEvent);
	// 同期アップロードはすべてここで終わる: ロードの合間もロード画面を動かし続ける。
	LoadingScreen::Pump();
}

void Renderer::BeginFrame(const float clearColorRGBA[4]) {
	(void)clearColorRGBA;
	collisionDispatchCount_ = 0;
	ID3D12DescriptorHeap* heaps[] = {srvHeap_};
	list_->SetDescriptorHeaps(1, heaps);

	const uint32_t fi = window_->FrameIndex();
	fluidFrameUpdated_ = false;
	volumeFrameSettings_ = 0;
	CollectFluidProfile(fi);
	CollectFluidBody(fi);
	CollectHydrantWater(fi);
	CollectMorphMeasure(fi);
	BeginFluidProfile(SceneRender);
	upload_[fi].Reset();

	drawCalls_.clear(); // ドローコールをクリア

	// 毎フレーム最初にカウンタをリセット
	frameDrawCalls_ = 0;
	lastSceneryLodStats_ = sceneryLodStats_;
	sceneryLodStats_ = {};
	frameParticleCount_ = 0;

	if (!worldFrozen_)
		cbFrame_.time += TimeManager::GetInstance().GetDeltaTime();

	// インスタンス描画用のキューをクリア
	instancedDrawCalls_.clear();
	temporalJobs_.clear();
	rtInstances_.clear();
	sceneCameraSet_ = false;
	instancedParticleDrawCalls_.clear();
	liquidParticleDrawCalls_.clear();
	lastIDCIndex_ = -1;
	// WindowDX はこの枠のフェンスを待ち終えている。他の枠はまだ実行中かもしれないので、
	// それらの PBR / RT のディスクリプタテーブルを CPU から上書きしてはいけない。
	srvDynamicCursor_ = kSrvStaticMax + fi * WindowDX::kSrvDynamicCountPerFrame;
	srvDynamicEnd_ = srvDynamicCursor_ + WindowDX::kSrvDynamicCountPerFrame;
	spriteDrawCalls_.clear(); // スプライトもクリア
	overlaySprites_.clear();
	overlayText_.clear();
	topSprites_.clear();
	topText_.clear();
	overlayQueue_ = topQueue_ = false;

	cbFrameAddr_ = 0;
	backBufferBarrierState_ = false;

	framePPEnabled_ = ppEnabled_ && ppSceneColor_;

	if (!worldFrozen_)
		cbFrame_.time += 1.0f / 60.0f;

	{
		const uint32_t off = upload_[fi].Allocate(sizeof(CBFrame), 256);
		if (off != UINT32_MAX) {
			std::memcpy(upload_[fi].mapped + off, &cbFrame_, sizeof(CBFrame));
			cbFrameAddr_ = upload_[fi].buffer->GetGPUVirtualAddress() + off;
		}
	}
	{
		const uint32_t off = upload_[fi].Allocate(sizeof(LightCB), 256);
		if (off != UINT32_MAX) {
			std::memcpy(upload_[fi].mapped + off, &lightCB_, sizeof(LightCB));
			cbLightAddr_ = upload_[fi].buffer->GetGPUVirtualAddress() + off;
		}
	}

	// GameSceneの描画時は常に画面全体(1920x1080)のViewportを使用する
	D3D12_VIEWPORT fullVP = {0.0f, 0.0f, static_cast<float>(window_->kW), static_cast<float>(window_->kH), 0.0f, 1.0f};
	D3D12_RECT fullScissor = {0, 0, static_cast<LONG>(window_->kW), static_cast<LONG>(window_->kH)};
	list_->RSSetViewports(1, &fullVP);
	list_->RSSetScissorRects(1, &fullScissor);
}

void Renderer::SetGameViewport(float x, float y, float w, float h) {
	viewport_.TopLeftX = x;
	viewport_.TopLeftY = y;
	viewport_.Width = w;
	viewport_.Height = h;
	viewport_.MinDepth = 0.0f;
	viewport_.MaxDepth = 1.0f;

	scissor_.left = static_cast<LONG>(x);
	scissor_.top = static_cast<LONG>(y);
	scissor_.right = static_cast<LONG>(x + w);
	scissor_.bottom = static_cast<LONG>(y + h);
}

void Renderer::ResetGameViewport() {
	if (!window_)
		return;
	float w = static_cast<float>(window_->kW);
	float h = static_cast<float>(window_->kH);

	viewport_.TopLeftX = 0.0f;
	viewport_.TopLeftY = 0.0f;
	viewport_.Width = w;
	viewport_.Height = h;
	viewport_.MinDepth = 0.0f;
	viewport_.MaxDepth = 1.0f;

	scissor_.left = 0;
	scissor_.top = 0;
	scissor_.right = static_cast<LONG>(w);
	scissor_.bottom = static_cast<LONG>(h);
}

#include "HdrBloom.inl"
#include "TemporalInputs.inl"
#include "RtShadows.inl"
#include "RtLighting.inl"

#include "../Fluid/FluidMorph.inl"

} // namespace Engine

namespace Engine {

void Renderer::SetSkySpaceBlend(float blend) {
	if (cbFrame_.useCubemapBackground == 0)
		return;
	const float k = blend < 0 ? 0.f : blend > 1 ? 1.f : blend;
	cbFrame_.useCubemapBackground = k <= 0 ? 1u : 2u + uint32_t(k * 1000 + .5f);
}

void Renderer::SetFluidProfilerEnabled(bool enabled) {
	if (enabled && !fluidProfilerAvailable_)
		InitFluidProfiler();
	fluidProfilerEnabled_ = enabled && fluidProfilerAvailable_;
}

void Renderer::SetDirectionalShadowRange(float extent, float depth, float lead) {
	shadowExtent_ = extent;
	shadowDepth_ = depth;
	shadowLead_ = lead;
}

void Renderer::SetSumiETextures(TextureHandle paper, TextureHandle vignette) {
	sumiEPaperTex_ = paper;
	sumiEVignetteTex_ = vignette;
}

auto Renderer::GetTextureSrvGpu(TextureHandle handle) const -> D3D12_GPU_DESCRIPTOR_HANDLE {
	if (handle < textures_.size())
		return textures_[handle].srvGpu;
	return D3D12_GPU_DESCRIPTOR_HANDLE{0};
}

float Renderer::PackLiquidBlend(float motion, float slopeRight, float slopeForward) {
	auto step = [](float v, float lo, float hi) {
		return std::round((std::clamp)((v - lo) / (hi - lo), 0.f, 1.f) * 100.f);
	};
	return kLiquidBlendPacked + step(motion, 0, 1) +
	       101.f * (step(slopeRight, -1, 1) + 101.f * step(slopeForward, -1, 1));
}

void Renderer::SetFluidMorphTargets(
    std::vector<FluidMorphTarget> targets, uint64_t revision, uint32_t mask, bool seed, float frameDt) {
	fluidMorphTargets_ = std::move(targets);
	fluidMorphRevision_ = revision;
	fluidMorphRetargetMask_ |= mask;
	fluidMorphSeedPending_ |= seed;
	fluidMorphDt_ = frameDt;
}

void Renderer::EnableHydrantWaterReadback(bool enabled) {
	hydrantWaterReadbackEnabled_ = enabled;
	if (!enabled) {
		hydrantWaterSnapshot_.particles.clear();
		for (auto& pending : hydrantWaterPending_)
			pending = false;
		++hydrantWaterSnapshot_.serial;
	}
}

void Renderer::SetHydrantTerrain(float x, float z, float cell, uint32_t n, std::vector<float> heights) {
	hydrantTerrainX_ = x;
	hydrantTerrainZ_ = z;
	hydrantTerrainCell_ = cell;
	hydrantTerrainSize_ = n;
	hydrantTerrain_ = std::move(heights);
}

void Renderer::ClearHydrantTerrain() {
	hydrantTerrain_.clear();
	hydrantTerrainSize_ = 0;
}

void Renderer::SetSlimeGround(Vector3 slopeHeight, bool grounded) {
	slimeGround_ = slopeHeight;
	slimeGrounded_ = grounded;
}

void Renderer::SetPoolWater(uint32_t particles, float spacing) {
	poolWaterParticles_ = (std::clamp)(particles, 1u, kPoolFluidMaxCapacity);
	poolWaterSpacing_ = (std::clamp)(spacing, kPoolWaterSpacingMin, kPoolWaterSpacingMax);
}

void Renderer::SetFluidVolumeFocus(const Vector3& low, const Vector3& high) {
	fluidVolumeFocusActive_ = true;
	fluidVolumeFocusLow_ = low;
	fluidVolumeFocusHigh_ = high;
}

void Renderer::ClearGPUFluid() {
	gpuFluidActiveParticleCount_ = 0;
	gpuFluidPhaseMask_ = 0;
	volumeHistoryValid_ = false;
	isGPUFluidInitialized_ = false;
	fluidMorphTargets_.clear();
	fluidTendrils_.clear();
	fluidVolumeExtras_.clear();
	fluidVolumeFocusActive_ = false;
	fluidMorphApplied_ = ~uint64_t(0);
	fluidMorphRetargetMask_ = kFluidMorphAllBodies;
	gpuFluidSplashSpheres_.clear();
	EnableHydrantWaterReadback(false);
}

void Renderer::SetGPUFluidTether(const Vector3& tip, bool active) {
	gpuFluidTetherTip_ = tip;
	gpuFluidTetherActive_ = active;
}

void Renderer::SetChronoFluidPresentation(float opacity, float flash, bool paused) {
	chronoFluidOpacity_ = opacity;
	chronoFluidFlash_ = flash;
	chronoFluidPaused_ = paused;
}

void Renderer::SetFluidInterior(float amount, float itemDepth) {
	fluidInterior_ = amount;
	fluidInteriorDepth_ = itemDepth;
}

} // namespace Engine
