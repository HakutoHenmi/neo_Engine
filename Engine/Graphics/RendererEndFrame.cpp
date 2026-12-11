// RendererEndFrame.cpp
// フレームの終わりの合成と表示・流体の計測・カメラと光の設定。
#include "RendererShared.h"

using Microsoft::WRL::ComPtr;
using namespace DirectX;

namespace Engine {

void Renderer::EndFrame() {
	FlushPaintUploads();
	const uint32_t fi = window_->FrameIndex();
	auto outputViewport = viewport_;
	auto outputScissor = scissor_;
	if (sceneWidth_ != WindowDX::kW || sceneHeight_ != WindowDX::kH) {
		viewport_ = {0, 0, float(sceneWidth_), float(sceneHeight_), 0, 1};
		scissor_ = {0, 0, LONG(sceneWidth_), LONG(sceneHeight_)};
	}

	static int dbgFrameCounter = 0;
	if (dbgFrameCounter++ < 5) { // 最初の数フレームだけログ出力
		std::string s = "[RendererDebug] Frame " + std::to_string(dbgFrameCounter) + ":\n";
		s += "  CameraPos=(" + std::to_string(cbFrame_.cameraPos.x) + ", " + std::to_string(cbFrame_.cameraPos.y) +
		     ", " + std::to_string(cbFrame_.cameraPos.z) + ")\n";
		s += "  DrawCalls=" + std::to_string(drawCalls_.size()) +
		     ", InstancedDrawCalls=" + std::to_string(instancedDrawCalls_.size()) + "\n";
		s += "  PostProcess Enabled=" + std::to_string(framePPEnabled_) + "\n";
		bool hasPso = psoPP_ ? true : false;
		s += "  psoPP_ exists=" + std::to_string(hasPso) + "\n";

		OutputDebugStringA(s.c_str());
		FILE* f = nullptr;
		fopen_s(&f, "black_screen_log.txt", "a");
		if (f) {
			fputs(s.c_str(), f);
			fclose(f);
		}
	}

	// ライトとカメラの両方の視点より前に、シミュレーションと再構成を 1 回だけ行う。
	PrepareGPUFluidFrame();

	// ====== 0. シャドウ行列の計算 ======
	// cbFrameAddr_ が 0 の場合、ダミーの CBFrame を割り当てる (Device Removed対策)
	if (cbFrameAddr_ == 0) {
		CBFrame dummyCb{};
		uint32_t dummyOff = upload_[fi].Allocate(sizeof(CBFrame), 256);
		if (dummyOff != UINT32_MAX) {
			std::memcpy(upload_[fi].mapped + dummyOff, &dummyCb, sizeof(CBFrame));
			cbFrameAddr_ = upload_[fi].buffer->GetGPUVirtualAddress() + dummyOff;
		}
	}

	Matrix4x4 lightVP = Matrix4x4::Identity();
	if (lightCB_.dirLights[0].enabled) {
		Vector3 ldir = lightCB_.dirLights[0].direction;
		Vector3 target = cbFrame_.cameraPos;
		if (shadowLead_ > 0) { // マップの中心を、カメラの水平の視線方向に沿って前方へ置く。
			float fx = cbFrame_.view.m[0][2], fz = cbFrame_.view.m[2][2], fl = std::sqrt(fx * fx + fz * fz);
			if (fl > 1e-4f) {
				target.x += fx / fl * shadowExtent_ * shadowLead_;
				target.z += fz / fl * shadowExtent_ * shadowLead_;
			}
		}
		const float back = shadowDepth_ * .5f;
		Vector3 pos = {target.x - ldir.x * back, target.y - ldir.y * back, target.z - ldir.z * back};

		DirectX::XMVECTOR pObj = DirectX::XMLoadFloat3(reinterpret_cast<const DirectX::XMFLOAT3*>(&pos));
		DirectX::XMVECTOR tObj = DirectX::XMLoadFloat3(reinterpret_cast<const DirectX::XMFLOAT3*>(&target));
		DirectX::XMVECTOR uObj = DirectX::XMVectorSet(0, 1, 0, 0);
		if (std::abs(ldir.y) > 0.999f)
			uObj = DirectX::XMVectorSet(1, 0, 0, 0);
		DirectX::XMMATRIX vMat = DirectX::XMMatrixLookAtLH(pObj, tObj, uObj);
		// 追従カメラが動いても、平行光源のマップをテクセルの格子に合わせて安定させる。
		const float shadowTexel = shadowExtent_ / kShadowMapSize;
		vMat.r[3] =
		    DirectX::XMVectorSetX(vMat.r[3], std::round(DirectX::XMVectorGetX(vMat.r[3]) / shadowTexel) * shadowTexel);
		vMat.r[3] =
		    DirectX::XMVectorSetY(vMat.r[3], std::round(DirectX::XMVectorGetY(vMat.r[3]) / shadowTexel) * shadowTexel);
		DirectX::XMMATRIX pMat = DirectX::XMMatrixOrthographicLH(shadowExtent_, shadowExtent_, 1.0f, shadowDepth_);
		lightVP = XMToM4(vMat * pMat);
		lightCB_.shadowMatrix = lightVP;
	}

	// ====== 1. シャドウパス ======
	if (shadowMap_) {
		BeginFluidProfile(SceneryShadow);
		auto b = CD3DX12_RESOURCE_BARRIER::Transition(
		    shadowMap_.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_DEPTH_WRITE);
		list_->ResourceBarrier(1, &b);

		list_->ClearDepthStencilView(shadowDsv_, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);
		list_->OMSetRenderTargets(0, nullptr, FALSE, &shadowDsv_);

		D3D12_VIEWPORT svp = {0.0f, 0.0f, float(kShadowMapSize), float(kShadowMapSize), 0.0f, 1.0f};
		D3D12_RECT ssc = {0, 0, LONG(kShadowMapSize), LONG(kShadowMapSize)};
		list_->RSSetViewports(1, &svp);
		list_->RSSetScissorRects(1, &ssc);

		CBFrame scb = cbFrame_;
		scb.viewProj = lightVP;
		uint32_t off = upload_[fi].Allocate(sizeof(CBFrame), 256);
		std::memcpy(upload_[fi].mapped + off, &scb, sizeof(CBFrame));
		D3D12_GPU_VIRTUAL_ADDRESS sCbAddr = upload_[fi].buffer->GetGPUVirtualAddress() + off;

		list_->SetGraphicsRootSignature(rootSig3D_.Get());

		// 通常の影のパス
		for (const auto& dc : drawCalls_) {
			if (dc.isParticle || !CastsOpaqueShadow(dc.shaderName))
				continue;

			auto* model = GetModel(dc.mesh);
			if (!model)
				continue;

			bool cutout = dc.shaderName == "MeadowGrass" && !dc.isSkinned;
			list_->SetPipelineState(
			    cutout ? shadowCutoutPso_.Get() : (dc.isSkinned ? shadowSkinPso_.Get() : shadowPso_.Get()));
			if (cutout)
				list_->SetGraphicsRootDescriptorTable(3, textures_[dc.tex < textures_.size() ? dc.tex : 0].srvGpu);
			list_->SetGraphicsRootConstantBufferView(0, sCbAddr);

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4324)
#endif
			// 1 つの物を描くときにシェーダーへ渡す定数 (ワールド行列・色・反射)
			struct alignas(256) CBObj {
				Matrix4x4 world;
				float color[4];
				float reflectivity;
				uint32_t useCubemap;
				float pad[2];
			};
#ifdef _MSC_VER
#pragma warning(pop)
#endif
			CBObj objCb{};
			objCb.world = dc.worldMatrix;
			objCb.reflectivity = dc.reflectivity;
			objCb.useCubemap = dc.useCubemap ? 1 : 0;
			uint32_t oOff = upload_[fi].Allocate(sizeof(CBObj), 256);
			std::memcpy(upload_[fi].mapped + oOff, &objCb, sizeof(CBObj));
			list_->SetGraphicsRootConstantBufferView(1, upload_[fi].buffer->GetGPUVirtualAddress() + oOff);

			// 未バインドによるDevice Removed防止 (InstanceData SRV)
			list_->SetGraphicsRootShaderResourceView(6, upload_[fi].buffer->GetGPUVirtualAddress() + oOff);

			if (dc.isSkinned) {
				// スキンメッシュのボーンの行列 (最大 128 本)
				struct CBBone {
					Matrix4x4 bones[128];
				};
				CBBone boneData{};
				size_t count = (std::min)(dc.bones.size(), size_t(128));
				std::memcpy(boneData.bones, dc.bones.data(), count * sizeof(Matrix4x4));
				uint32_t bOff = upload_[fi].Allocate(sizeof(CBBone), 256);
				std::memcpy(upload_[fi].mapped + bOff, &boneData, sizeof(CBBone));
				list_->SetGraphicsRootConstantBufferView(4, upload_[fi].buffer->GetGPUVirtualAddress() + bOff);
			} else {
				list_->SetGraphicsRootConstantBufferView(4, upload_[fi].buffer->GetGPUVirtualAddress() + oOff);
			}

			model->Draw(list_, 3, !cutout);
			++sceneryLodStats_.shadowDraws;
			sceneryLodStats_.shadowAllIndices += model->GetIndexCount();
		}

		// インスタンス描画の影のパス
		for (const auto& idc : instancedDrawCalls_) {
			if (!CastsOpaqueShadow(idc.shaderName))
				continue;

			auto* model = GetModel(idc.mesh);
			if (!model || idc.instances.empty())
				continue;
			std::vector<InstanceData> visible;
			const auto* shadowInstances = &idc.instances;
			if (sceneryOptimized_ && CullableInstances(idc.shaderName)) {
				for (const auto& instance : idc.instances)
					if (SceneryVisible(idc.mesh, instance.world, lightVP))
						visible.push_back(instance);
				shadowInstances = &visible;
				if (visible.empty())
					continue;
			}

			bool cutout = idc.shaderName == "MeadowGrass";
			if (idc.shaderName == "EnvironmentSurface" || cutout || idc.shaderName == "MeadowGround")
				sceneryLodStats_.shadowIndices += uint64_t(model->GetIndexCount()) * shadowInstances->size();
			list_->SetPipelineState(cutout ? shadowInstancedCutoutPso_.Get() : shadowInstancedPso_.Get());
			list_->SetGraphicsRootSignature(rootSig3D_.Get());
			if (cutout)
				list_->SetGraphicsRootDescriptorTable(3, textures_[idc.tex < textures_.size() ? idc.tex : 0].srvGpu);
			list_->SetGraphicsRootConstantBufferView(0, sCbAddr);

			uint32_t dataSize = static_cast<uint32_t>(sizeof(InstanceData) * shadowInstances->size());
			uint32_t offset = upload_[fi].Allocate(dataSize, 256);
			if (offset != UINT32_MAX) {
				std::memcpy(upload_[fi].mapped + offset, shadowInstances->data(), dataSize);
				list_->SetGraphicsRootShaderResourceView(6, upload_[fi].buffer->GetGPUVirtualAddress() + offset);
				model->DrawInstanced(list_, static_cast<uint32_t>(shadowInstances->size()), 3, !cutout);
				++sceneryLodStats_.shadowInstancedCalls;
				sceneryLodStats_.shadowInstances += uint32_t(shadowInstances->size());
				sceneryLodStats_.shadowAllIndices += uint64_t(model->GetIndexCount()) * shadowInstances->size();
			}
		}

		EndFluidProfile(SceneryShadow);
		// 流体の影を落とす
		if (isGPUFluidReady_ && gpuFluidActiveParticleCount_ > 0) {
			BeginFluidProfile(FluidShadow);
			if (volumeFrameSettings_)
				DrawFluidVolumeShadow(lightVP);
			else {
				list_->SetGraphicsRootSignature(rootSig3D_.Get());
				list_->SetGraphicsRootConstantBufferView(0, sCbAddr);
				DrawGPUFluidShadow();
			}
			EndFluidProfile(FluidShadow);
		}

		b = CD3DX12_RESOURCE_BARRIER::Transition(
		    shadowMap_.Get(), D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
		list_->ResourceBarrier(1, &b);
	}

	// ====== 2. メインパス (Color + Depth) ======
	// バリア遷移
	std::vector<D3D12_RESOURCE_BARRIER> mainBars;
	if (ppSceneState_ != D3D12_RESOURCE_STATE_RENDER_TARGET) {
		mainBars.push_back(CD3DX12_RESOURCE_BARRIER::Transition(
		    ppSceneColor_.Get(), ppSceneState_, D3D12_RESOURCE_STATE_RENDER_TARGET));
		ppSceneState_ = D3D12_RESOURCE_STATE_RENDER_TARGET;
	}
	if (ppDepthState_ != D3D12_RESOURCE_STATE_DEPTH_WRITE) {
		mainBars.push_back(
		    CD3DX12_RESOURCE_BARRIER::Transition(ppSceneDepth_.Get(), ppDepthState_, D3D12_RESOURCE_STATE_DEPTH_WRITE));
		ppDepthState_ = D3D12_RESOURCE_STATE_DEPTH_WRITE;
	}
	if (!mainBars.empty()) {
		list_->ResourceBarrier((UINT)mainBars.size(), mainBars.data());
	}

	list_->OMSetRenderTargets(1, &ppRtv_, FALSE, &ppDepthDsv_);

	list_->ClearRenderTargetView(ppRtv_, kPPSceneClearColor, 0, nullptr);
	list_->ClearDepthStencilView(ppDepthDsv_, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

	list_->RSSetViewports(1, &viewport_);
	list_->RSSetScissorRects(1, &scissor_);

	// Distortion オブジェクトの事前集約 (Mesh-Texture のペアごとに InstanceData をまとめる)
	struct DistortionKey {
		MeshHandle mesh;
		TextureHandle tex;
		bool operator<(const DistortionKey& o) const {
			if (mesh != o.mesh)
				return mesh < o.mesh;
			return tex < o.tex;
		}
	};
	std::map<DistortionKey, std::vector<InstanceData>> aggregatedJobs;

	for (const auto& dc : drawCalls_) {
		if (dc.shaderName == "Distortion") {
			InstanceData id;
			id.world = dc.worldMatrix;
			id.color = dc.color;
			id.uvScaleOffset = dc.uvScaleOffset;
			aggregatedJobs[{dc.mesh, dc.tex}].push_back(id);
		}
	}
	for (auto it = instancedDrawCalls_.begin(); it != instancedDrawCalls_.end();) {
		if (it->shaderName == "Distortion") {
			auto& target = aggregatedJobs[{it->mesh, it->tex}];
			target.insert(target.end(), it->instances.begin(), it->instances.end());
			it = instancedDrawCalls_.erase(it);
		} else
			++it;
	}

	FlushDrawCalls();

	// FlushDrawCalls 直後（通常の不透明/透過描画が終わった後）にカスタム描画ジョブを実行する
	if (customDrawJob_) {
		customDrawJob_(list_);
		customDrawJob_ = nullptr;
	}

	// 空間のゆがみ (Distortion) パス (一括インスタンス描画)
	if (!aggregatedJobs.empty()) {
		if (ppSceneColor_ && backdropColor_) {
			auto b1 = CD3DX12_RESOURCE_BARRIER::Transition(
			    ppSceneColor_.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_SOURCE);
			auto b2 = CD3DX12_RESOURCE_BARRIER::Transition(
			    backdropColor_.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
			D3D12_RESOURCE_BARRIER bars[] = {b1, b2};
			list_->ResourceBarrier(2, bars);
			list_->CopyResource(backdropColor_.Get(), ppSceneColor_.Get());
			auto b3 = CD3DX12_RESOURCE_BARRIER::Transition(
			    ppSceneColor_.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
			auto b4 = CD3DX12_RESOURCE_BARRIER::Transition(
			    backdropColor_.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
			D3D12_RESOURCE_BARRIER bars2[] = {b3, b4};
			list_->ResourceBarrier(2, bars2);
			ppSceneState_ = D3D12_RESOURCE_STATE_RENDER_TARGET;
		}

		if (ppSceneColor_ && backdropColor_) {
			list_->OMSetRenderTargets(1, &ppRtv_, FALSE, &ppDepthDsv_);
			list_->SetGraphicsRootSignature(rootSigDistortion_.Get());
			list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
			list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);
			list_->SetGraphicsRootConstantBufferView(1, cbFrameAddr_);
			list_->RSSetViewports(1, &viewport_);

			uint32_t bIdx = AllocateDynamicSrvIndex(1);
			if (bIdx != UINT32_MAX) {
				D3D12_CPU_DESCRIPTOR_HANDLE bDest = window_->SRV_CPU((int)bIdx);
				dev_->CopyDescriptorsSimple(1, bDest, backdropSrvCpuMaster_, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
				list_->SetGraphicsRootDescriptorTable(2, window_->SRV_GPU((int)bIdx));
			}

			for (auto& pair : aggregatedJobs) {
				const auto& key = pair.first;
				const auto& instances = pair.second;
				auto* model = GetModel(key.mesh);
				if (!model || instances.empty())
					continue;
				if (pipelines_.count("Distortion")) {
					list_->SetPipelineState(pipelines_["Distortion"].Get());
				} else
					continue;

				uint32_t sIdx = AllocateDynamicSrvIndex(1);
				if (sIdx != UINT32_MAX) {
					D3D12_CPU_DESCRIPTOR_HANDLE dest = window_->SRV_CPU((int)sIdx);
					// マスター記述子をソースにする
					D3D12_CPU_DESCRIPTOR_HANDLE src = (key.tex < textures_.size() && textures_[key.tex].res)
					                                      ? textures_[key.tex].srvCpuMaster
					                                      : textures_[0].srvCpuMaster;
					dev_->CopyDescriptorsSimple(1, dest, src, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
					list_->SetGraphicsRootDescriptorTable(3, window_->SRV_GPU((int)sIdx));

					uint32_t dataSize = static_cast<uint32_t>(sizeof(InstanceData) * instances.size());
					uint32_t offset = upload_[fi].Allocate(dataSize, 256);
					if (offset != UINT32_MAX) {
						std::memcpy(upload_[fi].mapped + offset, instances.data(), dataSize);
						list_->SetGraphicsRootShaderResourceView(
						    4, upload_[fi].buffer->GetGPUVirtualAddress() + offset);
						auto vbv = model->GetVBV();
						auto ibv = model->GetIBV();
						list_->IASetVertexBuffers(0, 1, &vbv);
						list_->IASetIndexBuffer(&ibv);
						list_->DrawIndexedInstanced(model->GetIndexCount(), (uint32_t)instances.size(), 0, 0, 0);
					}
				}
			}
		}
	}

	// --- 1. Color+Depth を PIXEL_SHADER_RESOURCE に遷移 ---
	std::vector<D3D12_RESOURCE_BARRIER> postBars;
	if (ppSceneState_ != D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE) {
		postBars.push_back(CD3DX12_RESOURCE_BARRIER::Transition(
		    ppSceneColor_.Get(), ppSceneState_, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE));
		ppSceneState_ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
	}
	if (ppDepthState_ != D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE) {
		postBars.push_back(CD3DX12_RESOURCE_BARRIER::Transition(
		    ppSceneDepth_.Get(), ppDepthState_, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE));
		ppDepthState_ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
	}
	if (!postBars.empty()) {
		list_->ResourceBarrier((UINT)postBars.size(), postBars.data());
	}
	postColorSrv_ = ppSrvGpu_;
	viewport_ = outputViewport;
	scissor_ = outputScissor;
	if (!rtLightingRendered_)
		rtLightingHistoryValid_ = false;
	rtLightingRendered_ = false;
	const bool temporalScene =
	    sceneCameraSet_ && frameDrawCalls_ > 0 && framePPEnabled_ && psoPP_.Get() == pipelines_["ChronoFocus"].Get();
	bool rtReady = temporalScene &&
	               (graphicsSettings_.rtShadows || graphicsSettings_.rtReflections || graphicsSettings_.rtIndirect) &&
	               RenderRtShadows_(fi);
	rtShadowRendered_ = rtReady && graphicsSettings_.rtShadows;
	// DLSS では、AO と RT 影はジッター付きの入力に入れておく必要がある。アップスケール後にかけると
	// フレームごとのジッターに合わせて動き (物が震えて見える)、地面との接地部分に
	// 描画解像度の階段状のギザギザが残る。
	const bool aoEnabled = temporalScene && graphicsSettings_.ambientOcclusion > .001f;
	bool occlusionBeforeDlss = false;
	if (dlssActive_ && temporalScene) {
		if (aoEnabled)
			RenderGtao_(fi);
		occlusionBeforeDlss = RenderOcclusionComposite_(fi, aoEnabled, rtShadowRendered_);
	}
	if (dlssActive_ && temporalScene) {
		dlssHistoryValid_ = EvaluateDlss_(fi);
		if (dlssHistoryValid_)
			postColorSrv_ = dlssOutput_.srv;
		else if (!SupportsDlss())
			dlssActive_ = false;
	} else
		dlssHistoryValid_ = false;

	// --- 2. finalSceneColor_ をRenderTargetStateに遷移し描画 ---
	if (!occlusionBeforeDlss && framePPEnabled_ && psoPP_.Get() == pipelines_["ChronoFocus"].Get() &&
	    graphicsSettings_.ambientOcclusion > .001f)
		RenderGtao_(fi);
	if (framePPEnabled_ && psoPP_.Get() == pipelines_["ChronoFocus"].Get() && graphicsSettings_.bloom > .001f)
		RenderHdrBloom_(fi);
	if (finalSceneState_ != D3D12_RESOURCE_STATE_RENDER_TARGET) {
		auto b = CD3DX12_RESOURCE_BARRIER::Transition(
		    finalSceneColor_.Get(), finalSceneState_, D3D12_RESOURCE_STATE_RENDER_TARGET);
		list_->ResourceBarrier(1, &b);
		finalSceneState_ = D3D12_RESOURCE_STATE_RENDER_TARGET;
	}

	auto rtvFinal = finalRtv_;
	list_->OMSetRenderTargets(1, &rtvFinal, FALSE, nullptr);
	list_->ClearRenderTargetView(rtvFinal, kFinalSceneClearColor, 0, nullptr);

	if (framePPEnabled_) {
		list_->SetPipelineState(psoPP_.Get());
	} else {
		list_->SetPipelineState(psoCopy_.Get());
	}
	list_->SetGraphicsRootSignature(rootSigPP_.Get());
	list_->RSSetViewports(1, &viewport_);
	list_->RSSetScissorRects(1, &scissor_);

	ID3D12DescriptorHeap* heaps[] = {srvHeap_};
	list_->SetDescriptorHeaps(1, heaps);

	if (framePPEnabled_) {
		ppParams_.time += 1.0f / 60.0f;
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4324)
#endif
		// ポストエフェクトのシェーダーに渡す定数 (ノイズ・歪み・色ずれ・周辺減光など)
		struct alignas(256) CBPost {
			float time;
			float noiseStrength;
			float distortion;
			float chromaShift;
			float vignette;
			float scanline;
			float san;
			float pad0;
			float dofFocus, dofRange, dofStrength, dofNear;
			float dofFar, texelX, texelY, dofBossDepth;
			float bloom, lensFlare, grading, ambientOcclusion;
			float motionBlur, exposure, projectionX, projectionY;
			float useFluidDepth, rtStrength, rtReflection, rtIndirect;
			Matrix4x4 inverseViewProjection, previousViewProjection;
		};
#ifdef _MSC_VER
#pragma warning(pop)
#endif
		CBPost cb{};
		static_assert(
		    sizeof(CBPost) == 256 && offsetof(CBPost, inverseViewProjection) == 112, "Post shader layout mismatch");
		cb.time = ppParams_.time;
		cb.noiseStrength = ppParams_.noiseStrength;
		cb.distortion = ppParams_.distortion;
		cb.chromaShift = ppParams_.chromaShift;
		cb.vignette = ppParams_.vignette;
		cb.scanline = ppParams_.scanline;
		cb.san = ppParams_.san;
		cb.pad0 = ppParams_.grow;
		cb.dofFocus = ppParams_.dofFocus;
		cb.dofRange = ppParams_.dofRange;
		cb.dofStrength = ppParams_.dofStrength;
		// 透視投影行列から、カメラの実際のクリップ面を求め直す。
		float projA = cbFrame_.proj.m[2][2], projB = cbFrame_.proj.m[3][2];
		cb.dofNear = std::abs(projB / (std::max)(.000001f, projA));
		cb.dofFar = std::abs(projB / (std::abs(projA - 1) > .000001f ? projA - 1 : .000001f));
		cb.texelX = 1.f / (std::max)(1.f, viewport_.Width);
		cb.texelY = 1.f / (std::max)(1.f, viewport_.Height);
		cb.dofBossDepth = ppParams_.dofBossDepth;
		cb.dofStrength *= graphicsSettings_.dof;
		cb.bloom = graphicsSettings_.bloom;
		cb.lensFlare = graphicsSettings_.lensFlare;
		cb.grading = graphicsSettings_.grading;
		cb.ambientOcclusion = graphicsSettings_.ambientOcclusion;
		cb.exposure = graphicsSettings_.exposure;
		auto cameraDelta = cbFrame_.cameraPos - previousPostCamera_;
		float cameraTravel =
		    std::sqrt(cameraDelta.x * cameraDelta.x + cameraDelta.y * cameraDelta.y + cameraDelta.z * cameraDelta.z);
		// カメラのぼかしは演出用の導入 / ボスのカットだけのもの。戦闘中の床の細部は
		// プレイヤーがカメラを回したり動かしたりしてもくっきりさせておく。
		cb.motionBlur =
		    postHistoryValid_ && cameraTravel < 40 && ppParams_.cinematicCamera ? graphicsSettings_.motionBlur : 0;
		cb.projectionX = cbFrame_.proj.m[0][0];
		cb.projectionY = cbFrame_.proj.m[1][1];
		cb.useFluidDepth = volumeSurfaceDepth_ && gpuFluidCoreMode_ >= 4 && fluidVolumeDebugMode_ == 0 ? 1.f : 0.f;
		cb.rtStrength = rtShadowRendered_ ? .35f : 0.f;
		if (occlusionBeforeDlss)
			cb.ambientOcclusion = cb.rtStrength = 0; // すでに DLSS の入力に入っている。
		// RT の放射輝度は、DLSS・ブルーム・被写界深度より前にすでに HDR のシーンに入っている。
		cb.rtReflection = cb.rtIndirect = 0;
		cb.inverseViewProjection = XMToM4(InverseCameraViewProjection(M4ToXM(cbFrame_.view), M4ToXM(cbFrame_.proj)));
		cb.previousViewProjection = postHistoryValid_ ? previousPostViewProjection_ : cbFrame_.viewProj;

		const uint32_t off = upload_[fi].Allocate(sizeof(CBPost), 256);
		if (off != UINT32_MAX) {
			std::memcpy(upload_[fi].mapped + off, &cb, sizeof(CBPost));
			const D3D12_GPU_VIRTUAL_ADDRESS cbAddr = upload_[fi].buffer->GetGPUVirtualAddress() + off;
			list_->SetGraphicsRootConstantBufferView(0, cbAddr);
		} else {
			// アロケーション失敗時は cbFrameAddr_ を代用してバインド漏れ（Device Removed）を防ぐ
			list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);
		}
	} else {
		// オブジェクト用定数を確保できない場合は、フレーム定数を共用する。
		list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);
	}

	list_->SetGraphicsRootDescriptorTable(1, postColorSrv_);
	// 未初期化(0)の場合はダミーとして ppSrvGpu_ をバインドし、無効なSRVやTextureCubeがバインドされてDevice Hung(0x887A0006)になるのを防ぐ
	const bool cinematicPost = psoPP_.Get() == pipelines_["ChronoFocus"].Get();
	list_->SetGraphicsRootDescriptorTable(
	    2, cinematicPost && cinematicLut_ ? GetTextureSrvGpu(cinematicLut_)
	                                      : (sumiEPaperTex_ ? GetTextureSrvGpu(sumiEPaperTex_) : ppSrvGpu_));
	list_->SetGraphicsRootDescriptorTable(
	    3, cinematicPost ? gtaoTarget_.srv : (sumiEVignetteTex_ ? GetTextureSrvGpu(sumiEVignetteTex_) : ppSrvGpu_));
	// ポストプロセスの深度テクスチャを t3 にバインドする。
	list_->SetGraphicsRootDescriptorTable(4, ppDepthSrvGpu_);
	list_->SetGraphicsRootDescriptorTable(5, cinematicPost ? bloomUp_[0].srv : ppSrvGpu_);
	list_->SetGraphicsRootDescriptorTable(
	    6, cinematicPost && volumeSurfaceDepth_ && gpuFluidCoreMode_ >= 4 && fluidVolumeDebugMode_ == 0
	           ? volumeSurfaceDepthSrv_
	           : ppDepthSrvGpu_);

	list_->SetGraphicsRootDescriptorTable(7, rtShadowRendered_ ? rtShadowTarget_.srv : ppSrvGpu_);
	list_->SetGraphicsRootDescriptorTable(8, rtLightingRendered_ ? rtReflectionTarget_.srv : ppSrvGpu_);
	list_->SetGraphicsRootDescriptorTable(9, rtLightingRendered_ ? rtIndirectTarget_.srv : ppSrvGpu_);
	list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	list_->DrawInstanced(3, 1, 0, 0);
	previousPostViewProjection_ = cbFrame_.viewProj;
	previousPostCamera_ = cbFrame_.cameraPos;
	postHistoryValid_ = temporalScene;
	previousTemporalViewProjection_ = unjitteredViewProjection_;
	++temporalFrame_;

	// エディタの Game ビューにも UI が映るよう、ポストプロセス適用後のテクスチャに UI を描く。
	FlushSprites();
	FlushText();
	FlushOverlayQueue();

	if (finalSceneState_ != D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE) {
		auto b = CD3DX12_RESOURCE_BARRIER::Transition(
		    finalSceneColor_.Get(), finalSceneState_, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
		list_->ResourceBarrier(1, &b);
		finalSceneState_ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
	}

	ID3D12Resource* backBuffer = window_->GetCurrentBackBufferResource();
	auto br = CD3DX12_RESOURCE_BARRIER::Transition(
	    backBuffer, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
	list_->ResourceBarrier(1, &br);

	auto rtvBack = window_->GetCurrentRTV();
	list_->OMSetRenderTargets(1, &rtvBack, FALSE, nullptr);
	const float bgClearColor[] = {0.06f, 0.06f, 0.06f, 1.0f};
	list_->ClearRenderTargetView(rtvBack, bgClearColor, 0, nullptr);

	D3D12_VIEWPORT fullVP = {0.0f, 0.0f, static_cast<float>(window_->kW), static_cast<float>(window_->kH), 0.0f, 1.0f};
	D3D12_RECT fullScissor = {0, 0, static_cast<LONG>(window_->kW), static_cast<LONG>(window_->kH)};
	list_->RSSetViewports(1, &fullVP);
	list_->RSSetScissorRects(1, &fullScissor);

	list_->SetPipelineState(psoCopy_.Get());
	list_->SetGraphicsRootSignature(rootSigPP_.Get());
	// このフレームの定数バッファをコピー用パスにも渡す。
	list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);
	list_->SetGraphicsRootDescriptorTable(1, finalSrvGpu_);

	// 未バインドによるDevice Removed防止 (t1 ... t5)
	list_->SetGraphicsRootDescriptorTable(2, textures_[0].srvGpu);
	list_->SetGraphicsRootDescriptorTable(3, textures_[0].srvGpu);
	list_->SetGraphicsRootDescriptorTable(4, textures_[0].srvGpu);
	list_->SetGraphicsRootDescriptorTable(5, textures_[0].srvGpu);
	list_->SetGraphicsRootDescriptorTable(6, textures_[0].srvGpu);

	list_->DrawInstanced(3, 1, 0, 0);
	EndFluidProfile(SceneRender);
	ResolveFluidProfile(fi);
}

void Renderer::InitFluidProfiler() {
	uint64_t frequency = 0;
	if (!queue_ || FAILED(queue_->GetTimestampFrequency(&frequency)) || !frequency)
		return;
	D3D12_QUERY_HEAP_DESC queryDesc{};
	queryDesc.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
	queryDesc.Count = kFrameCount * kFluidProfileStageCount * 2;
	if (FAILED(dev_->CreateQueryHeap(&queryDesc, IID_PPV_ARGS(&fluidProfilerQueries_))))
		return;
	auto heap = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_READBACK);
	auto buffer = CD3DX12_RESOURCE_DESC::Buffer(sizeof(uint64_t) * kFluidProfileStageCount * 2);
	for (auto& readback : fluidProfilerReadback_) {
		if (FAILED(dev_->CreateCommittedResource(
		        &heap, D3D12_HEAP_FLAG_NONE, &buffer, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
		        IID_PPV_ARGS(&readback)))) {
			fluidProfilerQueries_.Reset();
			for (auto& resource : fluidProfilerReadback_)
				resource.Reset();
			return;
		}
	}
	fluidProfilerFrequency_ = frequency;
	fluidProfilerAvailable_ = true;
	fluidProfileStats_.available = true;
}

void Renderer::BeginFluidProfile(FluidProfileStage stage) {
	if (!fluidProfilerEnabled_ || !fluidProfilerAvailable_)
		return;
	const UINT index = (window_->FrameIndex() * kFluidProfileStageCount + stage) * 2;
	list_->EndQuery(fluidProfilerQueries_.Get(), D3D12_QUERY_TYPE_TIMESTAMP, index);
}

void Renderer::EndFluidProfile(FluidProfileStage stage) {
	if (!fluidProfilerEnabled_ || !fluidProfilerAvailable_)
		return;
	const UINT fi = window_->FrameIndex();
	const UINT index = (fi * kFluidProfileStageCount + stage) * 2 + 1;
	list_->EndQuery(fluidProfilerQueries_.Get(), D3D12_QUERY_TYPE_TIMESTAMP, index);
	fluidProfilerFrames_[fi].used[stage] = true;
}

void Renderer::ResolveFluidProfile(uint32_t frameIndex) {
	if (!fluidProfilerEnabled_ || !fluidProfilerAvailable_)
		return;
	auto& frame = fluidProfilerFrames_[frameIndex];
	for (UINT stage = 0; stage < kFluidProfileStageCount; ++stage) {
		if (!frame.used[stage])
			continue;
		const UINT index = (frameIndex * kFluidProfileStageCount + stage) * 2;
		list_->ResolveQueryData(
		    fluidProfilerQueries_.Get(), D3D12_QUERY_TYPE_TIMESTAMP, index, 2, fluidProfilerReadback_[frameIndex].Get(),
		    stage * 2 * sizeof(uint64_t));
		frame.pending = true;
	}
}

void Renderer::CollectFluidProfile(uint32_t frameIndex) {
	if (!fluidProfilerAvailable_)
		return;
	if (fluidProfileStats_.valid && fluidProfileStats_.framesSinceSample < UINT32_MAX)
		++fluidProfileStats_.framesSinceSample;
	auto& frame = fluidProfilerFrames_[frameIndex];
	if (frame.pending) {
		D3D12_RANGE readRange{0, sizeof(uint64_t) * kFluidProfileStageCount * 2};
		uint64_t* ticks = nullptr;
		if (SUCCEEDED(fluidProfilerReadback_[frameIndex]->Map(0, &readRange, reinterpret_cast<void**>(&ticks)))) {
			FluidProfileSample sample{};
			for (UINT stage = 0; stage < kFluidProfileStageCount; ++stage) {
				if (frame.used[stage] && ticks[stage * 2 + 1] >= ticks[stage * 2]) {
					sample.ms[stage] = static_cast<float>(
					    (double(ticks[stage * 2 + 1] - ticks[stage * 2]) * 1000.0) / double(fluidProfilerFrequency_));
					if (stage < SceneRender)
						sample.totalMs += sample.ms[stage];
				}
			}
			D3D12_RANGE noWrites{0, 0};
			fluidProfilerReadback_[frameIndex]->Unmap(0, &noWrites);
			if (fluidProfilerHistoryCount_ == fluidProfilerHistory_.size()) {
				std::move(
				    fluidProfilerHistory_.begin() + 1, fluidProfilerHistory_.end(), fluidProfilerHistory_.begin());
				--fluidProfilerHistoryCount_;
			}
			fluidProfilerHistory_[fluidProfilerHistoryCount_++] = sample;
			auto& stats = fluidProfileStats_;
			stats.valid = true;
			stats.framesSinceSample = 0;
			stats.lastMs = sample.ms;
			stats.sampledStages = frame.used;
			stats.totalMs = sample.totalMs;
			stats.particleSlots = frame.particleSlots;
			stats.substeps = frame.substeps;
			stats.simulatedDtMs = frame.simulatedDtMs;
			stats.cpuSimulationMs = frame.cpuSimulationMs;
			stats.cpuVolumeMs = frame.cpuVolumeMs;
			stats.historyCount = fluidProfilerHistoryCount_;
			stats.averageMs.fill(0);
			stats.peakMs.fill(0);
			for (UINT i = 0; i < fluidProfilerHistoryCount_; ++i) {
				stats.totalHistory[i] = fluidProfilerHistory_[i].totalMs;
				for (UINT stage = 0; stage < kFluidProfileStageCount; ++stage) {
					stats.averageMs[stage] += fluidProfilerHistory_[i].ms[stage];
					stats.peakMs[stage] = (std::max)(stats.peakMs[stage], fluidProfilerHistory_[i].ms[stage]);
				}
			}
			for (auto& average : stats.averageMs)
				average /= fluidProfilerHistoryCount_;
		}
	}
	frame = FluidProfileFrame{};
}

void Renderer::SetCamera(const Camera& camera) {
	sceneCameraSet_ = true;
	cbFrame_.view = XMToM4(camera.View());
	cbFrame_.proj = XMToM4(camera.Proj());
	unjitteredProjection_ = cbFrame_.proj;
	unjitteredViewProjection_ = Matrix4x4::Multiply(cbFrame_.view, cbFrame_.proj);
	temporalJitter_ = {};
	if (dlssActive_) {
		auto halton = [](uint32_t index, uint32_t base) {
			float result = 0, weight = 1;
			while (index) {
				weight /= base;
				result += weight * (index % base);
				index /= base;
			}
			return result;
		};
		temporalJitter_ = {halton(temporalFrame_ % 32 + 1, 2) - .5f, halton(temporalFrame_ % 32 + 1, 3) - .5f};
		cbFrame_.proj.m[2][0] += temporalJitter_.x * 2 / sceneWidth_;
		cbFrame_.proj.m[2][1] -= temporalJitter_.y * 2 / sceneHeight_;
	}
	cbFrame_.viewProj = Matrix4x4::Multiply(cbFrame_.view, cbFrame_.proj);
	auto p = camera.Position();
	cbFrame_.cameraPos = Vector3{p.x, p.y, p.z};
}

void Renderer::SetAmbientColor(const Vector3& color) {
	lightCB_.ambientColor = color;
}
void Renderer::SetDirectionalLight(const Vector3& dir, const Vector3& color, bool enabled) {
	lightCB_.dirLights[0].direction = dir;
	lightCB_.dirLights[0].color = color;
	lightCB_.dirLights[0].enabled = enabled ? 1 : 0;
}
void Renderer::SetPointLight(
    int index, const Vector3& pos, const Vector3& color, float range, const Vector3& atten, bool enabled) {
	if (index < 0 || index >= kMaxPointLights)
		return;
	lightCB_.pointLights[index].position = pos;
	lightCB_.pointLights[index].color = color;
	lightCB_.pointLights[index].range = range;
	lightCB_.pointLights[index].atten = atten;
	lightCB_.pointLights[index].enabled = enabled ? 1 : 0;
}
void Renderer::SetSpotLight(
    int index, const Vector3& pos, const Vector3& dir, const Vector3& color, float range, float innerCos,
    float outerCos, const Vector3& atten, bool enabled) {
	if (index < 0 || index >= kMaxSpotLights)
		return;
	lightCB_.spotLights[index].position = pos;
	lightCB_.spotLights[index].direction = dir;
	lightCB_.spotLights[index].color = color;
	lightCB_.spotLights[index].range = range;
	lightCB_.spotLights[index].innerCos = innerCos;
	lightCB_.spotLights[index].outerCos = outerCos;
	lightCB_.spotLights[index].atten = atten;
	lightCB_.spotLights[index].enabled = enabled ? 1 : 0;
}
void Renderer::SetAreaLight(
    int index, const Vector3& pos, const Vector3& color, float range, const Vector3& right, const Vector3& up,
    float halfW, float halfH, const Vector3& atten, bool enabled) {
	if (index < 0 || index >= kMaxAreaLights)
		return;
	lightCB_.areaLights[index].position = pos;
	lightCB_.areaLights[index].color = color;
	lightCB_.areaLights[index].range = range;
	lightCB_.areaLights[index].right = right;
	lightCB_.areaLights[index].up = up;
	lightCB_.areaLights[index].halfWidth = halfW;
	lightCB_.areaLights[index].halfHeight = halfH;

	XMVECTOR R = XMLoadFloat3(reinterpret_cast<const XMFLOAT3*>(&right));
	XMVECTOR U = XMLoadFloat3(reinterpret_cast<const XMFLOAT3*>(&up));
	XMVECTOR D = XMVector3Normalize(XMVector3Cross(R, U));
	XMStoreFloat3(reinterpret_cast<XMFLOAT3*>(&lightCB_.areaLights[index].direction), D);

	lightCB_.areaLights[index].atten = atten;
	lightCB_.areaLights[index].enabled = enabled ? 1 : 0;
}

uint32_t Renderer::AllocateSrvIndex(uint32_t count) {
	std::lock_guard<std::mutex> lock(srvMutex_);
	uint32_t idx = srvCursor_;
	srvCursor_ += count;
	return idx;
}

void Renderer::SnapshotSceneForRefraction(ID3D12GraphicsCommandList* list) {
	if (!list || !ppSceneColor_ || !backdropColor_) {
		return;
	}
	auto b1 =
	    CD3DX12_RESOURCE_BARRIER::Transition(ppSceneColor_.Get(), ppSceneState_, D3D12_RESOURCE_STATE_COPY_SOURCE);
	auto b2 = CD3DX12_RESOURCE_BARRIER::Transition(
	    backdropColor_.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
	D3D12_RESOURCE_BARRIER bars[] = {b1, b2};
	list->ResourceBarrier(2, bars);
	list->CopyResource(backdropColor_.Get(), ppSceneColor_.Get());
	auto b3 = CD3DX12_RESOURCE_BARRIER::Transition(
	    ppSceneColor_.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
	auto b4 = CD3DX12_RESOURCE_BARRIER::Transition(
	    backdropColor_.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
	D3D12_RESOURCE_BARRIER bars2[] = {b3, b4};
	list->ResourceBarrier(2, bars2);
	ppSceneState_ = D3D12_RESOURCE_STATE_RENDER_TARGET;
}

uint32_t Renderer::AllocateDynamicSrvIndex(uint32_t count) {
	if (count > srvDynamicEnd_ - srvDynamicCursor_) {
		return UINT32_MAX; // 溢れた
	}
	uint32_t idx = srvDynamicCursor_;
	srvDynamicCursor_ += count;
	return idx;
}

} // namespace Engine
