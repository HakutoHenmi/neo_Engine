// RendererGPUFluidUpdate.cpp
// GPU 流体の毎フレームの更新と粒子の出し方。
#include "RendererShared.h"

using Microsoft::WRL::ComPtr;
using namespace DirectX;

namespace Engine {

void Renderer::UpdateGPUFluid(float dt) {
	if (!chronoFluidPaused_ && std::isfinite(dt))
		fluidDecorationTime_ += (std::clamp)(dt, 0.f, .1f);
	// CPU の圧力波が消えないインクの背骨を導く。プレイヤーと同じ GPU の
	// 粒子プール・密度の再構成・光学的な材質を使う。
	if (isGPUFluidInitialized_ && gpuFluidBuffer_) {
		uint32_t count = uint32_t((std::min)(guidedTrailParticles_.size(), size_t(kTrailFluidCapacity)));
		uint32_t copyCount = (std::max)(count, previousTrailParticleCount_);
		if (copyCount) {
			auto& ring = upload_[window_->FrameIndex()];
			uint32_t bytes = copyCount * sizeof(GPUFluidParticle), offset = ring.Allocate(bytes, 256);
			if (offset != UINT32_MAX) {
				auto* particles = reinterpret_cast<GPUFluidParticle*>(ring.mapped + offset);
				for (uint32_t i = 0; i < copyCount; ++i) {
					if (i < count)
						particles[i] = guidedTrailParticles_[i];
					else {
						particles[i] = {};
						particles[i].position.y = -1000;
					}
				}
				auto toCopy = CD3DX12_RESOURCE_BARRIER::Transition(
				    gpuFluidBuffer_.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_DEST);
				list_->ResourceBarrier(1, &toCopy);
				list_->CopyBufferRegion(
				    gpuFluidBuffer_.Get(), UINT64(kTrailFluidStart) * sizeof(GPUFluidParticle), ring.buffer.Get(),
				    offset, bytes);
				auto toSolve = CD3DX12_RESOURCE_BARRIER::Transition(
				    gpuFluidBuffer_.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
				list_->ResourceBarrier(1, &toSolve);
				gpuFluidActiveParticleCount_ = (std::max)(gpuFluidActiveParticleCount_, kTrailFluidStart + copyCount);
				gpuFluidPhaseMask_ |= 1;
				previousTrailParticleCount_ = count;
			}
		}
	}
	if (gpuFluidCoreMode_ >= 2.0f && chronoFluidPaused_) {
		fluidSimulatedDt_ = 0;
		if (fluidProfilerEnabled_)
			fluidProfilerFrames_[window_->FrameIndex()].particleSlots = gpuFluidActiveParticleCount_;
		return;
	}
	if (!isGPUFluidReady_ || !psoFluidDensity_ || !psoFluidForce_ || !gpuFluidBuffer_)
		return;

	// フェンスで守ったフレームのアップロード用リングを使う。ずっと共有する 1 つの
	// アップロードバッファだと、前のフレームが解いている途中で中身が変わりうる。
	auto& fluidUpload = upload_[window_->FrameIndex()];
	// (坂の町の放水の地面の高さの表は、箱と球の後ろに見出し 1 つと、高さを 8 個ずつ詰めて置く)
	const size_t terrainEntries = HydrantTerrainActive() ? 1 + (hydrantTerrain_.size() + 7) / 8 : 0;
	const uint32_t aabbOffset = fluidUpload.Allocate(
	    uint32_t(sizeof(FluidAABB) * (kFluidBoxCapacity + kFluidSphereCapacity + terrainEntries)), 256);
	if (aabbOffset == UINT32_MAX)
		return;
	size_t aabbCopyCount = (std::min)(gpuFluidAABBs_.size(), kFluidBoxCapacity);
	if (aabbCopyCount)
		memcpy(fluidUpload.mapped + aabbOffset, gpuFluidAABBs_.data(), sizeof(FluidAABB) * aabbCopyCount);
	// 球は箱の後ろに続き、pad0 = 1 の印を付けて範囲として保存する。
	for (size_t i = 0; i < (std::min)(gpuFluidSplashSpheres_.size(), kFluidSphereCapacity); ++i, ++aabbCopyCount) {
		const auto& sphere = gpuFluidSplashSpheres_[i];
		FluidAABB entry{
		    {sphere.x - sphere.w, sphere.y - sphere.w, sphere.z - sphere.w},
		    1.0f,
		    {sphere.x + sphere.w, sphere.y + sphere.w, sphere.z + sphere.w},
		    0.0f};
		memcpy(fluidUpload.mapped + aabbOffset + sizeof(FluidAABB) * aabbCopyCount, &entry, sizeof(entry));
	}
	if (terrainEntries) {
		FluidAABB head{
		    {hydrantTerrainX_, hydrantTerrainZ_, hydrantTerrainCell_}, float(hydrantTerrainSize_), {0, 0, 0}, 0};
		uint8_t* at = fluidUpload.mapped + aabbOffset + sizeof(FluidAABB) * aabbCopyCount;
		memcpy(at, &head, sizeof(head));
		std::memset(at + sizeof(FluidAABB), 0, sizeof(FluidAABB) * (terrainEntries - 1));
		memcpy(at + sizeof(FluidAABB), hydrantTerrain_.data(), hydrantTerrain_.size() * sizeof(float));
	}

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

		// デコイ用
		Vector3 decoyPos;
		float decoyAttraction;
		Vector3 decoyScale;
		float pad7;
		Vector3 decoyForward;
		float pad8;
	} cb;
	const uint32_t simulationCount = (std::min)(gpuFluidActiveParticleCount_, gpuFluidMaxParticles_);
	if (simulationCount == 0 && isGPUFluidInitialized_)
		return;

	// 通常の流体は 1/30 秒を上限とする。変形はコントローラーの経過時間を使い、
	// 体の移動とシミュレーションの時間をそろえる。PBF は各サブステップで 3 回反復する。
	const bool controllerClock = fluidMorphTargets_.size() == kPlayerFluidParticles && fluidMorphDt_ >= 0;
	if (controllerClock)
		dt = fluidMorphDt_;
	fluidSimulatedDt_ = (std::isfinite(dt) ? (std::clamp)(dt, 0.0f, controllerClock ? .05f : 1.0f / 30.0f) : 0.0f);
	// 通常の流体は 120 Hz、変形は 1 段 12 ms を上限に分割する。
	// 変形は毎秒 30 単位でも 1 段の移動が 0.36 単位となり、0.4 単位の近傍半径に収まる。
	// 20〜24 ms のフレームを 2 段に収め、サブステップ数による負荷の急増を抑える。
	const float stepRate = controllerClock ? 1.f / .012f : 120.f;
	const uint32_t substeps = (std::max)(1u, static_cast<uint32_t>(std::ceil(fluidSimulatedDt_ * stepRate - 0.0001f)));
	if (fluidProfilerEnabled_) {
		auto& profile = fluidProfilerFrames_[window_->FrameIndex()];
		profile.particleSlots = simulationCount;
		profile.substeps = substeps;
		profile.simulatedDtMs = fluidSimulatedDt_ * 1000.0f;
	}
	cb.dt = fluidSimulatedDt_ / substeps;
	cb.emitCursor = 0;
	cb.emitCount = 0;
	cb.maxParticles = simulationCount > 0 ? simulationCount : gpuFluidMaxParticles_;
	cb.emitPos = {0, 0, 0};
	cb.emitType = 0.0f;
	cb.emitDir = {0, 0, 0};
	cb.emitStartIndex = 0;
	cb.emitColor = {0, 0, 0, 0};
	cb.corePos = gpuFluidCorePos_;
	cb.coreAttraction = gpuFluidCoreAttraction_;
	cb.emitEndIndex = gpuFluidMaxParticles_;
	cb.pad3 = gpuFluidCoreVelocity_;
	cb.coreScale = gpuFluidCoreScale_;
	cb.pad4 = gpuFluidCoreFlowSpeed_;
	cb.coreForward = gpuFluidCoreForward_;
	cb.pad5 = gpuFluidCoreMode_;
	cb.aabbCount = (uint32_t)aabbCopyCount;
	cb.pad6 = {0, 0, 0};
	if (gpuFluidCoreMode_ >= 2.0f) {
		cb.pad6 = {
		    1.0f,
		    (std::clamp)(
		        gpuFluidCoreFlowSpeed_ * (kPlayerFluidParticles / 100.0f), 0.0f,
		        static_cast<float>(kPlayerFluidParticles)),
		    static_cast<float>(kPlayerFluidParticles)};
		// 手はすでに連続して進んでいる。見えている当たりの位置まで届かなければならない。
		gpuFluidTetherBlend_ =
		    gpuFluidTetherActive_ ? 1.0f : gpuFluidTetherBlend_ * std::exp(-24.0f * fluidSimulatedDt_);
		if (gpuFluidTetherBlend_ < 0.001f)
			gpuFluidTetherBlend_ = 0;
		// 放出用の欄はソルバーの実行では使わない。共有する 48 DWORD の並びは保つ。
		cb.emitPos = gpuFluidTetherTip_;
		cb.emitType = gpuFluidTetherBlend_;
	}
	fluidMorphFrame_ = nullptr;
	const bool morphActive = fluidMorphTargets_.size() == kPlayerFluidParticles;
	fluidSamplingScale_ = 1;
	if (morphActive) {
		uint32_t scaleOwners = 0;
		for (const auto& target : fluidMorphTargets_) {
			uint32_t bit = 1u << uint32_t(target.forward.y);
			if (scaleOwners & bit)
				continue;
			scaleOwners |= bit;
			fluidSamplingScale_ = (std::max)(fluidSamplingScale_, std::cbrt(275.f / (std::max)(target.density, 1e-6f)));
		}
		fluidMorphOffset_ = fluidUpload.Allocate(kPlayerFluidParticles * sizeof(FluidMorphTarget), 256);
		if (fluidMorphOffset_ == UINT32_MAX)
			return;
		memcpy(
		    fluidUpload.mapped + fluidMorphOffset_, fluidMorphTargets_.data(),
		    kPlayerFluidParticles * sizeof(FluidMorphTarget));
		fluidMorphFrame_ = fluidUpload.buffer.Get();
		cb.pad6 = {fluidMorphSeedPending_ ? 1.f : 0.f, float(kPlayerFluidParticles), float(kPlayerFluidParticles)};
	}
	cb.decoyPos = gpuFluidDecoyPos_;
	cb.decoyAttraction = gpuFluidDecoyAttraction_;
	cb.decoyScale = gpuFluidDecoyScale_;
	cb.pad7 = worldFrozen_ ? 1.f : 0.0f;
	// 変形の計算は 8192 個のバケットに詰めた近傍テーブルを使う (FluidSimCS の GetGridHash)。
	// ボリュームの BuildShapes も同じテーブルを探すので、大きさも渡す。
	fluidHashBuckets_ = morphActive ? 8192u : 65536u;
	cb.decoyForward = gpuFluidDecoyForward_;
	cb.pad8 = morphActive ? 1.f : 0.f;
	if (gpuFluidCoreMode_ >= 4) {
		cb.emitDir = slimeGround_;
		cb.emitStartIndex = slimeGrounded_ ? 1U : 0U;
	}

	list_->SetComputeRootSignature(rootSigFluid_.Get());
	// 定数バッファの 48 DWORDs をルート定数へ渡す。
	list_->SetComputeRoot32BitConstants(0, 48, &cb, 0);
	list_->SetComputeRootUnorderedAccessView(1, gpuFluidBuffer_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(2, gpuFluidGridCountBuffer_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(3, gpuFluidGridOffsetBuffer_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(4, gpuFluidSortedParticlesBuffer_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(5, gpuFluidOriginalIndicesBuffer_->GetGPUVirtualAddress());
	BindFluidMorphResources(fluidUpload.buffer.Get(), aabbOffset, uint32_t(terrainEntries));
	list_->SetComputeRootUnorderedAccessView(7, gpuFluidPreviousBuffer_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(8, gpuFluidScratchBuffer_->GetGPUVirtualAddress());

	uint32_t threadGroups = ((simulationCount > 0 ? simulationCount : gpuFluidMaxParticles_) + 63) / 64;
	uint32_t gridGroups = (65536 + 63) / 64;

	// 最初のフレームでバッファを確実にクリアする
	if (!isGPUFluidInitialized_ && psoFluidInit_) {
		list_->SetPipelineState(psoFluidInit_.Get());
		list_->Dispatch(threadGroups, 1, 1);
		auto bInit = CD3DX12_RESOURCE_BARRIER::UAV(gpuFluidBuffer_.Get());
		list_->ResourceBarrier(1, &bInit);
		isGPUFluidInitialized_ = true;
	}
	if (simulationCount == 0)
		return;
	// 空のリソースで、意図してすべての UAV のアクセスの順序を守る。ヘルパーの
	// 非 null の注釈では、この正しい D3D12 の全体バリアを表せない。
	auto uavBarrier = [&](ID3D12Resource* resource) {
		D3D12_RESOURCE_BARRIER barrier{};
		barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
		barrier.UAV.pResource = resource;
		list_->ResourceBarrier(1, &barrier);
	};
	auto dispatch = [&](ID3D12PipelineState* pipeline, ID3D12Resource* output) {
		list_->SetPipelineState(pipeline);
		list_->Dispatch(threadGroups, 1, 1);
		uavBarrier(output);
	};
	auto rebuildGrid = [&](bool prepareVelocity = false) {
		// パス 0.0: 元の番号を消す
		list_->SetPipelineState(psoFluidClearOriginal_.Get());
		list_->Dispatch(threadGroups, 1, 1);

		// パス 0.1: 格子ごとの個数を消す
		list_->SetPipelineState(psoFluidClearCount_.Get());
		list_->Dispatch(gridGroups, 1, 1);

		D3D12_RESOURCE_BARRIER bClear[2] = {
		    CD3DX12_RESOURCE_BARRIER::UAV(gpuFluidOriginalIndicesBuffer_.Get()),
		    CD3DX12_RESOURCE_BARRIER::UAV(gpuFluidGridCountBuffer_.Get())};
		list_->ResourceBarrier(2, bClear);

		// パス 0.2: 粒子を数える
		list_->SetPipelineState(psoFluidCount_.Get());
		list_->Dispatch(threadGroups, 1, 1);
		auto bCount = CD3DX12_RESOURCE_BARRIER::UAV(gpuFluidGridCountBuffer_.Get());
		list_->ResourceBarrier(1, &bCount);

		// パス 0.3: 累積和
		list_->SetPipelineState(psoFluidPrefixSum_.Get());
		list_->Dispatch(1, 1, 1);
		D3D12_RESOURCE_BARRIER bPrefixSum[2] = {
		    CD3DX12_RESOURCE_BARRIER::UAV(gpuFluidGridCountBuffer_.Get()),
		    CD3DX12_RESOURCE_BARRIER::UAV(gpuFluidGridOffsetBuffer_.Get())};
		list_->ResourceBarrier(2, bPrefixSum);

		// パス 0.4: 粒子を並べ替える
		list_->SetPipelineState(prepareVelocity ? psoFluidSortVelocity_.Get() : psoFluidSort_.Get());
		list_->Dispatch(threadGroups, 1, 1);
		D3D12_RESOURCE_BARRIER bSort[3] = {
		    CD3DX12_RESOURCE_BARRIER::UAV(gpuFluidSortedParticlesBuffer_.Get()),
		    CD3DX12_RESOURCE_BARRIER::UAV(gpuFluidOriginalIndicesBuffer_.Get()),
		    CD3DX12_RESOURCE_BARRIER::UAV(gpuFluidGridCountBuffer_.Get())};
		list_->ResourceBarrier(3, bSort);
	};
	if (morphActive && fluidMorphApplied_ != fluidMorphRevision_) {
		cb.emitType = float(fluidMorphRetargetMask_);
		list_->SetPipelineState(psoMorphKeys_.Get());
		list_->Dispatch(128, 1, 1);
		uavBarrier(nullptr);
		list_->SetPipelineState(psoMorphSort_.Get());
		for (uint32_t width = 2; width <= 8192; width *= 2)
			for (uint32_t stride = width / 2; stride; stride /= 2) {
				cb.emitCursor = stride;
				cb.emitCount = width;
				list_->SetComputeRoot32BitConstants(0, 48, &cb, 0);
				list_->Dispatch(128, 1, 1);
				uavBarrier(nullptr);
			}
		cb.emitCursor = cb.emitCount = 0;
		list_->SetComputeRoot32BitConstants(0, 48, &cb, 0);
		list_->SetPipelineState(psoMorphAssign_.Get());
		list_->Dispatch((kPlayerFluidParticles + 63) / 64, 1, 1);
		uavBarrier(nullptr);
		fluidMorphApplied_ = fluidMorphRevision_;
		fluidMorphRetargetMask_ = 0;
		fluidMorphSeedPending_ = false;
		cb.emitType = 0;
		cb.pad6.x = 0;
		list_->SetComputeRoot32BitConstants(0, 48, &cb, 0);
	}
	// 坂の町の放水の地面の高さの表があるか (emitColor の w はソルバーで使われていない。x は武器の経路の時刻)
	cb.emitColor.w = terrainEntries ? 1.f : 0.f;
	// y: たまる水の粒の間隔の倍率 (FluidSimCS の PoolWaterSpacing)
	cb.emitColor.y = poolWaterSpacing_;
	list_->SetComputeRoot32BitConstants(0, 48, &cb, 0);
	// ヒットストップ中でも、表面の再構成のために現在の格子を作る。
	if (cb.dt <= 0.0f) {
		rebuildGrid();
		return;
	}
	if (gpuFluidCoreMode_ < 2.0f)
		rebuildGrid();
	for (uint32_t step = 0; step < substeps; ++step) {
		if (morphActive) {
			// emitColor はソルバーでは使わない。武器の目標はフレームの終わりに送るので、
			// その経路は 4 サブステップ先ではなく、このサブステップの時点でサンプリングする。
			cb.emitColor.x = fluidSimulatedDt_ - cb.dt * (step + 1);
			list_->SetComputeRoot32BitConstants(0, 48, &cb, 0);
		}
		// ソルバーの各サブステップは、コントローラーの経路上の対応する点を目標にする
		// (すべてのサブステップをフレーム終わりの高さに縛らない)。
		if (gpuFluidCoreMode_ >= 4 && !morphActive) {
			float remaining = fluidSimulatedDt_ - cb.dt * (step + 1);
			cb.corePos = gpuFluidCorePos_ - gpuFluidCoreVelocity_ * remaining;
			cb.emitDir.y =
			    slimeGround_.y -
			    (slimeGround_.x * gpuFluidCoreVelocity_.x + slimeGround_.z * gpuFluidCoreVelocity_.z) * remaining;
			list_->SetComputeRoot32BitConstants(0, 48, &cb, 0);
		}
		dispatch(psoFluidSavePrevious_.Get(), gpuFluidPreviousBuffer_.Get());
		if (gpuFluidCoreMode_ >= 2.0f) {
			auto transported = CD3DX12_RESOURCE_BARRIER::UAV(gpuFluidBuffer_.Get());
			list_->ResourceBarrier(1, &transported);
			rebuildGrid();
		}
		// 前のサブステップは現在の格子で終わっている。速度の書き戻しは粒子を動かさないので、
		// ここで同じ格子を作り直すのは無駄だった。

		// パス 1: 密度
		list_->SetPipelineState(psoFluidDensity_.Get());
		list_->Dispatch(threadGroups, 1, 1);
		// CalcDensity は CalcForce のために表面の勾配も作業用バッファへ書く。
		uavBarrier(nullptr);

		// パス 2: 力と積分
		list_->SetPipelineState(psoFluidForce_.Get());
		list_->Dispatch(threadGroups, 1, 1);
		auto bForce = CD3DX12_RESOURCE_BARRIER::UAV(gpuFluidScratchBuffer_.Get());
		list_->ResourceBarrier(1, &bForce);

		// パス 3: 書き戻し
		list_->SetPipelineState(psoFluidWriteBack_.Get());
		list_->Dispatch(threadGroups, 1, 1);
		uavBarrier(nullptr);
		for (uint32_t iteration = 0; iteration < 3; ++iteration) {
			rebuildGrid();
			dispatch(psoFluidDensity_.Get(), gpuFluidSortedParticlesBuffer_.Get());
			dispatch(psoFluidDelta_.Get(), gpuFluidScratchBuffer_.Get());
			dispatch(psoFluidApply_.Get(), gpuFluidBuffer_.Get());
		}
		rebuildGrid(true);
		dispatch(psoFluidVelocity_.Get(), gpuFluidScratchBuffer_.Get());
		dispatch(psoFluidWriteBack_.Get(), nullptr);
	}
	// 速度の書き戻しは並べ替えたデータも変えるので、ボリュームの CS から見えるようにする。
	auto sortedReady = CD3DX12_RESOURCE_BARRIER::UAV(gpuFluidSortedParticlesBuffer_.Get());
	list_->ResourceBarrier(1, &sortedReady);
	QueueMorphMeasure();
	QueueFluidBody();
	QueueHydrantWater();
}

void Renderer::CollectFluidBody(uint32_t frame) {
	if (!fluidBodyPending_[frame] || !fluidBodyReadback_[frame])
		return;
	// BeginFrame はスワップチェーンの枠のフェンスが完了した後でだけ動く。
	D3D12_RANGE range{0, sizeof(GPUFluidParticle) * kPlayerFluidParticles};
	GPUFluidParticle* particles = nullptr;
	if (SUCCEEDED(fluidBodyReadback_[frame]->Map(0, &range, reinterpret_cast<void**>(&particles)))) {
		fluidBodySnapshot_.offsets.clear();
		fluidBodySnapshot_.core = fluidBodyReadbackCore_[frame];
		for (uint32_t i = 0; i < kPlayerFluidParticles; ++i) {
			const auto& p = particles[i];
			if (p.color.w > 0.01f && p.position.y > -500 && p.type < .5f && std::isfinite(p.position.x) &&
			    std::isfinite(p.position.y) && std::isfinite(p.position.z))
				fluidBodySnapshot_.offsets.push_back(p.position - fluidBodySnapshot_.core);
		}
		++fluidBodySnapshot_.serial;
		D3D12_RANGE noWrites{0, 0};
		fluidBodyReadback_[frame]->Unmap(0, &noWrites);
	}
	fluidBodyPending_[frame] = false;
}
void Renderer::QueueFluidBody() {
	if (gpuFluidCoreMode_ < 4 || !gpuFluidBuffer_)
		return;
	const auto frame = window_->FrameIndex();
	const UINT64 bytes = sizeof(GPUFluidParticle) * kPlayerFluidParticles;
	if (!fluidBodyReadback_[frame]) {
		auto heap = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_READBACK);
		auto desc = CD3DX12_RESOURCE_DESC::Buffer(bytes);
		if (FAILED(dev_->CreateCommittedResource(
		        &heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
		        IID_PPV_ARGS(&fluidBodyReadback_[frame]))))
			return;
	}
	auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(
	    gpuFluidBuffer_.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
	list_->ResourceBarrier(1, &barrier);
	list_->CopyBufferRegion(fluidBodyReadback_[frame].Get(), 0, gpuFluidBuffer_.Get(), 0, bytes);
	barrier = CD3DX12_RESOURCE_BARRIER::Transition(
	    gpuFluidBuffer_.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	list_->ResourceBarrier(1, &barrier);
	fluidBodyReadbackCore_[frame] = gpuFluidCorePos_;
	fluidBodyPending_[frame] = true;
}

void Renderer::CollectHydrantWater(uint32_t frame) {
	if (!hydrantWaterPending_[frame] || !hydrantWaterReadback_[frame])
		return;
	const uint32_t readCount = hydrantWaterReadCount_[frame];
	D3D12_RANGE range{0, sizeof(GPUFluidParticle) * readCount};
	GPUFluidParticle* particles = nullptr;
	if (SUCCEEDED(hydrantWaterReadback_[frame]->Map(0, &range, reinterpret_cast<void**>(&particles)))) {
		hydrantWaterSnapshot_.particles.clear();
		if (hydrantWaterReadbackEnabled_)
			for (uint32_t i = 0; i < readCount; ++i) {
				const auto& p = particles[i];
				if (p.type > 1.05f && p.type < 1.25f && p.color.w > .01f && p.position.y > -500 &&
				    std::isfinite(p.position.x) && std::isfinite(p.position.y) && std::isfinite(p.position.z) &&
				    std::isfinite(p.velocity.x) && std::isfinite(p.velocity.y) && std::isfinite(p.velocity.z))
					hydrantWaterSnapshot_.particles.push_back({p.position, p.velocity, p.type, p.pad2.x});
			}
		++hydrantWaterSnapshot_.serial;
		D3D12_RANGE noWrites{0, 0};
		hydrantWaterReadback_[frame]->Unmap(0, &noWrites);
	}
	hydrantWaterPending_[frame] = false;
}
void Renderer::QueueHydrantWater() {
	if (!hydrantWaterReadbackEnabled_ || !gpuFluidBuffer_)
		return;
	// 坂の町の放水では、水専用の流体の範囲を読む (戦闘の消火栓は今まで通り)
	auto frame = window_->FrameIndex();
	const bool pool = HydrantTerrainActive();
	const uint32_t first = pool ? kPoolFluidStart : kPlayerFluidParticles,
	               count = pool ? kPoolFluidCapacity : kHydrantWaterParticles;
	const UINT64 bytes = sizeof(GPUFluidParticle) * count;
	if (!hydrantWaterReadback_[frame]) {
		auto heap = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_READBACK);
		auto desc = CD3DX12_RESOURCE_DESC::Buffer(
		    sizeof(GPUFluidParticle) * (std::max)(kPoolFluidCapacity, kHydrantWaterParticles));
		if (FAILED(dev_->CreateCommittedResource(
		        &heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
		        IID_PPV_ARGS(&hydrantWaterReadback_[frame]))))
			return;
	}
	auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(
	    gpuFluidBuffer_.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
	list_->ResourceBarrier(1, &barrier);
	list_->CopyBufferRegion(
	    hydrantWaterReadback_[frame].Get(), 0, gpuFluidBuffer_.Get(), UINT64(first) * sizeof(GPUFluidParticle), bytes);
	hydrantWaterReadCount_[frame] = count;
	barrier = CD3DX12_RESOURCE_BARRIER::Transition(
	    gpuFluidBuffer_.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	list_->ResourceBarrier(1, &barrier);
	hydrantWaterPending_[frame] = true;
}
void Renderer::EmitGPUFluid(
    const Vector3& pos, const Vector3& velocityDir, const Vector4& color, int count, float type, bool retainWater,
    float nozzleRadius) {
	if (!isGPUFluidReady_ || !psoFluidEmit_ || !gpuFluidBuffer_)
		return;
	if (count <= 0)
		return;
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
	list_->SetPipelineState(psoFluidEmit_.Get());
	list_->SetComputeRootSignature(rootSigFluid_.Get());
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

		// デコイ用
		Vector3 decoyPos;
		float decoyAttraction;
		Vector3 decoyScale;
		float pad7;
		Vector3 decoyForward;
		float pad8;
	} cb;

	uint32_t startIndex = 0;
	uint32_t endIndex = kPlayerFluidParticles;
	uint32_t* cursorPtr = &gpuFluidEmitCursorPlayer_;
	const uint32_t effectParticleEnd = (std::min)(gpuFluidMaxParticles_, kEffectFluidEnd);

	if (type > 0.5f) { // しぶきか分身
		startIndex = kPlayerFluidParticles;
		endIndex = effectParticleEnd;
		cursorPtr = &gpuFluidEmitCursorSplash_;
		if (type > 1.05f && type < 1.15f && HydrantTerrainActive()) {
			// 坂の町の放水: 水専用の流体の大きな範囲 (24576 粒) を使い、地面に長く残ってたまる水にする。
			// 種類は消火栓の水のまま (地面の高さの表・当たったときのしぶき)
			startIndex = kPoolFluidStart;
			endIndex = (std::min)(gpuFluidMaxParticles_, kPoolFluidStart + kPoolFluidCapacity);
			cursorPtr = &gpuFluidEmitCursorPool_;
		} else if (type > 1.05f && type < 1.25f) {
			// リングを分けておくことで、構えた盾や着弾のしぶきが、目標に届く前の
			// 飛んでいる攻撃の流れを置き換えないようにする。
			bool attack = type < 1.15f;
			startIndex = kPlayerFluidParticles + (attack ? 0 : kHydrantAttackParticles);
			endIndex =
			    (std::min)(effectParticleEnd, startIndex + (attack ? kHydrantAttackParticles : kHydrantGuardParticles));
			cursorPtr = attack ? &hydrantAttackCursor_ : &hydrantGuardCursor_;
		} else if (IsPoolWater(type)) {
			// 水専用の流体: 専用の範囲のうち SetPoolWater の数だけを順に使う (いっぱいなら古い粒から出口へ戻る)
			startIndex = kPoolFluidStart;
			endIndex = (std::min)(gpuFluidMaxParticles_, kPoolFluidStart + poolWaterParticles_);
			cursorPtr = &gpuFluidEmitCursorPool_;
		} else
			startIndex = kPlayerFluidParticles + kHydrantWaterParticles;
	}
	if (*cursorPtr < startIndex || *cursorPtr >= endIndex)
		*cursorPtr = startIndex;
	uint32_t rangeSize = endIndex - startIndex;
	if (rangeSize == 0)
		return;
	uint32_t emitCount = (std::min)(static_cast<uint32_t>(count), rangeSize);
	const uint32_t phase =
	    (type < 0.5f || (type > 2.5f && type < 3.5f) || type >= 4.0f) ? 0u : ((type > 1.5f && type < 2.5f) ? 1u : 2u);
	gpuFluidPhaseMask_ |= 1u << phase;
	volumeColors_[phase] = color;

	bool hydrant = type > 1.05f && type < 1.25f;
	cb.dt = (std::min)((std::max)(TimeManager::GetInstance().GetDeltaTime(), 1e-4f), hydrant ? .05f : 1.0f / 30.0f);
	cb.emitCursor = *cursorPtr;
	cb.emitCount = emitCount;
	cb.maxParticles = gpuFluidMaxParticles_;
	cb.emitPos = pos;
	cb.emitType = type;
	cb.emitDir = velocityDir;
	cb.emitStartIndex = startIndex;
	cb.emitColor = color;
	cb.corePos = gpuFluidCorePos_;
	cb.coreAttraction = gpuFluidCoreAttraction_;
	cb.emitEndIndex = endIndex;
	cb.pad3 = {0, 0, 0};
	cb.coreScale = gpuFluidCoreScale_;
	cb.pad4 = gpuFluidCoreFlowSpeed_;
	cb.coreForward = gpuFluidCoreForward_;
	cb.pad5 = gpuFluidCoreMode_;
	cb.aabbCount = 0;
	cb.pad6 = {retainWater ? 1.0f : 0.0f, nozzleRadius, 0};
	cb.decoyPos = gpuFluidDecoyPos_;
	cb.decoyAttraction = gpuFluidDecoyAttraction_;
	cb.decoyScale = gpuFluidDecoyScale_;
	cb.pad7 = worldFrozen_ ? 1.f : 0.0f;
	cb.decoyForward = gpuFluidDecoyForward_;
	cb.pad8 = 0.0f;

	// 定数バッファの 48 DWORDs をルート定数へ渡す。
	list_->SetComputeRoot32BitConstants(0, 48, &cb, 0);
	list_->SetComputeRootUnorderedAccessView(1, gpuFluidBuffer_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(2, gpuFluidGridCountBuffer_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(3, gpuFluidGridOffsetBuffer_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(4, gpuFluidSortedParticlesBuffer_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(5, gpuFluidOriginalIndicesBuffer_->GetGPUVirtualAddress());
	if (gpuFluidAABBBuffer_)
		BindFluidMorphResources(gpuFluidAABBBuffer_.Get());

	uint32_t threadGroups = (emitCount + 63) / 64;
	list_->Dispatch(threadGroups, 1, 1);

	auto barrier = CD3DX12_RESOURCE_BARRIER::UAV(gpuFluidBuffer_.Get());
	list_->ResourceBarrier(1, &barrier);

	const uint32_t emittedEnd = (std::min)(endIndex, *cursorPtr + emitCount);
	*cursorPtr = startIndex + ((*cursorPtr - startIndex + emitCount) % rangeSize);
	if (startIndex == kPoolFluidStart) {
		gpuFluidActiveParticleCount_ = (std::max)(gpuFluidActiveParticleCount_, emittedEnd);
	} else if (type > 0.5f) {
		gpuFluidActiveParticleCount_ =
		    (std::min)(effectParticleEnd, (std::max)(gpuFluidActiveParticleCount_, emittedEnd));
	} else {
		gpuFluidActiveParticleCount_ =
		    (std::max)(gpuFluidActiveParticleCount_, (std::min)(endIndex, startIndex + emitCount));
	}
}

} // namespace Engine
