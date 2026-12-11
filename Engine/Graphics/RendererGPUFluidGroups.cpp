// RendererGPUFluidGroups.cpp
// プレイヤーから離れた流体の扱いと GPU 流体の描画。
#include "RendererShared.h"

using Microsoft::WRL::ComPtr;
using namespace DirectX;

namespace Engine {

uint32_t Renderer::ExtractGPUFluidFromPlayer(const Vector3& pos, const Vector3& velocityDir, int count) {
	if (!isGPUFluidReady_ || !psoFluidExtract_ || !gpuFluidBuffer_)
		return 0;
	if (count <= 0)
		return 0;
	if (!isGPUFluidInitialized_ && psoFluidInit_) {
		list_->SetComputeRootSignature(rootSigFluid_.Get());
		// GPU 流体の初期化の Compute Shader に渡す定数
		struct InitCB {
			float dt;
			uint32_t emitCursor;
			uint32_t emitCount;
			uint32_t maxParticles;
			Vector3 emitPos;
			float emitType;
			Vector3 emitDir;
			uint32_t emitStartIndex;
			Vector4 emitColor;
			Vector3 corePos;
			float coreAttraction;
			uint32_t emitEndIndex;
			Vector3 pad3;
			Vector3 coreScale;
			float pad4;
			Vector3 coreForward;
			float pad5;
			uint32_t aabbCount;
			Vector3 pad6;
			Vector3 decoyPos;
			float decoyAttraction;
			Vector3 decoyScale;
			float pad7;
			Vector3 decoyForward;
			float pad8;
		} initCb{};
		initCb.maxParticles = gpuFluidMaxParticles_;
		list_->SetComputeRoot32BitConstants(0, 48, &initCb, 0);
		list_->SetComputeRootUnorderedAccessView(1, gpuFluidBuffer_->GetGPUVirtualAddress());
		list_->SetComputeRootUnorderedAccessView(2, gpuFluidGridCountBuffer_->GetGPUVirtualAddress());
		list_->SetComputeRootUnorderedAccessView(3, gpuFluidGridOffsetBuffer_->GetGPUVirtualAddress());
		list_->SetComputeRootUnorderedAccessView(4, gpuFluidSortedParticlesBuffer_->GetGPUVirtualAddress());
		list_->SetComputeRootUnorderedAccessView(5, gpuFluidOriginalIndicesBuffer_->GetGPUVirtualAddress());
		if (gpuFluidAABBBuffer_)
			BindFluidMorphResources(gpuFluidAABBBuffer_.Get());
		list_->SetPipelineState(psoFluidInit_.Get());
		list_->Dispatch((gpuFluidMaxParticles_ + 63) / 64, 1, 1);
		auto initBarrier = CD3DX12_RESOURCE_BARRIER::UAV(gpuFluidBuffer_.Get());
		list_->ResourceBarrier(1, &initBarrier);
		isGPUFluidInitialized_ = true;
	}

	const uint32_t startIndex = 0;
	const uint32_t endIndex = kPlayerFluidParticles;
	const uint32_t rangeSize = endIndex - startIndex;
	const uint32_t extractCount = (std::min)(static_cast<uint32_t>(count), rangeSize);
	if (gpuFluidExtractCursor_ + extractCount > endIndex) {
		gpuFluidExtractCursor_ = startIndex;
	}
	const uint32_t firstGroupId = gpuFluidExtractCursor_ / 10;

	// GPU 流体の更新の Compute Shader に渡す定数 (時間・放出位置など)
	struct CB {
		float dt;
		uint32_t emitCursor;
		uint32_t emitCount;
		uint32_t maxParticles;
		Vector3 emitPos;
		float emitType;
		Vector3 emitDir;
		uint32_t emitStartIndex;
		Vector4 emitColor;
		Vector3 corePos;
		float coreAttraction;
		uint32_t emitEndIndex;
		Vector3 pad3;
		Vector3 coreScale;
		float pad4;
		Vector3 coreForward;
		float pad5;
		uint32_t aabbCount;
		Vector3 pad6;
		Vector3 decoyPos;
		float decoyAttraction;
		Vector3 decoyScale;
		float pad7;
		Vector3 decoyForward;
		float pad8;
	} cb{};

	cb.dt = 0.0f;
	cb.emitCursor = gpuFluidExtractCursor_;
	cb.emitCount = extractCount;
	cb.maxParticles = gpuFluidMaxParticles_;
	cb.emitPos = pos;
	cb.emitType = 3.0f;
	cb.emitDir = velocityDir;
	cb.emitStartIndex = startIndex;
	cb.emitColor = {0.35f, 0.95f, 0.20f, 1.0f};
	cb.corePos = gpuFluidCorePos_;
	cb.coreAttraction = gpuFluidCoreAttraction_;
	cb.emitEndIndex = endIndex;
	cb.pad3 = {0, 0, 0};
	cb.coreScale = gpuFluidCoreScale_;
	cb.pad4 = gpuFluidCoreFlowSpeed_;
	cb.coreForward = gpuFluidCoreForward_;
	cb.pad5 = gpuFluidCoreMode_;
	cb.aabbCount = 0;
	cb.pad6 = {0, 0, 0};
	cb.decoyPos = gpuFluidDecoyPos_;
	cb.decoyAttraction = gpuFluidDecoyAttraction_;
	cb.decoyScale = gpuFluidDecoyScale_;
	cb.pad7 = 0.0f;
	cb.decoyForward = gpuFluidDecoyForward_;
	cb.pad8 = 0.0f;

	list_->SetPipelineState(psoFluidExtract_.Get());
	list_->SetComputeRootSignature(rootSigFluid_.Get());
	list_->SetComputeRoot32BitConstants(0, 48, &cb, 0);
	list_->SetComputeRootUnorderedAccessView(1, gpuFluidBuffer_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(2, gpuFluidGridCountBuffer_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(3, gpuFluidGridOffsetBuffer_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(4, gpuFluidSortedParticlesBuffer_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(5, gpuFluidOriginalIndicesBuffer_->GetGPUVirtualAddress());
	if (gpuFluidAABBBuffer_)
		BindFluidMorphResources(gpuFluidAABBBuffer_.Get());

	list_->Dispatch((extractCount + 63) / 64, 1, 1);

	auto barrier = CD3DX12_RESOURCE_BARRIER::UAV(gpuFluidBuffer_.Get());
	list_->ResourceBarrier(1, &barrier);

	gpuFluidExtractCursor_ = startIndex + ((gpuFluidExtractCursor_ - startIndex + extractCount) % rangeSize);
	gpuFluidActiveParticleCount_ = (std::max)(gpuFluidActiveParticleCount_, endIndex);
	gpuFluidPhaseMask_ |= 1u; // 取り出したプレイヤーの粒子は相 (phase) 0 のまま。
	return firstGroupId;
}

void Renderer::SyncLostGPUFluidGroup(uint32_t groupId, const Vector3& pos) {
	if (!isGPUFluidReady_ || !psoFluidSyncLostGroup_ || !gpuFluidBuffer_)
		return;

	// GPU 流体の更新の Compute Shader に渡す定数 (時間・放出位置など)
	struct CB {
		float dt;
		uint32_t emitCursor;
		uint32_t emitCount;
		uint32_t maxParticles;
		Vector3 emitPos;
		float emitType;
		Vector3 emitDir;
		uint32_t emitStartIndex;
		Vector4 emitColor;
		Vector3 corePos;
		float coreAttraction;
		uint32_t emitEndIndex;
		Vector3 pad3;
		Vector3 coreScale;
		float pad4;
		Vector3 coreForward;
		float pad5;
		uint32_t aabbCount;
		Vector3 pad6;
		Vector3 decoyPos;
		float decoyAttraction;
		Vector3 decoyScale;
		float pad7;
		Vector3 decoyForward;
		float pad8;
	} cb{};

	cb.maxParticles = gpuFluidMaxParticles_;
	cb.emitPos = pos;
	cb.corePos = gpuFluidCorePos_;
	cb.coreAttraction = gpuFluidCoreAttraction_;
	cb.emitEndIndex = kPlayerFluidParticles;
	cb.pad3 = {static_cast<float>(groupId), 0.0f, 0.0f};
	cb.coreScale = gpuFluidCoreScale_;
	cb.coreForward = gpuFluidCoreForward_;
	cb.decoyPos = gpuFluidDecoyPos_;
	cb.decoyScale = gpuFluidDecoyScale_;
	cb.decoyForward = gpuFluidDecoyForward_;

	list_->SetPipelineState(psoFluidSyncLostGroup_.Get());
	list_->SetComputeRootSignature(rootSigFluid_.Get());
	list_->SetComputeRoot32BitConstants(0, 48, &cb, 0);
	list_->SetComputeRootUnorderedAccessView(1, gpuFluidBuffer_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(2, gpuFluidGridCountBuffer_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(3, gpuFluidGridOffsetBuffer_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(4, gpuFluidSortedParticlesBuffer_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(5, gpuFluidOriginalIndicesBuffer_->GetGPUVirtualAddress());
	if (gpuFluidAABBBuffer_)
		BindFluidMorphResources(gpuFluidAABBBuffer_.Get());
	list_->Dispatch(1, 1, 1);

	auto barrier = CD3DX12_RESOURCE_BARRIER::UAV(gpuFluidBuffer_.Get());
	list_->ResourceBarrier(1, &barrier);
}

void Renderer::AbsorbLostGPUFluidGroup(uint32_t groupId) {
	if (!isGPUFluidReady_ || !psoFluidAbsorbLostGroup_ || !gpuFluidBuffer_)
		return;

	// GPU 流体の更新の Compute Shader に渡す定数 (時間・放出位置など)
	struct CB {
		float dt;
		uint32_t emitCursor;
		uint32_t emitCount;
		uint32_t maxParticles;
		Vector3 emitPos;
		float emitType;
		Vector3 emitDir;
		uint32_t emitStartIndex;
		Vector4 emitColor;
		Vector3 corePos;
		float coreAttraction;
		uint32_t emitEndIndex;
		Vector3 pad3;
		Vector3 coreScale;
		float pad4;
		Vector3 coreForward;
		float pad5;
		uint32_t aabbCount;
		Vector3 pad6;
		Vector3 decoyPos;
		float decoyAttraction;
		Vector3 decoyScale;
		float pad7;
		Vector3 decoyForward;
		float pad8;
	} cb{};

	cb.maxParticles = gpuFluidMaxParticles_;
	cb.corePos = gpuFluidCorePos_;
	cb.coreAttraction = gpuFluidCoreAttraction_;
	cb.emitEndIndex = kPlayerFluidParticles;
	cb.pad3 = {static_cast<float>(groupId), 0.0f, 0.0f};
	cb.coreScale = gpuFluidCoreScale_;
	cb.coreForward = gpuFluidCoreForward_;
	cb.decoyPos = gpuFluidDecoyPos_;
	cb.decoyScale = gpuFluidDecoyScale_;
	cb.decoyForward = gpuFluidDecoyForward_;

	list_->SetPipelineState(psoFluidAbsorbLostGroup_.Get());
	list_->SetComputeRootSignature(rootSigFluid_.Get());
	list_->SetComputeRoot32BitConstants(0, 48, &cb, 0);
	list_->SetComputeRootUnorderedAccessView(1, gpuFluidBuffer_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(2, gpuFluidGridCountBuffer_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(3, gpuFluidGridOffsetBuffer_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(4, gpuFluidSortedParticlesBuffer_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(5, gpuFluidOriginalIndicesBuffer_->GetGPUVirtualAddress());
	if (gpuFluidAABBBuffer_)
		BindFluidMorphResources(gpuFluidAABBBuffer_.Get());
	list_->Dispatch(1, 1, 1);

	auto barrier = CD3DX12_RESOURCE_BARRIER::UAV(gpuFluidBuffer_.Get());
	list_->ResourceBarrier(1, &barrier);
}

void Renderer::DrawGPUFluid(TextureHandle texture) {
	if (!isGPUFluidReady_ || !psoFluidDepthRender_[0] || !psoFluidRender_[0] || !gpuFluidBuffer_)
		return;
	uint32_t drawCount = (std::min)(gpuFluidActiveParticleCount_, gpuFluidMaxParticles_);
	if (drawCount == 0)
		return;

	list_->SetGraphicsRootSignature(rootSig3D_.Get());
	list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);

	// 未バインドによるDevice Removed防止 (CBV)
	list_->SetGraphicsRootConstantBufferView(1, cbLightAddr_);
	list_->SetGraphicsRootConstantBufferView(2, cbLightAddr_);
	list_->SetGraphicsRootConstantBufferView(4, cbLightAddr_);

	list_->SetGraphicsRootDescriptorTable(3, GetTextureSrvGpu(texture));

	auto b1 = CD3DX12_RESOURCE_BARRIER::Transition(
	    gpuFluidBuffer_.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
	list_->ResourceBarrier(1, &b1);
	list_->SetGraphicsRootShaderResourceView(6, gpuFluidBuffer_->GetGPUVirtualAddress());

	// 未バインドによるDevice Removed防止 (EnvMap)
	if (envMapSrvGpu_.ptr != 0)
		list_->SetGraphicsRootDescriptorTable(7, envMapSrvGpu_);
	else
		list_->SetGraphicsRootDescriptorTable(7, textures_[0].srvGpu);

	list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	for (uint32_t phase = 0; phase < 3; ++phase) {
		// パス 1: このマテリアルについて、一番近い表面を独立に求める。
		if ((gpuFluidPhaseMask_ & (1u << phase)) == 0)
			continue;
		list_->OMSetRenderTargets(1, &liquidDepthRtv_[phase], FALSE, &ppDepthDsv_);
		list_->SetPipelineState(psoFluidDepthRender_[phase].Get());
		list_->SetGraphicsRootDescriptorTable(5, textures_[0].srvGpu);
		list_->DrawInstanced(6, drawCount, 0, 0);

		if (liquidDepthState_[phase] != D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE) {
			auto depthBarrier = CD3DX12_RESOURCE_BARRIER::Transition(
			    liquidDepthRT_[phase].Get(), liquidDepthState_[phase], D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
			list_->ResourceBarrier(1, &depthBarrier);
			liquidDepthState_[phase] = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
		}

		// パス 2: 選んだ相についてだけ、その相自身の手前の表面のまわりで
		// 色と厚みを積み上げる。
		list_->OMSetRenderTargets(1, &liquidRtv_[phase], FALSE, &ppDepthDsv_);
		list_->SetPipelineState(psoFluidRender_[phase].Get());
		list_->SetGraphicsRootDescriptorTable(5, liquidDepthSrv_[phase]);
		list_->DrawInstanced(6, drawCount, 0, 0);
	}

	auto b2 = CD3DX12_RESOURCE_BARRIER::Transition(
	    gpuFluidBuffer_.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	list_->ResourceBarrier(1, &b2);
}

void Renderer::DrawGPUFluidDebug() {
	if (!isGPUFluidReady_ || !psoFluidDebug_ || !gpuFluidBuffer_)
		return;

	list_->SetPipelineState(psoFluidDebug_.Get());
	list_->SetGraphicsRootSignature(rootSig3D_.Get());
	list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);

	// 未バインドによるDevice Removed防止 (CBV)
	list_->SetGraphicsRootConstantBufferView(1, cbLightAddr_);
	list_->SetGraphicsRootConstantBufferView(2, cbLightAddr_);
	list_->SetGraphicsRootConstantBufferView(4, cbLightAddr_);

	// 未バインドによるDevice Removed防止 (Texture, ShadowMap, EnvMap)
	list_->SetGraphicsRootDescriptorTable(3, textures_[0].srvGpu);
	if (shadowSrv_.ptr != 0)
		list_->SetGraphicsRootDescriptorTable(5, shadowSrv_);
	else
		list_->SetGraphicsRootDescriptorTable(5, textures_[0].srvGpu);
	if (envMapSrvGpu_.ptr != 0)
		list_->SetGraphicsRootDescriptorTable(7, envMapSrvGpu_);
	else
		list_->SetGraphicsRootDescriptorTable(7, textures_[0].srvGpu);

	auto b1 = CD3DX12_RESOURCE_BARRIER::Transition(
	    gpuFluidBuffer_.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
	list_->ResourceBarrier(1, &b1);

	list_->SetGraphicsRootShaderResourceView(6, gpuFluidBuffer_->GetGPUVirtualAddress());
	list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_LINELIST);
	list_->DrawInstanced(6, gpuFluidMaxParticles_, 0, 0); // 矢印は6頂点（3ライン）

	auto b2 = CD3DX12_RESOURCE_BARRIER::Transition(
	    gpuFluidBuffer_.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	list_->ResourceBarrier(1, &b2);
}
void Renderer::DrawGPUFluidShadow() {
	if (!isGPUFluidReady_ || !psoGPUFluidShadow_ || !gpuFluidBuffer_ || gpuFluidActiveParticleCount_ == 0)
		return;
	// シミュレーションは粒子を UAV の状態で残す。影の VS も色のパスと同じく
	// SRV として読むので、自分用の状態遷移が要る。
	auto toRead = CD3DX12_RESOURCE_BARRIER::Transition(
	    gpuFluidBuffer_.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
	list_->ResourceBarrier(1, &toRead);

	list_->SetPipelineState(psoGPUFluidShadow_.Get());
	list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	list_->SetGraphicsRootShaderResourceView(6, gpuFluidBuffer_->GetGPUVirtualAddress());

	const uint32_t simulationCount =
	    (std::min)((std::min)(gpuFluidActiveParticleCount_, gpuFluidMaxParticles_), 12000u);
	list_->DrawInstanced(6, simulationCount, 0, 0);
	auto toWrite = CD3DX12_RESOURCE_BARRIER::Transition(
	    gpuFluidBuffer_.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	list_->ResourceBarrier(1, &toWrite);
}

} // namespace Engine
