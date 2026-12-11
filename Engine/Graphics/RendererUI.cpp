// RendererUI.cpp
// UI の描画先・スプライトと文字・3D の線の描画。
#include "RendererShared.h"

using Microsoft::WRL::ComPtr;
using namespace DirectX;

namespace Engine {

bool Renderer::InitFinalTarget_() {
	if (finalSceneColor_)
		return true;
	// 最終描画用テクスチャの作成
	{
		const UINT W = Engine::WindowDX::kW;
		const UINT H = Engine::WindowDX::kH;
		D3D12_RESOURCE_DESC rd{};
		rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
		rd.Width = W;
		rd.Height = H;
		rd.DepthOrArraySize = 1;
		rd.MipLevels = 1;
		rd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		rd.SampleDesc.Count = 1;
		rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
		D3D12_CLEAR_VALUE cv{};
		cv.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		std::memcpy(cv.Color, kFinalSceneClearColor, sizeof(float) * 4);

		CD3DX12_HEAP_PROPERTIES heap(D3D12_HEAP_TYPE_DEFAULT);
		HRESULT hr = dev_->CreateCommittedResource(
		    &heap, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &cv,
		    IID_PPV_ARGS(&finalSceneColor_));
		if (FAILED(hr))
			return false;
		finalSceneState_ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;

		D3D12_DESCRIPTOR_HEAP_DESC hd{};
		hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
		hd.NumDescriptors = 64; // 流体の再構成で交互に使う RTV 6 つを含む。
		hr = dev_->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&finalRtvHeap_));
		if (FAILED(hr))
			return false;
		finalRtv_ = finalRtvHeap_->GetCPUDescriptorHandleForHeapStart();
		dev_->CreateRenderTargetView(finalSceneColor_.Get(), nullptr, finalRtv_);

		const uint32_t idx = AllocateSrvIndex();
		D3D12_CPU_DESCRIPTOR_HANDLE cpu = window_->SRV_CPU((int)idx);
		D3D12_CPU_DESCRIPTOR_HANDLE cpuMaster = window_->SRV_CPU_Master((int)idx);
		finalSrvGpu_ = window_->SRV_GPU((int)idx);
		D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
		srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		srv.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
		srv.Texture2D.MipLevels = 1;
		dev_->CreateShaderResourceView(finalSceneColor_.Get(), &srv, cpu);
		dev_->CreateShaderResourceView(finalSceneColor_.Get(), &srv, cpuMaster);
	}

	return true;
}

bool Renderer::InitUIFrame_() {
	if (!InitFinalTarget_())
		return false;
	for (uint32_t i = 0; i < kFrameCount; ++i) {
		if (FAILED(dev_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&uiAlloc_[i]))))
			return false;
		uiUpload_[i].sizeBytes = 4 * 1024 * 1024;
		CD3DX12_HEAP_PROPERTIES heap(D3D12_HEAP_TYPE_UPLOAD);
		CD3DX12_RESOURCE_DESC desc = CD3DX12_RESOURCE_DESC::Buffer(uiUpload_[i].sizeBytes);
		if (FAILED(dev_->CreateCommittedResource(
		        &heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
		        IID_PPV_ARGS(&uiUpload_[i].buffer))))
			return false;
		if (FAILED(uiUpload_[i].buffer->Map(0, nullptr, (void**)&uiUpload_[i].mapped)))
			return false;
	}
	if (FAILED(dev_->CreateCommandList(
	        0, D3D12_COMMAND_LIST_TYPE_DIRECT, uiAlloc_[0].Get(), nullptr, IID_PPV_ARGS(&uiList_))))
		return false;
	uiList_->Close();
	return true;
}

void Renderer::SetEditorLoadingViewport(float x, float y, float w, float h) {
	RECT rc{};
	GetClientRect(window_->GetHwnd(), &rc);
	const float sx = float(WindowDX::kW) / (std::max)(1L, rc.right);
	const float sy = float(WindowDX::kH) / (std::max)(1L, rc.bottom);
	editorLoadingViewport_ = {x * sx, y * sy, w * sx, h * sy, 0.f, 1.f};
	editorPresented_ = true;
}

bool Renderer::MapLoadingPointer(float& x, float& y) const {
	if (!preserveEditorLoading_)
		return true;
	const auto& v = editorLoadingViewport_;
	if (v.Width <= 0 || v.Height <= 0 || x < v.TopLeftX || y < v.TopLeftY || x >= v.TopLeftX + v.Width ||
	    y >= v.TopLeftY + v.Height)
		return false;
	x = (x - v.TopLeftX) * WindowDX::kW / v.Width;
	y = (y - v.TopLeftY) * WindowDX::kH / v.Height;
	return true;
}

// Present より前に取り込む: flip-discard のスワップチェーンでは、前に表示した
// バッファの中身が残っている保証がない。
void Renderer::CaptureEditorLoadingBackground(ID3D12GraphicsCommandList* commands) {
	auto* captureList = commands ? commands : list_;
	auto* source = window_->GetCurrentBackBufferResource();
	const bool first = !editorLoadingBackground_;
	if (first) {
		auto desc = source->GetDesc();
		desc.Flags = D3D12_RESOURCE_FLAG_NONE;
		CD3DX12_HEAP_PROPERTIES heap(D3D12_HEAP_TYPE_DEFAULT);
		if (FAILED(dev_->CreateCommittedResource(
		        &heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
		        IID_PPV_ARGS(&editorLoadingBackground_))))
			return;
	} else {
		auto writable = CD3DX12_RESOURCE_BARRIER::Transition(
		    editorLoadingBackground_.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
		captureList->ResourceBarrier(1, &writable);
	}
	auto readable = CD3DX12_RESOURCE_BARRIER::Transition(
	    source, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_SOURCE);
	captureList->ResourceBarrier(1, &readable);
	captureList->CopyResource(editorLoadingBackground_.Get(), source);
	readable = CD3DX12_RESOURCE_BARRIER::Transition(
	    source, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
	captureList->ResourceBarrier(1, &readable);
	auto ready = CD3DX12_RESOURCE_BARRIER::Transition(
	    editorLoadingBackground_.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COPY_SOURCE);
	captureList->ResourceBarrier(1, &ready);
}

bool Renderer::PrepareEditorLoadingFrame() {
	preserveEditorLoading_ = editorPresented_ && editorLoadingBackground_;
	return preserveEditorLoading_;
}

void Renderer::RenderUIFrame(
    const std::function<void()>& draw, const std::function<void(ID3D12GraphicsCommandList*)>& composite) {
	const uint32_t fi = window_->FrameIndex();
	uiAlloc_[fi]->Reset();
	uiList_->Reset(uiAlloc_[fi].Get(), nullptr);
	uiUpload_[fi].Reset();
	srvDynamicCursor_ = kSrvStaticMax + fi * WindowDX::kSrvDynamicCountPerFrame;
	srvDynamicEnd_ = srvDynamicCursor_ + WindowDX::kSrvDynamicCountPerFrame;
	spriteDrawCalls_.clear();
	textVerticesMap_.clear();
	overlaySprites_.clear();
	overlayText_.clear();
	topSprites_.clear();
	topText_.clear();
	overlayQueue_ = topQueue_ = false;
	tUiList_ = uiList_.Get();
	tUiUpload_ = &uiUpload_[fi];
	ID3D12DescriptorHeap* heaps[] = {srvHeap_};
	uiList_->SetDescriptorHeaps(1, heaps);
	if (draw)
		draw();

	const D3D12_VIEWPORT fullVP = {0.0f, 0.0f, static_cast<float>(window_->kW), static_cast<float>(window_->kH),
	                               0.0f, 1.0f};
	const D3D12_RECT fullScissor = {0, 0, static_cast<LONG>(window_->kW), static_cast<LONG>(window_->kH)};
	ID3D12Resource* backBuffer = window_->GetCurrentBackBufferResource();
	if (preserveEditorLoading_) {
		auto toCopy = CD3DX12_RESOURCE_BARRIER::Transition(
		    backBuffer, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_COPY_DEST);
		uiList_->ResourceBarrier(1, &toCopy);
		uiList_->CopyResource(backBuffer, editorLoadingBackground_.Get());
		toCopy = CD3DX12_RESOURCE_BARRIER::Transition(
		    backBuffer, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PRESENT);
		uiList_->ResourceBarrier(1, &toCopy);
	}
	auto toTarget = CD3DX12_RESOURCE_BARRIER::Transition(
	    backBuffer, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
	uiList_->ResourceBarrier(1, &toTarget);
	auto rtvBack = window_->GetCurrentRTV();
	const float clear[] = {0.022f, 0.045f, 0.035f, 1.0f};
	if (composite) {
		auto writable = CD3DX12_RESOURCE_BARRIER::Transition(
		    finalSceneColor_.Get(), finalSceneState_, D3D12_RESOURCE_STATE_RENDER_TARGET);
		uiList_->ResourceBarrier(1, &writable);
		finalSceneState_ = D3D12_RESOURCE_STATE_RENDER_TARGET;
		uiList_->OMSetRenderTargets(1, &finalRtv_, FALSE, nullptr);
		uiList_->ClearRenderTargetView(finalRtv_, clear, 0, nullptr);
	} else
		uiList_->OMSetRenderTargets(1, &rtvBack, FALSE, nullptr);
	if (!composite && !preserveEditorLoading_)
		uiList_->ClearRenderTargetView(rtvBack, clear, 0, nullptr);
	// エディタがスプライトのビューポートを Game パネルの大きさに狭めていることがある。
	const D3D12_VIEWPORT savedViewport = viewport_;
	const D3D12_RECT savedScissor = scissor_;
	viewport_ = !composite && preserveEditorLoading_ ? editorLoadingViewport_ : fullVP;
	scissor_ = !composite && preserveEditorLoading_ ? D3D12_RECT{
		LONG((std::max)(0.f, viewport_.TopLeftX)), LONG((std::max)(0.f, viewport_.TopLeftY)),
		LONG((std::min)(float(WindowDX::kW), viewport_.TopLeftX + viewport_.Width)),
		LONG((std::min)(float(WindowDX::kH), viewport_.TopLeftY + viewport_.Height))} : fullScissor;
	if (viewport_.Width > 0 && viewport_.Height > 0 && scissor_.right > scissor_.left &&
	    scissor_.bottom > scissor_.top) {
		FlushSprites();
		FlushText();
		FlushOverlayQueue();
	}
	spriteDrawCalls_.clear();
	textVerticesMap_.clear();
	overlaySprites_.clear();
	overlayText_.clear();
	topSprites_.clear();
	topText_.clear();
	viewport_ = savedViewport;
	scissor_ = savedScissor;
	tUiList_ = nullptr;
	tUiUpload_ = nullptr;
	if (composite) {
		auto readable = CD3DX12_RESOURCE_BARRIER::Transition(
		    finalSceneColor_.Get(), finalSceneState_, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
		uiList_->ResourceBarrier(1, &readable);
		finalSceneState_ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
		uiList_->OMSetRenderTargets(1, &rtvBack, FALSE, nullptr);
		uiList_->ClearRenderTargetView(rtvBack, clear, 0, nullptr);
		uiList_->RSSetViewports(1, &fullVP);
		uiList_->RSSetScissorRects(1, &fullScissor);
		composite(uiList_.Get());
	}
	window_->PresentList(uiList_.Get());
}

void Renderer::FlushSprites() {
	ID3D12GraphicsCommandList* cl = tUiList_ ? tUiList_ : list_;
	UploadRing& up = tUiUpload_ ? *tUiUpload_ : upload_[window_->FrameIndex()];
	if (spriteDrawCalls_.empty())
		return;

	// レイヤー値で安定ソート（小さい値が先 = 奥に描画）
	std::stable_sort(
	    spriteDrawCalls_.begin(), spriteDrawCalls_.end(),
	    [](const SpriteDrawCall& a, const SpriteDrawCall& b) { return a.desc.layer < b.desc.layer; });

	const float W = (float)Engine::WindowDX::kW;
	const float H = (float)Engine::WindowDX::kH;

	ID3D12DescriptorHeap* heaps[] = {srvHeap_};
	cl->SetDescriptorHeaps(1, heaps);
	cl->SetPipelineState(pso2D_.Get());
	cl->SetGraphicsRootSignature(rootSig2D_.Get());
	cl->RSSetViewports(1, &viewport_);
	cl->RSSetScissorRects(1, &scissor_);
	cl->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	for (const auto& dc : spriteDrawCalls_) {
		const auto& s = dc.desc;
		auto texH = dc.tex;

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4324)
#endif
		// スプライトのシェーダーへ渡す定数 (行列と色)
		struct alignas(256) CBSprite {
			Matrix4x4 mvp;
			float color[4];
		};
#ifdef _MSC_VER
#pragma warning(pop)
#endif

		CBSprite cb{};
		cb.mvp = Matrix4x4::Identity();
		cb.color[0] = s.color.x;
		cb.color[1] = s.color.y;
		cb.color[2] = s.color.z;
		cb.color[3] = s.color.w;

		const uint32_t cbOff = up.Allocate(sizeof(CBSprite), 256);
		if (cbOff == UINT32_MAX)
			continue;
		std::memcpy(up.mapped + cbOff, &cb, sizeof(CBSprite));
		cl->SetGraphicsRootConstantBufferView(0, up.buffer->GetGPUVirtualAddress() + cbOff);

		auto ToNDCX = [&](float x) { return (x / W) * 2.0f - 1.0f; };
		auto ToNDCY = [&](float y) { return 1.0f - (y / H) * 2.0f; };
		const float cx = s.x + s.w * 0.5f;
		const float cy = s.y + s.h * 0.5f;

		// スプライトの 1 つの頂点 (位置と UV)
		struct V {
			float x, y;
			float u, v;
		};
		auto Rot = [&](float x, float y) {
			float px = x - cx;
			float py = y - cy;
			const float c = cosf(s.rotationRad);
			const float si = sinf(s.rotationRad);
			float rx = px * c - py * si;
			float ry = px * si + py * c;
			return std::pair<float, float>(cx + rx, cy + ry);
		};
		auto P = [&](float sx, float sy) {
			auto [rx, ry] = Rot(sx, sy);
			return std::pair<float, float>(ToNDCX(rx), ToNDCY(ry));
		};

		auto p00 = P(s.x, s.y);
		auto p10 = P(s.x + s.w, s.y);
		auto p01 = P(s.x, s.y + s.h);
		auto p11 = P(s.x + s.w, s.y + s.h);

		V vtx[] = {
		    {p00.first, p00.second, 0 * s.uvScaleOffset.x + s.uvScaleOffset.z,
		     0 * s.uvScaleOffset.y + s.uvScaleOffset.w},
		    {p10.first, p10.second, 1 * s.uvScaleOffset.x + s.uvScaleOffset.z,
		     0 * s.uvScaleOffset.y + s.uvScaleOffset.w},
		    {p01.first, p01.second, 0 * s.uvScaleOffset.x + s.uvScaleOffset.z,
		     1 * s.uvScaleOffset.y + s.uvScaleOffset.w},
		    {p01.first, p01.second, 0 * s.uvScaleOffset.x + s.uvScaleOffset.z,
		     1 * s.uvScaleOffset.y + s.uvScaleOffset.w},
		    {p10.first, p10.second, 1 * s.uvScaleOffset.x + s.uvScaleOffset.z,
		     0 * s.uvScaleOffset.y + s.uvScaleOffset.w},
		    {p11.first, p11.second, 1 * s.uvScaleOffset.x + s.uvScaleOffset.z,
		     1 * s.uvScaleOffset.y + s.uvScaleOffset.w},
		};

		const uint32_t vbOff = up.Allocate(sizeof(vtx), 16);
		if (vbOff == UINT32_MAX)
			continue;
		std::memcpy(up.mapped + vbOff, vtx, sizeof(vtx));

		D3D12_VERTEX_BUFFER_VIEW vbv{};
		vbv.BufferLocation = up.buffer->GetGPUVirtualAddress() + vbOff;
		vbv.SizeInBytes = sizeof(vtx);
		vbv.StrideInBytes = sizeof(V);

		cl->IASetVertexBuffers(0, 1, &vbv);
		cl->SetGraphicsRootDescriptorTable(1, textures_[texH].srvGpu);
		cl->DrawInstanced(6, 1, 0, 0);
	}
}

// テキスト描画システム

bool Renderer::InitTextSystem(const std::string& fontPath, float pixelHeight) {
	std::lock_guard<std::recursive_mutex> lock(textMutex_);
	// 既にこのフォントがロード済みなら何もしない
	if (glyphCaches_.count(fontPath))
		return true;

	// "フォントのパス#256" は同じフォントを大きな文字用の解像度で読む
	std::string file = fontPath;
	if (const size_t mark = fontPath.rfind('#'); mark != std::string::npos) {
		file = fontPath.substr(0, mark);
		pixelHeight = std::stof(fontPath.substr(mark + 1));
	}
	auto cache = std::make_unique<DynamicGlyphCache>();
	if (!cache->Initialize(this, file, pixelHeight)) {
		return false;
	}
	glyphCaches_[fontPath] = std::move(cache);

	// テキスト描画用 PSO が未作成なら作成 (初回のみ)
	if (!psoText_) {
		if (!rootSig2D_)
			return false;

		static const char* kVSText = R"(
struct VSIn { float2 pos : POSITION; float2 uv : TEXCOORD0; float4 color : COLOR0; };
struct VSOut { float4 svpos : SV_POSITION; float2 uv : TEXCOORD0; float4 color : COLOR0; };
VSOut main(VSIn v) {
    VSOut o;
    o.svpos = float4(v.pos, 0, 1);
    o.uv = v.uv;
    o.color = v.color;
    return o;
})";

		static const char* kPSText = R"(
Texture2D gTex : register(t0);
SamplerState gSmp : register(s0);
struct PSIn { float4 svpos : SV_POSITION; float2 uv : TEXCOORD0; float4 color : COLOR0; };
float4 main(PSIn i) : SV_TARGET {
    float alpha = gTex.Sample(gSmp, i.uv).r;
    return float4(i.color.rgb, i.color.a * alpha);
})";

		auto vsBlob = CompileShader(kVSText, "main", "vs_5_0");
		auto psBlob = CompileShader(kPSText, "main", "ps_5_0");
		if (!vsBlob || !psBlob)
			return false;

		D3D12_INPUT_ELEMENT_DESC layout[] = {
		    {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		    {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		};

		D3D12_GRAPHICS_PIPELINE_STATE_DESC pso{};
		pso.pRootSignature = rootSig2D_.Get();
		pso.VS = {vsBlob->GetBufferPointer(), vsBlob->GetBufferSize()};
		pso.PS = {psBlob->GetBufferPointer(), psBlob->GetBufferSize()};
		pso.InputLayout = {layout, _countof(layout)};
		pso.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
		pso.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
		pso.NumRenderTargets = 1;
		pso.SampleDesc.Count = 1;
		pso.SampleMask = UINT_MAX;
		pso.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);

		auto blend = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
		blend.RenderTarget[0].BlendEnable = TRUE;
		blend.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
		blend.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
		blend.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
		blend.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;
		blend.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
		blend.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
		blend.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
		pso.BlendState = blend;

		pso.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
		pso.DepthStencilState.DepthEnable = FALSE;
		pso.DSVFormat = DXGI_FORMAT_UNKNOWN;

		if (FAILED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoText_)))) {
			return false;
		}
	}

	return true;
}

void Renderer::DrawString(
    const std::string& text, float x, float y, float scale, const Vector4& color, const std::string& fontPath) {
	if (uiThreadActive_ && !tUiThread_)
		return;
	std::lock_guard<std::recursive_mutex> lock(textMutex_);
	// フォントが未ロードなら遅延初期化
	if (!glyphCaches_.count(fontPath)) {
		if (!InitTextSystem(fontPath, 64.0f))
			return;
	}
	auto& cache = glyphCaches_[fontPath];
	if (!cache || !cache->IsInitialized())
		return;

	const float W = static_cast<float>(Engine::WindowDX::kW);
	const float H = static_cast<float>(Engine::WindowDX::kH);

	auto codepoints = Utf8ToCodepoints(text);

	float cursorX = x;
	float cursorY = y;

	int ascent = cache->GetAscent();
	float scaledAscent = ascent * scale;

	auto& vertices = (topQueue_ ? topText_ : overlayQueue_ ? overlayText_ : textVerticesMap_)[fontPath];

	for (uint32_t cp : codepoints) {
		// 改行処理
		if (cp == '\n') {
			cursorX = x;
			cursorY += cache->GetLineHeight() * scale;
			continue;
		}
		// タブ → 4スペース分
		if (cp == '\t') {
			const CachedGlyph* spaceGlyph = cache->GetGlyph(' ');
			if (spaceGlyph) {
				cursorX += spaceGlyph->metrics.advance * scale * 4.0f;
			}
			continue;
		}

		const CachedGlyph* glyph = cache->GetGlyph(cp);
		if (!glyph)
			continue;

		if (glyph->hasBitmap) {
			// Quadの位置を計算 (ピクセル座標)
			float xPos = cursorX + glyph->metrics.bearingX * scale;
			float yPos = cursorY + (scaledAscent - glyph->metrics.bearingY * scale);
			float w = glyph->metrics.width * scale;
			float h = glyph->metrics.height * scale;

			// ピクセル座標 → NDC
			auto toNdcX = [W](float px) { return (px / W) * 2.0f - 1.0f; };
			auto toNdcY = [H](float py) { return 1.0f - (py / H) * 2.0f; };

			float nx0 = toNdcX(xPos);
			float ny0 = toNdcY(yPos);
			float nx1 = toNdcX(xPos + w);
			float ny1 = toNdcY(yPos + h);

			// 6頂点 (2三角形)
			TextVertex v0 = {nx0, ny0, glyph->u0, glyph->v0, color.x, color.y, color.z, color.w};
			TextVertex v1 = {nx1, ny0, glyph->u1, glyph->v0, color.x, color.y, color.z, color.w};
			TextVertex v2 = {nx0, ny1, glyph->u0, glyph->v1, color.x, color.y, color.z, color.w};
			TextVertex v3 = {nx0, ny1, glyph->u0, glyph->v1, color.x, color.y, color.z, color.w};
			TextVertex v4 = {nx1, ny0, glyph->u1, glyph->v0, color.x, color.y, color.z, color.w};
			TextVertex v5 = {nx1, ny1, glyph->u1, glyph->v1, color.x, color.y, color.z, color.w};

			vertices.push_back(v0);
			vertices.push_back(v1);
			vertices.push_back(v2);
			vertices.push_back(v3);
			vertices.push_back(v4);
			vertices.push_back(v5);
		}

		cursorX += glyph->metrics.advance * scale;
	}
}

void Renderer::FlushText() {
	std::lock_guard<std::recursive_mutex> lock(textMutex_);
	ID3D12GraphicsCommandList* cl = tUiList_ ? tUiList_ : list_;
	UploadRing& up = tUiUpload_ ? *tUiUpload_ : upload_[window_->FrameIndex()];
	if (textVerticesMap_.empty() || !psoText_)
		return;

	ID3D12DescriptorHeap* heaps[] = {srvHeap_};
	cl->SetDescriptorHeaps(1, heaps);
	cl->SetPipelineState(psoText_.Get());
	cl->SetGraphicsRootSignature(rootSig2D_.Get());
	cl->RSSetViewports(1, &viewport_);
	cl->RSSetScissorRects(1, &scissor_);
	cl->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	// b0: ダミーのCBSprite
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4324)
#endif
	// スプライトのシェーダーへ渡す定数 (行列と色)
	struct alignas(256) CBSprite {
		Matrix4x4 mvp;
		float color[4];
	};
#ifdef _MSC_VER
#pragma warning(pop)
#endif
	CBSprite cb{};
	cb.mvp = Matrix4x4::Identity();
	cb.color[0] = cb.color[1] = cb.color[2] = cb.color[3] = 1.0f;
	const uint32_t cbOff = up.Allocate(sizeof(CBSprite), 256);
	if (cbOff != UINT32_MAX) {
		std::memcpy(up.mapped + cbOff, &cb, sizeof(CBSprite));
		cl->SetGraphicsRootConstantBufferView(0, up.buffer->GetGPUVirtualAddress() + cbOff);
	}

	// フォントごとにアトラスSRVをバインドして描画
	for (auto& [fontKey, vertices] : textVerticesMap_) {
		if (vertices.empty())
			continue;

		auto it = glyphCaches_.find(fontKey);
		if (it == glyphCaches_.end() || !it->second)
			continue;

		const uint32_t vertCount = static_cast<uint32_t>(vertices.size());
		const uint32_t bytesNeeded = vertCount * sizeof(TextVertex);

		const uint32_t vbOff = up.Allocate(bytesNeeded, 16);
		if (vbOff == UINT32_MAX)
			continue;

		std::memcpy(up.mapped + vbOff, vertices.data(), bytesNeeded);

		// このフォントのアトラスSRVをバインド
		uint32_t texIdx = AllocateDynamicSrvIndex(1);
		if (texIdx != UINT32_MAX) {
			D3D12_CPU_DESCRIPTOR_HANDLE dest = window_->SRV_CPU(static_cast<int>(texIdx));
			dev_->CopyDescriptorsSimple(
			    1, dest, it->second->GetAtlasSrvCpuMaster(), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
			cl->SetGraphicsRootDescriptorTable(1, window_->SRV_GPU(static_cast<int>(texIdx)));
		} else {
			// 枠が足りないときは固定の番号で付ける (前のフォントのアトラスのまま描かないように)
			cl->SetGraphicsRootDescriptorTable(1, it->second->GetAtlasSrvGpu());
		}

		D3D12_VERTEX_BUFFER_VIEW vbv{};
		vbv.BufferLocation = up.buffer->GetGPUVirtualAddress() + vbOff;
		vbv.SizeInBytes = bytesNeeded;
		vbv.StrideInBytes = sizeof(TextVertex);

		cl->IASetVertexBuffers(0, 1, &vbv);
		cl->DrawInstanced(vertCount, 1, 0, 0);
	}

	textVerticesMap_.clear();
}

float Renderer::MeasureTextWidth(const std::string& text, float scale, const std::string& fontPath) {
	std::lock_guard<std::recursive_mutex> lock(textMutex_);
	// フォントが未ロードなら遅延初期化
	if (!glyphCaches_.count(fontPath)) {
		if (!InitTextSystem(fontPath, 64.0f))
			return 0.0f;
	}
	auto it = glyphCaches_.find(fontPath);
	if (it == glyphCaches_.end() || !it->second || !it->second->IsInitialized())
		return 0.0f;
	auto& cache = it->second;

	auto codepoints = Utf8ToCodepoints(text);
	float width = 0.0f;

	for (uint32_t cp : codepoints) {
		if (cp == '\n')
			break;
		if (cp == '\t') {
			const CachedGlyph* spaceGlyph = cache->GetGlyph(' ');
			if (spaceGlyph)
				width += spaceGlyph->metrics.advance * scale * 4.0f;
			continue;
		}
		const CachedGlyph* glyph = cache->GetGlyph(cp);
		if (glyph) {
			width += glyph->metrics.advance * scale;
		}
	}
	return width;
}

float Renderer::GetTextLineHeight(float scale, const std::string& fontPath) const {
	auto it = glyphCaches_.find(fontPath);
	if (it == glyphCaches_.end() || !it->second || !it->second->IsInitialized())
		return 0.0f;
	return it->second->GetLineHeight() * scale;
}

// 3Dライン描画（蓄積API）
void Renderer::DrawLine3D(const Vector3& p0, const Vector3& p1, const Vector4& color, bool xray) {
	if (xray) {
		if (lineVerticesXRay_.size() + 2 > kMaxLineVertices)
			return; // 溢れ防止
		lineVerticesXRay_.push_back({p0.x, p0.y, p0.z, color.x, color.y, color.z, color.w});
		lineVerticesXRay_.push_back({p1.x, p1.y, p1.z, color.x, color.y, color.z, color.w});
	} else {
		if (lineVertices_.size() + 2 > kMaxLineVertices)
			return; // 溢れ防止
		lineVertices_.push_back({p0.x, p0.y, p0.z, color.x, color.y, color.z, color.w});
		lineVertices_.push_back({p1.x, p1.y, p1.z, color.x, color.y, color.z, color.w});
	}
}

// 蓄積した3Dラインを一括描画
void Renderer::FlushLines() {
	auto drawBuffer = [&](const std::vector<LineVertex>& vertices, ID3D12PipelineState* pipeline) {
		if (vertices.empty())
			return;

		const uint32_t vertCount = static_cast<uint32_t>(vertices.size());
		const uint32_t bytesNeeded = vertCount * sizeof(LineVertex);

		const uint32_t fi = window_->FrameIndex();
		const uint32_t off = upload_[fi].Allocate(bytesNeeded, 16);
		if (off == UINT32_MAX)
			return;

		std::memcpy(upload_[fi].mapped + off, vertices.data(), bytesNeeded);

		ID3D12DescriptorHeap* heaps[] = {srvHeap_};
		list_->SetDescriptorHeaps(1, heaps);

		list_->SetPipelineState(pipeline);
		list_->SetGraphicsRootSignature(rootSig3D_.Get());
		list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);

		// 未バインドによるDevice Removed防止 (b1, b2, t0, b3, t1, t2, t3)
		list_->SetGraphicsRootConstantBufferView(1, cbFrameAddr_);
		list_->SetGraphicsRootConstantBufferView(2, cbFrameAddr_);
		list_->SetGraphicsRootDescriptorTable(3, textures_[0].srvGpu);
		list_->SetGraphicsRootConstantBufferView(4, cbFrameAddr_);
		list_->SetGraphicsRootDescriptorTable(5, textures_[0].srvGpu);
		list_->SetGraphicsRootShaderResourceView(6, upload_[fi].buffer->GetGPUVirtualAddress());
		list_->SetGraphicsRootDescriptorTable(7, textures_[0].srvGpu);

		list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_LINELIST);

		D3D12_VERTEX_BUFFER_VIEW vbv{};
		vbv.BufferLocation = upload_[fi].buffer->GetGPUVirtualAddress() + off;
		vbv.SizeInBytes = bytesNeeded;
		vbv.StrideInBytes = sizeof(LineVertex);
		list_->IASetVertexBuffers(0, 1, &vbv);

		list_->DrawInstanced(vertCount, 1, 0, 0);
	};

	drawBuffer(lineVertices_, psoLine3D_.Get());
	drawBuffer(lineVerticesXRay_, psoLine3DXRay_.Get());

	lineVertices_.clear();
	lineVerticesXRay_.clear();
}

} // namespace Engine
