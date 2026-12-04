// RendererPipelines.cpp
// 描画に使うパイプラインをまとめて作る (InitPipelines)。
#include "RendererShared.h"

using Microsoft::WRL::ComPtr;
using namespace DirectX;

namespace Engine {

bool Renderer::InitPipelines() {
	ComPtr<ID3DBlob> shaderBlob, shaderError;

	// 共通 RootSignature (3D用)
	{
		CD3DX12_DESCRIPTOR_RANGE rangeSRV;
		rangeSRV.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0); // t0

		CD3DX12_DESCRIPTOR_RANGE rangeShadowSRV;
		rangeShadowSRV.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 1); // t1

		CD3DX12_DESCRIPTOR_RANGE rangeInstanceSRV;
		rangeInstanceSRV.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 2); // t2 (インスタンスのデータ)

		// 環境マップ用
		CD3DX12_DESCRIPTOR_RANGE rangeEnvMapSRV;
		rangeEnvMapSRV.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 3); // t3 (環境のキューブマップ)

		CD3DX12_DESCRIPTOR_RANGE rangePbr;
		rangePbr.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 3, 4);
		CD3DX12_ROOT_PARAMETER params[9]{};
		params[0].InitAsConstantBufferView(0);                                              // b0: CBFrame
		params[1].InitAsConstantBufferView(1);                                              // b1: CBObj
		params[2].InitAsConstantBufferView(2);                                              // b2: CBLight
		params[3].InitAsDescriptorTable(1, &rangeSRV, D3D12_SHADER_VISIBILITY_PIXEL);       // t0: テクスチャ
		params[4].InitAsConstantBufferView(3);                                              // b3: CBBone (スキニング用)
		params[5].InitAsDescriptorTable(1, &rangeShadowSRV, D3D12_SHADER_VISIBILITY_PIXEL); // t1: シャドウマップ
		params[6].InitAsShaderResourceView(2, 0, D3D12_SHADER_VISIBILITY_VERTEX); // t2: インスタンスのデータ (SRV)
		params[7].InitAsDescriptorTable(1, &rangeEnvMapSRV, D3D12_SHADER_VISIBILITY_PIXEL); // t3: EnvMap
		params[8].InitAsDescriptorTable(1, &rangePbr, D3D12_SHADER_VISIBILITY_PIXEL);

		// s0: 通常のテクスチャサンプラー, s1: 影比較用サンプラー
		CD3DX12_STATIC_SAMPLER_DESC samp[2]{};
		samp[0].Init(0, D3D12_FILTER_ANISOTROPIC);
		samp[0].MaxAnisotropy = 8;
		samp[1].Init(
		    1, D3D12_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT, D3D12_TEXTURE_ADDRESS_MODE_BORDER,
		    D3D12_TEXTURE_ADDRESS_MODE_BORDER, D3D12_TEXTURE_ADDRESS_MODE_BORDER);
		samp[1].ComparisonFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
		samp[1].BorderColor = D3D12_STATIC_BORDER_COLOR_OPAQUE_WHITE;

		CD3DX12_ROOT_SIGNATURE_DESC rsDesc;
		rsDesc.Init(_countof(params), params, 2, samp, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);

		if (FAILED(D3D12SerializeRootSignature(&rsDesc, D3D_ROOT_SIGNATURE_VERSION_1, &shaderBlob, &shaderError))) {
			if (shaderError)
				OutputDebugStringA((const char*)shaderError->GetBufferPointer());
			return false;
		}
		if (FAILED(dev_->CreateRootSignature(
		        0, shaderBlob->GetBufferPointer(), shaderBlob->GetBufferSize(), IID_PPV_ARGS(&rootSig3D_))))
			return false;
	}

	// 地形用 RootSignature (複数テクスチャ対応)
	{
		CD3DX12_DESCRIPTOR_RANGE rangeSRVs;
		rangeSRVs.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 6, 0); // t0-t5: スプラットマップ, レイヤー0-3, 細部

		CD3DX12_DESCRIPTOR_RANGE rangeShadowSRV;
		rangeShadowSRV.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 6); // t6: シャドウマップ

		CD3DX12_ROOT_PARAMETER params[6]{};
		params[0].InitAsConstantBufferView(0);                                              // b0: CBFrame
		params[1].InitAsConstantBufferView(1);                                              // b1: CBObj
		params[2].InitAsConstantBufferView(2);                                              // b2: CBLight
		params[3].InitAsDescriptorTable(1, &rangeSRVs, D3D12_SHADER_VISIBILITY_PIXEL);      // t0-t5
		params[4].InitAsDescriptorTable(1, &rangeShadowSRV, D3D12_SHADER_VISIBILITY_PIXEL); // t6: シャドウマップ
		params[5].InitAsShaderResourceView(2, 0, D3D12_SHADER_VISIBILITY_VERTEX); // t2: インスタンスのデータ (SRV)

		CD3DX12_STATIC_SAMPLER_DESC samp[2]{};
		samp[0].Init(0, D3D12_FILTER_MIN_MAG_MIP_LINEAR);
		samp[1].Init(
		    1, D3D12_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT, D3D12_TEXTURE_ADDRESS_MODE_BORDER,
		    D3D12_TEXTURE_ADDRESS_MODE_BORDER, D3D12_TEXTURE_ADDRESS_MODE_BORDER);
		samp[1].ComparisonFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
		samp[1].BorderColor = D3D12_STATIC_BORDER_COLOR_OPAQUE_WHITE;

		CD3DX12_ROOT_SIGNATURE_DESC rsDesc;
		rsDesc.Init(_countof(params), params, 2, samp, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);

		if (FAILED(D3D12SerializeRootSignature(&rsDesc, D3D_ROOT_SIGNATURE_VERSION_1, &shaderBlob, &shaderError))) {
			if (shaderError)
				OutputDebugStringA((const char*)shaderError->GetBufferPointer());
			return false;
		}
		if (FAILED(dev_->CreateRootSignature(
		        0, shaderBlob->GetBufferPointer(), shaderBlob->GetBufferSize(), IID_PPV_ARGS(&rootSigTerrain_)))) {
			return false;
		}
	}

	// 空間のゆがみ用 RootSignature (t0:Backdrop, t1:DistortionMap)
	{
		CD3DX12_DESCRIPTOR_RANGE rangeBackdrop;
		rangeBackdrop.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0); // t0: 背景

		CD3DX12_DESCRIPTOR_RANGE rangeDistMap;
		rangeDistMap.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 1); // t1: 歪みマップ

		CD3DX12_ROOT_PARAMETER params[5]{};
		params[0].InitAsConstantBufferView(0);                                             // b0: CBFrame
		params[1].InitAsConstantBufferView(1);                                             // b1: CBObj (互換用)
		params[2].InitAsDescriptorTable(1, &rangeBackdrop, D3D12_SHADER_VISIBILITY_PIXEL); // t0: 背景
		params[3].InitAsDescriptorTable(1, &rangeDistMap, D3D12_SHADER_VISIBILITY_PIXEL);  // t1: 歪みマップ
		params[4].InitAsShaderResourceView(2, 0, D3D12_SHADER_VISIBILITY_VERTEX); // t2: インスタンスのデータ (VS)

		CD3DX12_STATIC_SAMPLER_DESC samp(0, D3D12_FILTER_MIN_MAG_MIP_LINEAR);
		CD3DX12_ROOT_SIGNATURE_DESC rsDesc;
		rsDesc.Init(_countof(params), params, 1, &samp, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);

		if (FAILED(D3D12SerializeRootSignature(&rsDesc, D3D_ROOT_SIGNATURE_VERSION_1, &shaderBlob, &shaderError))) {
			if (shaderError)
				OutputDebugStringA((const char*)shaderError->GetBufferPointer());
			return false;
		}
		if (FAILED(dev_->CreateRootSignature(
		        0, shaderBlob->GetBufferPointer(), shaderBlob->GetBufferSize(), IID_PPV_ARGS(&rootSigDistortion_)))) {
			return false;
		}
	}

	// コンピュート RootSignature
	{
		CD3DX12_ROOT_PARAMETER computeParams[7]{};
		computeParams[0].InitAsConstants(1, 0);        // b0: { 要求の数 }
		computeParams[1].InitAsShaderResourceView(0);  // t0: 要求
		computeParams[2].InitAsShaderResourceView(1);  // t1: BVH のノード
		computeParams[3].InitAsShaderResourceView(2);  // t2: BVH のインデックス
		computeParams[4].InitAsUnorderedAccessView(0); // u0: 結果
		computeParams[5].InitAsShaderResourceView(3);  // t3: モデルの頂点
		computeParams[6].InitAsShaderResourceView(4);  // t4: モデルのインデックス

		CD3DX12_ROOT_SIGNATURE_DESC rsDescCompute;
		rsDescCompute.Init(_countof(computeParams), computeParams, 0, nullptr, D3D12_ROOT_SIGNATURE_FLAG_NONE);

		ComPtr<ID3DBlob> sigCompute, errCompute;
		if (FAILED(D3D12SerializeRootSignature(&rsDescCompute, D3D_ROOT_SIGNATURE_VERSION_1, &sigCompute, &errCompute)))
			return false;
		if (FAILED(dev_->CreateRootSignature(
		        0, sigCompute->GetBufferPointer(), sigCompute->GetBufferSize(), IID_PPV_ARGS(&rootSigCompute_))))
			return false;
	}

	// ---------------------------------------------------------
	// 既定のシェーダー
	// ---------------------------------------------------------
	auto vs3d = CompileShaderFromFile(L"Resources/Shaders/DefaultVS.hlsl", "main", "vs_5_0");
	auto ps3d = CompileShaderFromFile(L"Resources/Shaders/DefaultPS.hlsl", "main", "ps_5_0");
	auto vsSkin = CompileShaderFromFile(L"Resources/Shaders/SkinningVS.hlsl", "main", "vs_5_0");

	if (!vs3d || !ps3d || !vsSkin)
		return false;

	if (!CreatePSO("Default", vs3d.Get(), ps3d.Get()))
		return false;

	// 通常オブジェクト インスタンス描画 (インラインコンパイルで環境非依存にする)
	auto vsInst = CompileShaderFromFile(L"Resources/Shaders/InstancedObjVS.hlsl", "main", "vs_5_0");
	auto psInst = CompileShaderFromFile(L"Resources/Shaders/InstancedObjPS.hlsl", "main", "ps_5_0");
	if (!vsInst || !psInst || !CreatePSO("Instanced", vsInst.Get(), psInst.Get()))
		return false;

	// パーティクル インスタンス描画 (インラインコンパイルで環境非依存にする)
	auto vsPartInst = CompileShaderFromFile(L"Resources/Shaders/ParticleInstancedVS.hlsl", "main", "vs_5_0");
	auto psPart = CompileShaderFromFile(L"Resources/Shaders/ParticlePS.hlsl", "main", "ps_5_0");
	if (!vsPartInst || !psPart || !CreatePSO("ParticleInstanced", vsPartInst.Get(), psPart.Get()))
		return false;

	// パーティクル 加算 インスタンス描画
	if (vsPartInst && psPart) {
		CreatePSO_Transparent("ParticleAdditiveInstanced", vsPartInst.Get(), psPart.Get(), true);
	}

	// ソフトパーティクル 加算 インスタンス描画
	auto psSoftPart = CompileShaderFromFile(L"Resources/Shaders/SoftParticlePS.hlsl", "main", "ps_5_0");
	if (vsPartInst && psSoftPart) {
		CreatePSO_Transparent("SoftParticleAdditiveInstanced", vsPartInst.Get(), psSoftPart.Get(), true);
	}

	// プロシージャル煙パーティクル (FBMノイズベース)
	auto psProceduralSmoke = CompileShaderFromFile(L"Resources/Shaders/ProceduralSmokePS.hlsl", "main", "ps_5_0");
	if (vsPartInst && psProceduralSmoke) {
		CreatePSO_Transparent("ProceduralSmokeInstanced", vsPartInst.Get(), psProceduralSmoke.Get(), false);
		CreatePSO_Transparent("ProceduralSmokeAdditiveInstanced", vsPartInst.Get(), psProceduralSmoke.Get(), true);
	}

	// Skinning用レイアウト
	D3D12_INPUT_ELEMENT_DESC skinLayout[] = {
	    {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
	     0},                                                                                              // XMFLOAT4
	    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},  // XMFLOAT2
	    {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}, // XMFLOAT3
	    {"WEIGHTS", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 36, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
	     0}, // ボーンの重み
	    {"BONES", 0, DXGI_FORMAT_R32G32B32A32_UINT, 0, 52, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
	     0}, // ボーンの番号
	};
	if (!CreatePSO("Skinning", vsSkin.Get(), ps3d.Get(), skinLayout, _countof(skinLayout)))
		return false;

	// ---------------------------------------------------------
	// Shadow Depth Shaders
	// ---------------------------------------------------------
	static const char* kVSShadow = R"(
cbuffer CBFrame : register(b0) { row_major float4x4 gView; row_major float4x4 gProj; row_major float4x4 gViewProj; float3 gCamPos; float gTime; };
cbuffer CBObj : register(b1) { row_major float4x4 gWorld; float4 gColor; };
struct VSIn { float4 pos : POSITION; float2 uv : TEXCOORD0; float3 nrm : NORMAL; float4 weights : WEIGHTS; uint4 indices : BONES; };
float4 main(VSIn v) : SV_POSITION { 
    return mul(mul(v.pos, gWorld), gViewProj); 
}
)";
	static const char* kVSSkinShadow = R"(
cbuffer CBFrame : register(b0) { row_major float4x4 gView; row_major float4x4 gProj; row_major float4x4 gViewProj; float3 gCamPos; float gTime; };
cbuffer CBObj : register(b1) { row_major float4x4 gWorld; float4 gColor; };
cbuffer CBBone : register(b3) { row_major float4x4 gBones[128]; };
struct VSIn { float4 pos : POSITION; float2 uv : TEXCOORD0; float3 nrm : NORMAL; float4 weights : WEIGHTS; uint4 indices : BONES; };
static const uint kMaxSkinBones = 128;
float4x4 IdentityMatrix() {
    return float4x4(
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1);
}
void AccumulateBone(inout float4x4 skinMat, inout float validWeight, uint index, float weight) {
    if (weight > 0.0001f && index < kMaxSkinBones) {
        skinMat += gBones[index] * weight;
        validWeight += weight;
    }
}
float4 main(VSIn v) : SV_POSITION {
    float4x4 skinMat = IdentityMatrix() * 0.0f;
    float weightSum = 0.0f;
    AccumulateBone(skinMat, weightSum, v.indices.x, v.weights.x);
    AccumulateBone(skinMat, weightSum, v.indices.y, v.weights.y);
    AccumulateBone(skinMat, weightSum, v.indices.z, v.weights.z);
    AccumulateBone(skinMat, weightSum, v.indices.w, v.weights.w);
    if (weightSum < 0.001f) {
        skinMat = IdentityMatrix();
    } else {
        skinMat *= rcp(weightSum);
    }
    float4 skinnedPos = mul(v.pos, skinMat);
    return mul(mul(skinnedPos, gWorld), gViewProj); 
}
)";

	static const char* kVSInstancedShadow = R"(
struct InstanceData { row_major float4x4 world; float4 color; float4 uvScaleOffset; };
StructuredBuffer<InstanceData> gInstanceData : register(t2);
cbuffer CBFrame : register(b0) { row_major float4x4 gView; row_major float4x4 gProj; row_major float4x4 gViewProj; float3 gCamPos; float gTime; };
struct VSIn { float4 pos : POSITION; };
float4 main(VSIn v, uint instanceID : SV_InstanceID) : SV_POSITION {
    return mul(mul(v.pos, gInstanceData[instanceID].world), gViewProj);
}
)";
	auto vsShadow = CompileShader(kVSShadow, "main", "vs_5_0");
	auto vsSkinShadow = CompileShader(kVSSkinShadow, "main", "vs_5_0");
	auto vsInstShadow = CompileShader(kVSInstancedShadow, "main", "vs_5_0");
	if (vsShadow && vsSkinShadow && vsInstShadow) {
		D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc{};
		psoDesc.pRootSignature = rootSig3D_.Get();
		psoDesc.VS = {vsShadow->GetBufferPointer(), vsShadow->GetBufferSize()};
		psoDesc.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
		// D32 のバイアスは浮動小数点の深度の ULP 単位。100000 だと、この 99 単位の範囲で
		// 中くらいの距離の影を落とす物が約 0.6 ワールド単位ずれた。
		psoDesc.RasterizerState.DepthBias = 1500;
		psoDesc.RasterizerState.DepthBiasClamp = 0.0f;
		psoDesc.RasterizerState.SlopeScaledDepthBias = 2.0f;
		psoDesc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
		psoDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
		psoDesc.SampleMask = UINT_MAX;
		psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
		psoDesc.NumRenderTargets = 0; // 深度のみ
		psoDesc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
		psoDesc.SampleDesc.Count = 1;

		D3D12_INPUT_ELEMENT_DESC layout[] = {
		    {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		    {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		    {"WEIGHTS", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 36, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		    {"BONES", 0, DXGI_FORMAT_R32G32B32A32_UINT, 0, 52, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		};
		psoDesc.InputLayout = {layout, _countof(layout)};
		dev_->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&shadowPso_));

		psoDesc.VS = {vsSkinShadow->GetBufferPointer(), vsSkinShadow->GetBufferSize()};
		psoDesc.InputLayout = {skinLayout, _countof(skinLayout)};
		dev_->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&shadowSkinPso_));

		psoDesc.VS = {vsInstShadow->GetBufferPointer(), vsInstShadow->GetBufferSize()};
		D3D12_INPUT_ELEMENT_DESC instLayout[] = {
		    {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		};
		psoDesc.InputLayout = {instLayout, _countof(instLayout)};
		dev_->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&shadowInstancedPso_));
		auto cutVs = CompileShaderFromFile(L"Resources/Shaders/VegetationShadow.hlsl", "VSMain", "vs_5_0");
		auto cutInstVs = CompileShaderFromFile(L"Resources/Shaders/VegetationShadow.hlsl", "VSInstanced", "vs_5_0");
		auto cutPs = CompileShaderFromFile(L"Resources/Shaders/VegetationShadow.hlsl", "PSMain", "ps_5_0");
		if (!cutVs || !cutInstVs || !cutPs)
			return false;
		D3D12_INPUT_ELEMENT_DESC cutLayout[] = {
		    {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}};
		psoDesc.InputLayout = {cutLayout, 2};
		psoDesc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
		psoDesc.PS = {cutPs->GetBufferPointer(), cutPs->GetBufferSize()};
		psoDesc.VS = {cutVs->GetBufferPointer(), cutVs->GetBufferSize()};
		if (FAILED(dev_->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&shadowCutoutPso_))))
			return false;
		psoDesc.VS = {cutInstVs->GetBufferPointer(), cutInstVs->GetBufferSize()};
		if (FAILED(dev_->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&shadowInstancedCutoutPso_))))
			return false;
	}

	// ロード画面を早く描けるよう、2D スプライトは InitSpritePipeline_() で先に作る。
	if (!pso2D_ && !InitSpritePipeline_())
		return false;

	// ---------------------------------------------------------
	// 3Dライン描画用パイプライン (Position + Color)
	// ---------------------------------------------------------
	{
		static const char* kVSLine = R"(
cbuffer CBFrame : register(b0) { row_major float4x4 gView; row_major float4x4 gProj; row_major float4x4 gViewProj; float3 gCamPos; float gTime; };
struct VSIn { float3 pos : POSITION; float4 color : COLOR; };
struct VSOut { float4 svpos : SV_POSITION; float4 color : COLOR; };
VSOut main(VSIn v) {
    VSOut o;
    float4 wp = float4(v.pos, 1.0f);
    float4 vp = mul(wp, gView);
    o.svpos = mul(vp, gProj);
    o.color = v.color;
    return o;
})";
		static const char* kPSLine = R"(
struct PSIn { float4 svpos : SV_POSITION; float4 color : COLOR; };
float4 main(PSIn i) : SV_TARGET { return i.color; }
)";
		auto vsBlob = CompileShader(kVSLine, "main", "vs_5_0");
		auto psBlob = CompileShader(kPSLine, "main", "ps_5_0");
		if (!vsBlob || !psBlob)
			return false;

		D3D12_INPUT_ELEMENT_DESC layout[] = {
		    {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		    {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		};

		D3D12_GRAPHICS_PIPELINE_STATE_DESC pso{};
		pso.pRootSignature = rootSig3D_.Get(); // b0(CBFrame)を利用するため3DのRootSigを流用
		pso.VS = {vsBlob->GetBufferPointer(), vsBlob->GetBufferSize()};
		pso.PS = {psBlob->GetBufferPointer(), psBlob->GetBufferSize()};
		pso.InputLayout = {layout, _countof(layout)};
		pso.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE;
		pso.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
		pso.NumRenderTargets = 1;
		pso.SampleDesc.Count = 1;
		pso.SampleMask = UINT_MAX;
		pso.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
		pso.RasterizerState.AntialiasedLineEnable = TRUE;
		auto blend = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
		blend.RenderTarget[0].BlendEnable = TRUE;
		blend.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
		blend.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
		blend.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
		blend.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;
		blend.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_ZERO;
		blend.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
		blend.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
		pso.BlendState = blend;
		pso.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
		pso.DepthStencilState.DepthEnable = TRUE;                           // 格子の線は深度テストを行う
		pso.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO; // 線は深度を書き込まない
		pso.DSVFormat = DXGI_FORMAT_D32_FLOAT;
		if (FAILED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoLine3D_))))
			return false;

		// 透けて見える線のパイプラインステートを作る (深度テストなし)
		pso.DepthStencilState.DepthEnable = FALSE;
		pso.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_ALWAYS;
		if (FAILED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoLine3DXRay_))))
			return false;
	}

	// コンピュート PSOの作成
	auto csBlob = CompileShaderFromFile(L"Resources/Shaders/CollisionCompute.hlsl", "main", "cs_5_0");
	if (csBlob) {
		D3D12_COMPUTE_PIPELINE_STATE_DESC computePsoDesc{};
		computePsoDesc.pRootSignature = rootSigCompute_.Get();
		computePsoDesc.CS = {csBlob->GetBufferPointer(), csBlob->GetBufferSize()};
		dev_->CreateComputePipelineState(&computePsoDesc, IID_PPV_ARGS(&psoCollision_)); // 失敗しても続行
	}

	// 高品位地形シェーダーの登録
	{
		auto vs = CompileShaderFromFile(L"Resources/Shaders/EnhancedTerrainVS.hlsl", "main", "vs_5_0");
		auto ps = CompileShaderFromFile(L"Resources/Shaders/EnhancedTerrainPS.hlsl", "main", "ps_5_0");
		if (vs && ps) {
			D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc{};
			psoDesc.pRootSignature = rootSigTerrain_.Get();
			psoDesc.VS = {vs->GetBufferPointer(), vs->GetBufferSize()};
			psoDesc.PS = {ps->GetBufferPointer(), ps->GetBufferSize()};
			psoDesc.SampleMask = UINT_MAX;
			psoDesc.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
			psoDesc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
			psoDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
			psoDesc.InputLayout = {skinLayout, _countof(skinLayout)}; // VertexData に合わせる
			psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
			psoDesc.NumRenderTargets = 1;
			psoDesc.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
			psoDesc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
			psoDesc.SampleDesc.Count = 1;

			Microsoft::WRL::ComPtr<ID3D12PipelineState> pso;
			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&pso)))) {
				pipelines_["EnhancedTerrain"] = pso;
				shaderNames_.push_back("EnhancedTerrain");
			}
		}
	}

	// 鳴潮風スタイライズド草シェーダーの登録
	{
		auto vs = CompileShaderFromFile(L"Resources/Shaders/StylizedGrassVS.hlsl", "main", "vs_5_0");
		auto ps = CompileShaderFromFile(L"Resources/Shaders/StylizedGrassPS.hlsl", "main", "ps_5_0");
		if (vs && ps) {
			D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc{};
			psoDesc.pRootSignature = rootSig3D_.Get();
			psoDesc.VS = {vs->GetBufferPointer(), vs->GetBufferSize()};
			psoDesc.PS = {ps->GetBufferPointer(), ps->GetBufferSize()};
			psoDesc.SampleMask = UINT_MAX;
			psoDesc.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
			psoDesc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
			psoDesc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
			psoDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
			psoDesc.InputLayout = {skinLayout, _countof(skinLayout)};
			psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
			psoDesc.NumRenderTargets = 1;
			psoDesc.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
			psoDesc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
			psoDesc.SampleDesc.Count = 1;

			Microsoft::WRL::ComPtr<ID3D12PipelineState> pso;
			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&pso)))) {
				pipelines_["StylizedGrass"] = pso;
				shaderNames_.push_back("StylizedGrass");
			}
		}
	}

	// ---------------------------------------------------------
	// トゥーンシェーダー・アウトライン用パイプライン
	// ---------------------------------------------------------
	{
		// --- Toon (通常メッシュ) ---
		auto vsToon = CompileShaderFromFile(L"Resources/Shaders/ToonVS.hlsl", "main", "vs_5_0");
		auto psToon = CompileShaderFromFile(L"Resources/Shaders/ToonPS.hlsl", "main", "ps_5_0");
		if (vsToon && psToon) {
			CreatePSO("Toon", vsToon.Get(), psToon.Get());
		}

		// --- ToonOutline (アウトライン用: 前面カリング) ---
		auto vsOutline = CompileShaderFromFile(L"Resources/Shaders/ToonOutlineVS.hlsl", "main", "vs_5_0");
		auto psOutline = CompileShaderFromFile(L"Resources/Shaders/ToonOutlinePS.hlsl", "main", "ps_5_0");
		if (vsOutline && psOutline) {
			// アウトラインPSOは前面カリング（裏面を描画 = 膨張した部分が見える）
			D3D12_INPUT_ELEMENT_DESC outlineLayout[] = {
			    {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
			    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
			    {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
			    {"WEIGHTS", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 36, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
			    {"BONES", 0, DXGI_FORMAT_R32G32B32A32_UINT, 0, 52, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
			};

			D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc{};
			psoDesc.pRootSignature = rootSig3D_.Get();
			psoDesc.VS = {vsOutline->GetBufferPointer(), vsOutline->GetBufferSize()};
			psoDesc.PS = {psOutline->GetBufferPointer(), psOutline->GetBufferSize()};
			psoDesc.InputLayout = {outlineLayout, _countof(outlineLayout)};
			psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
			psoDesc.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
			psoDesc.NumRenderTargets = 1;
			psoDesc.SampleDesc.Count = 1;
			psoDesc.SampleMask = UINT_MAX;

			auto rast = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
			rast.CullMode = D3D12_CULL_MODE_FRONT; // 前面カリング（輪郭のみ見える）
			psoDesc.RasterizerState = rast;

			psoDesc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
			psoDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
			psoDesc.DSVFormat = DXGI_FORMAT_D32_FLOAT;

			Microsoft::WRL::ComPtr<ID3D12PipelineState> outlinePso;
			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&outlinePso)))) {
				pipelines_["ToonOutline"] = outlinePso;
			}
		}

		// --- ToonSkinning (スキニング対応トゥーン) ---
		auto vsToonSkin = CompileShaderFromFile(L"Resources/Shaders/ToonSkinningVS.hlsl", "main", "vs_5_0");
		if (vsToonSkin && psToon) {
			CreatePSO("ToonSkinning", vsToonSkin.Get(), psToon.Get(), skinLayout, _countof(skinLayout));
		}

		// --- ToonSkinningOutline (スキニング対応アウトライン) ---
		auto vsSkinOutline = CompileShaderFromFile(L"Resources/Shaders/ToonSkinningOutlineVS.hlsl", "main", "vs_5_0");
		if (vsSkinOutline && psOutline) {
			D3D12_INPUT_ELEMENT_DESC outlineSkinLayout[] = {
			    {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
			    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
			    {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
			    {"WEIGHTS", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 36, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
			    {"BONES", 0, DXGI_FORMAT_R32G32B32A32_UINT, 0, 52, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
			};

			D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc{};
			psoDesc.pRootSignature = rootSig3D_.Get();
			psoDesc.VS = {vsSkinOutline->GetBufferPointer(), vsSkinOutline->GetBufferSize()};
			psoDesc.PS = {psOutline->GetBufferPointer(), psOutline->GetBufferSize()};
			psoDesc.InputLayout = {outlineSkinLayout, _countof(outlineSkinLayout)};
			psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
			psoDesc.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
			psoDesc.NumRenderTargets = 1;
			psoDesc.SampleDesc.Count = 1;
			psoDesc.SampleMask = UINT_MAX;

			auto rast = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
			rast.CullMode = D3D12_CULL_MODE_FRONT;
			psoDesc.RasterizerState = rast;

			psoDesc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
			psoDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
			psoDesc.DSVFormat = DXGI_FORMAT_D32_FLOAT;

			Microsoft::WRL::ComPtr<ID3D12PipelineState> skinOutlinePso;
			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&skinOutlinePso)))) {
				pipelines_["ToonSkinningOutline"] = skinOutlinePso;
			}
		}

		// シェーダー名リストに追加 (エディタのドロップダウンに表示される)
		// ※CreatePSO や CreatePSO_Transparent 内部で重複チェック付きで push_back されるため、明示的な処理は不要です。

		// 反射(映り込み)用シェーダー
		auto vsReflection = CompileShaderFromFile(L"Resources/Shaders/ObjVS.hlsl", "main", "vs_5_0");
		auto psReflection = CompileShaderFromFile(L"Resources/Shaders/Object3d.PS.hlsl", "main", "ps_5_0");
		if (vsReflection && psReflection) {
			CreatePSO("Reflection", vsReflection.Get(), psReflection.Get());
		}

		// リッチシェーダー
		auto vsEmissive = CompileShaderFromFile(L"Resources/Shaders/EmissiveGlowVS.hlsl", "main", "vs_5_0");
		auto psEmissive = CompileShaderFromFile(L"Resources/Shaders/EmissiveGlowPS.hlsl", "main", "ps_5_0");
		if (vsEmissive && psEmissive) {
			CreatePSO("EmissiveGlow", vsEmissive.Get(), psEmissive.Get());
		}

		auto vsHologram = CompileShaderFromFile(L"Resources/Shaders/HologramVS.hlsl", "main", "vs_5_0");
		auto psHologram = CompileShaderFromFile(L"Resources/Shaders/HologramPS.hlsl", "main", "ps_5_0");
		if (vsHologram && psHologram) {
			CreatePSO_Transparent("Hologram", vsHologram.Get(), psHologram.Get(), false);
		}

		auto vsForceField = CompileShaderFromFile(L"Resources/Shaders/ForceFieldVS.hlsl", "main", "vs_5_0");
		auto psForceField = CompileShaderFromFile(L"Resources/Shaders/ForceFieldPS.hlsl", "main", "ps_5_0");
		if (vsForceField && psForceField) {
			CreatePSO_Transparent("ForceField", vsForceField.Get(), psForceField.Get(), true);
		}

		auto vsDissolve = CompileShaderFromFile(L"Resources/Shaders/DissolveVS.hlsl", "main", "vs_5_0");
		auto psDissolve = CompileShaderFromFile(L"Resources/Shaders/DissolvePS.hlsl", "main", "ps_5_0");
		if (vsDissolve && psDissolve) {
			CreatePSO("Dissolve", vsDissolve.Get(), psDissolve.Get());
		}

		// スライムシェーダー
		auto vsSlime = CompileShaderFromFile(L"Resources/Shaders/SlimeVS.hlsl", "main", "vs_5_0");
		auto psSlime = CompileShaderFromFile(L"Resources/Shaders/SlimePS.hlsl", "main", "ps_5_0");
		auto psSlimeNoFace = CompileShaderFromFile(L"Resources/Shaders/SlimeNoFacePS.hlsl", "main", "ps_5_0");
		if (vsSlime && psSlime) {
			CreatePSO_Transparent("Slime", vsSlime.Get(), psSlime.Get(), false);
		}
		if (vsSlime && psSlimeNoFace) {
			CreatePSO_Transparent("SlimeNoFace", vsSlime.Get(), psSlimeNoFace.Get(), false);
			CreatePSO_Transparent("SlimeNoFaceNoDepth", vsSlime.Get(), psSlimeNoFace.Get(), false, false);
		}
	}

	// 川用シェーダー
	{
		auto vsRiver = CompileShaderFromFile(L"Resources/Shaders/RiverVS.hlsl", "main", "vs_5_0");
		auto psRiver = CompileShaderFromFile(L"Resources/Shaders/RiverPS.hlsl", "main", "ps_5_0");
		if (vsRiver && psRiver) {
			D3D12_INPUT_ELEMENT_DESC layout[] = {
			    {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
			    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
			    {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
			};
			D3D12_GRAPHICS_PIPELINE_STATE_DESC pso{};
			pso.pRootSignature = rootSig3D_.Get();
			pso.VS = {vsRiver->GetBufferPointer(), vsRiver->GetBufferSize()};
			pso.PS = {psRiver->GetBufferPointer(), psRiver->GetBufferSize()};
			pso.InputLayout = {layout, _countof(layout)};
			pso.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
			pso.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
			pso.NumRenderTargets = 1;
			pso.SampleDesc.Count = 1;
			pso.SampleMask = UINT_MAX;
			auto rast = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
			rast.CullMode = D3D12_CULL_MODE_NONE; // 両面描画
			rast.DepthBias = -100;                // 地形より手前に描画
			rast.SlopeScaledDepthBias = -1.0f;
			pso.RasterizerState = rast;
			pso.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
			pso.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
			pso.DSVFormat = DXGI_FORMAT_D32_FLOAT;
			Microsoft::WRL::ComPtr<ID3D12PipelineState> riverPso;
			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&riverPso)))) {
				pipelines_["River"] = riverPso;
				shaderNames_.push_back("River");
			}
		}
	}

	// 空間のゆがみ (Distortion) シェーダーの登録
	{
		auto vs = CompileShaderFromFile(L"Resources/Shaders/Distortion.hlsl", "main", "vs_5_0");
		auto ps = CompileShaderFromFile(L"Resources/Shaders/Distortion.hlsl", "ps_main", "ps_5_0");
		if (vs && ps) {
			D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc{};
			psoDesc.pRootSignature = rootSigDistortion_.Get();
			psoDesc.VS = {vs->GetBufferPointer(), vs->GetBufferSize()};
			psoDesc.PS = {ps->GetBufferPointer(), ps->GetBufferSize()};
			psoDesc.SampleMask = UINT_MAX;
			psoDesc.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);

			// 背景サンプリングのため不透明描画
			psoDesc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
			psoDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
			psoDesc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO; // 深度は書かない

			psoDesc.InputLayout = {skinLayout, _countof(skinLayout)};
			psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
			psoDesc.NumRenderTargets = 1;
			psoDesc.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
			psoDesc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
			psoDesc.SampleDesc.Count = 1;

			Microsoft::WRL::ComPtr<ID3D12PipelineState> pso;
			if (SUCCEEDED(dev_->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&pso)))) {
				pipelines_["Distortion"] = pso;
				shaderNames_.push_back("Distortion");
			}
		}
	}

	// Skybox メッシュ＆パイプライン初期化
	InitSkyboxMesh();
	InitSkyboxPipeline();

	// リング、シリンダー用シェーダー
	CreateShaderPipelineTransparent(
	    "BoostRing", L"Resources/Shaders/BoostRingVS.hlsl", L"Resources/Shaders/BoostRingPS.hlsl", true);
	CreateShaderPipelineTransparent(
	    "EnergyCylinder", L"Resources/Shaders/EnergyCylinderVS.hlsl", L"Resources/Shaders/EnergyCylinderPS.hlsl", true,
	    false);
	CreateShaderPipelineTransparent(
	    "EnergyBeam", L"Resources/Shaders/EnergyCylinderVS.hlsl", L"Resources/Shaders/EnergyBeamPS.hlsl", true, false);

	// エフェクト用シェーダーを登録 (JumpPadEnergyは加算、他は通常アルファブレンド)
	CreateShaderPipelineTransparent(
	    "JumpPadEnergy", L"Resources/Shaders/JumpPadEnergyVS.hlsl", L"Resources/Shaders/JumpPadEnergyPS.hlsl", true);
	CreateShaderPipelineTransparent(
	    "Heathaze", L"Resources/Shaders/HeathazeVS.hlsl", L"Resources/Shaders/HeathazePS.hlsl", false);
	CreateShaderPipelineTransparent("Lift", L"Resources/Shaders/LiftVS.hlsl", L"Resources/Shaders/LiftPS.hlsl", false);
	CreateShaderPipelineTransparent(
	    "TimedBlock", L"Resources/Shaders/TimedBlockVS.hlsl", L"Resources/Shaders/TimedBlockPS.hlsl", false);
	CreateShaderPipelineTransparent(
	    "Glass", L"Resources/Shaders/GlassVS.hlsl", L"Resources/Shaders/GlassPS.hlsl", false);

	return true;
}

} // namespace Engine
