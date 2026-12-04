// RendererPostProcess.cpp
// ポストエフェクトの準備と切り替え。
#include "RendererShared.h"

using Microsoft::WRL::ComPtr;
using namespace DirectX;

namespace Engine {

bool Renderer::InitPostProcess_() {
	{
		const UINT W = sceneWidth_;
		const UINT H = sceneHeight_;
		D3D12_RESOURCE_DESC rd{};
		rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
		rd.Width = W;
		rd.Height = H;
		rd.DepthOrArraySize = 1;
		rd.MipLevels = 1;
		rd.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
		rd.SampleDesc.Count = 1;
		rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
		D3D12_CLEAR_VALUE cv{};
		cv.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
		std::memcpy(cv.Color, kPPSceneClearColor, sizeof(float) * 4);

		CD3DX12_HEAP_PROPERTIES heap(D3D12_HEAP_TYPE_DEFAULT);
		HRESULT hr = dev_->CreateCommittedResource(
		    &heap, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &cv,
		    IID_PPV_ARGS(&ppSceneColor_));
		if (FAILED(hr))
			return false;
		ppSceneState_ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;

		D3D12_DESCRIPTOR_HEAP_DESC hd{};
		hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
		hd.NumDescriptors = 1;
		dev_->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&ppRtvHeap_));
		ppRtv_ = ppRtvHeap_->GetCPUDescriptorHandleForHeapStart();
		dev_->CreateRenderTargetView(ppSceneColor_.Get(), nullptr, ppRtv_);

		// Depth Buffer (初期状態は DEPTH_WRITE)
		D3D12_RESOURCE_DESC drd = rd;
		drd.Format = DXGI_FORMAT_R32_TYPELESS;
		drd.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
		D3D12_CLEAR_VALUE dcv{};
		dcv.Format = DXGI_FORMAT_D32_FLOAT;
		dcv.DepthStencil.Depth = 1.0f;
		hr = dev_->CreateCommittedResource(
		    &heap, D3D12_HEAP_FLAG_NONE, &drd, D3D12_RESOURCE_STATE_DEPTH_WRITE, &dcv, IID_PPV_ARGS(&ppSceneDepth_));
		if (FAILED(hr))
			return false;
		ppDepthState_ = D3D12_RESOURCE_STATE_DEPTH_WRITE;

		hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
		hr = dev_->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&ppDepthDsvHeap_));
		if (FAILED(hr))
			return false;
		ppDepthDsv_ = ppDepthDsvHeap_->GetCPUDescriptorHandleForHeapStart();
		D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc{};
		dsvDesc.Format = DXGI_FORMAT_D32_FLOAT;
		dsvDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
		dev_->CreateDepthStencilView(ppSceneDepth_.Get(), &dsvDesc, ppDepthDsv_);

		auto SetSRV = [&](ID3D12Resource* res, D3D12_GPU_DESCRIPTOR_HANDLE& handle) {
			uint32_t i = AllocateSrvIndex();
			dev_->CreateShaderResourceView(res, nullptr, window_->SRV_CPU((int)i));
			dev_->CreateShaderResourceView(res, nullptr, window_->SRV_CPU_Master((int)i));
			handle = window_->SRV_GPU((int)i);
		};
		SetSRV(ppSceneColor_.Get(), ppSrvGpu_);

		uint32_t di = AllocateSrvIndex();
		D3D12_SHADER_RESOURCE_VIEW_DESC dsrv{};
		dsrv.Format = DXGI_FORMAT_R32_FLOAT;
		dsrv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
		dsrv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		dsrv.Texture2D.MipLevels = 1;
		dev_->CreateShaderResourceView(ppSceneDepth_.Get(), &dsrv, window_->SRV_CPU((int)di));
		dev_->CreateShaderResourceView(ppSceneDepth_.Get(), &dsrv, window_->SRV_CPU_Master((int)di));
		ppDepthSrvGpu_ = window_->SRV_GPU((int)di);
	}
	{
		static const char* kVSPP = R"(
struct VSOut { float4 svpos : SV_POSITION; float2 uv : TEXCOORD0; };
VSOut main(uint vid : SV_VertexID) {
    float2 p = (vid == 0) ? float2(-1, -1) : ((vid == 1) ? float2(-1,  3) : float2( 3, -1));
    VSOut o; o.svpos = float4(p, 0, 1); o.uv = float2((p.x + 1) * 0.5, 1.0 - (p.y + 1) * 0.5); return o;
})";
		static const char* kPSPP = R"(
Texture2D gScene : register(t0); SamplerState gSmp : register(s0);
cbuffer CBPost : register(b0) { float gTime; float gNoiseStrength; float gDistortion; float gChromaShift; float gVignette; float gScanline; float2 pad; };
float hash(float2 p) { return frac(sin(dot(p, float2(12.9898,78.233))) * 43758.5453); }
float4 main(float4 svpos:SV_POSITION, float2 uv:TEXCOORD0) : SV_TARGET {
    float wave = sin(uv.y * 900.0 + gTime * 12.0) * gDistortion;
    float2 uvd = uv + float2(wave, 0);
    float3 col = float3(gScene.Sample(gSmp, uvd + float2(gChromaShift,0)).r, gScene.Sample(gSmp, uvd).g, gScene.Sample(gSmp, uvd - float2(gChromaShift,0)).b);
    col -= sin(uv.y * 900.0).xxx * gScanline;
    col += (hash(uv * 1000.0 + gTime) - 0.5).xxx * gNoiseStrength;
    float2 d = uv - 0.5;
    col *= saturate(1.0 - dot(d,d) * gVignette);
    return float4(col, 1);
})";
		auto vs = CompileShader(kVSPP, "main", "vs_5_0");
		auto ps = CompileShaderFromFile(L"Resources/Shaders/CRTPost.hlsl", "main", "ps_5_0");
		if (!ps)
			ps = CompileShader(kPSPP, "main", "ps_5_0");
		if (!vs || !ps)
			return false;

		CD3DX12_DESCRIPTOR_RANGE rangeSRV;
		rangeSRV.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0); // t0: シーン
		CD3DX12_DESCRIPTOR_RANGE rangePaper;
		rangePaper.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 1); // t1: 紙
		CD3DX12_DESCRIPTOR_RANGE rangeVignette;
		rangeVignette.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 2); // t2: 周辺減光
		CD3DX12_DESCRIPTOR_RANGE rangeDepth;
		rangeDepth.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 3); // t3: Depth (Normalは廃止)
		CD3DX12_DESCRIPTOR_RANGE rangeFluidColor2;
		rangeFluidColor2.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 4); // t4
		CD3DX12_DESCRIPTOR_RANGE rangeFluidDepth2;
		rangeFluidDepth2.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 5); // t5

		CD3DX12_DESCRIPTOR_RANGE rangeRt;
		rangeRt.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 6);
		CD3DX12_DESCRIPTOR_RANGE rangeReflection, rangeIndirect;
		rangeReflection.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 7);
		rangeIndirect.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 8);
		CD3DX12_ROOT_PARAMETER params[10]{};
		params[0].InitAsConstantBufferView(0);                                                // b0
		params[1].InitAsDescriptorTable(1, &rangeSRV, D3D12_SHADER_VISIBILITY_PIXEL);         // t0
		params[2].InitAsDescriptorTable(1, &rangePaper, D3D12_SHADER_VISIBILITY_PIXEL);       // t1
		params[3].InitAsDescriptorTable(1, &rangeVignette, D3D12_SHADER_VISIBILITY_PIXEL);    // t2
		params[4].InitAsDescriptorTable(1, &rangeDepth, D3D12_SHADER_VISIBILITY_PIXEL);       // t3
		params[5].InitAsDescriptorTable(1, &rangeFluidColor2, D3D12_SHADER_VISIBILITY_PIXEL); // t4
		params[6].InitAsDescriptorTable(1, &rangeFluidDepth2, D3D12_SHADER_VISIBILITY_PIXEL); // t5
		params[7].InitAsDescriptorTable(1, &rangeRt, D3D12_SHADER_VISIBILITY_PIXEL);
		params[8].InitAsDescriptorTable(1, &rangeReflection, D3D12_SHADER_VISIBILITY_PIXEL);
		params[9].InitAsDescriptorTable(1, &rangeIndirect, D3D12_SHADER_VISIBILITY_PIXEL);

		CD3DX12_STATIC_SAMPLER_DESC samp(0, D3D12_FILTER_MIN_MAG_MIP_LINEAR);
		CD3DX12_ROOT_SIGNATURE_DESC rs{};
		rs.Init(_countof(params), params, 1, &samp, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);
		ComPtr<ID3DBlob> sig, err;
		D3D12SerializeRootSignature(&rs, D3D_ROOT_SIGNATURE_VERSION_1, &sig, &err);
		dev_->CreateRootSignature(0, sig->GetBufferPointer(), sig->GetBufferSize(), IID_PPV_ARGS(&rootSigPP_));

		D3D12_GRAPHICS_PIPELINE_STATE_DESC pso{};
		pso.pRootSignature = rootSigPP_.Get();
		pso.VS = {vs->GetBufferPointer(), vs->GetBufferSize()};
		pso.PS = {ps->GetBufferPointer(), ps->GetBufferSize()};
		pso.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
		pso.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
		pso.NumRenderTargets = 1;
		pso.SampleDesc.Count = 1;
		pso.SampleMask = UINT_MAX;
		pso.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
		pso.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
		pso.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
		pso.DepthStencilState.DepthEnable = FALSE;
		pso.DSVFormat = DXGI_FORMAT_UNKNOWN;
		if (FAILED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoPP_))))
			return false;
		psoPPDefault_ = psoPP_; // デフォルトPSOをバックアップ

		// PostProcessと同様、そのままテクスチャをコピーするだけのパイプライン
		auto psChrono = CompileShaderFromFile(L"Resources/Shaders/ChronoFocusPost.hlsl", "main", "ps_5_0");
		if (!psChrono)
			return false;
		pso.PS = {psChrono->GetBufferPointer(), psChrono->GetBufferSize()};
		if (FAILED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&pipelines_["ChronoFocus"]))))
			return false;
		cinematicLut_ = LoadTexture2D("Resources/Textures/ColorGrading/CinematicLUT.png", false);
		if (!cinematicLut_)
			return false;
		if (!InitHdrBloom_())
			return false;
		auto psCopy = CompileShaderFromFile(L"Resources/Shaders/CopyPS.hlsl", "main", "ps_5_0");
		if (psCopy) {
			pso.PS = {psCopy->GetBufferPointer(), psCopy->GetBufferSize()};
			dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoCopy_));
		}

		// Rich PostProcess パイプライン
		auto psRich = CompileShaderFromFile(L"Resources/Shaders/RichPostProcess.hlsl", "main", "ps_5_0");
		if (psRich) {
			pso.PS = {psRich->GetBufferPointer(), psRich->GetBufferSize()};
			Microsoft::WRL::ComPtr<ID3D12PipelineState> psoRich;
			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoRich)))) {
				pipelines_["Rich"] = psoRich;
			}
		}

		// Anime PostProcess パイプライン
		auto psAnime = CompileShaderFromFile(L"Resources/Shaders/AnimePostProcess.hlsl", "main", "ps_5_0");
		if (psAnime) {
			pso.PS = {psAnime->GetBufferPointer(), psAnime->GetBufferSize()};
			Microsoft::WRL::ComPtr<ID3D12PipelineState> psoAnime;
			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoAnime)))) {
				pipelines_["Anime"] = psoAnime;
			}
		}

		// Grayscale ポストエフェクト
		auto psGray = CompileShaderFromFile(L"Resources/Shaders/GrayscalePost.hlsl", "main", "ps_5_0");
		if (psGray) {
			pso.PS = {psGray->GetBufferPointer(), psGray->GetBufferSize()};
			Microsoft::WRL::ComPtr<ID3D12PipelineState> psoGray;
			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoGray)))) {
				pipelines_["Grayscale"] = psoGray;
			}
		}

		// Smoothing ポストエフェクト（平滑化 / ボックスフィルタ）
		auto psSmooth = CompileShaderFromFile(L"Resources/Shaders/SmoothingPost.hlsl", "main", "ps_5_0");
		if (psSmooth) {
			pso.PS = {psSmooth->GetBufferPointer(), psSmooth->GetBufferSize()};
			Microsoft::WRL::ComPtr<ID3D12PipelineState> psoSmooth;
			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoSmooth)))) {
				pipelines_["Smoothing"] = psoSmooth;
			}
		}

		// GaussianFilter ポストエフェクト（ガウシアンぼかし）
		auto psGauss = CompileShaderFromFile(L"Resources/Shaders/GaussianPost.hlsl", "main", "ps_5_0");
		if (psGauss) {
			pso.PS = {psGauss->GetBufferPointer(), psGauss->GetBufferSize()};
			Microsoft::WRL::ComPtr<ID3D12PipelineState> psoGauss;
			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoGauss)))) {
				pipelines_["GaussianFilter"] = psoGauss;
			}
		}

		// OutlinePost ポストエフェクト（エッジ検出アウトライン）
		auto psOutlinePost = CompileShaderFromFile(L"Resources/Shaders/OutlinePost.hlsl", "main", "ps_5_0");
		if (psOutlinePost) {
			pso.PS = {psOutlinePost->GetBufferPointer(), psOutlinePost->GetBufferSize()};
			Microsoft::WRL::ComPtr<ID3D12PipelineState> psoOutlinePost;
			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoOutlinePost)))) {
				pipelines_["OutlinePost"] = psoOutlinePost;
			}
		}

		// DepthBasedOutline ポストエフェクト
		auto psDepthOutline = CompileShaderFromFile(L"Resources/Shaders/DepthBasedOutline.hlsl", "main", "ps_5_0");
		if (psDepthOutline) {
			pso.PS = {psDepthOutline->GetBufferPointer(), psDepthOutline->GetBufferSize()};
			Microsoft::WRL::ComPtr<ID3D12PipelineState> psoDepthOutline;
			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoDepthOutline)))) {
				pipelines_["DepthBasedOutline"] = psoDepthOutline;
			}
		}

		// Vignetting ポストエフェクト
		auto psVignetting = CompileShaderFromFile(L"Resources/Shaders/Vignetting.hlsl", "main", "ps_5_0");
		if (psVignetting) {
			pso.PS = {psVignetting->GetBufferPointer(), psVignetting->GetBufferSize()};
			Microsoft::WRL::ComPtr<ID3D12PipelineState> psoVignetting;
			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoVignetting)))) {
				pipelines_["Vignetting"] = psoVignetting;
			}
		}

		// BoxFilter ポストエフェクト
		auto psBoxFilter = CompileShaderFromFile(L"Resources/Shaders/BoxFilter.hlsl", "main", "ps_5_0");
		if (psBoxFilter) {
			pso.PS = {psBoxFilter->GetBufferPointer(), psBoxFilter->GetBufferSize()};
			Microsoft::WRL::ComPtr<ID3D12PipelineState> psoBoxFilter;
			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoBoxFilter)))) {
				pipelines_["BoxFilter"] = psoBoxFilter;
			}
		}

		// Dissolve ポストエフェクト
		auto psDissolve = CompileShaderFromFile(L"Resources/Shaders/Dissolve.hlsl", "main", "ps_5_0");
		if (psDissolve) {
			pso.PS = {psDissolve->GetBufferPointer(), psDissolve->GetBufferSize()};
			Microsoft::WRL::ComPtr<ID3D12PipelineState> psoDissolve;
			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoDissolve)))) {
				pipelines_["Dissolve"] = psoDissolve;
			}
		}

		// RadialBlur ポストエフェクト（放射状ぼかし）
		auto psRadial = CompileShaderFromFile(L"Resources/Shaders/RadialBlurPost.hlsl", "main", "ps_5_0");
		if (psRadial) {
			pso.PS = {psRadial->GetBufferPointer(), psRadial->GetBufferSize()};
			Microsoft::WRL::ComPtr<ID3D12PipelineState> psoRadial;
			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoRadial)))) {
				pipelines_["RadialBlur"] = psoRadial;
			}
		}

		// Random ポストエフェクト（ランダムノイズ）
		auto psRandom = CompileShaderFromFile(L"Resources/Shaders/RandomPost.hlsl", "main", "ps_5_0");
		if (psRandom) {
			pso.PS = {psRandom->GetBufferPointer(), psRandom->GetBufferSize()};
			Microsoft::WRL::ComPtr<ID3D12PipelineState> psoRandom;
			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoRandom)))) {
				pipelines_["Random"] = psoRandom;
			}
		}

		// PaperFrame ポストエフェクト（和紙ビネットブレンド）
		auto psFlowingWater = CompileShaderFromFile(L"Resources/Shaders/FlowingWaterPost.hlsl", "main", "ps_5_0");
		if (psFlowingWater) {
			pso.PS = {psFlowingWater->GetBufferPointer(), psFlowingWater->GetBufferSize()};
			Microsoft::WRL::ComPtr<ID3D12PipelineState> psoFlowingWater;
			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoFlowingWater)))) {
				pipelines_["FlowingWaterPost"] = psoFlowingWater;
			}
		}

		auto psPaperFrame = CompileShaderFromFile(L"Resources/Shaders/PaperFramePost.hlsl", "main", "ps_5_0");
		if (psPaperFrame) {
			pso.PS = {psPaperFrame->GetBufferPointer(), psPaperFrame->GetBufferSize()};
			Microsoft::WRL::ComPtr<ID3D12PipelineState> psoPaperFrame;
			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoPaperFrame)))) {
				pipelines_["PaperFrame"] = psoPaperFrame;
			}
		}

		// 流体専用のシグネチャ: 通常のポストエフェクトは自分のバインドを持ち続ける。
		CD3DX12_DESCRIPTOR_RANGE fluidRanges[9]{};
		CD3DX12_ROOT_PARAMETER fluidParams[11]{};
		fluidParams[0].InitAsConstantBufferView(0);
		for (UINT i = 0; i < 9; ++i) {
			fluidRanges[i].Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, i);
			fluidParams[i + 1].InitAsDescriptorTable(1, &fluidRanges[i], D3D12_SHADER_VISIBILITY_PIXEL);
		}
		fluidParams[10].InitAsConstants(4, 1, 0, D3D12_SHADER_VISIBILITY_PIXEL);
		CD3DX12_STATIC_SAMPLER_DESC fluidSampler(
		    0, D3D12_FILTER_MIN_MAG_MIP_LINEAR, D3D12_TEXTURE_ADDRESS_MODE_CLAMP, D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
		    D3D12_TEXTURE_ADDRESS_MODE_CLAMP);
		CD3DX12_ROOT_SIGNATURE_DESC fluidRS;
		fluidRS.Init(_countof(fluidParams), fluidParams, 1, &fluidSampler);
		ComPtr<ID3DBlob> fluidSig, fluidError;
		if (FAILED(D3D12SerializeRootSignature(&fluidRS, D3D_ROOT_SIGNATURE_VERSION_1, &fluidSig, &fluidError)))
			return false;
		if (FAILED(dev_->CreateRootSignature(
		        0, fluidSig->GetBufferPointer(), fluidSig->GetBufferSize(), IID_PPV_ARGS(&rootSigLiquid_))))
			return false;
		auto psSurface = CompileShaderFromFile(L"Resources/Shaders/FluidSurfacePS.hlsl", "main", "ps_5_0");
		if (!psSurface)
			return false;
		D3D12_GRAPHICS_PIPELINE_STATE_DESC surfacePSO = pso;
		surfacePSO.pRootSignature = rootSigLiquid_.Get();
		surfacePSO.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
		surfacePSO.PS = {psSurface->GetBufferPointer(), psSurface->GetBufferSize()};
		surfacePSO.RTVFormats[0] = DXGI_FORMAT_R32G32_FLOAT;
		if (FAILED(dev_->CreateGraphicsPipelineState(&surfacePSO, IID_PPV_ARGS(&psoLiquidFilter_))))
			return false;

		// 屈折の合成は、ピクセルごとの並べ替えの後でシーン全体を書き込む。
		auto psMetaball = CompileShaderFromFile(L"Resources/Shaders/MetaballPS.hlsl", "main", "ps_5_0");
		if (psMetaball) {
			// 背景の透過とすべての流体のレイヤーは PS で合成する。
			D3D12_GRAPHICS_PIPELINE_STATE_DESC psoMeta = pso;
			psoMeta.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
			psoMeta.pRootSignature = rootSigLiquid_.Get();
			psoMeta.PS = {psMetaball->GetBufferPointer(), psMetaball->GetBufferSize()};
			auto& rt = psoMeta.BlendState.RenderTarget[0];
			rt.BlendEnable = FALSE;
			rt.SrcBlend = D3D12_BLEND_ONE; // プレマルチプライド・アルファ
			rt.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
			rt.BlendOp = D3D12_BLEND_OP_ADD;

			Microsoft::WRL::ComPtr<ID3D12PipelineState> psoMetaballState;
			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&psoMeta, IID_PPV_ARGS(&psoMetaballState)))) {
				pipelines_["Metaball"] = psoMetaballState;
			}
		}
	}

	if (!InitFinalTarget_())
		return false;

	// Distortion用バックドロップテクスチャの作成
	{
		const UINT W = sceneWidth_;
		const UINT H = sceneHeight_;
		D3D12_RESOURCE_DESC rd = CD3DX12_RESOURCE_DESC::Tex2D(
		    DXGI_FORMAT_R16G16B16A16_FLOAT, W, H, 1, 1, 1, 0, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET);
		CD3DX12_HEAP_PROPERTIES heap(D3D12_HEAP_TYPE_DEFAULT);
		D3D12_CLEAR_VALUE cv = {DXGI_FORMAT_R16G16B16A16_FLOAT, {0, 0, 0, 1}};
		HRESULT hr = dev_->CreateCommittedResource(
		    &heap, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &cv,
		    IID_PPV_ARGS(&backdropColor_));
		if (FAILED(hr)) {
			// 歪み用バックドロップの生成失敗は致命的ではないが警告を出す
			OutputDebugStringA("[Renderer] Failed to create backdropColor_ for Distortion pass.\n");
		}

		uint32_t sIdx = AllocateSrvIndex();
		backdropSrv_ = window_->SRV_GPU((int)sIdx);
		backdropSrvCpu_ = window_->SRV_CPU((int)sIdx);
		backdropSrvCpuMaster_ = window_->SRV_CPU_Master((int)sIdx);
		D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
		srv.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
		srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
		srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		srv.Texture2D.MipLevels = 1;
		dev_->CreateShaderResourceView(backdropColor_.Get(), &srv, backdropSrvCpu_);
		dev_->CreateShaderResourceView(backdropColor_.Get(), &srv, backdropSrvCpuMaster_);
	}

	// Distortion PSOの作成
	{
		auto vs = CompileShaderFromFile(L"Resources/Shaders/Distortion.hlsl", "main", "vs_5_0");
		auto ps = CompileShaderFromFile(L"Resources/Shaders/Distortion.hlsl", "ps_main", "ps_5_0");
		if (vs && ps) {
			D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc{};
			psoDesc.pRootSignature = rootSigDistortion_.Get(); // 専用RootSig
			psoDesc.VS = {vs->GetBufferPointer(), vs->GetBufferSize()};
			psoDesc.PS = {ps->GetBufferPointer(), ps->GetBufferSize()};

			D3D12_INPUT_ELEMENT_DESC layout[] = {
			    {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
			     0}, // XMFLOAT4
			    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
			     0}, // XMFLOAT2
			    {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
			     0}, // XMFLOAT3
			    {"WEIGHTS", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 36, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
			     0}, // ボーンの重み
			    {"BONES", 0, DXGI_FORMAT_R32G32B32A32_UINT, 0, 52, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
			     0}, // ボーンの番号
			};
			psoDesc.InputLayout = {layout, _countof(layout)};
			psoDesc.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
			psoDesc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);

			// 透明ブレンド設定
			auto& rt = psoDesc.BlendState.RenderTarget[0];
			rt.BlendEnable = TRUE;
			rt.SrcBlend = D3D12_BLEND_SRC_ALPHA;
			rt.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
			rt.BlendOp = D3D12_BLEND_OP_ADD;

			psoDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
			psoDesc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO; // 歪み自体は深度を書かない

			psoDesc.SampleMask = UINT_MAX;
			psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
			psoDesc.NumRenderTargets = 1;
			psoDesc.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
			psoDesc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
			psoDesc.SampleDesc.Count = 1;

			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&pipelines_["Distortion"])))) {
				OutputDebugStringA("[Renderer] Distortion PSO created.\n");
			}
		}
	}

	// 液体メタボール用の専用レンダーターゲット作成
	{
		const UINT W = sceneWidth_;
		const UINT H = sceneHeight_;
		CD3DX12_HEAP_PROPERTIES heap(D3D12_HEAP_TYPE_DEFAULT);
		const UINT rtvStride = dev_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
		D3D12_SHADER_RESOURCE_VIEW_DESC nullCube{};
		nullCube.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		nullCube.ViewDimension = D3D12_SRV_DIMENSION_TEXTURECUBE;
		nullCube.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		nullCube.TextureCube.MipLevels = 1;
		const UINT nullCubeIndex = AllocateSrvIndex();
		dev_->CreateShaderResourceView(nullptr, &nullCube, window_->SRV_CPU((int)nullCubeIndex));
		dev_->CreateShaderResourceView(nullptr, &nullCube, window_->SRV_CPU_Master((int)nullCubeIndex));
		liquidNullCubeSrv_ = window_->SRV_GPU((int)nullCubeIndex);
		for (uint32_t phase = 0; phase < 3; ++phase) {
			for (uint32_t ping = 0; ping < 2; ++ping) {
				auto surfaceDesc = CD3DX12_RESOURCE_DESC::Tex2D(
				    DXGI_FORMAT_R32G32_FLOAT, (W + 1) / 2, (H + 1) / 2, 1, 1, 1, 0,
				    D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET);
				D3D12_CLEAR_VALUE surfaceClear = {DXGI_FORMAT_R32G32_FLOAT, {0, 0, 0, 0}};
				if (FAILED(dev_->CreateCommittedResource(
				        &heap, D3D12_HEAP_FLAG_NONE, &surfaceDesc, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
				        &surfaceClear, IID_PPV_ARGS(&liquidSurface_[phase][ping]))))
					return false;
				liquidSurfaceRtv_[phase][ping] = CD3DX12_CPU_DESCRIPTOR_HANDLE(
				    finalRtvHeap_->GetCPUDescriptorHandleForHeapStart(), rtvCursor_++, rtvStride);
				dev_->CreateRenderTargetView(
				    liquidSurface_[phase][ping].Get(), nullptr, liquidSurfaceRtv_[phase][ping]);
				D3D12_SHADER_RESOURCE_VIEW_DESC surfaceSrv{};
				surfaceSrv.Format = DXGI_FORMAT_R32G32_FLOAT;
				surfaceSrv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
				surfaceSrv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
				surfaceSrv.Texture2D.MipLevels = 1;
				const UINT index = AllocateSrvIndex();
				dev_->CreateShaderResourceView(
				    liquidSurface_[phase][ping].Get(), &surfaceSrv, window_->SRV_CPU((int)index));
				dev_->CreateShaderResourceView(
				    liquidSurface_[phase][ping].Get(), &surfaceSrv, window_->SRV_CPU_Master((int)index));
				liquidSurfaceSrv_[phase][ping] = window_->SRV_GPU((int)index);
			}
			D3D12_RESOURCE_DESC colorDesc = CD3DX12_RESOURCE_DESC::Tex2D(
			    DXGI_FORMAT_R16G16B16A16_FLOAT, W, H, 1, 1, 1, 0, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET);
			D3D12_CLEAR_VALUE colorClear = {DXGI_FORMAT_R16G16B16A16_FLOAT, {0, 0, 0, 0}};
			HRESULT hr = dev_->CreateCommittedResource(
			    &heap, D3D12_HEAP_FLAG_NONE, &colorDesc, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &colorClear,
			    IID_PPV_ARGS(&liquidRT_[phase]));
			if (FAILED(hr))
				continue;

			liquidRtv_[phase] = CD3DX12_CPU_DESCRIPTOR_HANDLE(
			    finalRtvHeap_->GetCPUDescriptorHandleForHeapStart(), rtvCursor_++, rtvStride);
			dev_->CreateRenderTargetView(liquidRT_[phase].Get(), nullptr, liquidRtv_[phase]);

			uint32_t colorSrvIndex = AllocateSrvIndex();
			liquidSrv_[phase] = window_->SRV_GPU((int)colorSrvIndex);
			D3D12_SHADER_RESOURCE_VIEW_DESC colorSrv{};
			colorSrv.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
			colorSrv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
			colorSrv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
			colorSrv.Texture2D.MipLevels = 1;
			dev_->CreateShaderResourceView(liquidRT_[phase].Get(), &colorSrv, window_->SRV_CPU((int)colorSrvIndex));
			dev_->CreateShaderResourceView(
			    liquidRT_[phase].Get(), &colorSrv, window_->SRV_CPU_Master((int)colorSrvIndex));

			D3D12_RESOURCE_DESC depthDesc = CD3DX12_RESOURCE_DESC::Tex2D(
			    DXGI_FORMAT_R32_FLOAT, W, H, 1, 1, 1, 0, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET);
			D3D12_CLEAR_VALUE depthClear = {DXGI_FORMAT_R32_FLOAT, {1.0e20f, 0, 0, 0}};
			hr = dev_->CreateCommittedResource(
			    &heap, D3D12_HEAP_FLAG_NONE, &depthDesc, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &depthClear,
			    IID_PPV_ARGS(&liquidDepthRT_[phase]));
			if (FAILED(hr))
				continue;

			liquidDepthRtv_[phase] = CD3DX12_CPU_DESCRIPTOR_HANDLE(
			    finalRtvHeap_->GetCPUDescriptorHandleForHeapStart(), rtvCursor_++, rtvStride);
			D3D12_RENDER_TARGET_VIEW_DESC depthRtv{};
			depthRtv.Format = DXGI_FORMAT_R32_FLOAT;
			depthRtv.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
			dev_->CreateRenderTargetView(liquidDepthRT_[phase].Get(), &depthRtv, liquidDepthRtv_[phase]);

			uint32_t depthSrvIndex = AllocateSrvIndex();
			liquidDepthSrv_[phase] = window_->SRV_GPU((int)depthSrvIndex);
			D3D12_SHADER_RESOURCE_VIEW_DESC depthSrv{};
			depthSrv.Format = DXGI_FORMAT_R32_FLOAT;
			depthSrv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
			depthSrv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
			depthSrv.Texture2D.MipLevels = 1;
			dev_->CreateShaderResourceView(
			    liquidDepthRT_[phase].Get(), &depthSrv, window_->SRV_CPU((int)depthSrvIndex));
			dev_->CreateShaderResourceView(
			    liquidDepthRT_[phase].Get(), &depthSrv, window_->SRV_CPU_Master((int)depthSrvIndex));
		}
	}

	return true;
}

void Renderer::SetPostEffect(const std::string& name) {
	// 空文字または "Default" の場合はパススルー（コピー）にする
	if (name.empty() || name == "Default") {
		postHistoryValid_ = dlssHistoryValid_ = false;
		if (psoCopy_) {
			psoPP_ = psoCopy_;
			ppEnabled_ = false; // メモリ不足によるバインド漏れ（Device Removed）を防ぐため false に
		}
		return;
	}

	// パイプラインマップから検索
	auto it = pipelines_.find(name);
	if (it != pipelines_.end()) {
		if (psoPP_.Get() != it->second.Get())
			postHistoryValid_ = dlssHistoryValid_ = false;
		psoPP_ = it->second; // パイプラインステートを切り替え
		ppEnabled_ = true;   // 有効化
	}
}

} // namespace Engine
