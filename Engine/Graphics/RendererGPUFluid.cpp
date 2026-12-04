// RendererGPUFluid.cpp
// 水の描画パスと GPU 流体の準備・リセット。
#include "RendererShared.h"

using Microsoft::WRL::ComPtr;
using namespace DirectX;

namespace Engine {

// 液体描画パス開始
void Renderer::BeginLiquidPass() {
	if (!liquidRT_[0] || !liquidDepthRT_[0])
		return;

	D3D12_RESOURCE_BARRIER barriers[6];
	UINT barrierCount = 0;
	for (uint32_t phase = 0; phase < 3; ++phase) {
		if (liquidState_[phase] != D3D12_RESOURCE_STATE_RENDER_TARGET) {
			barriers[barrierCount++] = CD3DX12_RESOURCE_BARRIER::Transition(
			    liquidRT_[phase].Get(), liquidState_[phase], D3D12_RESOURCE_STATE_RENDER_TARGET);
			liquidState_[phase] = D3D12_RESOURCE_STATE_RENDER_TARGET;
		}
		if (liquidDepthState_[phase] != D3D12_RESOURCE_STATE_RENDER_TARGET) {
			barriers[barrierCount++] = CD3DX12_RESOURCE_BARRIER::Transition(
			    liquidDepthRT_[phase].Get(), liquidDepthState_[phase], D3D12_RESOURCE_STATE_RENDER_TARGET);
			liquidDepthState_[phase] = D3D12_RESOURCE_STATE_RENDER_TARGET;
		}
	}
	if (barrierCount > 0)
		list_->ResourceBarrier(barrierCount, barriers);

	const float clearColor[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	const float clearDepth[4] = {1.0e20f, 0.0f, 0.0f, 0.0f};
	for (uint32_t phase = 0; phase < 3; ++phase) {
		list_->ClearRenderTargetView(liquidRtv_[phase], clearColor, 0, nullptr);
		list_->ClearRenderTargetView(liquidDepthRtv_[phase], clearDepth, 0, nullptr);
	}
}

// 液体描画パス終了
void Renderer::EndLiquidPass() {
	if (!liquidRT_[0] || !liquidDepthRT_[0] || !psoLiquidFilter_ || !liquidSurface_[2][1])
		return;

	D3D12_RESOURCE_BARRIER barriers[6];
	UINT barrierCount = 0;
	for (uint32_t phase = 0; phase < 3; ++phase) {
		if (liquidState_[phase] != D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE) {
			barriers[barrierCount++] = CD3DX12_RESOURCE_BARRIER::Transition(
			    liquidRT_[phase].Get(), liquidState_[phase], D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
			liquidState_[phase] = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
		}
		if (liquidDepthState_[phase] != D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE) {
			barriers[barrierCount++] = CD3DX12_RESOURCE_BARRIER::Transition(
			    liquidDepthRT_[phase].Get(), liquidDepthState_[phase], D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
			liquidDepthState_[phase] = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
		}
	}
	if (barrierCount > 0)
		list_->ResourceBarrier(barrierCount, barriers);

	SnapshotSceneForRefraction(list_);
	list_->SetGraphicsRootSignature(rootSigLiquid_.Get());
	list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);
	list_->SetPipelineState(psoLiquidFilter_.Get());
	list_->RSSetViewports(1, &viewport_);
	list_->RSSetScissorRects(1, &scissor_);
	ID3D12DescriptorHeap* fluidHeaps[] = {srvHeap_};
	list_->SetDescriptorHeaps(1, fluidHeaps);
	// 宣言したテーブルは、それを使わない PS の入口でもすべて有効にしておく。
	for (UINT i = 1; i <= 8; ++i)
		list_->SetGraphicsRootDescriptorTable(i, liquidSrv_[0]);
	list_->SetGraphicsRootDescriptorTable(9, envMapSrvGpu_.ptr ? envMapSrvGpu_ : liquidNullCubeSrv_);
	list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	// 最初の密なパスで入力を前もってフィルターし、その後で広くサンプリングする。
	// まばらな 7x7 の回帰 1 回と違い、隣り合う出力ピクセルがフィルター済みのデータを共有する。
	const auto surfaceDesc = liquidSurface_[0][0]->GetDesc();
	const D3D12_VIEWPORT surfaceViewport = {
	    0, 0, static_cast<float>(surfaceDesc.Width), static_cast<float>(surfaceDesc.Height), 0, 1};
	const D3D12_RECT surfaceScissor = {
	    0, 0, static_cast<LONG>(surfaceDesc.Width), static_cast<LONG>(surfaceDesc.Height)};
	list_->RSSetViewports(1, &surfaceViewport);
	list_->RSSetScissorRects(1, &surfaceScissor);
	// 半分の解像度でのずれは、前回のワールド上の広がりをおおよそ保つ。
	const float strides[8] = {1, 1, 2, 2, 4, 4, 6, 6};
	for (UINT phase = 0; phase < 3; ++phase) {
		if ((gpuFluidPhaseMask_ & (1u << phase)) == 0)
			continue;
		list_->SetGraphicsRootDescriptorTable(1, liquidSrv_[phase]);
		list_->SetGraphicsRootDescriptorTable(2, liquidDepthSrv_[phase]);
		for (UINT pass = 0; pass < _countof(strides); ++pass) {
			const UINT destination = pass % 2;
			// 0 番目のパスは前回の表面を読まない。初期化していない交互用の RT を
			// 使われない形でも参照しないよう、生の色を結び付ける。
			list_->SetGraphicsRootDescriptorTable(
			    3, pass == 0 ? liquidSrv_[phase] : liquidSurfaceSrv_[phase][1 - destination]);
			auto toRT = CD3DX12_RESOURCE_BARRIER::Transition(
			    liquidSurface_[phase][destination].Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
			    D3D12_RESOURCE_STATE_RENDER_TARGET);
			list_->ResourceBarrier(1, &toRT);
			list_->OMSetRenderTargets(1, &liquidSurfaceRtv_[phase][destination], FALSE, nullptr);
			const float settings[4] = {
			    pass % 2 == 0 ? 1.0f : 0.0f, pass % 2 == 0 ? 0.0f : 1.0f, strides[pass], pass == 0 ? 1.0f : 0.0f};
			list_->SetGraphicsRoot32BitConstants(10, 4, settings, 0);
			list_->DrawInstanced(3, 1, 0, 0);
			auto toSRV = CD3DX12_RESOURCE_BARRIER::Transition(
			    liquidSurface_[phase][destination].Get(), D3D12_RESOURCE_STATE_RENDER_TARGET,
			    D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
			list_->ResourceBarrier(1, &toSRV);
		}
	}
	auto depthToSRV = CD3DX12_RESOURCE_BARRIER::Transition(
	    ppSceneDepth_.Get(), ppDepthState_, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
	list_->ResourceBarrier(1, &depthToSRV);
	ppDepthState_ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
	list_->OMSetRenderTargets(1, &ppRtv_, FALSE, nullptr);

	// Metaball シェーダーでメイン画面へ合成する。
	if (pipelines_.count("Metaball")) {
		list_->SetPipelineState(pipelines_["Metaball"].Get());
		list_->SetGraphicsRootSignature(rootSigLiquid_.Get());
		list_->RSSetViewports(1, &viewport_);
		list_->RSSetScissorRects(1, &scissor_);

		ID3D12DescriptorHeap* heaps[] = {srvHeap_};
		list_->SetDescriptorHeaps(1, heaps);

		// b0: CBFrame (カメラ行列など)
		if (cbFrameAddr_ != 0) {
			list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);
		}

		// マテリアルのレイヤーをすべて結び付ける。MetaballPS はピクセルごとに視点からの深度で
		// 並べ替えるので、常に優先して描かれるマテリアルは無い。
		const UINT compositeSettings[4] = {gpuFluidPhaseMask_, 0, 0, 0};
		list_->SetGraphicsRoot32BitConstants(10, 4, compositeSettings, 0);
		list_->SetGraphicsRootDescriptorTable(1, liquidDepthSrv_[0]);
		list_->SetGraphicsRootDescriptorTable(2, liquidSurfaceSrv_[0][1]);
		list_->SetGraphicsRootDescriptorTable(3, liquidDepthSrv_[1]);
		list_->SetGraphicsRootDescriptorTable(4, liquidSurfaceSrv_[1][1]);
		list_->SetGraphicsRootDescriptorTable(5, liquidDepthSrv_[2]);
		list_->SetGraphicsRootDescriptorTable(6, liquidSurfaceSrv_[2][1]);
		list_->SetGraphicsRootDescriptorTable(7, backdropSrv_);
		list_->SetGraphicsRootDescriptorTable(8, ppDepthSrvGpu_);
		list_->SetGraphicsRootDescriptorTable(9, envMapSrvGpu_.ptr ? envMapSrvGpu_ : liquidNullCubeSrv_);
		list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		list_->DrawInstanced(3, 1, 0, 0);
	}
	auto depthToWrite =
	    CD3DX12_RESOURCE_BARRIER::Transition(ppSceneDepth_.Get(), ppDepthState_, D3D12_RESOURCE_STATE_DEPTH_WRITE);
	list_->ResourceBarrier(1, &depthToWrite);
	ppDepthState_ = D3D12_RESOURCE_STATE_DEPTH_WRITE;
	list_->OMSetRenderTargets(1, &ppRtv_, FALSE, &ppDepthDsv_);
}
// GPU流体パーティクルシステム
void Renderer::InitGPUFluid() {
	CD3DX12_ROOT_PARAMETER computeParams[9]{};
	// ルート定数はデコイ情報を含む 12 x 4 = 48 DWORDs。
	computeParams[0].InitAsConstants(48, 0);
	computeParams[1].InitAsUnorderedAccessView(0); // u0 (粒子)
	computeParams[2].InitAsUnorderedAccessView(1); // u1 (格子ごとの個数)
	computeParams[3].InitAsUnorderedAccessView(2); // u2 (格子ごとの開始位置)
	computeParams[4].InitAsUnorderedAccessView(3); // u3 (並べ替えた粒子)
	computeParams[5].InitAsUnorderedAccessView(4); // u4 (元の番号)
	CD3DX12_DESCRIPTOR_RANGE morphRanges[2]{};
	morphRanges[0].Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 2, 0);
	morphRanges[1].Init(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 7);
	computeParams[6].InitAsDescriptorTable(2, morphRanges); // t0 AABB, t1 目標, u7 割り当て
	computeParams[7].InitAsUnorderedAccessView(5);          // 前回の位置 (解いている間は変えない)
	computeParams[8].InitAsUnorderedAccessView(6);          // ヤコビ法の出力。隣の値をその場で読み書きしない

	CD3DX12_ROOT_SIGNATURE_DESC rsDescCompute;
	rsDescCompute.Init(_countof(computeParams), computeParams, 0, nullptr, D3D12_ROOT_SIGNATURE_FLAG_NONE);

	ComPtr<ID3DBlob> sigCompute, errCompute;
	D3D12SerializeRootSignature(&rsDescCompute, D3D_ROOT_SIGNATURE_VERSION_1, &sigCompute, &errCompute);
	dev_->CreateRootSignature(
	    0, sigCompute->GetBufferPointer(), sigCompute->GetBufferSize(), IID_PPV_ARGS(&rootSigFluid_));

	auto csEmit = CompileShaderFromFile(L"Resources/Shaders/FluidSimCS.hlsl", "Emit", "cs_5_0");
	auto csExtract = CompileShaderFromFile(L"Resources/Shaders/FluidSimCS.hlsl", "ExtractLostFluid", "cs_5_0");
	auto csSyncLostGroup = CompileShaderFromFile(L"Resources/Shaders/FluidSimCS.hlsl", "SyncLostFluidGroup", "cs_5_0");
	auto csAbsorbLostGroup =
	    CompileShaderFromFile(L"Resources/Shaders/FluidSimCS.hlsl", "AbsorbLostFluidGroup", "cs_5_0");
	auto csInit = CompileShaderFromFile(L"Resources/Shaders/FluidSimCS.hlsl", "InitParticles", "cs_5_0");
	auto csClearOriginal =
	    CompileShaderFromFile(L"Resources/Shaders/FluidSimCS.hlsl", "ClearOriginalIndices", "cs_5_0");
	auto csClearCount = CompileShaderFromFile(L"Resources/Shaders/FluidSimCS.hlsl", "ClearGridCount", "cs_5_0");
	auto csCount = CompileShaderFromFile(L"Resources/Shaders/FluidSimCS.hlsl", "CountParticles", "cs_5_0");
	auto csPrefixSum = CompileShaderFromFile(L"Resources/Shaders/FluidSimCS.hlsl", "PrefixSum", "cs_5_0");
	auto csSort = CompileShaderFromFile(L"Resources/Shaders/FluidSimCS.hlsl", "SortParticles", "cs_5_0");
	auto csSortVelocity =
	    CompileShaderFromFile(L"Resources/Shaders/FluidSimCS.hlsl", "SortParticlesVelocity", "cs_5_0");
	auto csDensity = CompileShaderFromFile(L"Resources/Shaders/FluidSimCS.hlsl", "CalcDensity", "cs_5_0");
	auto csForce = CompileShaderFromFile(L"Resources/Shaders/FluidSimCS.hlsl", "CalcForce", "cs_5_0");
	auto csWriteBack = CompileShaderFromFile(L"Resources/Shaders/FluidSimCS.hlsl", "WriteBack", "cs_5_0");

	if (csEmit && csExtract && csSyncLostGroup && csAbsorbLostGroup && csInit && csClearOriginal && csClearCount &&
	    csCount && csPrefixSum && csSort && csSortVelocity && csDensity && csForce && csWriteBack) {
		D3D12_COMPUTE_PIPELINE_STATE_DESC psoDesc{};
		psoDesc.pRootSignature = rootSigFluid_.Get();

		psoDesc.CS = {csEmit->GetBufferPointer(), csEmit->GetBufferSize()};
		dev_->CreateComputePipelineState(&psoDesc, IID_PPV_ARGS(&psoFluidEmit_));

		psoDesc.CS = {csExtract->GetBufferPointer(), csExtract->GetBufferSize()};
		dev_->CreateComputePipelineState(&psoDesc, IID_PPV_ARGS(&psoFluidExtract_));

		psoDesc.CS = {csSyncLostGroup->GetBufferPointer(), csSyncLostGroup->GetBufferSize()};
		dev_->CreateComputePipelineState(&psoDesc, IID_PPV_ARGS(&psoFluidSyncLostGroup_));

		psoDesc.CS = {csAbsorbLostGroup->GetBufferPointer(), csAbsorbLostGroup->GetBufferSize()};
		dev_->CreateComputePipelineState(&psoDesc, IID_PPV_ARGS(&psoFluidAbsorbLostGroup_));

		psoDesc.CS = {csInit->GetBufferPointer(), csInit->GetBufferSize()};
		dev_->CreateComputePipelineState(&psoDesc, IID_PPV_ARGS(&psoFluidInit_));

		psoDesc.CS = {csClearOriginal->GetBufferPointer(), csClearOriginal->GetBufferSize()};
		dev_->CreateComputePipelineState(&psoDesc, IID_PPV_ARGS(&psoFluidClearOriginal_));

		psoDesc.CS = {csClearCount->GetBufferPointer(), csClearCount->GetBufferSize()};
		dev_->CreateComputePipelineState(&psoDesc, IID_PPV_ARGS(&psoFluidClearCount_));

		psoDesc.CS = {csCount->GetBufferPointer(), csCount->GetBufferSize()};
		dev_->CreateComputePipelineState(&psoDesc, IID_PPV_ARGS(&psoFluidCount_));

		psoDesc.CS = {csPrefixSum->GetBufferPointer(), csPrefixSum->GetBufferSize()};
		dev_->CreateComputePipelineState(&psoDesc, IID_PPV_ARGS(&psoFluidPrefixSum_));

		psoDesc.CS = {csSort->GetBufferPointer(), csSort->GetBufferSize()};
		dev_->CreateComputePipelineState(&psoDesc, IID_PPV_ARGS(&psoFluidSort_));
		psoDesc.CS = {csSortVelocity->GetBufferPointer(), csSortVelocity->GetBufferSize()};
		dev_->CreateComputePipelineState(&psoDesc, IID_PPV_ARGS(&psoFluidSortVelocity_));

		psoDesc.CS = {csDensity->GetBufferPointer(), csDensity->GetBufferSize()};
		dev_->CreateComputePipelineState(&psoDesc, IID_PPV_ARGS(&psoFluidDensity_));

		psoDesc.CS = {csForce->GetBufferPointer(), csForce->GetBufferSize()};
		dev_->CreateComputePipelineState(&psoDesc, IID_PPV_ARGS(&psoFluidForce_));

		psoDesc.CS = {csWriteBack->GetBufferPointer(), csWriteBack->GetBufferSize()};
		dev_->CreateComputePipelineState(&psoDesc, IID_PPV_ARGS(&psoFluidWriteBack_));
		auto makePbf = [&](const char* entry, ComPtr<ID3D12PipelineState>& target) {
			auto cs = CompileShaderFromFile(L"Resources/Shaders/FluidSimCS.hlsl", entry, "cs_5_0");
			if (!cs)
				return;
			psoDesc.CS = {cs->GetBufferPointer(), cs->GetBufferSize()};
			dev_->CreateComputePipelineState(&psoDesc, IID_PPV_ARGS(&target));
		};
		makePbf("SavePrevious", psoFluidSavePrevious_);
		makePbf("CalcDeltaP", psoFluidDelta_);
		makePbf("ApplyDeltaP", psoFluidApply_);
		makePbf("UpdateVelocity", psoFluidVelocity_);
	}

	const char* phaseEntries[3] = {"mainPhase0", "mainPhase1", "mainPhase2"};
	Microsoft::WRL::ComPtr<ID3DBlob> vsBlobs[3];
	Microsoft::WRL::ComPtr<ID3DBlob> psBlobs[3];
	Microsoft::WRL::ComPtr<ID3DBlob> psDepthBlobs[3];
	bool fluidShadersReady = true;
	for (uint32_t phase = 0; phase < 3; ++phase) {
		vsBlobs[phase] = CompileShaderFromFile(L"Resources/Shaders/GPUFluidVS.hlsl", phaseEntries[phase], "vs_5_0");
		psBlobs[phase] = CompileShaderFromFile(L"Resources/Shaders/GPUFluidPS.hlsl", phaseEntries[phase], "ps_5_0");
		psDepthBlobs[phase] =
		    CompileShaderFromFile(L"Resources/Shaders/GPUFluidDepthPS.hlsl", phaseEntries[phase], "ps_5_0");
		fluidShadersReady = fluidShadersReady && vsBlobs[phase] && psBlobs[phase] && psDepthBlobs[phase];
	}
	if (fluidShadersReady) {
		D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc{};
		psoDesc.pRootSignature = rootSig3D_.Get();
		D3D12_INPUT_ELEMENT_DESC layout[] = {
		    {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		    {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		};
		psoDesc.InputLayout = {layout, _countof(layout)};
		psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
		psoDesc.NumRenderTargets = 1;
		// 1.0 を超える加算の密度と、乗算済みアルファの色を保つ。
		psoDesc.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
		psoDesc.SampleDesc.Count = 1;
		psoDesc.SampleMask = UINT_MAX;
		psoDesc.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
		psoDesc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);

		// RenderTarget[0]: 色と密度の蓄積 (加算ブレンド)
		auto& rt0 = psoDesc.BlendState.RenderTarget[0];
		rt0.BlendEnable = TRUE;
		rt0.SrcBlend = D3D12_BLEND_ONE;
		rt0.DestBlend = D3D12_BLEND_ONE;
		rt0.BlendOp = D3D12_BLEND_OP_ADD;
		// アルファ成分を加算合成にしてメタボールの密度を蓄積する
		rt0.SrcBlendAlpha = D3D12_BLEND_ONE;
		rt0.DestBlendAlpha = D3D12_BLEND_ONE;
		rt0.BlendOpAlpha = D3D12_BLEND_OP_ADD;

		psoDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
		psoDesc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
		psoDesc.DSVFormat = DXGI_FORMAT_D32_FLOAT;

		for (uint32_t phase = 0; phase < 3; ++phase) {
			psoDesc.VS = {vsBlobs[phase]->GetBufferPointer(), vsBlobs[phase]->GetBufferSize()};
			psoDesc.PS = {psBlobs[phase]->GetBufferPointer(), psBlobs[phase]->GetBufferSize()};
			dev_->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&psoFluidRender_[phase]));

			// マテリアルごとに一番近い表面を持つ。そのためプレイヤーは合成のときに
			// 水を隠せても、水の再構成を消してしまうことはない。
			D3D12_GRAPHICS_PIPELINE_STATE_DESC depthPso = psoDesc;
			depthPso.PS = {psDepthBlobs[phase]->GetBufferPointer(), psDepthBlobs[phase]->GetBufferSize()};
			depthPso.RTVFormats[0] = DXGI_FORMAT_R32_FLOAT;
			depthPso.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
			auto& depthRt = depthPso.BlendState.RenderTarget[0];
			depthRt.BlendEnable = TRUE;
			depthRt.SrcBlend = D3D12_BLEND_ONE;
			depthRt.DestBlend = D3D12_BLEND_ONE;
			depthRt.BlendOp = D3D12_BLEND_OP_MIN;
			depthRt.SrcBlendAlpha = D3D12_BLEND_ONE;
			depthRt.DestBlendAlpha = D3D12_BLEND_ONE;
			depthRt.BlendOpAlpha = D3D12_BLEND_OP_MIN;
			dev_->CreateGraphicsPipelineState(&depthPso, IID_PPV_ARGS(&psoFluidDepthRender_[phase]));
		}
	}

	auto vsShadow = CompileShaderFromFile(L"Resources/Shaders/GPUFluidShadowVS.hlsl", "main", "vs_5_0");
	auto psShadow = CompileShaderFromFile(L"Resources/Shaders/GPUFluidShadowPS.hlsl", "main", "ps_5_0");
	if (vsShadow && psShadow) {
		D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc{};
		psoDesc.pRootSignature = rootSig3D_.Get();
		psoDesc.VS = {vsShadow->GetBufferPointer(), vsShadow->GetBufferSize()};
		psoDesc.PS = {psShadow->GetBufferPointer(), psShadow->GetBufferSize()};
		D3D12_INPUT_ELEMENT_DESC layout[] = {
		    {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		    {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		};
		psoDesc.InputLayout = {layout, _countof(layout)};
		psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
		psoDesc.NumRenderTargets = 0; // デプスのみ書き込む
		psoDesc.SampleDesc.Count = 1;
		psoDesc.SampleMask = UINT_MAX;
		psoDesc.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
		psoDesc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
		psoDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
		psoDesc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
		dev_->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&psoGPUFluidShadow_));
	}

	auto vsDebug = CompileShaderFromFile(L"Resources/Shaders/GPUFluidDebugVS.hlsl", "main", "vs_5_0");
	auto psDebug = CompileShaderFromFile(L"Resources/Shaders/GPUFluidDebugPS.hlsl", "main", "ps_5_0");
	if (vsDebug && psDebug) {
		D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc{};
		psoDesc.pRootSignature = rootSig3D_.Get();
		psoDesc.VS = {vsDebug->GetBufferPointer(), vsDebug->GetBufferSize()};
		psoDesc.PS = {psDebug->GetBufferPointer(), psDebug->GetBufferSize()};
		psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE;
		psoDesc.NumRenderTargets = 1;
		psoDesc.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
		psoDesc.SampleDesc.Count = 1;
		psoDesc.SampleMask = UINT_MAX;
		psoDesc.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
		psoDesc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
		auto& rt = psoDesc.BlendState.RenderTarget[0];
		rt.BlendEnable = TRUE;
		rt.SrcBlend = D3D12_BLEND_SRC_ALPHA;
		rt.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
		rt.BlendOp = D3D12_BLEND_OP_ADD;
		rt.SrcBlendAlpha = D3D12_BLEND_ONE;
		rt.DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
		rt.BlendOpAlpha = D3D12_BLEND_OP_ADD;
		psoDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
		psoDesc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
		dev_->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&psoFluidDebug_));
	}

	uint32_t bufferSize = gpuFluidMaxParticles_ * sizeof(GPUFluidParticle);
	auto heapProps = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_DEFAULT);

	auto resDesc = CD3DX12_RESOURCE_DESC::Buffer(bufferSize, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
	dev_->CreateCommittedResource(
	    &heapProps, D3D12_HEAP_FLAG_NONE, &resDesc, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, nullptr,
	    IID_PPV_ARGS(&gpuFluidBuffer_));

	// 格子ごとの個数のバッファ (65536 セル)
	auto countDesc =
	    CD3DX12_RESOURCE_DESC::Buffer(65536 * sizeof(uint32_t), D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
	dev_->CreateCommittedResource(
	    &heapProps, D3D12_HEAP_FLAG_NONE, &countDesc, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, nullptr,
	    IID_PPV_ARGS(&gpuFluidGridCountBuffer_));

	// 格子ごとの開始位置のバッファ (65536 セル)
	auto offsetDesc =
	    CD3DX12_RESOURCE_DESC::Buffer(65536 * sizeof(uint32_t), D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
	dev_->CreateCommittedResource(
	    &heapProps, D3D12_HEAP_FLAG_NONE, &offsetDesc, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, nullptr,
	    IID_PPV_ARGS(&gpuFluidGridOffsetBuffer_));

	// 並べ替えた粒子のバッファ
	auto sortedDesc = CD3DX12_RESOURCE_DESC::Buffer(
	    gpuFluidMaxParticles_ * sizeof(GPUFluidParticle), D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
	dev_->CreateCommittedResource(
	    &heapProps, D3D12_HEAP_FLAG_NONE, &sortedDesc, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, nullptr,
	    IID_PPV_ARGS(&gpuFluidSortedParticlesBuffer_));

	// 元の番号のバッファ
	auto origDesc = CD3DX12_RESOURCE_DESC::Buffer(
	    gpuFluidMaxParticles_ * sizeof(uint32_t), D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
	dev_->CreateCommittedResource(
	    &heapProps, D3D12_HEAP_FLAG_NONE, &origDesc, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, nullptr,
	    IID_PPV_ARGS(&gpuFluidOriginalIndicesBuffer_));
	auto previousDesc = CD3DX12_RESOURCE_DESC::Buffer(
	    gpuFluidMaxParticles_ * sizeof(Vector4), D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
	dev_->CreateCommittedResource(
	    &heapProps, D3D12_HEAP_FLAG_NONE, &previousDesc, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, nullptr,
	    IID_PPV_ARGS(&gpuFluidPreviousBuffer_));
	dev_->CreateCommittedResource(
	    &heapProps, D3D12_HEAP_FLAG_NONE, &sortedDesc, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, nullptr,
	    IID_PPV_ARGS(&gpuFluidScratchBuffer_));

	// AABB用バッファ
	auto hpAABB = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_UPLOAD);
	auto aabbDesc = CD3DX12_RESOURCE_DESC::Buffer(sizeof(FluidAABB) * (kFluidBoxCapacity + kFluidSphereCapacity));
	dev_->CreateCommittedResource(
	    &hpAABB, D3D12_HEAP_FLAG_NONE, &aabbDesc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
	    IID_PPV_ARGS(&gpuFluidAABBBuffer_));

	InitFluidMorph();
	isGPUFluidReady_ = psoFluidSavePrevious_ && psoFluidDelta_ && psoFluidApply_ && psoFluidVelocity_ &&
	                   psoFluidSortVelocity_ && gpuFluidPreviousBuffer_ && gpuFluidScratchBuffer_;
}

void Renderer::SetGPUFluidCore(
    const Vector3& pos, float attraction, const Vector3& scale, const Vector3& forward, float mode, float flowSpeed) {
	const float frameDt = TimeManager::GetInstance().GetDeltaTime();
	gpuFluidCoreVelocity_ = {0, 0, 0};
	if (gpuFluidCoreAttraction_ > 0.0f && frameDt > 1e-5f) {
		Vector3 delta = pos - gpuFluidCorePos_;
		const float distanceSquared = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
		// 瞬間移動を打ち出しの勢いにしてはいけない。
		// 流体ソルバーはシミュレーションの時間を 1 フレーム 1/30 秒までに抑える。
		// 操作の速度も同じ時間幅で表し、遅いフレームで中心が粒子の
		// ついて来られる距離より遠くへ動かないようにする。
		if (distanceSquared < 4.0f || mode >= 2.0f) {
			const float simulatedDt = (std::min)(frameDt, 1.0f / 30.0f);
			gpuFluidCoreVelocity_ = delta * (1.0f / simulatedDt);
		}
	}
	gpuFluidCorePos_ = pos;
	gpuFluidCoreAttraction_ = attraction;
	gpuFluidCoreScale_ = scale;
	gpuFluidCoreForward_ = forward;
	gpuFluidCoreMode_ = mode;
	gpuFluidCoreFlowSpeed_ = flowSpeed;
}

// デコイ用コア情報の設定
void Renderer::SetGPUFluidDecoy(const Vector3& pos, float attraction, const Vector3& scale, const Vector3& forward) {
	gpuFluidDecoyPos_ = pos;
	gpuFluidDecoyAttraction_ = attraction;
	gpuFluidDecoyScale_ = scale;
	gpuFluidDecoyForward_ = forward;
}

void Renderer::ResetGPUFluid() {
	fluidTendrils_.clear();
	fluidMorphApplied_ = ~uint64_t(0);
	fluidMorphRetargetMask_ = kFluidMorphAllBodies;
	fluidMorphTargets_.clear();
	fluidMorphSeedPending_ = false;
	guidedTrailParticles_.clear();
	previousTrailParticleCount_ = 0;
	fluidBodySnapshot_ = {};
	for (auto& pending : fluidBodyPending_)
		pending = false;
	chronoFluidOpacity_ = 1;
	chronoFluidFlash_ = 0;
	chronoFluidPaused_ = false;
	fluidInterior_ = 0;
	gpuFluidTetherActive_ = false;
	gpuFluidTetherBlend_ = 0;
	volumeHistoryValid_ = false;
	gpuFluidEmitCursorPlayer_ = 0;
	gpuFluidEmitCursorSplash_ = kPlayerFluidParticles;
	gpuFluidEmitCursorPool_ = kPoolFluidStart;
	hydrantAttackCursor_ = kPlayerFluidParticles;
	hydrantGuardCursor_ = kPlayerFluidParticles + kHydrantAttackParticles;
	gpuFluidExtractCursor_ = 0;
	gpuFluidActiveParticleCount_ = 0;
	gpuFluidPhaseMask_ = 0;
	isGPUFluidInitialized_ = false;
	gpuFluidAABBs_.clear();
	gpuFluidSplashSpheres_.clear();

	gpuFluidCorePos_ = {0.0f, -1000.0f, 0.0f};
	gpuFluidCoreAttraction_ = 0.0f;
	gpuFluidCoreScale_ = {1.0f, 1.0f, 1.0f};
	gpuFluidCoreForward_ = {0.0f, 0.0f, 1.0f};
	gpuFluidCoreMode_ = 0.0f;
	gpuFluidCoreFlowSpeed_ = 0.0f;

	gpuFluidDecoyPos_ = {0.0f, -1000.0f, 0.0f};
	gpuFluidDecoyAttraction_ = 0.0f;
	gpuFluidDecoyScale_ = {1.0f, 1.0f, 1.0f};
	gpuFluidDecoyForward_ = {0.0f, 0.0f, 1.0f};
}

} // namespace Engine
