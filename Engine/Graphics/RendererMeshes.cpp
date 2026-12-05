// RendererMeshes.cpp
// メッシュ・パーティクル・スプライトの描画の受け付けと遠くの LOD。
#include "RendererShared.h"

using Microsoft::WRL::ComPtr;
using namespace DirectX;

namespace Engine {

void Renderer::DrawMeshInstanced(
    MeshHandle mesh, TextureHandle texture, const Transform& transform, const Vector4& mulColor,
    const std::string& shaderName, const std::vector<TextureHandle>& extraTex) {
	DrawMeshInstanced(mesh, texture, transform.ToMatrix(), mulColor, shaderName, extraTex);
}

void Renderer::DrawMeshInstanced(
    MeshHandle mesh, TextureHandle texture, const Matrix4x4& worldMatrix, const Vector4& mulColor,
    const std::string& shaderName, const std::vector<TextureHandle>& extraTex, uint64_t motionId) {
	const bool scenery = shaderName == "EnvironmentSurface" || shaderName == "MeadowGround";
	auto rtMesh = mesh; // レイはカメラに依らない形を使う。
	if (sceneryOptimized_ && scenery && shaderName != "MeadowGround")
		rtMesh = GetDistanceLodMeshes(mesh)[1];
	if (scenery && (graphicsSettings_.rtReflections || graphicsSettings_.rtIndirect))
		mesh = rtMesh;
	else if (
	    sceneryOptimized_ && (shaderName == "CitySurface" || shaderName == "LowpolySurface") &&
	    TooSmallOnScreen(mesh, worldMatrix))
		return;
	else
		mesh = SelectDistanceLod(mesh, worldMatrix);
	if ((graphicsSettings_.rtShadows || graphicsSettings_.rtReflections || graphicsSettings_.rtIndirect) &&
	    psoRtShadow_ && (shaderName == "EnvironmentSurface" || shaderName == "MeadowGround"))
		rtInstances_.push_back(
		    {rtMesh, worldMatrix, texture, extraTex.empty() ? neutralNormal_ : extraTex[0],
		     extraTex.size() > 1 ? extraTex[1] : 0, mulColor, shaderName == "MeadowGround"});
	if (dlssActive_ && motionId)
		temporalJobs_.push_back({motionId, mesh, texture, worldMatrix});
	// キャッシュチェック (前回のドローコールと同じアセットなら検索をスキップ)
	if (lastIDCIndex_ != -1 && lastIDCIndex_ < (int)instancedDrawCalls_.size()) {
		auto& last = instancedDrawCalls_[lastIDCIndex_];
		if (last.mesh == mesh && last.tex == texture && last.shaderName == shaderName && last.extraTex == extraTex) {
			InstanceData data;
			data.world = worldMatrix;
			data.color = mulColor;
			data.uvScaleOffset = {1, 1, 0, 0};
			last.instances.push_back(data);
			return;
		}
	}

	// 既存のInstancedDrawCallを探す
	auto it = std::find_if(instancedDrawCalls_.begin(), instancedDrawCalls_.end(), [&](const InstancedDrawCall& idc) {
		return idc.mesh == mesh && idc.tex == texture && idc.shaderName == shaderName && idc.extraTex == extraTex;
	});

	if (it == instancedDrawCalls_.end()) {
		InstancedDrawCall newIdc;
		newIdc.mesh = mesh;
		newIdc.tex = texture;
		newIdc.extraTex = extraTex;
		newIdc.shaderName = shaderName;
		instancedDrawCalls_.push_back(newIdc);
		it = instancedDrawCalls_.end() - 1;
	}

	lastIDCIndex_ = static_cast<int>(std::distance(instancedDrawCalls_.begin(), it));

	InstanceData data;
	data.world = worldMatrix;
	data.color = mulColor;
	data.uvScaleOffset = {1, 1, 0, 0}; // デフォルト
	it->instances.push_back(data);
}

void Renderer::DrawParticleInstanced(
    MeshHandle mesh, TextureHandle texture, const Transform& transform, const Vector4& mulColor,
    const Vector4& uvScaleOffset, const std::string& shaderName) {
	auto it = std::find_if(
	    instancedParticleDrawCalls_.begin(), instancedParticleDrawCalls_.end(), [&](const InstancedDrawCall& idc) {
		    return idc.mesh == mesh && idc.tex == texture && idc.shaderName == shaderName;
	    });

	if (it == instancedParticleDrawCalls_.end()) {
		InstancedDrawCall newIdc;
		newIdc.mesh = mesh;
		newIdc.tex = texture;
		newIdc.shaderName = shaderName;
		instancedParticleDrawCalls_.push_back(newIdc);
		it = instancedParticleDrawCalls_.end() - 1;
	}

	InstanceData data;
	data.world = transform.ToMatrix();
	data.color = mulColor;
	data.uvScaleOffset = uvScaleOffset;
	it->instances.push_back(data);
}

void Renderer::DrawLiquidParticleInstanced(
    MeshHandle mesh, TextureHandle texture, const Transform& transform, const Vector4& mulColor,
    const Vector4& uvScaleOffset, const std::string& shaderName) {
	auto it = std::find_if(
	    liquidParticleDrawCalls_.begin(), liquidParticleDrawCalls_.end(), [&](const InstancedDrawCall& idc) {
		    return idc.mesh == mesh && idc.tex == texture && idc.shaderName == shaderName;
	    });

	if (it == liquidParticleDrawCalls_.end()) {
		InstancedDrawCall newIdc;
		newIdc.mesh = mesh;
		newIdc.tex = texture;
		newIdc.shaderName = shaderName;
		liquidParticleDrawCalls_.push_back(newIdc);
		it = liquidParticleDrawCalls_.end() - 1;
	}

	InstanceData data;
	data.world = transform.ToMatrix();
	data.color = mulColor;
	data.uvScaleOffset = uvScaleOffset;
	it->instances.push_back(data);
}

Renderer::MeshHandle Renderer::LoadObjMesh(const std::string& objFilePath) {
	LoadProfile::Scope profile("mesh", objFilePath);
	if (objFilePath.empty())
		return 0;

	std::string unifiedPath = PathUtils::GetUnifiedPath(objFilePath);
	auto it = meshCache_.find(unifiedPath);
	if (it != meshCache_.end())
		return (MeshHandle)it->second;

	// 一時的なコマンドリストを作成して使用する
	ComPtr<ID3D12CommandAllocator> alloc;
	ComPtr<ID3D12GraphicsCommandList> cmd;
	if (FAILED(dev_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&alloc)))) {
		return 0;
	}
	if (FAILED(dev_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, alloc.Get(), nullptr, IID_PPV_ARGS(&cmd)))) {
		return 0;
	}

	auto model = std::make_shared<Model>();

	// 作成した一時コマンドリストを渡す
	if (!model->Load(dev_, cmd.Get(), unifiedPath)) {
		return 0;
	}

	// コマンドリストを閉じて実行
	cmd->Close();
	ID3D12CommandList* ppCommandLists[] = {cmd.Get()};
	queue_->ExecuteCommandLists(1, ppCommandLists);

	// 完了を待機 (テクスチャ転送を確実にするため)。まとめ読み中は同じキューの順序に任せ、
	// 待ちは EndAssetBatch で 1 回にまとめる (コマンドリストはそれまで保持する)
	if (assetBatchDepth_ > 0) {
		pendingMeshUploads_.emplace_back(alloc, cmd);
		LoadingScreen::Pump();
	} else
		WaitGPU();

	if (model->HasTexture()) {
		std::vector<uint32_t> indices;
		for (uint32_t i = 0; i < model->GetTextureCount(); ++i) {
			indices.push_back(AllocateSrvIndex());
		}
		model->CreateSrvs(dev_, srvHeap_, window_->SRV_CPU_Heap(), srvInc_, indices);
	}

	MeshHandle handle = (MeshHandle)models_.size();
	models_.push_back(model);
	meshCache_[unifiedPath] = (int)handle;
	return handle;
}

Model* Renderer::GetModel(MeshHandle handle) {
	if (handle == 0 || handle >= models_.size())
		return nullptr;
	return models_[handle].get();
}
void Renderer::PrepareDistanceLods(uint32_t mesh, bool grassCards, bool authoredLeaves) {
	sceneryOptimized_ = wcsstr(GetCommandLineW(), L"--scenery-baseline") == nullptr;
	if (authoredLeaves && !sceneryOptimized_)
		return;
	if (sceneryLods_.count(mesh))
		return;
	// まとめ読み中は予約だけして、EndAssetBatch で並列に作る
	if (assetBatchDepth_ > 0) {
		for (const auto& p : pendingLods_)
			if (p.mesh == mesh)
				return;
		pendingLods_.push_back({mesh, grassCards, authoredLeaves});
		return;
	}
	LoadProfile::Scope profile("lod", std::to_string(mesh));
	std::vector<LodJob> jobs(1);
	jobs[0].mesh = mesh;
	jobs[0].grassCards = grassCards;
	jobs[0].authoredLeaves = authoredLeaves;
	jobs[0].valid = BuildDistanceLods_(jobs[0]);
	FinishDistanceLods_(jobs);
}
// CPU 側: 範囲を求め、2 段階の簡略化モデルを作る。models_ には触れないので複数のスレッドから同時に呼べる
bool Renderer::BuildDistanceLods_(LodJob& job) const {
	auto* source = job.mesh != 0 && job.mesh < models_.size() ? models_[job.mesh].get() : nullptr;
	if (!source || !source->GetData().bones.empty())
		return false;
	auto& lod = job.lod;
	lod.meshes.fill(job.mesh);
	lod.foliage = job.authoredLeaves;
	Vector3 lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};
	for (const auto& v : source->GetData().vertices) {
		lo.x = (std::min)(lo.x, v.position.x);
		lo.y = (std::min)(lo.y, v.position.y);
		lo.z = (std::min)(lo.z, v.position.z);
		hi.x = (std::max)(hi.x, v.position.x);
		hi.y = (std::max)(hi.y, v.position.y);
		hi.z = (std::max)(hi.z, v.position.z);
	}
	lod.center = (lo + hi) * .5f;
	Vector3 half = (hi - lo) * .5f;
	lod.radius = std::sqrt(half.x * half.x + half.y * half.y + half.z * half.z);
	for (int level = 1; level <= 2; ++level) {
		auto reduced = std::make_shared<Model>();
		// 固い物の遠景レベル: 辺の縮約は UV の継ぎ目をすべて残すので、細かいスキャンの小物はほとんど減らなかった。代わりに 16 マスの格子でクラスタにまとめる
		const bool cluster = level == 2 && !job.grassCards && !job.authoredLeaves;
		int reduction = job.authoredLeaves ? (level == 1 ? 4 : 12)
		                : job.grassCards   ? (level == 1 ? 2 : 4)
		                                   : (level == 1 ? 32
		                                      : cluster  ? 16
		                                                 : 20);
		if (reduced->InitializeStaticLOD(dev_, *source, reduction, job.grassCards, job.authoredLeaves, cluster))
			job.reduced[size_t(level - 1)] = reduced;
	}
	return true;
}
// メインスレッド: 簡略化モデルを登録し、全メッシュの頂点を 1 回の GPU 待ちで DEFAULT ヒープへ移す
void Renderer::FinishDistanceLods_(std::vector<LodJob>& jobs) {
	for (auto& job : jobs) {
		if (!job.valid)
			continue;
		for (int level = 1; level <= 2; ++level) {
			if (auto& reduced = job.reduced[size_t(level - 1)]) {
				job.lod.meshes[level] = uint32_t(models_.size());
				models_.push_back(reduced);
			} else
				job.lod.meshes[level] = job.lod.meshes[level - 1];
		}
	}
	if (sceneryOptimized_) {
		ComPtr<ID3D12CommandAllocator> allocator;
		ComPtr<ID3D12GraphicsCommandList> commands;
		if (SUCCEEDED(dev_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&allocator))) &&
		    SUCCEEDED(dev_->CreateCommandList(
		        0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator.Get(), nullptr, IID_PPV_ARGS(&commands)))) {
			for (const auto& job : jobs)
				if (job.valid)
					for (auto handle : job.lod.meshes)
						models_[handle]->PromoteStaticGeometry(dev_, commands.Get());
			if (SUCCEEDED(commands->Close())) {
				ID3D12CommandList* lists[] = {commands.Get()};
				queue_->ExecuteCommandLists(1, lists);
				WaitGPU();
				for (const auto& job : jobs)
					if (job.valid)
						for (auto handle : job.lod.meshes)
							models_[handle]->ReleaseUploadBuffers();
			}
		}
	}
	for (const auto& job : jobs)
		if (job.valid)
			sceneryLods_.emplace(job.mesh, job.lod);
}
std::array<uint32_t, 3> Renderer::GetDistanceLodMeshes(uint32_t mesh) const {
	auto it = sceneryLods_.find(mesh);
	return it == sceneryLods_.end() ? std::array<uint32_t, 3>{mesh, mesh, mesh} : it->second.meshes;
}
uint32_t Renderer::SelectDistanceLod(uint32_t mesh, const Matrix4x4& world) {
	auto it = sceneryLods_.find(mesh);
	if (it == sceneryLods_.end())
		return mesh;
	const auto& lod = it->second;
	auto center = lod.center;
	Vector3 point{
	    center.x * world.m[0][0] + center.y * world.m[1][0] + center.z * world.m[2][0] + world.m[3][0],
	    center.x * world.m[0][1] + center.y * world.m[1][1] + center.z * world.m[2][1] + world.m[3][1],
	    center.x * world.m[0][2] + center.y * world.m[1][2] + center.z * world.m[2][2] + world.m[3][2]};
	float scale = 0;
	for (int a = 0; a < 3; ++a)
		scale = (std::max)(
		    scale,
		    std::sqrt(world.m[a][0] * world.m[a][0] + world.m[a][1] * world.m[a][1] + world.m[a][2] * world.m[a][2]));
	Vector3 delta = point - cbFrame_.cameraPos;
	float distance = std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
	int level = distanceLodEnabled_ ? (lod.foliage ? (distance > 60   ? 2
	                                                  : distance > 22 ? 1
	                                                                  : 0)
	                                               : DistanceLodLevel(distance, lod.radius * scale))
	                                : 0;
	uint32_t selected = lod.meshes[level];
	sceneryLodStats_.originalIndices += models_[mesh]->GetIndexCount();
	sceneryLodStats_.selectedIndices += models_[selected]->GetIndexCount();
	sceneryLodStats_.originalVertices += models_[mesh]->GetVertexCount();
	sceneryLodStats_.selectedVertices += models_[selected]->GetVertexCount();
	++sceneryLodStats_.instances[level];
	return selected;
}
bool Renderer::TooSmallOnScreen(uint32_t mesh, const Matrix4x4& world) const {
	auto it = sceneryLods_.find(mesh);
	if (it == sceneryLods_.end())
		return false;
	const auto& lod = it->second;
	const auto& c = lod.center;
	Vector3 point{
	    c.x * world.m[0][0] + c.y * world.m[1][0] + c.z * world.m[2][0] + world.m[3][0],
	    c.x * world.m[0][1] + c.y * world.m[1][1] + c.z * world.m[2][1] + world.m[3][1],
	    c.x * world.m[0][2] + c.y * world.m[1][2] + c.z * world.m[2][2] + world.m[3][2]};
	float scale = 0;
	for (int a = 0; a < 3; ++a)
		scale = (std::max)(
		    scale,
		    std::sqrt(world.m[a][0] * world.m[a][0] + world.m[a][1] * world.m[a][1] + world.m[a][2] * world.m[a][2]));
	Vector3 d = point - cbFrame_.cameraPos;
	return TooSmallToDraw(std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z), lod.radius * scale);
}
bool Renderer::SceneryVisible(uint32_t mesh, const Matrix4x4& world, const Matrix4x4& viewProjection) const {
	if (!mesh || mesh >= models_.size())
		return true;
	const auto& data = models_[mesh]->GetData();
	if (data.min.x > data.max.x || (data.min.x == data.max.x && data.min.y == data.max.y && data.min.z == data.max.z))
		return true; // 範囲が不明
	auto transform = M4ToXM(world) * M4ToXM(viewProjection);
	uint32_t outside = 63;
	for (int i = 0; i < 8; ++i) {
		auto p = DirectX::XMVectorSet(
		    i & 1 ? data.max.x : data.min.x, i & 2 ? data.max.y : data.min.y, i & 4 ? data.max.z : data.min.z, 1);
		DirectX::XMFLOAT4 clip;
		DirectX::XMStoreFloat4(&clip, DirectX::XMVector4Transform(p, transform));
		uint32_t mask = (clip.x < -clip.w ? 1u : 0u) | (clip.x > clip.w ? 2u : 0u) | (clip.y < -clip.w ? 4u : 0u) |
		                (clip.y > clip.w ? 8u : 0u) | (clip.z < 0 ? 16u : 0u) | (clip.z > clip.w ? 32u : 0u);
		outside &= mask;
	}
	return outside == 0;
}

bool Renderer::LoadAdditionalAnimation(MeshHandle handle, const std::string& animPath) {
	Model* model = GetModel(handle);
	if (!model)
		return false;

	std::string unifiedPath = PathUtils::GetUnifiedPath(animPath);
	return model->LoadAdditionalAnimation(unifiedPath);
}

void Renderer::DrawMesh(
    MeshHandle meshH, TextureHandle texH, const Transform& tr, const Vector4& mulColor, const std::string& shaderName,
    float reflectivity, bool useCubemap) {
	DrawMesh(meshH, texH, tr.ToMatrix(), mulColor, shaderName, reflectivity, useCubemap);
}

void Renderer::DrawMesh(
    MeshHandle meshH, TextureHandle texH, const Matrix4x4& worldMatrix, const Vector4& mulColor,
    const std::string& shaderName, float reflectivity, bool useCubemap) {
	meshH = SelectDistanceLod(meshH, worldMatrix);
	if (meshH == 0 || meshH >= models_.size())
		return;

	DrawCall dc{};
	dc.mesh = meshH;
	dc.tex = texH;
	dc.worldMatrix = worldMatrix;
	dc.color = mulColor;
	dc.shaderName = shaderName;
	dc.reflectivity = reflectivity;
	dc.useCubemap = useCubemap;
	drawCalls_.push_back(dc);
}

// UVスケール・オフセット付きパーティクル描画
void Renderer::DrawParticle(
    MeshHandle meshH, TextureHandle texH, const Transform& tr, const Vector4& mulColor, const Vector4& uvScaleOffset,
    const std::string& shaderName) {
	DrawParticle(meshH, texH, tr.ToMatrix(), mulColor, uvScaleOffset, shaderName);
}

void Renderer::DrawParticle(
    MeshHandle meshH, TextureHandle texH, const Matrix4x4& worldMatrix, const Vector4& mulColor,
    const Vector4& uvScaleOffset, const std::string& shaderName) {
	if (meshH == 0 || meshH >= models_.size())
		return;

	DrawCall dc{};
	dc.mesh = meshH;
	dc.tex = texH;
	dc.worldMatrix = worldMatrix;
	dc.color = mulColor;
	dc.shaderName = shaderName;
	dc.isParticle = true;
	dc.uvScaleOffset = uvScaleOffset;
	drawCalls_.push_back(dc);
}

void Renderer::DrawSkinnedMesh(
    MeshHandle meshH, TextureHandle texH, const Transform& tr, const std::vector<Matrix4x4>& bones,
    const Vector4& mulColor) {
	DrawSkinnedMesh(meshH, texH, tr.ToMatrix(), bones, mulColor);
}

void Renderer::DrawSkinnedMesh(
    MeshHandle meshH, TextureHandle texH, const Matrix4x4& worldMatrix, const std::vector<Matrix4x4>& bones,
    const Vector4& mulColor) {
	if (meshH == 0 || meshH >= models_.size())
		return;

	DrawCall dc{};
	dc.mesh = meshH;
	dc.tex = texH;
	dc.worldMatrix = worldMatrix;
	dc.color = mulColor;
	dc.shaderName = "Skinning";
	dc.isSkinned = true;
	dc.bones = bones;
	drawCalls_.push_back(dc);
}

void Renderer::DrawSprite(TextureHandle texH, const SpriteDesc& s) {
	if (texH == 0 || texH >= textures_.size())
		return;
	if (uiThreadActive_ && !tUiThread_)
		return;
	(topQueue_ ? topSprites_ : overlayQueue_ ? overlaySprites_ : spriteDrawCalls_).push_back({texH, s});
}

void Renderer::DrawSprite9Slice(TextureHandle texH, const Sprite9SliceDesc& s) {
	if (texH >= textures_.size() || !textures_[texH].res)
		return;

	D3D12_RESOURCE_DESC texDesc = textures_[texH].res->GetDesc();
	float tw = (float)texDesc.Width;
	float th = (float)texDesc.Height;

	float x[4] = {s.x, s.x + s.left, s.x + s.w - s.right, s.x + s.w};
	float y[4] = {s.y, s.y + s.top, s.y + s.h - s.bottom, s.y + s.h};
	float u[4] = {0, s.left / tw, (tw - s.right) / tw, 1};
	float v[4] = {0, s.top / th, (th - s.bottom) / th, 1};

	for (int row = 0; row < 3; ++row) {
		for (int col = 0; col < 3; ++col) {
			float w = x[col + 1] - x[col];
			float h = y[row + 1] - y[row];
			if (w <= 0.01f || h <= 0.01f)
				continue;

			SpriteDesc sd;
			sd.x = x[col];
			sd.y = y[row];
			sd.w = w;
			sd.h = h;
			sd.color = s.color;
			sd.rotationRad = s.rotationRad;
			sd.uvScaleOffset = {u[col + 1] - u[col], v[row + 1] - v[row], u[col], v[row]};
			sd.layer = s.layer; // レイヤー引き継ぎ
			DrawSprite(texH, sd);
		}
	}
}

void Renderer::FlushOverlayQueue() {
	// 重ねる待ち行列 → 一番上の待ち行列の順。それぞれ絵の後に文字
	auto flush = [&](std::vector<SpriteDrawCall>& sprites,
	                 std::unordered_map<std::string, std::vector<TextVertex>>& text) {
		if (sprites.empty() && text.empty())
			return;
		spriteDrawCalls_.swap(sprites);
		sprites.clear();
		textVerticesMap_.swap(text);
		text.clear();
		FlushSprites();
		FlushText();
		spriteDrawCalls_.clear();
	};
	flush(overlaySprites_, overlayText_);
	flush(topSprites_, topText_);
}

} // namespace Engine
