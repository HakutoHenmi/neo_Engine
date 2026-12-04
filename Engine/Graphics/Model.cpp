#include "ModelShared.h"

// Assimp のヘッダー

using Microsoft::WRL::ComPtr;
using namespace DirectX;

namespace Engine {

// モデルの色の画像を読む。隣に同じ名前の .dds (Release パッケージで BCn に圧縮した物) があればそちらを使う。
// 16 ビットの PNG は 8 ビットにして、ほかの画像と同じく sRGB として扱う
bool LoadModelImage(const std::filesystem::path& path, ScratchImage& out) {
	std::filesystem::path dds = path;
	dds.replace_extension(L".dds");
	if (std::filesystem::exists(dds))
		return SUCCEEDED(
		    LoadFromDDSFile(PathUtils::GetUnifiedPathW(dds.wstring()).c_str(), DDS_FLAGS_NONE, nullptr, out));
	ScratchImage image;
	if (FAILED(
	        LoadFromWICFile(PathUtils::GetUnifiedPathW(path.wstring()).c_str(), WIC_FLAGS_FORCE_SRGB, nullptr, image)))
		return false;
	const Image& src = *image.GetImage(0, 0, 0);
	if (src.format == DXGI_FORMAT_R16G16B16A16_UNORM) {
		// 上位 8 ビットを取るだけ (Convert は Debug ビルドだと 1 枚に数秒かかる)
		if (FAILED(out.Initialize2D(DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, src.width, src.height, 1, 1)))
			return false;
		const Image& dst = *out.GetImage(0, 0, 0);
		for (size_t y = 0; y < src.height; ++y) {
			const uint16_t* in = reinterpret_cast<const uint16_t*>(src.pixels + y * src.rowPitch);
			uint8_t* to = dst.pixels + y * dst.rowPitch;
			for (size_t i = 0; i < src.width * 4; ++i)
				to[i] = uint8_t(in[i] >> 8);
		}
		return true;
	}
	if (!IsSRGB(src.format) && !IsCompressed(src.format)) {
		if (FAILED(Convert(src, DXGI_FORMAT_R8G8B8A8_UNORM, TEX_FILTER_DEFAULT, TEX_THRESHOLD_DEFAULT, out)))
			return false;
		return SUCCEEDED(out.OverrideFormat(DXGI_FORMAT_R8G8B8A8_UNORM_SRGB));
	}
	out = std::move(image);
	return true;
}

static void SplitPath(const std::string& full, std::string& dir, std::string& file) {
	size_t p = full.find_last_of("/\\");
	if (p == std::string::npos) {
		dir = ".";
		file = full;
	} else {
		dir = full.substr(0, p);
		file = full.substr(p + 1);
	}
}

static Matrix4x4 XMToM4(const DirectX::XMMATRIX& xm) {
	Matrix4x4 out{};
	DirectX::XMStoreFloat4x4(reinterpret_cast<DirectX::XMFLOAT4X4*>(&out), xm);
	return out;
}

// Assimp(Column) -> DirectX(Row) 転置 + X軸反転
static Matrix4x4 AiToMat4(const aiMatrix4x4& m) {
	Matrix4x4 out;
	// 転置しつつ、0列目と0行目（0,0以外）を反転させてX軸ミラーリングを行う
	out.m[0][0] = m.a1;
	out.m[0][1] = -m.b1;
	out.m[0][2] = -m.c1;
	out.m[0][3] = -m.d1;
	out.m[1][0] = -m.a2;
	out.m[1][1] = m.b2;
	out.m[1][2] = m.c2;
	out.m[1][3] = m.d2;
	out.m[2][0] = -m.a3;
	out.m[2][1] = m.b3;
	out.m[2][2] = m.c3;
	out.m[2][3] = m.d3;
	out.m[3][0] = -m.a4;
	out.m[3][1] = m.b4;
	out.m[3][2] = m.c4;
	out.m[3][3] = m.d4;
	return out;
}

static void ReadNodeHierarchy(Node& node, const aiNode* src) {
	node.name = src->mName.C_Str();

	aiVector3D scale, pos;
	aiQuaternion rot;
	src->mTransformation.Decompose(scale, rot, pos);
	node.transform.scale = {scale.x, scale.y, scale.z};
	node.transform.rotate = {rot.x, -rot.y, -rot.z, rot.w};
	node.transform.translate = {-pos.x, pos.y, pos.z};

	node.localMatrix = AiToMat4(src->mTransformation);

	node.children.resize(src->mNumChildren);
	for (unsigned int i = 0; i < src->mNumChildren; ++i) {
		ReadNodeHierarchy(node.children[i], src->mChildren[i]);
	}
}

static void ReadAnimation(ModelData& modelData, const aiScene* scene) {
	for (unsigned int i = 0; i < scene->mNumAnimations; ++i) {
		aiAnimation* srcAnim = scene->mAnimations[i];
		Animation dstAnim;
		dstAnim.name = srcAnim->mName.C_Str();
		dstAnim.duration = (float)srcAnim->mDuration;
		dstAnim.ticksPerSecond = (srcAnim->mTicksPerSecond != 0) ? (float)srcAnim->mTicksPerSecond : 25.0f;

		for (unsigned int j = 0; j < srcAnim->mNumChannels; ++j) {
			aiNodeAnim* channel = srcAnim->mChannels[j];
			NodeAnimation nodeAnim;
			// Translation: X反転
			for (unsigned int k = 0; k < channel->mNumPositionKeys; ++k) {
				aiVector3D v = channel->mPositionKeys[k].mValue;
				nodeAnim.translations.push_back({(float)channel->mPositionKeys[k].mTime, {-v.x, v.y, v.z}});
			}
			// Rotation: Y, Z反転 (X軸ミラー)
			for (unsigned int k = 0; k < channel->mNumRotationKeys; ++k) {
				aiQuaternion q = channel->mRotationKeys[k].mValue;
				nodeAnim.rotations.push_back({(float)channel->mRotationKeys[k].mTime, {q.x, -q.y, -q.z, q.w}});
			}
			// Scale: そのまま
			for (unsigned int k = 0; k < channel->mNumScalingKeys; ++k) {
				aiVector3D v = channel->mScalingKeys[k].mValue;
				nodeAnim.scales.push_back({(float)channel->mScalingKeys[k].mTime, {v.x, v.y, v.z}});
			}
			dstAnim.nodeAnimations[channel->mNodeName.C_Str()] = nodeAnim;
		}
		modelData.animations.push_back(dstAnim);
	}
}

static Vector3 CalculateTranslation(const std::vector<Keyframe<XMFLOAT3>>& keys, float time, const Vector3& fallback) {
	if (keys.empty())
		return fallback;
	if (keys.size() == 1 || time <= keys.front().time)
		return {keys.front().value.x, keys.front().value.y, keys.front().value.z};
	for (size_t i = 0; i < keys.size() - 1; ++i) {
		if (time >= keys[i].time && time <= keys[i + 1].time) {
			float t = (time - keys[i].time) / (keys[i + 1].time - keys[i].time);
			XMVECTOR p = XMVectorLerp(XMLoadFloat3(&keys[i].value), XMLoadFloat3(&keys[i + 1].value), t);
			Vector3 res;
			XMStoreFloat3((XMFLOAT3*)&res, p);
			return res;
		}
	}
	return {keys.back().value.x, keys.back().value.y, keys.back().value.z};
}

static Vector3 CalculateScale(const std::vector<Keyframe<XMFLOAT3>>& keys, float time, const Vector3& fallback) {
	if (keys.empty())
		return fallback;
	if (keys.size() == 1 || time <= keys.front().time)
		return {keys.front().value.x, keys.front().value.y, keys.front().value.z};
	for (size_t i = 0; i < keys.size() - 1; ++i) {
		if (time >= keys[i].time && time <= keys[i + 1].time) {
			float t = (time - keys[i].time) / (keys[i + 1].time - keys[i].time);
			XMVECTOR s = XMVectorLerp(XMLoadFloat3(&keys[i].value), XMLoadFloat3(&keys[i + 1].value), t);
			Vector3 res;
			XMStoreFloat3((XMFLOAT3*)&res, s);
			return res;
		}
	}
	return {keys.back().value.x, keys.back().value.y, keys.back().value.z};
}

static XMFLOAT4 CalculateRotation(const std::vector<Keyframe<XMFLOAT4>>& keys, float time, const XMFLOAT4& fallback) {
	if (keys.empty())
		return fallback;
	if (keys.size() == 1 || time <= keys.front().time)
		return keys.front().value;
	for (size_t i = 0; i < keys.size() - 1; ++i) {
		if (time >= keys[i].time && time <= keys[i + 1].time) {
			float t = (time - keys[i].time) / (keys[i + 1].time - keys[i].time);
			XMVECTOR q = XMQuaternionSlerp(XMLoadFloat4(&keys[i].value), XMLoadFloat4(&keys[i + 1].value), t);
			XMFLOAT4 res;
			XMStoreFloat4(&res, q);
			return res;
		}
	}
	return keys.back().value;
}

ComPtr<ID3D12Resource> Model::CreateBufferResource(ID3D12Device* device, size_t sizeInBytes) {
	D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_UPLOAD};
	D3D12_RESOURCE_DESC rd{
	    D3D12_RESOURCE_DIMENSION_BUFFER,
	    0,
	    (UINT64)sizeInBytes,
	    1,
	    1,
	    1,
	    DXGI_FORMAT_UNKNOWN,
	    {1, 0},
	    D3D12_TEXTURE_LAYOUT_ROW_MAJOR,
	    D3D12_RESOURCE_FLAG_NONE};
	ComPtr<ID3D12Resource> res;
	// device 省略時は Renderer が保持するデバイスを使用する。
	ID3D12Device* pDev = device;
	if (!pDev && Renderer::GetInstance())
		pDev = Renderer::GetInstance()->GetDevice();

	if (pDev) {
		pDev->CreateCommittedResource(
		    &hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&res));
	}
	return res;
}

ComPtr<ID3D12Resource> Model::CreateUAVBufferResource(ID3D12Device* device, size_t sizeInBytes) {
	D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT};
	D3D12_RESOURCE_DESC rd{
	    D3D12_RESOURCE_DIMENSION_BUFFER,
	    0,
	    (UINT64)sizeInBytes,
	    1,
	    1,
	    1,
	    DXGI_FORMAT_UNKNOWN,
	    {1, 0},
	    D3D12_TEXTURE_LAYOUT_ROW_MAJOR,
	    D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS};
	ComPtr<ID3D12Resource> res;
	ID3D12Device* pDev = device;
	if (!pDev && Renderer::GetInstance())
		pDev = Renderer::GetInstance()->GetDevice();

	if (pDev) {
		pDev->CreateCommittedResource(
		    &hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(&res));
	}
	return res;
}

ComPtr<ID3D12Resource> Model::CreateTextureResource(ID3D12Device* device, const DirectX::TexMetadata& m) {
	D3D12_RESOURCE_DESC rd{
	    D3D12_RESOURCE_DIMENSION(m.dimension),
	    0,
	    (UINT64)m.width,
	    (UINT)m.height,
	    (UINT16)m.arraySize,
	    (UINT16)m.mipLevels,
	    m.format,
	    {1, 0},
	    D3D12_TEXTURE_LAYOUT_UNKNOWN,
	    D3D12_RESOURCE_FLAG_NONE};
	D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT};
	ComPtr<ID3D12Resource> tex;
	device->CreateCommittedResource(
	    &hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&tex));
	return tex;
}

ComPtr<ID3D12Resource> Model::UploadTextureData(
    ID3D12Resource* tex, const DirectX::ScratchImage& mip, ID3D12Device* dev, ID3D12GraphicsCommandList* cmd) {
	std::vector<D3D12_SUBRESOURCE_DATA> subs;
	const DirectX::Image* imgs = mip.GetImages();
	for (size_t i = 0; i < mip.GetImageCount(); ++i)
		subs.push_back({imgs[i].pixels, (LONG_PTR)imgs[i].rowPitch, (LONG_PTR)imgs[i].slicePitch});
	ComPtr<ID3D12Resource> inter = CreateBufferResource(dev, GetRequiredIntermediateSize(tex, 0, (UINT)subs.size()));
	UpdateSubresources(cmd, tex, inter.Get(), 0, 0, (UINT)subs.size(), subs.data());
	D3D12_RESOURCE_BARRIER b =
	    CD3DX12_RESOURCE_BARRIER::Transition(tex, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_GENERIC_READ);
	cmd->ResourceBarrier(1, &b);
	return inter;
}

bool Model::Load(ID3D12Device* device, ID3D12GraphicsCommandList* cmd, const std::string& objPath) {
	if (objPath.length() >= 4) {
		std::string ext = objPath.substr(objPath.length() - 4);
		for (char& c : ext) {
			c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		}
		if (ext == ".fbx") {
			return LoadWithUFBX(device, cmd, objPath);
		}
	}

	Assimp::Importer importer;
	const unsigned int flags = aiProcess_FlipWindingOrder | aiProcess_FlipUVs | aiProcess_Triangulate |
	                           aiProcess_LimitBoneWeights | aiProcess_PreTransformVertices;

	// ReadFile は外部ファイル (.bin, .mtl) を読める (IO ハンドラー無しの ReadFileFromMemory とは違う)
	const aiScene* scene = importer.ReadFile(objPath.c_str(), flags);

	if (!scene || !scene->mRootNode) {
		OutputDebugStringA(("[Model::Load] Failed to load model: " + objPath + "\n").c_str());
		if (importer.GetErrorString()) {
			OutputDebugStringA((std::string("Assimp Error: ") + importer.GetErrorString() + "\n").c_str());
		}
		return false;
	}

	ReadNodeHierarchy(data_.rootNode, scene->mRootNode);
	if (scene->HasAnimations())
		ReadAnimation(data_, scene);

	uint32_t vertexOffset = 0;
	for (unsigned int m = 0; m < scene->mNumMeshes; ++m) {
		aiMesh* mesh = scene->mMeshes[m];

		MeshSubset subset;
		subset.indexStart = (uint32_t)data_.indices.size();
		subset.materialIndex = mesh->mMaterialIndex;

		for (unsigned int i = 0; i < mesh->mNumVertices; ++i) {
			VertexData v{};
			// 手動X反転 (World.cppと一致させる)
			v.position = {mesh->mVertices[i].x * -1.0f, mesh->mVertices[i].y, mesh->mVertices[i].z, 1.0f};
			if (mesh->HasNormals())
				v.normal = {mesh->mNormals[i].x * -1.0f, mesh->mNormals[i].y, mesh->mNormals[i].z};
			if (mesh->HasTextureCoords(0))
				v.texcoord = {mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y};
			data_.vertices.push_back(v);
		}
		for (unsigned int f = 0; f < mesh->mNumFaces; ++f) {
			aiFace& face = mesh->mFaces[f];
			data_.indices.push_back(vertexOffset + face.mIndices[0]);
			data_.indices.push_back(vertexOffset + face.mIndices[1]);
			data_.indices.push_back(vertexOffset + face.mIndices[2]);
		}
		if (mesh->HasBones()) {
			for (unsigned int i = 0; i < mesh->mNumBones; ++i) {
				aiBone* bone = mesh->mBones[i];
				std::string bName = bone->mName.C_Str();
				int bIdx = 0;
				if (data_.boneMapping.find(bName) == data_.boneMapping.end()) {
					if (data_.bones.size() >= kMaxBones) {
						continue;
					}
					bIdx = (int)data_.bones.size();
					// AiToMat4でX反転処理済み
					data_.bones.push_back({bName, AiToMat4(bone->mOffsetMatrix), bIdx});
					data_.boneMapping[bName] = bIdx;
				} else
					bIdx = data_.boneMapping[bName];
				if (bIdx < 0 || bIdx >= kMaxBones) {
					continue;
				}
				for (unsigned int j = 0; j < bone->mNumWeights; ++j) {
					VertexData& v = data_.vertices[vertexOffset + bone->mWeights[j].mVertexId];
					for (int k = 0; k < 4; ++k) {
						if (v.boneWeights[k] == 0.0f) {
							v.boneWeights[k] = bone->mWeights[j].mWeight;
							v.boneIndices[k] = bIdx;
							break;
						}
					}
				}
			}
		}

		subset.indexCount = (uint32_t)data_.indices.size() - subset.indexStart;
		data_.subsets.push_back(subset);

		vertexOffset += mesh->mNumVertices;
	}

	// AABB を計算する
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

	// マテリアルごとのテクスチャを読み込み、描画用の番号へ対応付ける。
	std::vector<int> materialToTexIdx(scene->mNumMaterials, -1);

	for (unsigned int i = 0; i < scene->mNumMaterials; ++i) {
		aiMaterial* material = scene->mMaterials[i];
		aiString str;
		if (material->GetTexture(aiTextureType_DIFFUSE, 0, &str) != aiReturn_SUCCESS) {
			material->GetTexture(aiTextureType_BASE_COLOR, 0, &str);
		}

		if (str.length > 0) {
			ScratchImage mip;
			bool textureReady = false;

			const aiTexture* embeddedTex = scene->GetEmbeddedTexture(str.C_Str());
			if (embeddedTex) {
				if (embeddedTex->mHeight == 0) {
					if (SUCCEEDED(LoadFromWICMemory(
					        embeddedTex->pcData, embeddedTex->mWidth, WIC_FLAGS_FORCE_SRGB, nullptr, mip))) {
						textureReady = true;
					}
				}
			} else {
				std::filesystem::path fullPath(PathUtils::FromUTF8(objPath));
				std::filesystem::path dir = fullPath.parent_path();
				textureReady = LoadModelImage(dir / str.C_Str(), mip);
			}

			if (textureReady) {
				auto tex = CreateTextureResource(device, mip.GetMetadata());
				auto upload = UploadTextureData(tex.Get(), mip, device, cmd);

				D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
				srvDesc.Format = mip.GetMetadata().format;
				srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
				srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
				srvDesc.Texture2D.MipLevels = (UINT)mip.GetMetadata().mipLevels;
				srvDesc.Texture2D.MostDetailedMip = 0;
				srvDesc.Texture2D.PlaneSlice = 0;
				srvDesc.Texture2D.ResourceMinLODClamp = 0.0f;

				texs_.push_back(tex);
				uploads_.push_back(upload);
				srvDescs_.push_back(srvDesc);

				materialToTexIdx[i] = (int)texs_.size() - 1;
			}
		}
	}

	// サブメッシュのマテリアルIDをテクスチャIDに変換
	for (auto& sub : data_.subsets) {
		if (sub.materialIndex >= 0 && sub.materialIndex < materialToTexIdx.size()) {
			sub.materialIndex = materialToTexIdx[sub.materialIndex];
		}
		// -1 にしない (SRV を後から手で差し込めるようにする)
	}

	bool hasBones = !data_.bones.empty();
	NormalizeSkinWeights(data_);
	vb_ = CreateBufferResource(device, sizeof(VertexData) * data_.vertices.size());
	if (!vb_)
		return false;

	if (hasBones) {
		skinnedVb_ = CreateUAVBufferResource(device, sizeof(VertexData) * data_.vertices.size());
		if (!skinnedVb_)
			return false;
	}

	void* vmap = nullptr;
	if (FAILED(vb_->Map(0, nullptr, &vmap)))
		return false;
	std::memcpy(vmap, data_.vertices.data(), sizeof(VertexData) * data_.vertices.size());
	vb_->Unmap(0, nullptr);
	vbv_ = {vb_->GetGPUVirtualAddress(), (UINT)(sizeof(VertexData) * data_.vertices.size()), sizeof(VertexData)};

	if (hasBones && skinnedVb_) {
		skinnedVbv_ = {
		    skinnedVb_->GetGPUVirtualAddress(), (UINT)(sizeof(VertexData) * data_.vertices.size()), sizeof(VertexData)};
	}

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

	// BVH構築
	BuildBVH();

	float sizeMB =
	    (sizeof(VertexData) * data_.vertices.size() + sizeof(uint32_t) * data_.indices.size()) / (1024.0f * 1024.0f);
	std::string detailsStr =
	    std::to_string(data_.vertices.size() / 3) + " Triangles / " + std::to_string(data_.materials.size()) + " Mats";
	NetworkProfiler::GetInstance().RegisterAsset(objPath, "Mesh", sizeMB, detailsStr);

	return true;
}

bool Model::InitializeStaticLOD(
    ID3D12Device* device, const Model& source, int grid, bool grassCards, bool authoredLeaves, bool cluster) {
	if (!source.data_.bones.empty())
		return false;
	std::vector<LodSubset> subsets;
	for (const auto& sub : source.data_.subsets)
		subsets.push_back({sub.indexStart, sub.indexCount, sub.materialIndex});
	auto mesh = authoredLeaves ? ReduceLeafCards(source.data_.vertices, source.data_.indices, subsets, uint32_t(grid))
	            : cluster      ? ClusterStaticMesh(source.data_.vertices, source.data_.indices, subsets, grid)
	                      : ReduceStaticMesh(source.data_.vertices, source.data_.indices, subsets, grid, grassCards);
	if (mesh.indices.empty() || mesh.indices.size() >= source.data_.indices.size() * .95)
		return false;
	data_.vertices = std::move(mesh.vertices);
	data_.indices = std::move(mesh.indices);
	data_.materials = source.data_.materials;
	data_.min = source.data_.min;
	data_.max = source.data_.max;
	for (const auto& sub : mesh.subsets)
		data_.subsets.push_back({sub.first, sub.count, sub.material});
	srvGpus_ = source.srvGpus_;
	texs_ = source.texs_;
	vb_ = CreateBufferResource(device, sizeof(VertexData) * data_.vertices.size());
	ib_ = CreateBufferResource(device, sizeof(uint32_t) * data_.indices.size());
	if (!vb_ || !ib_)
		return false;
	void* mapped = nullptr;
	if (FAILED(vb_->Map(0, nullptr, &mapped)))
		return false;
	std::memcpy(mapped, data_.vertices.data(), sizeof(VertexData) * data_.vertices.size());
	vb_->Unmap(0, nullptr);
	if (FAILED(ib_->Map(0, nullptr, &mapped)))
		return false;
	std::memcpy(mapped, data_.indices.data(), sizeof(uint32_t) * data_.indices.size());
	ib_->Unmap(0, nullptr);
	vbv_ = {vb_->GetGPUVirtualAddress(), UINT(sizeof(VertexData) * data_.vertices.size()), sizeof(VertexData)};
	ibv_ = {ib_->GetGPUVirtualAddress(), UINT(sizeof(uint32_t) * data_.indices.size()), DXGI_FORMAT_R32_UINT};
	indexCount_ = uint32_t(data_.indices.size());
	return true;
}
bool Model::PromoteStaticGeometry(ID3D12Device* device, ID3D12GraphicsCommandList* commands) {
	if (staticGpuGeometry_)
		return true;
	if (!data_.bones.empty() || !vb_ || !ib_)
		return false;
	auto heap = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_DEFAULT);
	ComPtr<ID3D12Resource> gpu[2];
	ID3D12Resource* sources[] = {vb_.Get(), ib_.Get()};
	for (int i = 0; i < 2; ++i) {
		auto desc = CD3DX12_RESOURCE_DESC::Buffer(sources[i]->GetDesc().Width);
		if (FAILED(device->CreateCommittedResource(
		        &heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&gpu[i]))))
			return false;
	}
	for (int i = 0; i < 2; ++i) {
		commands->CopyBufferRegion(gpu[i].Get(), 0, sources[i], 0, sources[i]->GetDesc().Width);
		auto state = (i == 0 ? D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER : D3D12_RESOURCE_STATE_INDEX_BUFFER) |
		             D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
		auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(gpu[i].Get(), D3D12_RESOURCE_STATE_COPY_DEST, state);
		commands->ResourceBarrier(1, &barrier);
	}
	uploads_.push_back(vb_);
	uploads_.push_back(ib_);
	vb_ = gpu[0];
	ib_ = gpu[1];
	vbv_.BufferLocation = vb_->GetGPUVirtualAddress();
	ibv_.BufferLocation = ib_->GetGPUVirtualAddress();
	staticGpuGeometry_ = true;
	return true;
}
void Model::InitializeDynamic(
    ID3D12Device* device, const std::vector<VertexData>& vertices, const std::vector<uint32_t>& indices) {
	staticGpuGeometry_ = false;
	data_.vertices = vertices;
	data_.indices = indices;
	UpdateBounds();

	vb_ = CreateBufferResource(device, sizeof(VertexData) * vertices.size());
	skinnedVb_ = CreateUAVBufferResource(device, sizeof(VertexData) * vertices.size());
	if (vb_ && skinnedVb_) {
		UpdateVertices(vertices);
		vbv_ = {vb_->GetGPUVirtualAddress(), (UINT)(sizeof(VertexData) * vertices.size()), sizeof(VertexData)};
		skinnedVbv_ = {
		    skinnedVb_->GetGPUVirtualAddress(), (UINT)(sizeof(VertexData) * vertices.size()), sizeof(VertexData)};
	}

	if (indices.size() > 0) {
		ib_ = CreateBufferResource(device, sizeof(uint32_t) * indices.size());
		if (ib_) {
			void* imap = nullptr;
			if (SUCCEEDED(ib_->Map(0, nullptr, &imap))) {
				std::memcpy(imap, indices.data(), sizeof(uint32_t) * indices.size());
				ib_->Unmap(0, nullptr);
			}
			ibv_ = {ib_->GetGPUVirtualAddress(), (UINT)(sizeof(uint32_t) * indices.size()), DXGI_FORMAT_R32_UINT};
		}
	}
	indexCount_ = (uint32_t)indices.size();

	// 動的メッシュにおけるBVH構築（地形追従などの必要性があれば追加可能）
	BuildBVH();
}

// 組み立てたメッシュにも範囲の箱が要る: レンダラーは箱が画面外のインスタンスを飛ばす
void Model::UpdateBounds() {
	if (data_.vertices.empty())
		return;
	data_.min = {FLT_MAX, FLT_MAX, FLT_MAX};
	data_.max = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
	for (const auto& v : data_.vertices) {
		data_.min = {
		    (std::min)(data_.min.x, v.position.x), (std::min)(data_.min.y, v.position.y),
		    (std::min)(data_.min.z, v.position.z)};
		data_.max = {
		    (std::max)(data_.max.x, v.position.x), (std::max)(data_.max.y, v.position.y),
		    (std::max)(data_.max.z, v.position.z)};
	}
}

void Model::UpdateVertices(const std::vector<VertexData>& vertices) {
	if (vertices.size() != data_.vertices.size() || !vb_ || staticGpuGeometry_)
		return; // 静的な景色は変更しない。
	data_.vertices = vertices;
	UpdateBounds();
	void* vmap = nullptr;
	if (SUCCEEDED(vb_->Map(0, nullptr, &vmap))) {
		std::memcpy(vmap, vertices.data(), sizeof(VertexData) * vertices.size());
		vb_->Unmap(0, nullptr);
	}
}

void Model::CreateSrvs(
    ID3D12Device* device, ID3D12DescriptorHeap* srvHeap, ID3D12DescriptorHeap* srvHeapMaster, UINT descriptorSize,
    const std::vector<uint32_t>& heapIndices) {
	if (texs_.empty() || heapIndices.size() != texs_.size())
		return;

	srvGpus_.resize(texs_.size());
	for (size_t i = 0; i < texs_.size(); ++i) {
		D3D12_CPU_DESCRIPTOR_HANDLE cpu = srvHeap->GetCPUDescriptorHandleForHeapStart();
		cpu.ptr += (SIZE_T)descriptorSize * heapIndices[i];

		if (srvHeapMaster) {
			D3D12_CPU_DESCRIPTOR_HANDLE cpuMaster = srvHeapMaster->GetCPUDescriptorHandleForHeapStart();
			cpuMaster.ptr += (SIZE_T)descriptorSize * heapIndices[i];
			device->CreateShaderResourceView(texs_[i].Get(), &srvDescs_[i], cpuMaster);
		}

		srvGpus_[i] = srvHeap->GetGPUDescriptorHandleForHeapStart();
		srvGpus_[i].ptr += (UINT64)descriptorSize * heapIndices[i];
		device->CreateShaderResourceView(texs_[i].Get(), &srvDescs_[i], cpu);
	}
}

void Model::Draw(ID3D12GraphicsCommandList* cmd, UINT rootSrvParamIndex, bool useModelTextures, bool useSkinnedVb) {
	cmd->IASetVertexBuffers(0, 1, useSkinnedVb && skinnedVb_ ? &skinnedVbv_ : &vbv_);
	cmd->IASetIndexBuffer(&ibv_);
	cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	if (data_.subsets.empty()) {
		cmd->DrawIndexedInstanced(indexCount_, 1, 0, 0, 0);
	} else {
		for (const auto& sub : data_.subsets) {
			if (useModelTextures && sub.materialIndex >= 0 && sub.materialIndex < (int)srvGpus_.size()) {
				cmd->SetGraphicsRootDescriptorTable(rootSrvParamIndex, srvGpus_[sub.materialIndex]);
			}
			cmd->DrawIndexedInstanced(sub.indexCount, 1, sub.indexStart, 0, 0);
		}
	}
}

void Model::DrawInstanced(
    ID3D12GraphicsCommandList* cmd, UINT instanceCount, UINT rootSrvParamIndex, bool useModelTextures,
    bool useSkinnedVb) {
	cmd->IASetVertexBuffers(0, 1, useSkinnedVb && skinnedVb_ ? &skinnedVbv_ : &vbv_);
	cmd->IASetIndexBuffer(&ibv_);
	cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	if (data_.subsets.empty()) {
		cmd->DrawIndexedInstanced(indexCount_, instanceCount, 0, 0, 0);
	} else {
		for (const auto& sub : data_.subsets) {
			if (useModelTextures && sub.materialIndex >= 0 && sub.materialIndex < (int)srvGpus_.size()) {
				cmd->SetGraphicsRootDescriptorTable(rootSrvParamIndex, srvGpus_[sub.materialIndex]);
			}
			cmd->DrawIndexedInstanced(sub.indexCount, instanceCount, sub.indexStart, 0, 0);
		}
	}
}

void Model::UpdateSkeleton(
    const Node& node, const Matrix4x4& parentMatrix, const Animation& animation, float time,
    const Animation* prevAnimation, float prevTime, float blendFactor, std::vector<Matrix4x4>& skeletonParams,
    std::vector<DebugBone>* debugBones) {
	Matrix4x4 localTransform = node.localMatrix;

	Vector3 trans = node.transform.translate;
	XMFLOAT4 rot = node.transform.rotate;
	Vector3 scale = node.transform.scale;

	auto it = animation.nodeAnimations.find(node.name);
	if (it != animation.nodeAnimations.end()) {
		const NodeAnimation& nodeAnim = it->second;
		trans = CalculateTranslation(nodeAnim.translations, time, node.transform.translate);
		rot = CalculateRotation(nodeAnim.rotations, time, node.transform.rotate);
		scale = CalculateScale(nodeAnim.scales, time, node.transform.scale);
	}

	if (prevAnimation && blendFactor > 0.0f) {
		Vector3 pTrans = node.transform.translate;
		XMFLOAT4 pRot = node.transform.rotate;
		Vector3 pScale = node.transform.scale;

		auto prevIt = prevAnimation->nodeAnimations.find(node.name);
		if (prevIt != prevAnimation->nodeAnimations.end()) {
			const NodeAnimation& prevNodeAnim = prevIt->second;
			pTrans = CalculateTranslation(prevNodeAnim.translations, prevTime, node.transform.translate);
			pRot = CalculateRotation(prevNodeAnim.rotations, prevTime, node.transform.rotate);
			pScale = CalculateScale(prevNodeAnim.scales, prevTime, node.transform.scale);
		}

		// ブレンド
		DirectX::XMVECTOR t1 = DirectX::XMLoadFloat3(reinterpret_cast<const DirectX::XMFLOAT3*>(&pTrans));
		DirectX::XMVECTOR t2 = DirectX::XMLoadFloat3(reinterpret_cast<const DirectX::XMFLOAT3*>(&trans));
		DirectX::XMVECTOR tBlend = DirectX::XMVectorLerp(t1, t2, blendFactor);
		DirectX::XMStoreFloat3(reinterpret_cast<DirectX::XMFLOAT3*>(&trans), tBlend);

		DirectX::XMVECTOR r1 = DirectX::XMLoadFloat4(&pRot);
		DirectX::XMVECTOR r2 = DirectX::XMLoadFloat4(&rot);
		DirectX::XMVECTOR rBlend = DirectX::XMQuaternionSlerp(r1, r2, blendFactor);
		DirectX::XMStoreFloat4(&rot, rBlend);

		DirectX::XMVECTOR s1 = DirectX::XMLoadFloat3(reinterpret_cast<const DirectX::XMFLOAT3*>(&pScale));
		DirectX::XMVECTOR s2 = DirectX::XMLoadFloat3(reinterpret_cast<const DirectX::XMFLOAT3*>(&scale));
		DirectX::XMVECTOR sBlend = DirectX::XMVectorLerp(s1, s2, blendFactor);
		DirectX::XMStoreFloat3(reinterpret_cast<DirectX::XMFLOAT3*>(&scale), sBlend);
	}

	// 少なくともどちらか一方にアニメーション、あるいはブレンドがあれば行列を更新
	// 全くアニメーションがない場合は localMatrix をそのまま使う
	if (it != animation.nodeAnimations.end() || (prevAnimation && blendFactor > 0.0f)) {
		DirectX::XMMATRIX S = DirectX::XMMatrixScaling(scale.x, scale.y, scale.z);
		DirectX::XMMATRIX R = DirectX::XMMatrixRotationQuaternion(DirectX::XMLoadFloat4(&rot));
		DirectX::XMMATRIX T = DirectX::XMMatrixTranslation(trans.x, trans.y, trans.z);
		localTransform = XMToM4(S * R * T);
	}

	DirectX::XMMATRIX localMat = DirectX::XMLoadFloat4x4(reinterpret_cast<const DirectX::XMFLOAT4X4*>(&localTransform));
	DirectX::XMMATRIX parentMat = DirectX::XMLoadFloat4x4(reinterpret_cast<const DirectX::XMFLOAT4X4*>(&parentMatrix));
	Matrix4x4 globalTransform = XMToM4(localMat * parentMat);

	if (debugBones) {
		Vector3 pParent = {parentMatrix.m[3][0], parentMatrix.m[3][1], parentMatrix.m[3][2]};
		if (node.name != "RootNode") {
			debugBones->push_back({node.name, globalTransform, pParent});
		}
	}

	auto boneIt = data_.boneMapping.find(node.name);
	if (boneIt != data_.boneMapping.end()) {
		int boneIndex = boneIt->second;
		if (boneIndex < (int)skeletonParams.size()) {
			DirectX::XMMATRIX offsetMat = DirectX::XMLoadFloat4x4(
			    reinterpret_cast<const DirectX::XMFLOAT4X4*>(&data_.bones[boneIndex].offsetMatrix));
			DirectX::XMMATRIX globalMat =
			    DirectX::XMLoadFloat4x4(reinterpret_cast<const DirectX::XMFLOAT4X4*>(&globalTransform));
			skeletonParams[boneIndex] = XMToM4(offsetMat * globalMat);
		}
	}

	for (const Node& child : node.children) {
		UpdateSkeleton(
		    child, globalTransform, animation, time, prevAnimation, prevTime, blendFactor, skeletonParams, debugBones);
	}
}

void Skeleton::Update() {
	for (Joint& joint : joints) {
		joint.localMatrix = joint.transform.ToMatrix();
		if (joint.parent) {
			joint.skeletonSpaceMatrix =
			    Matrix4x4::Multiply(joint.localMatrix, joints[*joint.parent].skeletonSpaceMatrix);
		} else {
			joint.skeletonSpaceMatrix = joint.localMatrix;
		}
	}
}

} // namespace Engine

namespace Engine {

auto Model::GetSrvGpu(int index) const -> D3D12_GPU_DESCRIPTOR_HANDLE {
	if (index >= 0 && index < srvGpus_.size())
		return srvGpus_[index];
	return D3D12_GPU_DESCRIPTOR_HANDLE{0};
}

void Model::SetMaterialSrv(int index, D3D12_GPU_DESCRIPTOR_HANDLE srv) {
	if (index >= 0) {
		if (index >= srvGpus_.size()) {
			srvGpus_.resize(index + 1, D3D12_GPU_DESCRIPTOR_HANDLE{0});
		}
		srvGpus_[index] = srv;
	}
}

} // namespace Engine
