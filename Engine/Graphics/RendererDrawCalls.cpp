// RendererDrawCalls.cpp
// たまった描画の命令を GPU に出す (FlushDrawCalls)。
#include "RendererShared.h"

using Microsoft::WRL::ComPtr;
using namespace DirectX;

namespace Engine {

void Renderer::FlushDrawCalls() {
	// オブジェクトが無い場合も、Skybox を描いてから終了する。

	const uint32_t fi = window_->FrameIndex();

	cbFrameAddr_ = upload_[fi].buffer->GetGPUVirtualAddress() + upload_[fi].Allocate(sizeof(CBFrame), 256);
	std::memcpy(
	    upload_[fi].mapped + (cbFrameAddr_ - upload_[fi].buffer->GetGPUVirtualAddress()), &cbFrame_, sizeof(CBFrame));

	cbLightAddr_ = upload_[fi].buffer->GetGPUVirtualAddress() + upload_[fi].Allocate(sizeof(LightCB), 256);
	std::memcpy(
	    upload_[fi].mapped + (cbLightAddr_ - upload_[fi].buffer->GetGPUVirtualAddress()), &lightCB_, sizeof(LightCB));

	list_->SetGraphicsRootSignature(rootSig3D_.Get());
	list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);
	list_->SetGraphicsRootConstantBufferView(2, cbLightAddr_);
	if (shadowSrv_.ptr != 0) {
		list_->SetGraphicsRootDescriptorTable(5, shadowSrv_);
	}

	D3D12_GPU_DESCRIPTOR_HANDLE defaultSrv = textures_[0].srvGpu;

	// Skybox描画（最背面、全ドローコールの前）
	DrawSkybox();

	// RootSignatureを3D用に戻す（DrawSkyboxで変更されたため）
	list_->SetGraphicsRootSignature(rootSig3D_.Get());
	list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);
	list_->SetGraphicsRootConstantBufferView(2, cbLightAddr_);
	if (shadowSrv_.ptr != 0)
		list_->SetGraphicsRootDescriptorTable(5, shadowSrv_);

	// 環境マップ(t3)をバインド
	if (envMapSrvGpu_.ptr != 0) {
		list_->SetGraphicsRootDescriptorTable(7, envMapSrvGpu_);
	} else {
		list_->SetGraphicsRootDescriptorTable(7, textures_[0].srvGpu); // フォールバック (RootSig要件を満たすため)
	}

	// Skybox描画後にオブジェクトがなければ早期リターン
	if (drawCalls_.empty() && instancedDrawCalls_.empty() && instancedParticleDrawCalls_.empty() &&
	    liquidParticleDrawCalls_.empty() && !(isGPUFluidReady_ && gpuFluidActiveParticleCount_ > 0)) {
		FlushLines();
		return;
	}

	// カウンタに加算 (Skyboxや通常ドローコールの数)
	frameDrawCalls_ += 1; // Skybox用
	frameDrawCalls_ += static_cast<uint32_t>(drawCalls_.size());

	for (const auto& dc : drawCalls_) {
		if (dc.shaderName == "Distortion")
			continue; // 空間のゆがみは EndFrame で別途描画
		if (dc.shaderName == "Slime" || dc.shaderName == "SlimeNoFace" || dc.shaderName == "SlimeNoFaceNoDepth" ||
		    dc.shaderName == "Hologram" || dc.shaderName == "ForceField" || dc.shaderName == "Reflection" ||
		    dc.shaderName == "Glass" || dc.shaderName == "EnergyBeam" || dc.shaderName == "SlimeBeam" ||
		    dc.shaderName == "EnergyCylinder" || dc.shaderName == "Particle" || dc.shaderName == "ParticleAdditive" ||
		    dc.isParticle)
			continue;

		auto* model = GetModel(dc.mesh);
		if (!model)
			continue;

		ID3D12PipelineState* pso = pipelines_["Default"].Get();
		if (pipelines_.find(dc.shaderName) != pipelines_.end()) {
			pso = pipelines_[dc.shaderName].Get();
		}

		if (!pso)
			continue;
		list_->SetPipelineState(pso);

		bool useModelTex = false;
		list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);
		list_->SetGraphicsRootConstantBufferView(2, cbLightAddr_);
		if (shadowSrv_.ptr != 0) {
			list_->SetGraphicsRootDescriptorTable(5, shadowSrv_);
		}

		if (dc.shaderName == "EnhancedTerrain") {
			list_->SetGraphicsRootSignature(rootSigTerrain_.Get());
			list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);
			list_->SetGraphicsRootConstantBufferView(2, cbLightAddr_);

			// t0-t5: ディスクリプタテーブル
			uint32_t sIdx = AllocateDynamicSrvIndex(6);
			if (sIdx != UINT32_MAX) {
				D3D12_CPU_DESCRIPTOR_HANDLE dest = window_->SRV_CPU((int)sIdx);
				D3D12_GPU_DESCRIPTOR_HANDLE destGpu = window_->SRV_GPU((int)sIdx);
				for (int i = 0; i < 6; ++i) {
					Texture* texObj = &textures_[0];
					if (i == 0 && dc.tex < textures_.size())
						texObj = &textures_[dc.tex];
					else if (i > 0 && (i - 1) < (int)dc.extraTex.size() && dc.extraTex[i - 1] < textures_.size())
						texObj = &textures_[dc.extraTex[i - 1]];

					if (texObj && texObj->res) {
						D3D12_RESOURCE_DESC resDesc = texObj->res->GetDesc();
						D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
						srvDesc.Format = resDesc.Format;
						srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
						srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
						srvDesc.Texture2D.MipLevels = resDesc.MipLevels > 0 ? resDesc.MipLevels : 1;
						dev_->CreateShaderResourceView(texObj->res.Get(), &srvDesc, dest);
					}
					dest.ptr += srvInc_;
				}
				list_->SetGraphicsRootDescriptorTable(3, destGpu);
			}
			if (shadowSrv_.ptr != 0)
				list_->SetGraphicsRootDescriptorTable(4, shadowSrv_);
		} else {
			list_->SetGraphicsRootSignature(rootSig3D_.Get());
			BindPbrTextures_(dc.extraTex);
			list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);
			list_->SetGraphicsRootConstantBufferView(2, cbLightAddr_);
			if (shadowSrv_.ptr != 0)
				list_->SetGraphicsRootDescriptorTable(5, shadowSrv_);

			if (dc.useCubemap && envMapSrvGpu_.ptr != 0) {
				list_->SetGraphicsRootDescriptorTable(7, envMapSrvGpu_);
			} else {
				list_->SetGraphicsRootDescriptorTable(7, textures_[0].srvGpu);
			}

			if (dc.tex != 0 && dc.tex < textures_.size()) {
				list_->SetGraphicsRootDescriptorTable(3, textures_[dc.tex].srvGpu);
			} else if (model->HasTexture() && model->GetSrvGpu(0).ptr != 0) {
				useModelTex = true;
				list_->SetGraphicsRootDescriptorTable(3, model->GetSrvGpu(0));
			} else {
				list_->SetGraphicsRootDescriptorTable(3, textures_[0].srvGpu);
			}
		}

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
		CBObj ocb{};
		ocb.world = dc.worldMatrix;
		ocb.color[0] = dc.color.x;
		ocb.color[1] = dc.color.y;
		ocb.color[2] = dc.color.z;
		ocb.color[3] = dc.color.w;
		ocb.reflectivity = dc.reflectivity;
		ocb.useCubemap = dc.useCubemap ? 1 : 0;
		uint32_t oOff = upload_[fi].Allocate(sizeof(CBObj), 256);
		if (oOff != UINT32_MAX) {
			std::memcpy(upload_[fi].mapped + oOff, &ocb, sizeof(CBObj));
			auto gpuAddr = upload_[fi].buffer->GetGPUVirtualAddress() + oOff;
			list_->SetGraphicsRootConstantBufferView(1, gpuAddr);

			// 重要: EnhancedTerrain の場合は StructuredBuffer<InstanceData> (Slot 5) にもバインド
			if (dc.shaderName == "EnhancedTerrain") {
				list_->SetGraphicsRootShaderResourceView(5, gpuAddr);
			}

			// 通常の描画でも、InstanceData SRV (Slot 6) が未バインドにならないようダミーアドレスを設定
			if (dc.shaderName != "EnhancedTerrain") {
				list_->SetGraphicsRootShaderResourceView(6, gpuAddr);
			}
		}

		if (dc.shaderName != "EnhancedTerrain") {
			if (dc.isSkinned) {
				// スキンメッシュのボーンの行列 (最大 128 本)
				struct CBBone {
					Matrix4x4 bones[128];
				};
				auto boneData = std::make_unique<CBBone>();
				size_t count = (std::min)(dc.bones.size(), size_t(128));
				std::memcpy(boneData->bones, dc.bones.data(), count * sizeof(Matrix4x4));
				uint32_t bOff = upload_[fi].Allocate(sizeof(CBBone), 256);
				std::memcpy(upload_[fi].mapped + bOff, boneData.get(), sizeof(CBBone));
				list_->SetGraphicsRootConstantBufferView(4, upload_[fi].buffer->GetGPUVirtualAddress() + bOff);
			} else {
				list_->SetGraphicsRootConstantBufferView(4, upload_[fi].buffer->GetGPUVirtualAddress() + oOff);
			}
		}

		// トゥーン: アウトライン先行描画パス
		// Toon/ToonSkinning のドローコールに対して、アウトラインPSOで先に描画し、その後にモデル本体を描画する
		if (dc.shaderName == "Toon" || dc.shaderName == "ToonSkinning") {
			// アウトラインPSOを選択
			std::string outlineName = dc.isSkinned ? "ToonSkinningOutline" : "ToonOutline";
			if (pipelines_.count(outlineName)) {
				list_->SetPipelineState(pipelines_[outlineName].Get());
				model->Draw(list_, 3, useModelTex);
			}
			// 本体PSOに戻す
			list_->SetPipelineState(pso);
		}

		model->Draw(list_, 3, useModelTex);
	}

	// ====== インスタンス描画の共通処理関数 (ラムダ) ======
	auto flushInstanced = [&](std::vector<InstancedDrawCall>& calls, const std::string& defaultShaderName) {
		if (calls.empty())
			return;
		frameDrawCalls_ += static_cast<uint32_t>(calls.size());

		for (auto& idc : calls) {
			auto* model = GetModel(idc.mesh);
			if (!model || idc.instances.empty())
				continue;
			if (sceneryOptimized_ && CullableInstances(idc.shaderName)) {
				auto& instances = idc.instances;
				instances.erase(
				    std::remove_if(
				        instances.begin(), instances.end(),
				        [&](const InstanceData& data) {
					        return !SceneryVisible(idc.mesh, data.world, cbFrame_.viewProj);
				        }),
				    instances.end());
				if (instances.empty())
					continue;
			}

			if (defaultShaderName == "ParticleInstanced") {
				frameParticleCount_ += static_cast<uint32_t>(idc.instances.size());
			}

			// シェーダー設定
			std::string sName = idc.shaderName;
			bool useModelTex = false;
			if (sName == "Default")
				sName = defaultShaderName;
			// "Particle" -> "ParticleInstanced", "ParticleAdditive" -> "ParticleAdditiveInstanced" への自動マッピング
			if (defaultShaderName == "ParticleInstanced") {
				if (sName == "Particle")
					sName = "ParticleInstanced";
				else if (sName == "ParticleAdditive")
					sName = "ParticleAdditiveInstanced";
				else if (sName == "SoftParticleAdditive")
					sName = "SoftParticleAdditiveInstanced";
				else if (sName == "ProceduralSmoke")
					sName = "ProceduralSmokeInstanced";
				else if (sName == "ProceduralSmokeAdditive")
					sName = "ProceduralSmokeAdditiveInstanced";
			}
			// インスタンス描画に対応しないシェーダーは、既定のシェーダーへフォールバックする。
			if (sName == "Toon" || sName == "ToonSkinning" || sName == "ToonOutline" ||
			    sName == "ToonSkinningOutline" || sName == "Hologram" || sName == "EmissiveGlow" ||
			    sName == "ForceField" || sName == "Dissolve" || sName == "Distortion" || sName == "Reflection" ||
			    sName == "Slime") {
				sName = defaultShaderName;
			}

			if (pipelines_.count(sName)) {
				list_->SetPipelineState(pipelines_[sName].Get());
			} else if (pipelines_.count(defaultShaderName)) {
				list_->SetPipelineState(pipelines_[defaultShaderName].Get());
			} else {
				continue; // 有効なPSOがない場合はスキップ
			}

			// テクスチャ設定
			// インスタンスデータの転送
			uint32_t dataSize = static_cast<uint32_t>(sizeof(InstanceData) * idc.instances.size());
			uint32_t offset = upload_[fi].Allocate(dataSize, 256);
			if (offset != UINT32_MAX) {
				std::memcpy(upload_[fi].mapped + offset, idc.instances.data(), dataSize);

				// EnhancedTerrainの場合のセットアップ (RootSignatureを先に設定してからバインドする)
				if (sName == "EnhancedTerrain") {
					list_->SetGraphicsRootSignature(rootSigTerrain_.Get());
					list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);
					list_->SetGraphicsRootConstantBufferView(2, cbLightAddr_);
					if (shadowSrv_.ptr != 0)
						list_->SetGraphicsRootDescriptorTable(4, shadowSrv_);

					// テクスチャバインド
					uint32_t sIdx = AllocateDynamicSrvIndex(6);
					if (sIdx != UINT32_MAX) {
						D3D12_CPU_DESCRIPTOR_HANDLE dest = window_->SRV_CPU((int)sIdx);
						D3D12_GPU_DESCRIPTOR_HANDLE destGpu = window_->SRV_GPU((int)sIdx);
						for (int i = 0; i < 6; ++i) {
							Texture* texObj = &textures_[0];
							if (i == 0 && idc.tex < textures_.size())
								texObj = &textures_[idc.tex];
							else if (
							    i > 0 && (i - 1) < (int)idc.extraTex.size() && idc.extraTex[i - 1] < textures_.size())
								texObj = &textures_[idc.extraTex[i - 1]];

							if (texObj->res) {
								D3D12_RESOURCE_DESC resDesc = texObj->res->GetDesc();
								D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
								srvDesc.Format = resDesc.Format;
								srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
								srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
								srvDesc.Texture2D.MipLevels = resDesc.MipLevels > 0 ? resDesc.MipLevels : 1;
								dev_->CreateShaderResourceView(texObj->res.Get(), &srvDesc, dest);
							}
							dest.ptr += srvInc_;
						}
						list_->SetGraphicsRootDescriptorTable(3, destGpu);
					}
					// インスタンスデータバインド (Slot 5)
					list_->SetGraphicsRootShaderResourceView(5, upload_[fi].buffer->GetGPUVirtualAddress() + offset);
				} else {
					list_->SetGraphicsRootSignature(rootSig3D_.Get());
					BindPbrTextures_(idc.extraTex);
					list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);
					list_->SetGraphicsRootConstantBufferView(2, cbLightAddr_);
					if (shadowSrv_.ptr != 0)
						list_->SetGraphicsRootDescriptorTable(5, shadowSrv_);

					// テクスチャ
					if (idc.tex != 0 && idc.tex < textures_.size()) {
						list_->SetGraphicsRootDescriptorTable(3, textures_[idc.tex].srvGpu);
					} else if (model->HasTexture() && model->GetSrvGpu(0).ptr != 0) {
						useModelTex = true;
						list_->SetGraphicsRootDescriptorTable(
						    3, model->GetSrvGpu(0)); // 1 枚目のテクスチャを既定として結び付ける
					} else {
						list_->SetGraphicsRootDescriptorTable(3, textures_[0].srvGpu);
					}
					// インスタンスデータバインド (Slot 6)
					list_->SetGraphicsRootShaderResourceView(6, upload_[fi].buffer->GetGPUVirtualAddress() + offset);
				}
			}

			if (CullableInstances(idc.shaderName) || idc.shaderName == "MeadowGround")
				sceneryLodStats_.visibleIndices += uint64_t(model->GetIndexCount()) * idc.instances.size();
			model->DrawInstanced(list_, static_cast<uint32_t>(idc.instances.size()), 3, useModelTex);
		}
		calls.clear();
	};

	// 通常オブジェクトのインスタンス描画
	flushInstanced(instancedDrawCalls_, "Instanced");

	// パーティクルのインスタンス描画
	flushInstanced(instancedParticleDrawCalls_, "ParticleInstanced");

	// GPU流体更新
	const bool hasGpuFluidParticles = isGPUFluidReady_ && gpuFluidActiveParticleCount_ > 0;
	if (hasGpuFluidParticles) {
		PrepareGPUFluidFrame();
	}

	// 液体パーティクルのパス (メタボール)
	if (!liquidParticleDrawCalls_.empty() || (hasGpuFluidParticles && !fluidVolumeReady_)) {
		BeginLiquidPass();
		if (!liquidParticleDrawCalls_.empty()) {
			flushInstanced(liquidParticleDrawCalls_, "ParticleInstanced");
		}
		if (hasGpuFluidParticles && !fluidVolumeReady_) {
			DrawGPUFluid(LoadTexture2D("Resources/Textures/ball.png"));
		}
		EndLiquidPass();

		// 描画先が liquidRT に切り替わった後、元のメイン用パイプライン設定に戻す必要がある場合のため、シグネチャを復帰する
		list_->SetGraphicsRootSignature(rootSig3D_.Get());
		list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);
		list_->SetGraphicsRootConstantBufferView(2, cbLightAddr_);
		if (shadowSrv_.ptr != 0)
			list_->SetGraphicsRootDescriptorTable(5, shadowSrv_);

		// GPU流体のデバッグベクトルを描画
		if (drawFluidDebugArrows_) {
			DrawGPUFluidDebug();
		}
	}
	if (hasGpuFluidParticles && fluidVolumeReady_) {
		const auto cpuStart =
		    fluidProfilerEnabled_ ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
		DrawFluidVolume();
		if (fluidProfilerEnabled_)
			fluidProfilerFrames_[fi].cpuVolumeMs +=
			    std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - cpuStart).count();
		if (drawFluidDebugArrows_)
			DrawGPUFluidDebug();
	}

	// 遠いガラス板を先に描く。水はすでに表面の深度を出している。
	std::vector<DrawCall> glassCalls;
	for (const auto& dc : drawCalls_)
		if (dc.shaderName == "Glass")
			glassCalls.push_back(dc);
	auto glassDistance = [&](const DrawCall& dc) {
		const float x = dc.worldMatrix.m[3][0] - cbFrame_.cameraPos.x;
		const float y = dc.worldMatrix.m[3][1] - cbFrame_.cameraPos.y;
		const float z = dc.worldMatrix.m[3][2] - cbFrame_.cameraPos.z;
		return x * x + y * y + z * z;
	};
	std::stable_sort(glassCalls.begin(), glassCalls.end(), [&](const DrawCall& a, const DrawCall& b) {
		return glassDistance(a) > glassDistance(b);
	});
	size_t glassIndex = 0;
	for (auto& dc : drawCalls_)
		if (dc.shaderName == "Glass")
			dc = glassCalls[glassIndex++];

	// --- 半透明オブジェクトの描画 (不透明オブジェクトの後に描画する) ---
	for (const auto& dc : drawCalls_) {
		if (dc.shaderName != "Slime" && dc.shaderName != "SlimeNoFace" && dc.shaderName != "SlimeNoFaceNoDepth" &&
		    dc.shaderName != "Hologram" && dc.shaderName != "ForceField" && dc.shaderName != "Reflection" &&
		    dc.shaderName != "Glass" && dc.shaderName != "EnergyBeam" && dc.shaderName != "SlimeBeam" &&
		    dc.shaderName != "EnergyCylinder" && dc.shaderName != "Particle" && dc.shaderName != "ParticleAdditive" &&
		    !dc.isParticle)
			continue;

		auto* model = GetModel(dc.mesh);
		if (!model)
			continue;

		ID3D12PipelineState* pso = pipelines_["Default"].Get();
		if (pipelines_.find(dc.shaderName) != pipelines_.end()) {
			pso = pipelines_[dc.shaderName].Get();
		}

		if (!pso)
			continue;
		list_->SetPipelineState(pso);

		list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);
		list_->SetGraphicsRootConstantBufferView(2, cbLightAddr_);
		if (shadowSrv_.ptr != 0) {
			list_->SetGraphicsRootDescriptorTable(5, shadowSrv_);
		}

		bool useModelTex = false;
		if (dc.shaderName == "EnhancedTerrain") {
			list_->SetGraphicsRootSignature(rootSigTerrain_.Get());
			list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);
			list_->SetGraphicsRootConstantBufferView(2, cbLightAddr_);

			// t0-t5: ディスクリプタテーブル
			uint32_t sIdx = AllocateDynamicSrvIndex(6);
			if (sIdx != UINT32_MAX) {
				D3D12_CPU_DESCRIPTOR_HANDLE dest = window_->SRV_CPU((int)sIdx);
				D3D12_GPU_DESCRIPTOR_HANDLE destGpu = window_->SRV_GPU((int)sIdx);
				for (int i = 0; i < 6; ++i) {
					Texture* texObj = &textures_[0];
					if (i == 0 && dc.tex < textures_.size())
						texObj = &textures_[dc.tex];
					else if (i > 0 && (i - 1) < (int)dc.extraTex.size() && dc.extraTex[i - 1] < textures_.size())
						texObj = &textures_[dc.extraTex[i - 1]];

					if (texObj && texObj->res) {
						D3D12_RESOURCE_DESC resDesc = texObj->res->GetDesc();
						D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
						srvDesc.Format = resDesc.Format;
						srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
						srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
						srvDesc.Texture2D.MipLevels = resDesc.MipLevels > 0 ? resDesc.MipLevels : 1;
						dev_->CreateShaderResourceView(texObj->res.Get(), &srvDesc, dest);
					}
					dest.ptr += srvInc_;
				}
				list_->SetGraphicsRootDescriptorTable(3, destGpu);
			}
			if (shadowSrv_.ptr != 0)
				list_->SetGraphicsRootDescriptorTable(4, shadowSrv_);
		} else {
			list_->SetGraphicsRootSignature(rootSig3D_.Get());
			list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);
			list_->SetGraphicsRootConstantBufferView(2, cbLightAddr_);
			if (shadowSrv_.ptr != 0)
				list_->SetGraphicsRootDescriptorTable(5, shadowSrv_);

			if (dc.useCubemap && envMapSrvGpu_.ptr != 0) {
				list_->SetGraphicsRootDescriptorTable(7, envMapSrvGpu_);
			} else {
				list_->SetGraphicsRootDescriptorTable(7, textures_[0].srvGpu);
			}

			if (dc.tex != 0 && dc.tex < textures_.size()) {
				list_->SetGraphicsRootDescriptorTable(3, textures_[dc.tex].srvGpu);
			} else if (model->HasTexture() && model->GetSrvGpu(0).ptr != 0) {
				useModelTex = true;
				list_->SetGraphicsRootDescriptorTable(3, model->GetSrvGpu(0));
			} else {
				list_->SetGraphicsRootDescriptorTable(3, textures_[0].srvGpu);
			}
		}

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
		CBObj ocb{};
		ocb.world = dc.worldMatrix;
		ocb.color[0] = dc.color.x;
		ocb.color[1] = dc.color.y;
		ocb.color[2] = dc.color.z;
		ocb.color[3] = dc.color.w;
		ocb.reflectivity = dc.reflectivity;
		ocb.useCubemap = dc.useCubemap ? 1 : 0;
		uint32_t oOff = upload_[fi].Allocate(sizeof(CBObj), 256);
		if (oOff != UINT32_MAX) {
			std::memcpy(upload_[fi].mapped + oOff, &ocb, sizeof(CBObj));
			auto gpuAddr = upload_[fi].buffer->GetGPUVirtualAddress() + oOff;
			list_->SetGraphicsRootConstantBufferView(1, gpuAddr);

			if (dc.shaderName == "EnhancedTerrain") {
				list_->SetGraphicsRootShaderResourceView(5, gpuAddr);
			}
		}

		if (dc.shaderName != "EnhancedTerrain") {
			if (dc.isSkinned) {
				// スキンメッシュのボーンの行列 (最大 128 本)
				struct CBBone {
					Matrix4x4 bones[128];
				};
				auto boneData = std::make_unique<CBBone>();
				size_t count = (std::min)(dc.bones.size(), size_t(128));
				std::memcpy(boneData->bones, dc.bones.data(), count * sizeof(Matrix4x4));
				uint32_t bOff = upload_[fi].Allocate(sizeof(CBBone), 256);
				std::memcpy(upload_[fi].mapped + bOff, boneData.get(), sizeof(CBBone));
				list_->SetGraphicsRootConstantBufferView(4, upload_[fi].buffer->GetGPUVirtualAddress() + bOff);
			} else {
				list_->SetGraphicsRootConstantBufferView(4, upload_[fi].buffer->GetGPUVirtualAddress() + oOff);
			}
		}

		if (dc.shaderName == "Toon" || dc.shaderName == "ToonSkinning") {
			std::string outlineName = dc.isSkinned ? "ToonSkinningOutline" : "ToonOutline";
			if (pipelines_.count(outlineName)) {
				list_->SetPipelineState(pipelines_[outlineName].Get());
				model->Draw(list_, 3, useModelTex);
			}
			list_->SetPipelineState(pso);
		}

		model->Draw(list_, 3, useModelTex);
	}

	FlushLines();
	drawCalls_.clear();
}

void Renderer::PrepareGPUFluidFrame() {
	if (fluidFrameUpdated_ || !isGPUFluidReady_ || !gpuFluidActiveParticleCount_)
		return;
	fluidFrameUpdated_ = true;
	const auto fi = window_->FrameIndex();
	BeginFluidProfile(FluidSimulation);
	const auto cpuStart =
	    fluidProfilerEnabled_ ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
	UpdateGPUFluid(TimeManager::GetInstance().GetDeltaTime());
	if (fluidProfilerEnabled_)
		fluidProfilerFrames_[fi].cpuSimulationMs =
		    std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - cpuStart).count();
	EndFluidProfile(FluidSimulation);
	if (fluidVolumeReady_) {
		const auto start = std::chrono::steady_clock::now();
		PrepareFluidVolume();
		if (fluidProfilerEnabled_)
			fluidProfilerFrames_[fi].cpuVolumeMs =
			    std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start).count();
	}
}

} // namespace Engine
