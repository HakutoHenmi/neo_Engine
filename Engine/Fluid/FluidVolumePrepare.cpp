// FluidVolumePrepare.cpp
// 流体の体積を描く前の準備 (範囲・粒子の詰め込み)。
#include "FluidVolumeShared.h"

using Microsoft::WRL::ComPtr;

namespace Engine {

void Renderer::PrepareFluidVolume() {
	if (!fluidVolumeReady_ || !cbFrameAddr_ || !gpuFluidActiveParticleCount_)
		return;
	// プレイヤーの周りの領域 (ボクセルの境界に合わせる)。地面の高さで y=-8..27.84 を
	// 覆う。格子全体を当たり判定の床より下に置いてはいけない。
	Vector3 center = gpuFluidCoreAttraction_ > 0 ? gpuFluidCorePos_ : cbFrame_.playerPos;
	if (!std::isfinite(center.x) || !std::isfinite(center.y) || !std::isfinite(center.z))
		return;
	Vector3 origin = {
	    std::floor(center.x / kVoxelSize) * kVoxelSize - kVolumeHalfWidth,
	    std::floor(center.y / kVoxelSize) * kVoxelSize - 8,
	    std::floor(center.z / kVoxelSize) * kVoxelSize - kVolumeHalfWidth};
	if (gpuFluidCoreMode_ >= 2.0f && gpuFluidTetherBlend_ > 0.01f) {
		const float low = (std::min)(center.y, center.y + (gpuFluidTetherTip_.y - center.y) * gpuFluidTetherBlend_);
		origin.y = std::floor(low / kVoxelSize) * kVoxelSize - 4;
	}
	float cell = kVoxelSize;
	volumeShadowLow_ = origin;
	volumeShadowHigh_ = origin + Vector3{kVolumeWidth * cell, kVolumeHeight * cell, kVolumeWidth * cell};
	if (!fluidMorphTargets_.empty()) {
		// 薄い体にも十分なボクセル数を割り当てるため、
		// 動いているすべての体と実際の表面に合わせて領域を絞る。
		Vector3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
		auto include = [&](Vector3 p) {
			lo = {(std::min)(lo.x, p.x), (std::min)(lo.y, p.y), (std::min)(lo.z, p.z)};
			hi = {(std::max)(hi.x, p.x), (std::max)(hi.y, p.y), (std::max)(hi.z, p.z)};
		};
		uint32_t owners = 0;
		for (const auto& t : fluidMorphTargets_) {
			uint32_t owner = uint32_t(t.forward.y);
			if (t.shape.w > .5f) {
				if (owners & (1u << owner))
					continue;
				owners |= 1u << owner;
				float stretch = 1 + .55f * LiquidBlendMotion(t.blend);
				Vector3 extent{t.shape.x * stretch * 1.5f, t.shape.y, t.shape.z * stretch * 1.5f};
				include(t.origin - extent);
				include(t.origin + extent);
			} else {
				include(
				    t.origin + Vector3{
				                   t.forward.z * t.local.x + t.forward.x * t.local.z, t.local.y,
				                   -t.forward.x * t.local.x + t.forward.z * t.local.z});
			}
		}
		for (const auto& p : fluidBodySnapshot_.offsets) {
			auto world = p + fluidBodySnapshot_.core;
			if (std::isfinite(world.x) && std::isfinite(world.y) && std::isfinite(world.z) &&
			    std::abs(world.x - center.x) < 100 && std::abs(world.y - center.y) < 100 &&
			    std::abs(world.z - center.z) < 100)
				include(world);
		}
		// (ここまでがスライムの体。坂の町の放水では、升が粗くならないように範囲をこの体を含む大きさまでに抑える)
		const Vector3 bodyLow = lo, bodyHigh = hi;
		Vector3 extraLow{1e9f, 1e9f, 1e9f}, extraHigh{-1e9f, -1e9f, -1e9f};
		for (const auto& s : fluidVolumeExtras_) {
			Vector3 c{s.x, s.y, s.z}, r{s.w, s.w, s.w};
			include(c - r);
			include(c + r);
			extraLow = {
			    (std::min)(extraLow.x, c.x - r.x), (std::min)(extraLow.y, c.y - r.y),
			    (std::min)(extraLow.z, c.z - r.z)};
			extraHigh = {
			    (std::max)(extraHigh.x, c.x + r.x), (std::max)(extraHigh.y, c.y + r.y),
			    (std::max)(extraHigh.z, c.z + r.z)};
		}
		for (const auto& arm : fluidTendrils_) {
			// 箱の外皮は半分の大きさを end に入れている (SplatTendrils 参照)。
			if (arm.endRadius < 0) {
				float r = (std::max)({arm.end.x, arm.end.y, arm.end.z}) * 1.5f - arm.endRadius * 2;
				Vector3 extent{r, r, r};
				include(arm.start - extent);
				include(arm.start + extent);
				continue;
			}
			float r = (std::max)(arm.radius, arm.endRadius) * 2;
			Vector3 extent{r, r, r};
			include(arm.start - extent);
			include(arm.start + extent);
			include(arm.end - extent);
			include(arm.end + extent);
		}
		if (HydrantVolumeWater() && extraLow.x <= extraHigh.x) {
			// 坂の町の放水: 水は 200 以上の広さに散るので、全部を入れると升が粗くなる (水がかたまりに見える)。
			// 箱庭のデモに近い細かさ (升 maxCell 以下) の窓を、体を含んだまま水の真ん中へ寄せて置く。窓の外の水は画面の上の面で描く
			const float maxCell = (std::max)(.7f, .28f * fluidSamplingScale_), margin = 2 * .8f * fluidSamplingScale_;
			auto window = [&](float& low, float& high, float bodyMin, float bodyMax, float focus, float extent) {
				if (high - low <= extent || bodyMax - bodyMin >= extent)
					return;
				low = std::clamp(focus - extent * .5f, bodyMax - extent, bodyMin);
				high = low + extent;
			};
			const Vector3 focus = (extraLow + extraHigh) * .5f;
			const float across = maxCell * float(kVolumeWidth - 8) - margin,
			            up = maxCell * float(kVolumeHeight - 8) - margin;
			window(lo.x, hi.x, bodyLow.x, bodyHigh.x, focus.x, across);
			window(lo.y, hi.y, bodyLow.y, bodyHigh.y, focus.y, up);
			window(lo.z, hi.z, bodyLow.z, bodyHigh.z, focus.z, across);
		}
		const float shadowMargin = 1.2f * fluidSamplingScale_;
		volumeShadowLow_ = lo - Vector3{shadowMargin, shadowMargin, shadowMargin};
		volumeShadowHigh_ = hi + Vector3{shadowMargin, shadowMargin, shadowMargin};
		cell = FluidVolumeDomain::StableCell(
		    FluidVolumeDomain::FitCell(
		        hi.x - lo.x, hi.y - lo.y, hi.z - lo.z, kVolumeWidth, kVolumeHeight, .8f * fluidSamplingScale_,
		        .2f * fluidSamplingScale_),
		    volumeHistoryValid_ ? volumePreviousVoxelSize_ : 0);
		origin = {
		    FluidVolumeDomain::Origin(lo.x, hi.x, cell, kVolumeWidth),
		    FluidVolumeDomain::Origin(lo.y, hi.y, cell, kVolumeHeight),
		    FluidVolumeDomain::Origin(lo.z, hi.z, cell, kVolumeWidth)};
	}
	if (fluidVolumeFocusActive_ && fluidMorphTargets_.empty()) {
		// 箱庭など: 決めた箱に升を合わせる (スライムの体と同じ細かさで水を描く)
		const Vector3 lo = fluidVolumeFocusLow_, hi = fluidVolumeFocusHigh_;
		cell = FluidVolumeDomain::StableCell(
		    FluidVolumeDomain::FitCell(hi.x - lo.x, hi.y - lo.y, hi.z - lo.z, kVolumeWidth, kVolumeHeight, 1.f, .18f),
		    volumeHistoryValid_ ? volumePreviousVoxelSize_ : 0);
		origin = {
		    FluidVolumeDomain::Origin(lo.x, hi.x, cell, kVolumeWidth),
		    FluidVolumeDomain::Origin(lo.y, hi.y, cell, kVolumeHeight),
		    FluidVolumeDomain::Origin(lo.z, hi.z, cell, kVolumeWidth)};
		volumeShadowLow_ = lo - Vector3{1, 1, 1};
		volumeShadowHigh_ = hi + Vector3{1, 1, 1};
	}
	if (std::abs(volumePreviousVoxelSize_ - cell) > 1e-5f)
		volumeHistoryValid_ = false;
	volumePreviousVoxelSize_ = cell;
	float move = std::abs(origin.x - volumePreviousOrigin_.x) + std::abs(origin.y - volumePreviousOrigin_.y) +
	             std::abs(origin.z - volumePreviousOrigin_.z);
	if (move > 8)
		volumeHistoryValid_ = false;
	VolumeConstants cb{
	    origin,
	    cell,
	    {kVolumeWidth, kVolumeHeight, kVolumeWidth},
	    (std::min)(gpuFluidActiveParticleCount_, gpuFluidMaxParticles_),
	    volumePreviousOrigin_,
	    volumeHistoryValid_ ? 1.0f : 0.0f,
	    fluidSimulatedDt_,
	    0.25f,
	    0,
	    static_cast<float>(fluidVolumeDebugMode_),
	    {volumeColors_[0], volumeColors_[1], volumeColors_[2]},
	    {gpuFluidCorePos_.x, gpuFluidCorePos_.y - 1.25f + 0.8f * std::clamp(gpuFluidCoreScale_.y, 0.0f, 1.0f),
	     gpuFluidCorePos_.z},
	    gpuFluidCoreMode_ >= 4.0f ? chronoFluidOpacity_ : 0.0f,
	    gpuFluidCoreForward_,
	    slimeFaceCamera_,
	    {},
	    0,
	    slimeGround_,
	    std::clamp(gpuFluidCoreScale_.y, 0.f, 1.f)};
	// 体の中から見るときは、顔や泡の飾りを描かない (内側から裏返しに見える)
	if (fluidInterior_ > .01f)
		cb.playerDecoration = 0;
	// BuildShapes: -(ソルバーの近傍テーブルの大きさ)。ホースの水をボリュームでなく画面空間で描くときは +.5。
	// フィルターのパスでは axis を 0..2 で上書きする。
	cb.axis = -(float(fluidHashBuckets_) + (HydrantScreenWater() ? .5f : HydrantVolumeWater() ? .25f : 0.f));
	// シミュレーションの閉じ込め場 (質量・着地のつぶれ・滑りを含む) に合わせる。
	float scale = std::cbrt(std::clamp(gpuFluidCoreFlowSpeed_ / 100.f, .05f, 2.f));
	float aspect = gpuFluidCoreScale_.x > .1f ? std::clamp(gpuFluidCoreScale_.x, .55f, 1.6f) : 1.f;
	float flatRadius = gpuFluidCoreMode_ >= 5.f ? 4.2f : 2.55f, flatHeight = gpuFluidCoreMode_ >= 5.f ? .66f : 1.8f;
	float horizontal = (flatRadius + (1.8f - flatRadius) * cb.playerAir) * scale / std::sqrt(aspect);
	cb.playerRadii = {horizontal, (flatHeight + (1.8f - flatHeight) * cb.playerAir) * scale * aspect, horizontal};
	cb.playerMotion = std::clamp(gpuFluidCoreScale_.z, 0.f, 1.f) * (1 - .75f * cb.playerAir);
	if (!fluidMorphTargets_.empty()) {
		const auto& t = fluidMorphTargets_[0];
		UINT mainCount = 0;
		for (const auto& target : fluidMorphTargets_) {
			if (target.forward.y != 0)
				break;
			++mainCount;
		}
		scale = std::cbrt(275.f * mainCount / (6600.f * (std::max)(t.density, .1f)));
		cb.playerMorph = {t.shape.w, scale, float(mainCount), 1};
		cb.playerFaceCamera = slimeFaceCamera_;
		cb.playerForward = {t.forward.x, 0, t.forward.z};
		cb.playerMotion = 0;
		if (t.shape.w > .5f) {
			cb.playerBodyCenter = t.origin;
			cb.playerRadii = {t.shape.x, t.shape.y, t.shape.z};
			// (核が体の真ん中から横へずれていれば、坂の傾き (slimeGround_ の x・z) の分だけ高さもずらす: 坂で核が体の外へ出ないように)
			cb.playerLiquidCore = {
			    t.origin.x + t.reserved.z,
			    t.origin.y + t.shape.y * .43f + slimeGround_.x * t.reserved.z + slimeGround_.z * t.reserved.w,
			    t.origin.z + t.reserved.w, 1};
		} else {
			Vector3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
			for (UINT i = 0; i < mainCount; ++i) {
				const auto& target = fluidMorphTargets_[i];
				auto p = target.origin + Vector3{
				                             target.forward.z * target.local.x + target.forward.x * target.local.z,
				                             target.local.y,
				                             -target.forward.x * target.local.x + target.forward.z * target.local.z};
				lo = {(std::min)(lo.x, p.x), (std::min)(lo.y, p.y), (std::min)(lo.z, p.z)};
				hi = {(std::max)(hi.x, p.x), (std::max)(hi.y, p.y), (std::max)(hi.z, p.z)};
			}
			cb.playerBodyCenter = (lo + hi) * .5f;
			cb.playerRadii = (hi - lo) * .5f;
			// 目の所が分かる形: 目の探し始め (真ん中 + 高さ x 0.38。SlimeDecoration.hlsli) がその点になるよう、真ん中をずらす
			if (slimeEyeAnchor_.w > .5f) {
				const auto& e = slimeEyeAnchor_;
				const Vector3 at =
				    t.origin +
				    Vector3{t.forward.z * e.x + t.forward.x * e.z, e.y, -t.forward.x * e.x + t.forward.z * e.z};
				cb.playerBodyCenter = {at.x, at.y - cb.playerRadii.y * .38f, at.z};
				// 口の形: 有効かどうか (w) を 2 にして、飾りに目ではなく口の中を描かせる (SlimeDecoration.hlsli の SlimeMouthMode)
				if (e.w > 1.5f)
					cb.playerMorph.w = 2;
			}
		}
	}
	cb.playerSlope.y = scale; // 飾りの大きさは質量で決め、体の伸びには決して依らない。
	if (lightCB_.dirLights[0].enabled) {
		// 消火栓の霧はこの太陽光を散らし、太陽と反対の点のまわりに虹を作る。
		const auto& sun = lightCB_.dirLights[0];
		float length = std::sqrt(
		    sun.direction.x * sun.direction.x + sun.direction.y * sun.direction.y + sun.direction.z * sun.direction.z);
		if (length > 1e-4f)
			cb.sunDirection = {
			    sun.direction.x / length, sun.direction.y / length, sun.direction.z / length,
			    std::clamp((std::max)(sun.color.x, (std::max)(sun.color.y, sun.color.z)), 0.f, 4.f)};
	}
	if (gpuFluidCoreMode_ >= 2.0f) {
		cb.colors[0].w = chronoFluidOpacity_;
		cb.colors[0].x += (1 - cb.colors[0].x) * chronoFluidFlash_;
		cb.colors[0].y += (1 - cb.colors[0].y) * chronoFluidFlash_;
		cb.colors[0].z += (1 - cb.colors[0].z) * chronoFluidFlash_;
	}
	// コンピュートは debug の欄を使わないので、たまる水の粒の間隔の倍率を入れる (PoolWaterSpacing)。
	// 描く段の定数 (下の memcpy) の前に、表示の切り替えの値へ戻す
	const float debugMode = cb.debug;
	cb.debug = poolWaterSpacing_;
	auto& fluidUpload = upload_[window_->FrameIndex()];
	uint32_t settingsOffset = fluidUpload.Allocate(sizeof(cb), 256);
	if (settingsOffset == UINT32_MAX)
		return;
	auto transition = [&](ID3D12Resource* resource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
		auto b = CD3DX12_RESOURCE_BARRIER::Transition(resource, before, after);
		list_->ResourceBarrier(1, &b);
	};
	auto uavBarrier = [&]() {
		auto b = CD3DX12_RESOURCE_BARRIER::UAV(nullptr);
		list_->ResourceBarrier(1, &b);
	};
	ID3D12Resource* simulationReads[] = {
	    gpuFluidSortedParticlesBuffer_.Get(), gpuFluidOriginalIndicesBuffer_.Get(), gpuFluidGridCountBuffer_.Get(),
	    gpuFluidGridOffsetBuffer_.Get(), gpuFluidBuffer_.Get()};
	for (auto resource : simulationReads)
		transition(resource, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
	ID3D12DescriptorHeap* heaps[] = {srvHeap_};
	list_->SetDescriptorHeaps(1, heaps);
	list_->SetComputeRootSignature(rootSigVolumeCompute_.Get());
	list_->SetComputeRoot32BitConstants(0, kVolumeComputeConstantCount, &cb, 0);
	for (UINT i = 0; i < 4; ++i)
		list_->SetComputeRootShaderResourceView(i + 1, simulationReads[i]->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(5, volumeAccum_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(6, volumeMomentum_->GetGPUVirtualAddress());
	list_->SetComputeRootUnorderedAccessView(7, volumeShapes_->GetGPUVirtualAddress());
	list_->SetComputeRootDescriptorTable(8, volumeUav_[0]);
	list_->SetComputeRootDescriptorTable(9, volumeUav_[4]);
	list_->SetComputeRootDescriptorTable(10, volumeSrv_[0]);
	list_->SetComputeRootDescriptorTable(11, volumeSrv_[2 + volumeHistoryIndex_]);
	list_->SetComputeRootDescriptorTable(12, volumeSrv_[4]);
	const UINT groups = (cb.count + 63) / 64;
	BeginFluidProfile(FluidShapes);
	list_->SetPipelineState(psoVolumeClear_.Get());
	list_->Dispatch(kVolumeWidth / 4, kVolumeHeight / 4, kVolumeWidth / 4);
	uavBarrier();
	list_->SetPipelineState(psoVolumeShapes_.Get());
	list_->Dispatch(groups, 1, 1);
	uavBarrier();
	EndFluidProfile(FluidShapes);
	BeginFluidProfile(FluidSplat);
	list_->SetPipelineState(psoVolumeSplat_.Get());
	list_->Dispatch(groups, 1, 1);
	uavBarrier();
	if (!fluidTendrils_.empty() && !fluidMorphTargets_.empty()) {
		// t0 を別のカーネルに使い回す。普通の粒子の SRV は解決の前に戻す。
		// ルートシグネチャの予算も粒子の枠も増やさない。
		UINT bytes = UINT(fluidTendrils_.size() * sizeof(FluidTendril));
		UINT offset = fluidUpload.Allocate(bytes, 256);
		if (offset != UINT32_MAX) {
			std::memcpy(fluidUpload.mapped + offset, fluidTendrils_.data(), bytes);
			list_->SetComputeRootShaderResourceView(1, fluidUpload.buffer->GetGPUVirtualAddress() + offset);
			UINT count = UINT(fluidTendrils_.size());
			list_->SetComputeRoot32BitConstant(0, count, 7);
			list_->SetPipelineState(psoVolumeTendrils_.Get());
			list_->Dispatch((count + 63) / 64, 1, 1);
			uavBarrier();
			list_->SetComputeRoot32BitConstant(0, cb.count, 7);
			list_->SetComputeRootShaderResourceView(1, simulationReads[0]->GetGPUVirtualAddress());
		}
	}
	transition(volumeTextures_[0].Get(), kVolumeRead, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	transition(volumeTextures_[4].Get(), kVolumeRead, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	list_->SetPipelineState(psoVolumeResolve_.Get());
	list_->Dispatch(kVolumeWidth / 4, kVolumeHeight / 4, kVolumeWidth / 4);
	transition(volumeTextures_[0].Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, kVolumeRead);
	transition(volumeTextures_[4].Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, kVolumeRead);
	EndFluidProfile(FluidSplat);
	BeginFluidProfile(FluidFiltering);
	for (UINT axis = 0; axis < 3; ++axis) {
		UINT source = axis % 2, destination = 1 - source;
		cb.axis = static_cast<float>(axis);
		list_->SetComputeRoot32BitConstants(0, kVolumeComputeConstantCount, &cb, 0);
		list_->SetComputeRootDescriptorTable(10, volumeSrv_[source]);
		list_->SetComputeRootDescriptorTable(8, volumeUav_[destination]);
		transition(volumeTextures_[destination].Get(), kVolumeRead, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
		list_->SetPipelineState(psoVolumeSmooth_.Get());
		list_->Dispatch(kVolumeWidth / 4, kVolumeHeight / 4, kVolumeWidth / 4);
		transition(volumeTextures_[destination].Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, kVolumeRead);
	}
	UINT historyDestination = 2 + (1 - volumeHistoryIndex_);
	list_->SetComputeRootDescriptorTable(10, volumeSrv_[1]);
	list_->SetComputeRootDescriptorTable(8, volumeUav_[historyDestination]);
	transition(volumeTextures_[historyDestination].Get(), kVolumeRead, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	list_->SetPipelineState(psoVolumeTemporal_.Get());
	list_->Dispatch(kVolumeWidth / 4, kVolumeHeight / 4, kVolumeWidth / 4);
	transition(volumeTextures_[historyDestination].Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, kVolumeRead);
	list_->SetComputeRootDescriptorTable(10, volumeSrv_[historyDestination]);
	list_->SetComputeRootDescriptorTable(8, volumeUav_[5]);
	transition(volumeTextures_[5].Get(), kVolumeRead, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	list_->SetPipelineState(psoVolumeOccupancy_.Get());
	list_->Dispatch(kVolumeWidth / 16, kVolumeHeight / 16, kVolumeWidth / 16);
	transition(volumeTextures_[5].Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, kVolumeRead);
	// 水だけの粗いボリューム。細かい形と近くの履歴はそのまま残す。
	FarWaterConstants farSettings{};
	farSettings.cell = kFarWaterCell;
	farSettings.dimensions[0] = farSettings.dimensions[2] = kFarWaterWidth;
	farSettings.dimensions[1] = kFarWaterHeight;
	// (放水の水を画面の上で描いている間は、遠くの水の升は使わない)
	// (坂の町の放水では、水の範囲を細かい升に入れるので遠くの水の升は使わない)
	farSettings.enabled = (gpuFluidPhaseMask_ & 4u) != 0 && !HydrantTerrainActive() && !fluidVolumeFocusActive_;
	farSettings.interior = {fluidInterior_, fluidInteriorDepth_, 0, 0};
	farSettings.origin = {
	    std::floor(center.x / farSettings.cell) * farSettings.cell - kFarWaterWidth * farSettings.cell * .5f,
	    std::floor((center.y - 4) / (farSettings.cell * .4f)) * (farSettings.cell * .4f),
	    std::floor(center.z / farSettings.cell) * farSettings.cell - kFarWaterWidth * farSettings.cell * .5f};
	UINT farOffset = fluidUpload.Allocate(sizeof(farSettings), 256);
	farWaterFrameSettings_ = 0;
	if (farOffset != UINT32_MAX) {
		std::memcpy(fluidUpload.mapped + farOffset, &farSettings, sizeof(farSettings));
		farWaterFrameSettings_ = fluidUpload.buffer->GetGPUVirtualAddress() + farOffset;
	}
	if (farSettings.enabled && farWaterFrameSettings_) {
		auto coarse = cb;
		coarse.origin = farSettings.origin;
		coarse.cell = farSettings.cell;
		coarse.dimensions[0] = coarse.dimensions[2] = kFarWaterWidth;
		coarse.dimensions[1] = kFarWaterHeight;
		coarse.historyValid = 0;
		list_->SetComputeRoot32BitConstants(0, kVolumeComputeConstantCount, &coarse, 0);
		list_->SetComputeRootUnorderedAccessView(5, farWaterAccum_->GetGPUVirtualAddress());
		list_->SetComputeRootUnorderedAccessView(6, farWaterMomentum_->GetGPUVirtualAddress());
		list_->SetPipelineState(psoVolumeClear_.Get());
		list_->Dispatch(kFarWaterWidth / 4, kFarWaterHeight / 4, kFarWaterWidth / 4);
		uavBarrier();
		list_->SetPipelineState(psoFarWaterSplat_.Get());
		list_->Dispatch(groups, 1, 1);
		uavBarrier();
		list_->SetComputeRootDescriptorTable(8, farWaterUav_[0]);
		list_->SetComputeRootDescriptorTable(9, farWaterUav_[2]);
		transition(farWaterTextures_[0].Get(), kVolumeRead, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
		transition(farWaterTextures_[2].Get(), kVolumeRead, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
		list_->SetPipelineState(psoVolumeResolve_.Get());
		list_->Dispatch(kFarWaterWidth / 4, kFarWaterHeight / 4, kFarWaterWidth / 4);
		transition(farWaterTextures_[0].Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, kVolumeRead);
		transition(farWaterTextures_[2].Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, kVolumeRead);
		// 水平方向のフィルターで地面の薄い膜をつなげる (厚くはしない)。
		for (UINT pass = 0; pass < 2; ++pass) {
			UINT source = pass, destination = 1 - pass;
			coarse.axis = pass == 0 ? 0.f : 2.f;
			list_->SetComputeRoot32BitConstants(0, kVolumeComputeConstantCount, &coarse, 0);
			list_->SetComputeRootDescriptorTable(10, farWaterSrv_[source]);
			list_->SetComputeRootDescriptorTable(8, farWaterUav_[destination]);
			transition(farWaterTextures_[destination].Get(), kVolumeRead, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
			list_->SetPipelineState(psoVolumeSmooth_.Get());
			list_->Dispatch(kFarWaterWidth / 4, kFarWaterHeight / 4, kFarWaterWidth / 4);
			transition(farWaterTextures_[destination].Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, kVolumeRead);
		}
		list_->SetComputeRootDescriptorTable(10, farWaterSrv_[0]);
		list_->SetComputeRootDescriptorTable(8, farWaterUav_[3]);
		transition(farWaterTextures_[3].Get(), kVolumeRead, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
		list_->SetPipelineState(psoVolumeOccupancy_.Get());
		list_->Dispatch(kFarWaterWidth / 16, kFarWaterHeight / 16, kFarWaterWidth / 16);
		transition(farWaterTextures_[3].Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, kVolumeRead);
	}
	EndFluidProfile(FluidFiltering);
	// 描く段へ: axis 3 = 坂の町の放水を箱庭のデモと同じ澄んだ水で描く (速い水の白い泡をほとんど出さない)
	cb.axis = HydrantVolumeWater() ? 3.f : 2.f;
	cb.debug = debugMode;
	std::memcpy(fluidUpload.mapped + settingsOffset, &cb, sizeof(cb));
	volumeFrameSettings_ = fluidUpload.buffer->GetGPUVirtualAddress() + settingsOffset;
	volumeDrawCount_ = cb.count + (cb.playerDecoration > 0.001f ? 224 + 24 + 2 : 0);
	for (auto resource : simulationReads)
		transition(resource, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	volumeHistoryIndex_ = 1 - volumeHistoryIndex_;
	volumePreviousOrigin_ = origin;
	volumeHistoryValid_ = true;
}

} // namespace Engine
