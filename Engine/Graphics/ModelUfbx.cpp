// ModelUfbx.cpp
// ufbx でモデルとアニメーションを読み込む。
#include "ModelShared.h"

// Assimp のヘッダー

using Microsoft::WRL::ComPtr;
using namespace DirectX;

namespace Engine {

static Matrix4x4 UfbxToMat4(const ufbx_matrix& m) {
	Matrix4x4 out;
	out.m[0][0] = (float)m.cols[0].x;
	out.m[0][1] = (float)-m.cols[0].y;
	out.m[0][2] = (float)-m.cols[0].z;
	out.m[0][3] = 0.0f;
	out.m[1][0] = (float)-m.cols[1].x;
	out.m[1][1] = (float)m.cols[1].y;
	out.m[1][2] = (float)m.cols[1].z;
	out.m[1][3] = 0.0f;
	out.m[2][0] = (float)-m.cols[2].x;
	out.m[2][1] = (float)m.cols[2].y;
	out.m[2][2] = (float)m.cols[2].z;
	out.m[2][3] = 0.0f;
	out.m[3][0] = (float)-m.cols[3].x;
	out.m[3][1] = (float)m.cols[3].y;
	out.m[3][2] = (float)m.cols[3].z;
	out.m[3][3] = 1.0f;
	return out;
}

static std::string SanitizeNodeName(const std::string& name) {
	std::string res = name;
	size_t colonPos = res.find(':');
	if (colonPos != std::string::npos) {
		res = res.substr(colonPos + 1);
	}
	// Mixamo の FBX は mixamorig: の代わりに mixamorig_ を使うことがある
	size_t mixaPos = res.find("mixamorig_");
	if (mixaPos == 0) {
		res = res.substr(10);
	}
	return res;
}

void NormalizeSkinWeights(ModelData& modelData) {
	for (auto& v : modelData.vertices) {
		float sum = 0.0f;
		for (int i = 0; i < 4; ++i) {
			if (v.boneIndices[i] >= kMaxBones) {
				v.boneIndices[i] = 0;
				v.boneWeights[i] = 0.0f;
			}
			sum += v.boneWeights[i];
		}
		if (sum > 0.0001f) {
			const float inv = 1.0f / sum;
			for (float& weight : v.boneWeights) {
				weight *= inv;
			}
		}
	}
}

static void ReadNodeHierarchyUfbx(Node& node, const ufbx_node* src) {
	node.name = SanitizeNodeName(src->name.data);

	ufbx_vec3 scale = src->local_transform.scale;
	ufbx_quat rot = src->local_transform.rotation;
	ufbx_vec3 pos = src->local_transform.translation;

	node.transform.scale = {(float)scale.x, (float)scale.y, (float)scale.z};
	node.transform.rotate = {(float)rot.x, (float)-rot.y, (float)-rot.z, (float)rot.w};
	node.transform.translate = {(float)-pos.x, (float)pos.y, (float)pos.z};

	node.localMatrix = UfbxToMat4(src->node_to_parent);

	node.children.resize(src->children.count);
	for (size_t i = 0; i < src->children.count; ++i) {
		ReadNodeHierarchyUfbx(node.children[i], src->children.data[i]);
	}
}

static void ReadAnimationUfbx(ModelData& modelData, const ufbx_scene* scene, const std::string& namePrefix = "") {
	for (size_t i = 0; i < scene->anim_stacks.count; ++i) {
		ufbx_anim_stack* srcAnim = scene->anim_stacks.data[i];
		Animation dstAnim;
		std::string baseName = srcAnim->name.data;
		dstAnim.name = namePrefix.empty() ? baseName : namePrefix + "_" + baseName;
		dstAnim.duration = (float)srcAnim->time_end * 25.0f; // 1 秒あたりのティック数が無ければ 25fps とみなす
		dstAnim.ticksPerSecond = 25.0f;

		float durationSecs = (float)(srcAnim->time_end - srcAnim->time_begin);

		char debugMsg[256];
		sprintf_s(
		    debugMsg, "[Model] Anim Stack '%s': duration=%f (begin=%f, end=%f)\n", dstAnim.name.c_str(), durationSecs,
		    srcAnim->time_begin, srcAnim->time_end);
		OutputDebugStringA(debugMsg);

		if (durationSecs <= 0) {
			OutputDebugStringA(
			    ("[Model] Skipping anim '" + dstAnim.name + "' due to zero or negative duration.\n").c_str());
			continue;
		}

		int numFrames = (int)(durationSecs * 25.0f) + 1;

		for (size_t n = 0; n < scene->nodes.count; ++n) {
			ufbx_node* node = scene->nodes.data[n];
			if (node->is_root)
				continue;

			NodeAnimation nodeAnim;
			std::string sanitizedName = SanitizeNodeName(node->name.data);
			for (int f = 0; f < numFrames; ++f) {
				float time = (float)srcAnim->time_begin + (float)f / 25.0f;
				ufbx_transform transform = ufbx_evaluate_transform(srcAnim->anim, node, time);

				float frameTime = (float)f;

				ufbx_vec3 v = transform.translation;
				float tx = (float)-v.x;
				float ty = (float)v.y;
				float tz = (float)v.z;

				// Hipsのルートモーション（XZ平面の移動）を無効化し、すべてのアニメーションで原点に揃える（ブレンド時のワープ防止）
				if (sanitizedName == "Hips") {
					tx = 0.0f;
					tz = 0.0f;
				}

				nodeAnim.translations.push_back({frameTime, {tx, ty, tz}});

				ufbx_quat q = transform.rotation;
				nodeAnim.rotations.push_back({frameTime, {(float)q.x, (float)-q.y, (float)-q.z, (float)q.w}});

				ufbx_vec3 s = transform.scale;
				nodeAnim.scales.push_back({frameTime, {(float)s.x, (float)s.y, (float)s.z}});
			}
			dstAnim.nodeAnimations[SanitizeNodeName(node->name.data)] = nodeAnim;
		}

		if (dstAnim.nodeAnimations.empty()) {
			OutputDebugStringA(
			    ("[Model] Skipping anim '" + dstAnim.name + "' because it has no node animations.\n").c_str());
			continue;
		}

		sprintf_s(
		    debugMsg, "[Model] Successfully loaded anim '%s' with %zu animated nodes.\n", dstAnim.name.c_str(),
		    dstAnim.nodeAnimations.size());
		OutputDebugStringA(debugMsg);

		modelData.animations.push_back(dstAnim);
	}
}

bool Model::LoadWithUFBX(ID3D12Device* device, ID3D12GraphicsCommandList* cmd, const std::string& objPath) {
	ufbx_load_opts opts = {0};
	opts.ignore_missing_external_files = true;
	opts.target_axes = ufbx_axes_right_handed_y_up;
	opts.generate_missing_normals = true;
	// Quaternius の静的 FBX の形状は Z 軸が上。軸とセンチメートルの換算はノードが持ち、
	// 生の頂点データは持たない。
	const bool inQuaternius =
	    objPath.find("/Quaternius/") != std::string::npos || objPath.find("\\Quaternius\\") != std::string::npos;
	const bool quaterniusAsset = inQuaternius && objPath.find("/Character/") == std::string::npos &&
	                             objPath.find("\\Character\\") == std::string::npos &&
	                             objPath.find("/Enemies/") == std::string::npos &&
	                             objPath.find("\\Enemies\\") == std::string::npos;
	const bool polyHavenAsset =
	    objPath.find("/PolyHaven/") != std::string::npos || objPath.find("\\PolyHaven\\") != std::string::npos;
	if (quaterniusAsset || polyHavenAsset)
		opts.target_unit_meters = 1.0;

	ufbx_error error;
	ufbx_scene* scene = ufbx_load_file(objPath.c_str(), &opts, &error);
	if (!scene) {
		OutputDebugStringA(("[Model::LoadWithUFBX] Failed to load model: " + objPath + "\n").c_str());
		return false;
	}

	if (scene->root_node) {
		ReadNodeHierarchyUfbx(data_.rootNode, scene->root_node);
	}

	if (scene->anim_stacks.count > 0) {
		size_t slash = objPath.find_last_of("/\\");
		std::string filename = (slash != std::string::npos) ? objPath.substr(slash + 1) : objPath;
		size_t dot = filename.find_last_of('.');
		if (dot != std::string::npos)
			filename = filename.substr(0, dot);
		ReadAnimationUfbx(data_, scene, filename);
	}

	uint32_t vertexOffset = 0;
	for (size_t m = 0; m < scene->meshes.count; ++m) {
		ufbx_mesh* mesh = scene->meshes.data[m];

		bool is_visible = false;
		for (size_t inst = 0; inst < mesh->instances.count; ++inst) {
			if (mesh->instances.data[inst]->visible) {
				is_visible = true;
				break;
			}
		}
		if (!is_visible)
			continue;

		// Poly Haven の FBX は Z 軸が上への変換を頂点ではなくノードに持つ。
		// 書き出された LOD がすべて表示扱いのことがあるので、決して重ねて描かない。
		if (polyHavenAsset && mesh->instances.count) {
			std::string name = mesh->instances.data[0]->name.data;
			size_t lod = name.find("_LOD");
			if (lod != std::string::npos && name.substr(lod + 4) != "0")
				continue;
		}
		const ufbx_node* instance =
		    (quaterniusAsset || polyHavenAsset) && mesh->instances.count > 0 ? mesh->instances.data[0] : nullptr;
		const ufbx_matrix normalMatrix =
		    instance ? ufbx_matrix_for_normals(&instance->geometry_to_world) : ufbx_matrix{};

		// メッシュをマテリアルごとに分ける
		for (size_t part_idx = 0; part_idx < mesh->material_parts.count; ++part_idx) {
			ufbx_mesh_part part = mesh->material_parts.data[part_idx];
			if (part.num_faces == 0)
				continue;

			MeshSubset subset;
			subset.indexStart = (uint32_t)data_.indices.size();
			subset.materialIndex = -1;

			if (part_idx < mesh->materials.count && mesh->materials.data[part_idx] != nullptr) {
				ufbx_material* mat = mesh->materials.data[part_idx];
				for (size_t mat_i = 0; mat_i < scene->materials.count; ++mat_i) {
					if (scene->materials.data[mat_i] == mat) {
						subset.materialIndex = (int)mat_i;
						break;
					}
				}
			}

			// 三角形を取り出す
			uint32_t max_tri_indices = (uint32_t)mesh->max_face_triangles * 3;
			std::vector<uint32_t> tri_indices(max_tri_indices);

			for (size_t i = 0; i < part.num_faces; ++i) {
				uint32_t face_idx = part.face_indices.data[i];
				ufbx_face face = mesh->faces.data[face_idx];

				uint32_t num_tris = ufbx_triangulate_face(tri_indices.data(), max_tri_indices, mesh, face);

				for (uint32_t j = 0; j < num_tris; ++j) {
					for (uint32_t k = 0; k < 3; ++k) {
						// X軸を反転させるため、カリング(Winding Order)が逆になるのを防ぐべく、
						// 1番目と2番目のインデックスを入れ替える (0, 1, 2 -> 0, 2, 1)
						uint32_t corner = (k == 1) ? 2 : ((k == 2) ? 1 : 0);
						uint32_t index = tri_indices[j * 3 + corner];
						uint32_t vertex_id = mesh->vertex_indices.data[index];

						VertexData v{};
						ufbx_vec3 pos = ufbx_get_vertex_vec3(&mesh->vertex_position, index);
						if (instance)
							pos = ufbx_transform_position(&instance->geometry_to_world, pos);
						v.position = {(float)-pos.x, (float)pos.y, (float)pos.z, 1.0f};

						if (mesh->vertex_normal.exists) {
							ufbx_vec3 norm = ufbx_get_vertex_vec3(&mesh->vertex_normal, index);
							if (instance)
								norm = ufbx_vec3_normalize(ufbx_transform_direction(&normalMatrix, norm));
							v.normal = {(float)-norm.x, (float)norm.y, (float)norm.z};
						}
						if (mesh->vertex_uv.exists) {
							ufbx_vec2 uv = ufbx_get_vertex_vec2(&mesh->vertex_uv, index);
							v.texcoord = {(float)uv.x, polyHavenAsset ? 1.f - (float)uv.y : (float)uv.y};
						}

						// スキニング
						if (mesh->skin_deformers.count > 0) {
							ufbx_skin_deformer* skin = mesh->skin_deformers.data[0];
							ufbx_skin_vertex skin_vert = skin->vertices.data[vertex_id];

							int weightCount = 0;
							for (size_t w = 0; w < skin_vert.num_weights && weightCount < 4; ++w) {
								ufbx_skin_weight skin_weight = skin->weights.data[skin_vert.weight_begin + w];
								ufbx_skin_cluster* cluster = skin->clusters.data[skin_weight.cluster_index];

								std::string bName = cluster->bone_node ? cluster->bone_node->name.data : "unnamed";
								bName = SanitizeNodeName(bName);
								int bIdx = 0;
								if (data_.boneMapping.find(bName) == data_.boneMapping.end()) {
									if (data_.bones.size() >= kMaxBones) {
										continue;
									}
									bIdx = (int)data_.bones.size();
									data_.bones.push_back({bName, UfbxToMat4(cluster->geometry_to_bone), bIdx});
									data_.boneMapping[bName] = bIdx;
								} else {
									bIdx = data_.boneMapping[bName];
								}
								if (bIdx < 0 || bIdx >= kMaxBones) {
									continue;
								}

								v.boneWeights[weightCount] = (float)skin_weight.weight;
								v.boneIndices[weightCount] = bIdx;
								weightCount++;
							}
						}

						data_.vertices.push_back(v);
						data_.indices.push_back(vertexOffset++);
					}
				}
			}

			subset.indexCount = (uint32_t)data_.indices.size() - subset.indexStart;
			data_.subsets.push_back(subset);
		}
	}

	if (!data_.vertices.empty()) {
		data_.min = {FLT_MAX, FLT_MAX, FLT_MAX};
		data_.max = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
		for (const auto& v : data_.vertices) {
			data_.min.x = (std::min)(data_.min.x, v.position.x);
			data_.min.y = (std::min)(data_.min.y, v.position.y);
			data_.min.z = (std::min)(data_.min.z, v.position.z);
			data_.max.x = (std::max)(data_.max.x, v.position.x);
			data_.max.y = (std::max)(data_.max.y, v.position.y);
			data_.max.z = (std::max)(data_.max.z, v.position.z);
		}
	}

	std::vector<int> materialToTexIdx(scene->materials.count, -1);
	for (size_t i = 0; i < scene->materials.count; ++i) {
		ufbx_material* mat = scene->materials.data[i];
		ufbx_texture* tex = mat->pbr.base_color.texture;
		if (!tex && mat->fbx.diffuse_color.texture)
			tex = mat->fbx.diffuse_color.texture;
		if (!tex && !inQuaternius)
			continue;

		std::string str;
		if (tex) {
			str = tex->relative_filename.data;
			if (str.empty())
				str = tex->filename.data;
		}

		if (tex && !str.empty()) {
			DirectX::ScratchImage mip;
			bool textureReady = false;

			if (tex->content.size > 0) {
				if (SUCCEEDED(DirectX::LoadFromWICMemory(
				        tex->content.data, tex->content.size, DirectX::WIC_FLAGS_FORCE_SRGB, nullptr, mip))) {
					textureReady = true;
				}
			} else {
				std::filesystem::path fullPath(PathUtils::FromUTF8(objPath));
				std::filesystem::path dir = fullPath.parent_path();
				textureReady = LoadModelImage(dir / str, mip);
			}

			if (textureReady) {
				auto t = CreateTextureResource(device, mip.GetMetadata());
				auto upload = UploadTextureData(t.Get(), mip, device, cmd);

				D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
				srvDesc.Format = mip.GetMetadata().format;
				srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
				srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
				srvDesc.Texture2D.MipLevels = (UINT)mip.GetMetadata().mipLevels;

				texs_.push_back(t);
				uploads_.push_back(upload);
				srvDescs_.push_back(srvDesc);

				materialToTexIdx[i] = (int)texs_.size() - 1;
			}
		}

		// このパックは画像のテクスチャではなく、マテリアルごとの拡散色の定数を使う。
		// 1 ピクセルのマテリアル用テクスチャを作れば、既存のサブセットの描画で
		// シェーダーを変えずに FBX のすべてのマテリアルを保てる。
		if (inQuaternius && materialToTexIdx[i] < 0) {
			const ufbx_material_map& diffuse =
			    mat->fbx.diffuse_color.has_value ? mat->fbx.diffuse_color : mat->pbr.base_color;
			const double factor = mat->fbx.diffuse_factor.has_value ? mat->fbx.diffuse_factor.value_real : 1.0;
			DirectX::ScratchImage solid;
			if (SUCCEEDED(solid.Initialize2D(DXGI_FORMAT_R8G8B8A8_UNORM, 1, 1, 1, 1))) {
				uint8_t* pixel = solid.GetImage(0, 0, 0)->pixels;
				const double channels[3] = {diffuse.value_vec3.x, diffuse.value_vec3.y, diffuse.value_vec3.z};
				for (int c = 0; c < 3; ++c) {
					pixel[c] = static_cast<uint8_t>(std::clamp(channels[c] * factor, 0.0, 1.0) * 255.0 + 0.5);
				}
				pixel[3] = 255;
				auto texture = CreateTextureResource(device, solid.GetMetadata());
				if (texture) {
					auto upload = UploadTextureData(texture.Get(), solid, device, cmd);
					D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
					srvDesc.Format = solid.GetMetadata().format;
					srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
					srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
					srvDesc.Texture2D.MipLevels = 1;
					texs_.push_back(texture);
					uploads_.push_back(upload);
					srvDescs_.push_back(srvDesc);
					materialToTexIdx[i] = static_cast<int>(texs_.size()) - 1;
				}
			}
		}
	}

	for (auto& sub : data_.subsets) {
		if (sub.materialIndex >= 0 && sub.materialIndex < materialToTexIdx.size()) {
			sub.materialIndex = materialToTexIdx[sub.materialIndex];
		}
		// -1 にしない (SRV を後から手で差し込めるようにする)
	}

	NormalizeSkinWeights(data_);

	ufbx_free_scene(scene);

	vb_ = CreateBufferResource(device, sizeof(VertexData) * data_.vertices.size());
	skinnedVb_ = CreateUAVBufferResource(device, sizeof(VertexData) * data_.vertices.size());
	if (!vb_ || !skinnedVb_)
		return false;

	void* vmap = nullptr;
	if (FAILED(vb_->Map(0, nullptr, &vmap)))
		return false;
	std::memcpy(vmap, data_.vertices.data(), sizeof(VertexData) * data_.vertices.size());
	vb_->Unmap(0, nullptr);
	vbv_ = {vb_->GetGPUVirtualAddress(), (UINT)(sizeof(VertexData) * data_.vertices.size()), sizeof(VertexData)};
	skinnedVbv_ = {
	    skinnedVb_->GetGPUVirtualAddress(), (UINT)(sizeof(VertexData) * data_.vertices.size()), sizeof(VertexData)};

	if (data_.indices.size() > 0) {
		ib_ = CreateBufferResource(device, sizeof(uint32_t) * data_.indices.size());
		if (!ib_)
			return false;

		void* imap = nullptr;
		if (FAILED(ib_->Map(0, nullptr, &imap)))
			return false;
		std::memcpy(imap, data_.indices.data(), sizeof(uint32_t) * data_.indices.size());
		ib_->Unmap(0, nullptr);
		ibv_ = {ib_->GetGPUVirtualAddress(), (UINT)(sizeof(uint32_t) * data_.indices.size()), DXGI_FORMAT_R32_UINT};
	}
	indexCount_ = (uint32_t)data_.indices.size();

	BuildBVH();

	float sizeMB =
	    (sizeof(VertexData) * data_.vertices.size() + sizeof(uint32_t) * data_.indices.size()) / (1024.0f * 1024.0f);
	std::string detailsStr =
	    std::to_string(data_.vertices.size() / 3) + " Triangles / " + std::to_string(data_.materials.size()) + " Mats";
	NetworkProfiler::GetInstance().RegisterAsset(objPath, "Mesh", sizeMB, detailsStr);

	return true;
}

bool Model::LoadAdditionalAnimation(const std::string& animPath) {
	ufbx_load_opts opts = {0};
	opts.ignore_missing_external_files = true;
	opts.target_axes = ufbx_axes_right_handed_y_up;
	opts.generate_missing_normals = true;

	ufbx_error error;
	ufbx_scene* scene = ufbx_load_file(animPath.c_str(), &opts, &error);
	if (!scene) {
		OutputDebugStringA(("[Model::LoadAdditionalAnimation] Failed to load animation: " + animPath + "\n").c_str());
		return false;
	}

	if (scene->anim_stacks.count > 0) {
		size_t slash = animPath.find_last_of("/\\");
		std::string filename = (slash != std::string::npos) ? animPath.substr(slash + 1) : animPath;
		size_t dot = filename.find_last_of('.');
		if (dot != std::string::npos)
			filename = filename.substr(0, dot);
		ReadAnimationUfbx(data_, scene, filename);
	}

	ufbx_free_scene(scene);
	return true;
}

} // namespace Engine
