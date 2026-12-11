#include "FluidVolumeShared.h"

using Microsoft::WRL::ComPtr;

namespace Engine {
namespace {
static_assert(sizeof(FarWaterConstants) == 48);
static_assert(sizeof(VolumeConstants) == 224);
static_assert(kVolumeComputeConstantCount + 7 * 2 + 5 <= 64);
static_assert(3 * 2 + 3 * 2 + 10 <= 64); // CBV 3 つ、構造化バッファの SRV 3 つ、テーブル 10 個。
static_assert(sizeof(Renderer::GPUFluidParticle) == 64);
} // namespace

bool Renderer::InitFluidVolume() {
	if (!isGPUFluidReady_)
		return false;
	CD3DX12_ROOT_PARAMETER compute[13];
	CD3DX12_DESCRIPTOR_RANGE computeRanges[5];
	compute[0].InitAsConstants(kVolumeComputeConstantCount, 1);
	for (UINT i = 0; i < 4; ++i)
		compute[i + 1].InitAsShaderResourceView(i);
	for (UINT i = 0; i < 3; ++i)
		compute[i + 5].InitAsUnorderedAccessView(i);
	for (UINT i = 0; i < 5; ++i) {
		computeRanges[i].Init(
		    i < 2 ? D3D12_DESCRIPTOR_RANGE_TYPE_UAV : D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, i < 2 ? i + 3 : i + 2);
		compute[i + 8].InitAsDescriptorTable(1, &computeRanges[i]);
	}
	CD3DX12_STATIC_SAMPLER_DESC sampler(
	    0, D3D12_FILTER_MIN_MAG_MIP_LINEAR, D3D12_TEXTURE_ADDRESS_MODE_CLAMP, D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
	    D3D12_TEXTURE_ADDRESS_MODE_CLAMP);
	auto root = [&](CD3DX12_ROOT_PARAMETER* parameters, UINT count, ComPtr<ID3D12RootSignature>& result) {
		CD3DX12_ROOT_SIGNATURE_DESC desc(count, parameters, 1, &sampler);
		ComPtr<ID3DBlob> blob, error;
		if (FAILED(D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &error))) {
			if (error)
				OutputDebugStringA(static_cast<const char*>(error->GetBufferPointer()));
			return false;
		}
		return SUCCEEDED(
		    dev_->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&result)));
	};
	if (!root(compute, _countof(compute), rootSigVolumeCompute_))
		return false;
	CD3DX12_ROOT_PARAMETER draw[16];
	CD3DX12_DESCRIPTOR_RANGE drawRanges[10];
	draw[0].InitAsConstantBufferView(0);
	draw[1].InitAsConstantBufferView(1);
	for (UINT i = 0; i < 4; ++i) {
		drawRanges[i].Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, i);
		draw[i + 2].InitAsDescriptorTable(
		    1, &drawRanges[i], i == 0 ? D3D12_SHADER_VISIBILITY_ALL : D3D12_SHADER_VISIBILITY_PIXEL);
	}
	draw[6].InitAsShaderResourceView(4);
	draw[7].InitAsShaderResourceView(5);
	for (UINT i = 4; i < 6; ++i) {
		drawRanges[i].Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, i + 2);
		draw[i + 4].InitAsDescriptorTable(1, &drawRanges[i], D3D12_SHADER_VISIBILITY_PIXEL);
	}
	draw[10].InitAsShaderResourceView(8);
	// 求めた流体の速度: RaymarchPS で速い水に空気を含ませて白い泡にする。
	drawRanges[6].Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 9);
	draw[11].InitAsDescriptorTable(1, &drawRanges[6], D3D12_SHADER_VISIBILITY_PIXEL);
	draw[12].InitAsConstantBufferView(2);
	for (UINT i = 0; i < 3; ++i) {
		drawRanges[7 + i].Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 10 + i);
		draw[13 + i].InitAsDescriptorTable(1, &drawRanges[7 + i]);
	}
	if (!root(draw, _countof(draw), rootSigVolumeDraw_))
		return false;
	CD3DX12_ROOT_PARAMETER shadow[4];
	CD3DX12_DESCRIPTOR_RANGE shadowRanges[2];
	shadow[0].InitAsConstantBufferView(0);
	shadow[1].InitAsConstantBufferView(1);
	for (UINT i = 0; i < 2; ++i) {
		shadowRanges[i].Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, i);
		shadow[i + 2].InitAsDescriptorTable(1, &shadowRanges[i], D3D12_SHADER_VISIBILITY_PIXEL);
	}
	if (!root(shadow, _countof(shadow), rootSigVolumeShadow_))
		return false;
	auto shadowVS = CompileShaderFromFile(L"Resources/Shaders/FluidShadow.hlsl", "ShadowVS", "vs_5_0");
	auto shadowPS = CompileShaderFromFile(L"Resources/Shaders/FluidShadow.hlsl", "ShadowPS", "ps_5_0");
	if (!shadowVS || !shadowPS)
		return false;
	D3D12_GRAPHICS_PIPELINE_STATE_DESC shadowPso{};
	shadowPso.pRootSignature = rootSigVolumeShadow_.Get();
	shadowPso.VS = {shadowVS->GetBufferPointer(), shadowVS->GetBufferSize()};
	shadowPso.PS = {shadowPS->GetBufferPointer(), shadowPS->GetBufferSize()};
	shadowPso.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
	shadowPso.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
	shadowPso.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
	shadowPso.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
	shadowPso.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	shadowPso.SampleDesc.Count = 1;
	shadowPso.SampleMask = UINT_MAX;
	shadowPso.DSVFormat = DXGI_FORMAT_D32_FLOAT;
	if (FAILED(dev_->CreateGraphicsPipelineState(&shadowPso, IID_PPV_ARGS(&psoVolumeShadow_))))
		return false;
	auto computePso = [&](const char* entry, ComPtr<ID3D12PipelineState>& pso) {
		auto cs = CompileShaderFromFile(L"Resources/Shaders/FluidVolumeCS.hlsl", entry, "cs_5_0");
		if (!cs)
			return false;
		D3D12_COMPUTE_PIPELINE_STATE_DESC desc{};
		desc.pRootSignature = rootSigVolumeCompute_.Get();
		desc.CS = {cs->GetBufferPointer(), cs->GetBufferSize()};
		return SUCCEEDED(dev_->CreateComputePipelineState(&desc, IID_PPV_ARGS(&pso)));
	};
	if (!computePso("ClearVolume", psoVolumeClear_) || !computePso("BuildShapes", psoVolumeShapes_) ||
	    !computePso("SplatDensity", psoVolumeSplat_) || !computePso("ResolveDensity", psoVolumeResolve_) ||
	    !computePso("SmoothDensity", psoVolumeSmooth_) || !computePso("TemporalDensity", psoVolumeTemporal_) ||
	    !computePso("SplatFarWater", psoFarWaterSplat_) || !computePso("BuildOccupancy", psoVolumeOccupancy_) ||
	    !computePso("SplatTendrils", psoVolumeTendrils_))
		return false;
	auto vs = CompileShaderFromFile(L"Resources/Shaders/FluidCompositeVS.hlsl", "main", "vs_5_0");
	auto ps = CompileShaderFromFile(L"Resources/Shaders/FluidRaymarch.hlsl", "RaymarchPS", "ps_5_0");
	auto sprayVS = CompileShaderFromFile(L"Resources/Shaders/FluidRaymarch.hlsl", "SprayVS", "vs_5_0");
	auto sprayPS = CompileShaderFromFile(L"Resources/Shaders/FluidRaymarch.hlsl", "SprayPS", "ps_5_0");
	if (!vs || !ps || !sprayVS || !sprayPS)
		return false;
	D3D12_GRAPHICS_PIPELINE_STATE_DESC graphics{};
	graphics.pRootSignature = rootSigVolumeDraw_.Get();
	graphics.VS = {vs->GetBufferPointer(), vs->GetBufferSize()};
	graphics.PS = {ps->GetBufferPointer(), ps->GetBufferSize()};
	graphics.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	graphics.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
	graphics.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
	graphics.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
	graphics.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
	graphics.DepthStencilState.DepthEnable = FALSE;
	graphics.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
	graphics.SampleDesc.Count = 1;
	graphics.SampleMask = UINT_MAX;
	graphics.NumRenderTargets = 2;
	graphics.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
	graphics.RTVFormats[1] = DXGI_FORMAT_R32_FLOAT;
	if (FAILED(dev_->CreateGraphicsPipelineState(&graphics, IID_PPV_ARGS(&psoVolumeRaymarch_))))
		return false;
	graphics.NumRenderTargets = 1;
	graphics.RTVFormats[1] = DXGI_FORMAT_UNKNOWN;
	graphics.VS = {sprayVS->GetBufferPointer(), sprayVS->GetBufferSize()};
	graphics.PS = {sprayPS->GetBufferPointer(), sprayPS->GetBufferSize()};
	graphics.BlendState.RenderTarget[0].BlendEnable = TRUE;
	graphics.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
	graphics.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
	if (FAILED(dev_->CreateGraphicsPipelineState(&graphics, IID_PPV_ARGS(&psoVolumeSpray_))))
		return false;
	CD3DX12_HEAP_PROPERTIES heap(D3D12_HEAP_TYPE_DEFAULT);
	auto buffer = [&](UINT64 bytes, ComPtr<ID3D12Resource>& target) {
		auto desc = CD3DX12_RESOURCE_DESC::Buffer(bytes, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
		return SUCCEEDED(dev_->CreateCommittedResource(
		    &heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, nullptr, IID_PPV_ARGS(&target)));
	};
	const UINT64 voxels = UINT64(kVolumeWidth) * kVolumeHeight * kVolumeWidth;
	if (!buffer(voxels * 16, volumeAccum_) || !buffer(voxels * 16, volumeMomentum_) ||
	    !buffer(UINT64(gpuFluidMaxParticles_) * 64, volumeShapes_))
		return false;
	for (UINT i = 0; i < 6; ++i) {
		const UINT width = i == 5 ? kVolumeWidth / 4 : kVolumeWidth;
		const UINT height = i == 5 ? kVolumeHeight / 4 : kVolumeHeight;
		auto desc = CD3DX12_RESOURCE_DESC::Tex3D(
		    DXGI_FORMAT_R16G16B16A16_FLOAT, width, height, static_cast<UINT16>(width), 1,
		    D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
		if (FAILED(dev_->CreateCommittedResource(
		        &heap, D3D12_HEAP_FLAG_NONE, &desc, kVolumeRead, nullptr, IID_PPV_ARGS(&volumeTextures_[i]))))
			return false;
		D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
		srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		srv.Format = desc.Format;
		srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D;
		srv.Texture3D.MipLevels = 1;
		UINT index = AllocateSrvIndex();
		dev_->CreateShaderResourceView(volumeTextures_[i].Get(), &srv, window_->SRV_CPU(index));
		dev_->CreateShaderResourceView(volumeTextures_[i].Get(), &srv, window_->SRV_CPU_Master(index));
		volumeSrv_[i] = window_->SRV_GPU(index);
		D3D12_UNORDERED_ACCESS_VIEW_DESC uav{};
		uav.Format = desc.Format;
		uav.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE3D;
		uav.Texture3D.WSize = width;
		index = AllocateSrvIndex();
		dev_->CreateUnorderedAccessView(volumeTextures_[i].Get(), nullptr, &uav, window_->SRV_CPU(index));
		dev_->CreateUnorderedAccessView(volumeTextures_[i].Get(), nullptr, &uav, window_->SRV_CPU_Master(index));
		volumeUav_[i] = window_->SRV_GPU(index);
	}
	const UINT64 farVoxels = UINT64(kFarWaterWidth) * kFarWaterHeight * kFarWaterWidth;
	if (!buffer(farVoxels * 16, farWaterAccum_) || !buffer(farVoxels * 16, farWaterMomentum_))
		return false;
	for (UINT i = 0; i < 4; ++i) {
		UINT width = i == 3 ? kFarWaterWidth / 4 : kFarWaterWidth,
		     height = i == 3 ? kFarWaterHeight / 4 : kFarWaterHeight;
		auto desc = CD3DX12_RESOURCE_DESC::Tex3D(
		    DXGI_FORMAT_R16G16B16A16_FLOAT, width, height, UINT16(width), 1,
		    D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
		if (FAILED(dev_->CreateCommittedResource(
		        &heap, D3D12_HEAP_FLAG_NONE, &desc, kVolumeRead, nullptr, IID_PPV_ARGS(&farWaterTextures_[i]))))
			return false;
		D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
		srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		srv.Format = desc.Format;
		srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D;
		srv.Texture3D.MipLevels = 1;
		UINT index = AllocateSrvIndex();
		dev_->CreateShaderResourceView(farWaterTextures_[i].Get(), &srv, window_->SRV_CPU(index));
		dev_->CreateShaderResourceView(farWaterTextures_[i].Get(), &srv, window_->SRV_CPU_Master(index));
		farWaterSrv_[i] = window_->SRV_GPU(index);
		D3D12_UNORDERED_ACCESS_VIEW_DESC uav{};
		uav.Format = desc.Format;
		uav.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE3D;
		uav.Texture3D.WSize = width;
		index = AllocateSrvIndex();
		dev_->CreateUnorderedAccessView(farWaterTextures_[i].Get(), nullptr, &uav, window_->SRV_CPU(index));
		dev_->CreateUnorderedAccessView(farWaterTextures_[i].Get(), nullptr, &uav, window_->SRV_CPU_Master(index));
		farWaterUav_[i] = window_->SRV_GPU(index);
	}
	auto depthDesc = CD3DX12_RESOURCE_DESC::Tex2D(
	    DXGI_FORMAT_R32_FLOAT, sceneWidth_, sceneHeight_, 1, 1, 1, 0, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET);
	if (FAILED(dev_->CreateCommittedResource(
	        &heap, D3D12_HEAP_FLAG_NONE, &depthDesc, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr,
	        IID_PPV_ARGS(&volumeSurfaceDepth_))))
		return false;
	D3D12_DESCRIPTOR_HEAP_DESC rtvHeap{};
	rtvHeap.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
	rtvHeap.NumDescriptors = 1;
	if (FAILED(dev_->CreateDescriptorHeap(&rtvHeap, IID_PPV_ARGS(&volumeRtvHeap_))))
		return false;
	dev_->CreateRenderTargetView(
	    volumeSurfaceDepth_.Get(), nullptr, volumeRtvHeap_->GetCPUDescriptorHandleForHeapStart());
	D3D12_SHADER_RESOURCE_VIEW_DESC depthSrv{};
	depthSrv.Format = DXGI_FORMAT_R32_FLOAT;
	depthSrv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
	depthSrv.Texture2D.MipLevels = 1;
	depthSrv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	UINT index = AllocateSrvIndex();
	dev_->CreateShaderResourceView(volumeSurfaceDepth_.Get(), &depthSrv, window_->SRV_CPU(index));
	dev_->CreateShaderResourceView(volumeSurfaceDepth_.Get(), &depthSrv, window_->SRV_CPU_Master(index));
	volumeSurfaceDepthSrv_ = window_->SRV_GPU(index);
	volumeHistoryValid_ = false;
	// 放水の水の画面の上の面。作れなくても流体の体積はそのまま使える (水は体積で描く)
	screenWaterReady_ = InitScreenWater();
	if (!screenWaterReady_)
		OutputDebugStringA("[Fluid] Screen-space hose water unavailable; hose water uses the volume.\n");
	return true;
}

bool Renderer::InitScreenWater() {
	// b0 カメラ・b1 流体の設定・b2 段ごとの値 (8 個)・t0 粒・t1〜t7 の表 (それぞれ 1 つ)
	CD3DX12_ROOT_PARAMETER parameters[11];
	CD3DX12_DESCRIPTOR_RANGE ranges[7];
	parameters[0].InitAsConstantBufferView(0);
	parameters[1].InitAsConstantBufferView(1);
	parameters[2].InitAsConstants(8, 2);
	parameters[3].InitAsShaderResourceView(0, 0, D3D12_SHADER_VISIBILITY_VERTEX);
	for (UINT i = 0; i < 7; ++i) {
		ranges[i].Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, i + 1);
		parameters[4 + i].InitAsDescriptorTable(1, &ranges[i], D3D12_SHADER_VISIBILITY_PIXEL);
	}
	CD3DX12_STATIC_SAMPLER_DESC sampler(
	    0, D3D12_FILTER_MIN_MAG_MIP_LINEAR, D3D12_TEXTURE_ADDRESS_MODE_CLAMP, D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
	    D3D12_TEXTURE_ADDRESS_MODE_CLAMP);
	CD3DX12_ROOT_SIGNATURE_DESC desc(_countof(parameters), parameters, 1, &sampler);
	ComPtr<ID3DBlob> blob, error;
	if (FAILED(D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &error))) {
		if (error)
			OutputDebugStringA(static_cast<const char*>(error->GetBufferPointer()));
		return false;
	}
	if (FAILED(dev_->CreateRootSignature(
	        0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&rootSigScreenWater_))))
		return false;
	const wchar_t* file = L"Resources/Shaders/FluidScreenWater.hlsl";
	auto spriteVS = CompileShaderFromFile(file, "WaterSpriteVS", "vs_5_0"),
	     spritePS = CompileShaderFromFile(file, "WaterSpritePS", "ps_5_0");
	auto smoothPS = CompileShaderFromFile(file, "WaterSmoothPS", "ps_5_0"),
	     compositePS = CompileShaderFromFile(file, "WaterCompositePS", "ps_5_0");
	auto fullscreenVS = CompileShaderFromFile(L"Resources/Shaders/FluidCompositeVS.hlsl", "main", "vs_5_0");
	if (!spriteVS || !spritePS || !smoothPS || !compositePS || !fullscreenVS)
		return false;
	D3D12_GRAPHICS_PIPELINE_STATE_DESC pso{};
	pso.pRootSignature = rootSigScreenWater_.Get();
	pso.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	pso.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
	pso.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
	pso.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
	pso.DepthStencilState.DepthEnable = FALSE;
	pso.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
	pso.SampleDesc.Count = 1;
	pso.SampleMask = UINT_MAX;
	// 粒: RT0 は近さの最大 (いちばん手前の粒)、RT1 は厚みと速さの足し算
	pso.VS = {spriteVS->GetBufferPointer(), spriteVS->GetBufferSize()};
	pso.PS = {spritePS->GetBufferPointer(), spritePS->GetBufferSize()};
	pso.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
	pso.BlendState.IndependentBlendEnable = TRUE;
	for (UINT i = 0; i < 2; ++i) {
		auto& target = pso.BlendState.RenderTarget[i];
		target.BlendEnable = TRUE;
		target.SrcBlend = target.SrcBlendAlpha = D3D12_BLEND_ONE;
		target.DestBlend = target.DestBlendAlpha = D3D12_BLEND_ONE;
		target.BlendOp = target.BlendOpAlpha = i == 0 ? D3D12_BLEND_OP_MAX : D3D12_BLEND_OP_ADD;
	}
	pso.NumRenderTargets = 2;
	pso.RTVFormats[0] = DXGI_FORMAT_R32_FLOAT;
	pso.RTVFormats[1] = DXGI_FORMAT_R16G16B16A16_FLOAT;
	if (FAILED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoScreenWaterSprite_))))
		return false;
	// なめらかにする段: 奥行きをそのまま書く
	pso.VS = {fullscreenVS->GetBufferPointer(), fullscreenVS->GetBufferSize()};
	pso.PS = {smoothPS->GetBufferPointer(), smoothPS->GetBufferSize()};
	pso.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
	pso.NumRenderTargets = 1;
	pso.RTVFormats[0] = DXGI_FORMAT_R32_FLOAT;
	pso.RTVFormats[1] = DXGI_FORMAT_UNKNOWN;
	if (FAILED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoScreenWaterSmooth_))))
		return false;
	// 重ねる段: 前もって掛けた色 (色 + 後ろ × (1 - α))
	pso.PS = {compositePS->GetBufferPointer(), compositePS->GetBufferSize()};
	pso.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
	auto& blend = pso.BlendState.RenderTarget[0];
	blend.BlendEnable = TRUE;
	blend.SrcBlend = D3D12_BLEND_ONE;
	blend.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
	blend.BlendOp = D3D12_BLEND_OP_ADD;
	blend.SrcBlendAlpha = D3D12_BLEND_ONE;
	blend.DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
	blend.BlendOpAlpha = D3D12_BLEND_OP_ADD;
	if (FAILED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoScreenWaterComposite_))))
		return false;
	// 画面と同じ大きさの 4 枚 (近さ・厚み・なめらかな奥行き 2 枚)
	D3D12_DESCRIPTOR_HEAP_DESC rtvHeap{};
	rtvHeap.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
	rtvHeap.NumDescriptors = 4;
	if (FAILED(dev_->CreateDescriptorHeap(&rtvHeap, IID_PPV_ARGS(&screenWaterRtvHeap_))))
		return false;
	const UINT rtvStep = dev_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
	CD3DX12_HEAP_PROPERTIES heap(D3D12_HEAP_TYPE_DEFAULT);
	for (UINT i = 0; i < 4; ++i) {
		const DXGI_FORMAT format = i == 1 ? DXGI_FORMAT_R16G16B16A16_FLOAT : DXGI_FORMAT_R32_FLOAT;
		auto texture = CD3DX12_RESOURCE_DESC::Tex2D(
		    format, sceneWidth_, sceneHeight_, 1, 1, 1, 0, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET);
		D3D12_CLEAR_VALUE clear{};
		clear.Format = format;
		if (FAILED(dev_->CreateCommittedResource(
		        &heap, D3D12_HEAP_FLAG_NONE, &texture, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &clear,
		        IID_PPV_ARGS(&screenWaterTargets_[i]))))
			return false;
		auto rtv = screenWaterRtvHeap_->GetCPUDescriptorHandleForHeapStart();
		rtv.ptr += SIZE_T(i) * rtvStep;
		dev_->CreateRenderTargetView(screenWaterTargets_[i].Get(), nullptr, rtv);
		D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
		srv.Format = format;
		srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
		srv.Texture2D.MipLevels = 1;
		srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		const UINT slot = AllocateSrvIndex();
		dev_->CreateShaderResourceView(screenWaterTargets_[i].Get(), &srv, window_->SRV_CPU(slot));
		dev_->CreateShaderResourceView(screenWaterTargets_[i].Get(), &srv, window_->SRV_CPU_Master(slot));
		screenWaterSrv_[i] = window_->SRV_GPU(slot);
	}
	return true;
}

// 放水の水を画面の上で描く: 粒 → 奥行きを 2 回ずつ横・縦になめらかに → 色を付けて画面へ重ねる。
// 呼ぶ前は画面の色 (ppRtv) が描き先で、場面の奥行き・体の面の奥行きは読める状態
void Renderer::DrawScreenWater(D3D12_GPU_VIRTUAL_ADDRESS camera) {
	BeginFluidProfile(FluidScreenWater);
	auto transition = [&](ID3D12Resource* resource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
		auto b = CD3DX12_RESOURCE_BARRIER::Transition(resource, before, after);
		list_->ResourceBarrier(1, &b);
	};
	const UINT rtvStep = dev_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
	auto rtv = [&](UINT i) {
		auto handle = screenWaterRtvHeap_->GetCPUDescriptorHandleForHeapStart();
		handle.ptr += SIZE_T(i) * rtvStep;
		return handle;
	};
	const D3D12_VIEWPORT viewport{0, 0, float(sceneWidth_), float(sceneHeight_), 0, 1};
	const D3D12_RECT scissor{0, 0, LONG(sceneWidth_), LONG(sceneHeight_)};
	list_->RSSetViewports(1, &viewport);
	list_->RSSetScissorRects(1, &scissor);
	list_->SetGraphicsRootSignature(rootSigScreenWater_.Get());
	list_->SetGraphicsRootConstantBufferView(0, camera);
	list_->SetGraphicsRootConstantBufferView(1, volumeFrameSettings_);
	list_->SetGraphicsRootShaderResourceView(3, gpuFluidBuffer_->GetGPUVirtualAddress());
	list_->SetGraphicsRootDescriptorTable(4, backdropSrv_);
	list_->SetGraphicsRootDescriptorTable(5, ppDepthSrvGpu_);
	list_->SetGraphicsRootDescriptorTable(6, envMapSrvGpu_.ptr ? envMapSrvGpu_ : liquidNullCubeSrv_);
	list_->SetGraphicsRootDescriptorTable(7, volumeSurfaceDepthSrv_);
	list_->SetGraphicsRootDescriptorTable(8, screenWaterSrv_[0]);
	list_->SetGraphicsRootDescriptorTable(9, screenWaterSrv_[1]);
	list_->SetGraphicsRootDescriptorTable(10, screenWaterSrv_[2]);
	list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	// outsideOnly: 体積で描いている放水では、細かい升の窓の外の粒だけを描く
	const bool pool = HydrantTerrainActive();
	// ぼかしの 1 回分のパスに渡す定数 (向き・幅・対象の範囲)
	struct Pass {
		float axis[2];
		float size;
		uint32_t first, slots;
		float firstSmooth, outsideOnly, unused;
	} pass{
	    {0, 0},
	    1,
	    pool ? kPoolFluidStart : kPlayerFluidParticles,
	    pool ? kPoolFluidCapacity : kHydrantWaterParticles,
	    0,
	    HydrantVolumeWater() ? 1.f : 0.f,
	    0};
	static_assert(sizeof(Pass) == 32);
	// 1. 粒
	transition(
	    screenWaterTargets_[0].Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
	transition(
	    screenWaterTargets_[1].Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
	const float zero[4] = {0, 0, 0, 0};
	D3D12_CPU_DESCRIPTOR_HANDLE sprites[2] = {rtv(0), rtv(1)};
	list_->ClearRenderTargetView(sprites[0], zero, 0, nullptr);
	list_->ClearRenderTargetView(sprites[1], zero, 0, nullptr);
	list_->OMSetRenderTargets(2, sprites, FALSE, nullptr);
	list_->SetGraphicsRoot32BitConstants(2, 8, &pass, 0);
	list_->SetPipelineState(psoScreenWaterSprite_.Get());
	list_->DrawInstanced(6, pass.slots, 0, 0);
	transition(
	    screenWaterTargets_[0].Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
	transition(
	    screenWaterTargets_[1].Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
	// 2. なめらかに (横 → 縦 を 2 回)。最初は近さ (RT0) から読み、あとは 2 と 3 を交互に使う
	list_->SetPipelineState(psoScreenWaterSmooth_.Get());
	UINT source = 3;
	for (UINT step = 0; step < 4; ++step) {
		const UINT destination = source == 2 ? 3 : 2;
		pass.axis[0] = step % 2 == 0 ? 1.f : 0.f;
		pass.axis[1] = step % 2 == 0 ? 0.f : 1.f;
		pass.firstSmooth = step == 0 ? 1.f : 0.f;
		list_->SetGraphicsRoot32BitConstants(2, 8, &pass, 0);
		list_->SetGraphicsRootDescriptorTable(10, screenWaterSrv_[source]);
		transition(
		    screenWaterTargets_[destination].Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
		    D3D12_RESOURCE_STATE_RENDER_TARGET);
		auto target = rtv(destination);
		list_->OMSetRenderTargets(1, &target, FALSE, nullptr);
		list_->DrawInstanced(3, 1, 0, 0);
		transition(
		    screenWaterTargets_[destination].Get(), D3D12_RESOURCE_STATE_RENDER_TARGET,
		    D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
		source = destination;
	}
	// 3. 画面へ重ねる
	list_->OMSetRenderTargets(1, &ppRtv_, FALSE, nullptr);
	list_->SetGraphicsRootDescriptorTable(10, screenWaterSrv_[source]);
	list_->SetPipelineState(psoScreenWaterComposite_.Get());
	list_->DrawInstanced(3, 1, 0, 0);
	list_->RSSetViewports(1, &viewport_);
	list_->RSSetScissorRects(1, &scissor_);
	EndFluidProfile(FluidScreenWater);
}

void Renderer::DrawFluidVolumeShadow(const Matrix4x4& lightVP) {
	if (!volumeFrameSettings_ || !psoVolumeShadow_ || (gpuFluidPhaseMask_ & 3u) == 0)
		return;
	// 液体の影を描くパスに渡す定数 (光の行列と範囲)
	struct ShadowConstants {
		Matrix4x4 vp, inverse;
		Vector4 bounds;
	} cb{};
	cb.vp = lightVP;
	DirectX::XMFLOAT4X4 matrix{};
	std::memcpy(&matrix, &lightVP, sizeof(matrix));
	auto vp = DirectX::XMLoadFloat4x4(&matrix);
	DirectX::XMStoreFloat4x4(&matrix, DirectX::XMMatrixInverse(nullptr, vp));
	std::memcpy(&cb.inverse, &matrix, sizeof(matrix));
	cb.bounds = {1, 1, -1, -1};
	for (UINT i = 0; i < 8; ++i) {
		auto lo = volumeShadowLow_, hi = volumeShadowHigh_;
		auto p = DirectX::XMVectorSet(i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z, 1);
		DirectX::XMFLOAT3 clip{};
		DirectX::XMStoreFloat3(&clip, DirectX::XMVector3TransformCoord(p, vp));
		cb.bounds.x = (std::min)(cb.bounds.x, clip.x);
		cb.bounds.y = (std::min)(cb.bounds.y, clip.y);
		cb.bounds.z = (std::max)(cb.bounds.z, clip.x);
		cb.bounds.w = (std::max)(cb.bounds.w, clip.y);
	}
	cb.bounds.x = (std::max)(-1.f, cb.bounds.x);
	cb.bounds.y = (std::max)(-1.f, cb.bounds.y);
	cb.bounds.z = (std::min)(1.f, cb.bounds.z);
	cb.bounds.w = (std::min)(1.f, cb.bounds.w);
	if (cb.bounds.x >= cb.bounds.z || cb.bounds.y >= cb.bounds.w)
		return;
	auto& ring = upload_[window_->FrameIndex()];
	UINT offset = ring.Allocate(sizeof(cb), 256);
	if (offset == UINT32_MAX)
		return;
	std::memcpy(ring.mapped + offset, &cb, sizeof(cb));
	list_->SetGraphicsRootSignature(rootSigVolumeShadow_.Get());
	list_->SetPipelineState(psoVolumeShadow_.Get());
	list_->SetGraphicsRootConstantBufferView(0, ring.buffer->GetGPUVirtualAddress() + offset);
	list_->SetGraphicsRootConstantBufferView(1, volumeFrameSettings_);
	list_->SetGraphicsRootDescriptorTable(2, volumeSrv_[2 + volumeHistoryIndex_]);
	list_->SetGraphicsRootDescriptorTable(3, volumeSrv_[5]);
	list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	list_->DrawInstanced(6, 1, 0, 0);
}

void Renderer::DrawFluidVolume() {
	if (!volumeFrameSettings_ || !farWaterFrameSettings_)
		return;
	auto transition = [&](ID3D12Resource* resource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
		auto b = CD3DX12_RESOURCE_BARRIER::Transition(resource, before, after);
		list_->ResourceBarrier(1, &b);
	};
	auto& fluidUpload = upload_[window_->FrameIndex()];
	ID3D12Resource* simulationReads[] = {gpuFluidSortedParticlesBuffer_.Get(), gpuFluidBuffer_.Get()};
	for (auto resource : simulationReads)
		transition(resource, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, kVolumeRead);
	transition(volumeShapes_.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, kVolumeRead);
	const UINT historyDestination = 2 + volumeHistoryIndex_;
	BeginFluidProfile(FluidRaymarch);
	SnapshotSceneForRefraction(list_);
	transition(ppSceneDepth_.Get(), ppDepthState_, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
	ppDepthState_ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
	transition(
	    volumeSurfaceDepth_.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
	D3D12_CPU_DESCRIPTOR_HANDLE targets[] = {ppRtv_, volumeRtvHeap_->GetCPUDescriptorHandleForHeapStart()};
	list_->OMSetRenderTargets(2, targets, FALSE, nullptr);
	list_->RSSetViewports(1, &viewport_);
	list_->RSSetScissorRects(1, &scissor_);
	// ワールドの素材の時計は止めたまま、流体の飾りには
	// 独自の見た目用の時間を与え、メニュー中も体の中や外の泡が上がり続けるようにする。
	auto fluidCamera = cbFrame_;
	fluidCamera.time = fluidDecorationTime_;
	uint32_t cameraOffset = fluidUpload.Allocate(sizeof(fluidCamera), 256);
	D3D12_GPU_VIRTUAL_ADDRESS cameraAddress = cbFrameAddr_;
	if (cameraOffset != UINT32_MAX) {
		std::memcpy(fluidUpload.mapped + cameraOffset, &fluidCamera, sizeof(fluidCamera));
		cameraAddress = fluidUpload.buffer->GetGPUVirtualAddress() + cameraOffset;
	}
	// (放水の水を描いたあと、霧と粒の段のためにもう一度つなぐ)
	auto bindVolumeDraw = [&]() {
		list_->SetGraphicsRootSignature(rootSigVolumeDraw_.Get());
		list_->SetGraphicsRootConstantBufferView(0, cameraAddress);
		list_->SetGraphicsRootConstantBufferView(1, volumeFrameSettings_);
		list_->SetGraphicsRootDescriptorTable(2, volumeSrv_[historyDestination]);
		list_->SetGraphicsRootDescriptorTable(3, backdropSrv_);
		list_->SetGraphicsRootDescriptorTable(4, ppDepthSrvGpu_);
		list_->SetGraphicsRootDescriptorTable(5, envMapSrvGpu_.ptr ? envMapSrvGpu_ : liquidNullCubeSrv_);
		list_->SetGraphicsRootShaderResourceView(6, volumeShapes_->GetGPUVirtualAddress());
		list_->SetGraphicsRootShaderResourceView(7, gpuFluidSortedParticlesBuffer_->GetGPUVirtualAddress());
		// RaymarchPS は t6 を参照しない。SprayPS は RTV へ遷移した後でそれを使う。
		list_->SetGraphicsRootDescriptorTable(8, volumeSurfaceDepthSrv_);
		list_->SetGraphicsRootDescriptorTable(9, volumeSrv_[5]);
		list_->SetGraphicsRootShaderResourceView(10, gpuFluidBuffer_->GetGPUVirtualAddress());
		list_->SetGraphicsRootDescriptorTable(11, volumeSrv_[4]);
		list_->SetGraphicsRootConstantBufferView(12, farWaterFrameSettings_);
		list_->SetGraphicsRootDescriptorTable(13, farWaterSrv_[0]);
		list_->SetGraphicsRootDescriptorTable(14, farWaterSrv_[2]);
		list_->SetGraphicsRootDescriptorTable(15, farWaterSrv_[3]);
	};
	bindVolumeDraw();
	list_->SetPipelineState(psoVolumeRaymarch_.Get());
	list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	list_->DrawInstanced(3, 1, 0, 0);
	transition(
	    volumeSurfaceDepth_.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
	EndFluidProfile(FluidRaymarch);
	list_->OMSetRenderTargets(1, &ppRtv_, FALSE, nullptr);
	// 放水の水 (画面の上の面)。霧と水しぶきの粒はその上に描く
	// (体積で描くときも、細かい升の窓の外へ流れた水だけは画面の上の面で描く)
	if ((HydrantScreenWater() || HydrantVolumeWater()) && fluidVolumeDebugMode_ == 0) {
		DrawScreenWater(cameraAddress);
		bindVolumeDraw();
		list_->OMSetRenderTargets(1, &ppRtv_, FALSE, nullptr);
	}
	if (fluidVolumeDebugMode_ == 0) {
		BeginFluidProfile(FluidImpostors);
		list_->SetPipelineState(psoVolumeSpray_.Get());
		list_->DrawInstanced(6, volumeDrawCount_, 0, 0);
		EndFluidProfile(FluidImpostors);
	}
	transition(ppSceneDepth_.Get(), ppDepthState_, D3D12_RESOURCE_STATE_DEPTH_WRITE);
	ppDepthState_ = D3D12_RESOURCE_STATE_DEPTH_WRITE;
	list_->OMSetRenderTargets(1, &ppRtv_, FALSE, &ppDepthDsv_);
	for (auto resource : simulationReads)
		transition(resource, kVolumeRead, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	transition(volumeShapes_.Get(), kVolumeRead, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);

	list_->SetGraphicsRootSignature(rootSig3D_.Get());
	list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);
	list_->SetGraphicsRootConstantBufferView(2, cbLightAddr_);
	if (shadowSrv_.ptr)
		list_->SetGraphicsRootDescriptorTable(5, shadowSrv_);
}
} // namespace Engine
