// RendererShaders.cpp
// シェーダーのコンパイルとパイプライン (PSO) の作成。
#include "RendererShared.h"

using Microsoft::WRL::ComPtr;
using namespace DirectX;

namespace Engine {

ComPtr<ID3DBlob> Renderer::CompileShader(const char* src, const char* entry, const char* target) {
	LoadProfile::Scope profile("shader", std::string("(inline) ") + entry + " " + target);
	UINT flags = D3DCOMPILE_ENABLE_STRICTNESS;
#if defined(_DEBUG)
	flags |= D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif
	ComPtr<ID3DBlob> blob, err;
	HRESULT hr = ShaderCache::Compile(src, std::strlen(src), entry, target, flags, &blob, &err);
	if (FAILED(hr)) {
		if (err)
			::MessageBoxA(nullptr, (const char*)err->GetBufferPointer(), "HLSL Compile Error", MB_OK);
		return nullptr;
	}
	LoadingScreen::Pump();
	return blob;
}

ComPtr<ID3DBlob> Renderer::CompileShaderFromFile(const wchar_t* filePath, const char* entry, const char* target) {
	LoadProfile::Scope profile("shader", LoadProfile::Narrow(filePath) + " " + entry + " " + target);
	std::wstring unifiedPath = PathUtils::GetUnifiedPathW(filePath);
	UINT flags = D3DCOMPILE_ENABLE_STRICTNESS;
#if defined(_DEBUG)
	flags |= D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif
	ComPtr<ID3DBlob> blob, err;
	HRESULT hr = ShaderCache::CompileFromFile(unifiedPath, entry, target, flags, &blob, &err);
	if (FAILED(hr)) {
		if (err) {
			::MessageBoxA(nullptr, (const char*)err->GetBufferPointer(), "HLSL CompileFromFile Error", MB_OK);
		} else {
			wchar_t msg[512];
			wsprintfW(msg, L"File: %s\nHRESULT: 0x%08X", unifiedPath.c_str(), hr);
			::MessageBoxW(nullptr, msg, L"HLSL CompileFromFile Error (no message)", MB_OK);
		}
		return nullptr;
	}
	LoadingScreen::Pump();
	return blob;
}

// デフォルトPSO作成
bool Renderer::CreatePSO(const std::string& name, ID3DBlob* vsBlob, ID3DBlob* psBlob) {
	// 標準レイアウト
	D3D12_INPUT_ELEMENT_DESC layout[] = {
	    {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
	     0},                                                                                              // XMFLOAT4
	    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},  // XMFLOAT2
	    {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}, // XMFLOAT3
	    {"WEIGHTS", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 36, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
	     0}, // ボーンの重み
	    {"BONES", 0, DXGI_FORMAT_R32G32B32A32_UINT, 0, 52, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
	     0}, // ボーンの番号
	};
	return CreatePSO(name, vsBlob, psBlob, layout, _countof(layout));
}

// レイアウト指定PSO作成
bool Renderer::CreatePSO(
    const std::string& name, ID3DBlob* vsBlob, ID3DBlob* psBlob, const D3D12_INPUT_ELEMENT_DESC* layout,
    UINT numElements) {
	if (!vsBlob || !psBlob)
		return false;

	D3D12_GRAPHICS_PIPELINE_STATE_DESC pso{};
	pso.pRootSignature = rootSig3D_.Get();
	pso.VS = {vsBlob->GetBufferPointer(), vsBlob->GetBufferSize()};
	pso.PS = {psBlob->GetBufferPointer(), psBlob->GetBufferSize()};
	pso.InputLayout = {layout, numElements};
	pso.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	pso.NumRenderTargets = 1;
	pso.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
	pso.SampleDesc.Count = 1;
	pso.SampleMask = UINT_MAX;

	auto rast = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
	rast.CullMode = D3D12_CULL_MODE_NONE; // ボスなどのモデルで面が欠ける問題への対策
	pso.RasterizerState = rast;

	pso.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
	pso.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
	pso.DSVFormat = DXGI_FORMAT_D32_FLOAT;

	Microsoft::WRL::ComPtr<ID3D12PipelineState> newPipeline;
	if (FAILED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&newPipeline)))) {
		return false;
	}

	pipelines_[name] = newPipeline;
	if (std::find(shaderNames_.begin(), shaderNames_.end(), name) == shaderNames_.end()) {
		shaderNames_.push_back(name);
	}
	return true;
}

bool Renderer::CreateShaderPipeline(
    const std::string& shaderName, const std::wstring& vsPath, const std::wstring& psPath) {
	LoadProfile::Scope profile("pipeline", shaderName);
	auto vs = CompileShaderFromFile(vsPath.c_str(), "main", "vs_5_0");
	auto ps = CompileShaderFromFile(psPath.c_str(), "main", "ps_5_0");
	if (!vs || !ps)
		return false;
	return CreatePSO(shaderName, vs.Get(), ps.Get());
}

// 透明/加算 用 PSO作成
// additive=false: 通常αブレンド
// additive=true : 加算（エネルギー向き）
bool Renderer::CreatePSO_Transparent(
    const std::string& name, ID3DBlob* vsBlob, ID3DBlob* psBlob, bool additive, bool depthTest) {
	if (!vsBlob || !psBlob)
		return false;

	D3D12_GRAPHICS_PIPELINE_STATE_DESC pso{};
	pso.pRootSignature = rootSig3D_.Get();
	pso.VS = {vsBlob->GetBufferPointer(), vsBlob->GetBufferSize()};
	pso.PS = {psBlob->GetBufferPointer(), psBlob->GetBufferSize()};

	D3D12_INPUT_ELEMENT_DESC layout[] = {
	    {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
	     0},                                                                                              // XMFLOAT4
	    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},  // XMFLOAT2
	    {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}, // XMFLOAT3
	};
	pso.InputLayout = {layout, _countof(layout)};
	pso.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	pso.NumRenderTargets = 1;
	pso.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
	pso.SampleDesc.Count = 1;
	pso.SampleMask = UINT_MAX;

	// ラスタライザ（円柱が欠けるなら NONE に）
	auto rast = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
	rast.CullMode = D3D12_CULL_MODE_NONE; // 円柱の側面などがカリングされて見えない問題への対策
	rast.FrontCounterClockwise = FALSE;
	pso.RasterizerState = rast;

	// ブレンドを有効化
	pso.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
	{
		auto& rt = pso.BlendState.RenderTarget[0];
		rt.BlendEnable = TRUE;
		rt.LogicOpEnable = FALSE;
		rt.BlendOp = D3D12_BLEND_OP_ADD;
		rt.BlendOpAlpha = D3D12_BLEND_OP_ADD;
		rt.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

		if (!additive) {
			// 通常αブレンド
			rt.SrcBlend = D3D12_BLEND_SRC_ALPHA;
			rt.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
			rt.SrcBlendAlpha = D3D12_BLEND_ONE;
			rt.DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
		} else {
			// 加算（エネルギー向き）
			rt.SrcBlend = D3D12_BLEND_SRC_ALPHA; // ONE でもOK
			rt.DestBlend = D3D12_BLEND_ONE;
			rt.SrcBlendAlpha = D3D12_BLEND_ONE;
			rt.DestBlendAlpha = D3D12_BLEND_ONE;
		}
	}

	// 深度（透明は“深度書き込みOFF”が定番）
	pso.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
	pso.DSVFormat = DXGI_FORMAT_D32_FLOAT;
	pso.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
	if (!depthTest) {
		pso.DepthStencilState.DepthEnable = FALSE;
		pso.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_ALWAYS;
	}

	Microsoft::WRL::ComPtr<ID3D12PipelineState> newPipeline;
	if (FAILED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&newPipeline)))) {
		return false;
	}

	pipelines_[name] = newPipeline;

	if (std::find(shaderNames_.begin(), shaderNames_.end(), name) == shaderNames_.end()) {
		shaderNames_.push_back(name);
	}

	return true;
}

// 透明/加算 シェーダー登録
bool Renderer::CreateShaderPipelineTransparent(
    const std::string& shaderName, const std::wstring& vsPath, const std::wstring& psPath, bool additive,
    bool depthTest) {
	LoadProfile::Scope profile("pipeline", shaderName);
	auto vs = CompileShaderFromFile(vsPath.c_str(), "main", "vs_5_0");
	auto ps = CompileShaderFromFile(psPath.c_str(), "main", "ps_5_0");
	if (!vs || !ps)
		return false;

	return CreatePSO_Transparent(shaderName, vs.Get(), ps.Get(), additive, depthTest);
}

// ロード画面のフレームに要るのはスプライトのパイプラインだけ。起動時のロード画面を早く
// 出せるよう、時間のかかるシェーダーのコンパイルより前に作る。
bool Renderer::InitSpritePipeline_() {
	ComPtr<ID3DBlob> shaderBlob, shaderError;
	static const char* kVS2D =
	    R"(cbuffer CBSprite : register(b0) { float4x4 gMVP; float4 gColor; }; struct VSIn { float2 pos : POSITION; float2 uv : TEXCOORD0; }; struct VSOut { float4 svpos : SV_POSITION; float2 uv : TEXCOORD0; }; VSOut main(VSIn v) { VSOut o; o.svpos = mul(float4(v.pos, 0, 1), gMVP); o.uv = v.uv; return o; })";
	static const char* kPS2D =
	    R"(Texture2D gTex : register(t0); SamplerState gSmp : register(s0); cbuffer CBSprite : register(b0) { float4x4 gMVP; float4 gColor; }; float4 main(float4 svpos:SV_POSITION, float2 uv:TEXCOORD0) : SV_TARGET { return gTex.Sample(gSmp, uv) * gColor; })";
	auto vs2d = CompileShader(kVS2D, "main", "vs_5_0");
	auto ps2d = CompileShader(kPS2D, "main", "ps_5_0");
	if (!vs2d || !ps2d)
		return false;

	CD3DX12_DESCRIPTOR_RANGE rangeSRV;
	rangeSRV.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0);
	CD3DX12_ROOT_PARAMETER params[2]{};
	params[0].InitAsConstantBufferView(0);
	params[1].InitAsDescriptorTable(1, &rangeSRV, D3D12_SHADER_VISIBILITY_PIXEL);
	CD3DX12_STATIC_SAMPLER_DESC samp(0, D3D12_FILTER_MIN_MAG_MIP_LINEAR);
	CD3DX12_ROOT_SIGNATURE_DESC rsDesc;
	rsDesc.Init(_countof(params), params, 1, &samp, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);
	if (FAILED(D3D12SerializeRootSignature(&rsDesc, D3D_ROOT_SIGNATURE_VERSION_1, &shaderBlob, &shaderError)))
		return false;
	if (FAILED(dev_->CreateRootSignature(
	        0, shaderBlob->GetBufferPointer(), shaderBlob->GetBufferSize(), IID_PPV_ARGS(&rootSig2D_))))
		return false;

	D3D12_INPUT_ELEMENT_DESC layout[] = {
	    {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
	    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
	};
	D3D12_GRAPHICS_PIPELINE_STATE_DESC pso{};
	pso.pRootSignature = rootSig2D_.Get();
	pso.VS = {vs2d->GetBufferPointer(), vs2d->GetBufferSize()};
	pso.PS = {ps2d->GetBufferPointer(), ps2d->GetBufferSize()};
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
	// アルファチャネルは常に最大値を維持し、スプライトのアルファ値でRTのアルファを破壊しない
	blend.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ZERO;
	blend.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_ONE;
	blend.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
	blend.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
	pso.BlendState = blend;
	pso.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
	pso.DepthStencilState.DepthEnable = FALSE;
	pso.DSVFormat = DXGI_FORMAT_UNKNOWN;
	if (FAILED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&pso2D_))))
		return false;
	return true;
}

} // namespace Engine
