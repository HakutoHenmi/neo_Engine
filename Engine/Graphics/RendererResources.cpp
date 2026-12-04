// RendererResources.cpp
// 描画先・当たりの確かめ・動くメッシュ・空の箱 (スカイボックス)。
#include "RendererShared.h"

using Microsoft::WRL::ComPtr;
using namespace DirectX;

namespace Engine {

// 外部用のカスタムレンダーターゲット生成
Renderer::CustomRenderTarget Renderer::CreateRenderTarget(uint32_t width, uint32_t height) {
	CustomRenderTarget target{};
	target.width = width;
	target.height = height;

	// Texture (RTV用)
	D3D12_RESOURCE_DESC rd{};
	rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	rd.Width = width;
	rd.Height = height;
	rd.DepthOrArraySize = 1;
	rd.MipLevels = 1;
	rd.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
	rd.SampleDesc.Count = 1;
	rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;

	D3D12_CLEAR_VALUE cv{};
	cv.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
	static const float kClearColor[] = {0.1f, 0.1f, 0.1f, 1.0f};
	std::memcpy(cv.Color, kClearColor, sizeof(float) * 4);

	CD3DX12_HEAP_PROPERTIES heap(D3D12_HEAP_TYPE_DEFAULT);
	dev_->CreateCommittedResource(
	    &heap, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &cv,
	    IID_PPV_ARGS(&target.texture));

	// Depth (DSV用)
	rd.Format = DXGI_FORMAT_D32_FLOAT;
	rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
	D3D12_CLEAR_VALUE dcv{};
	dcv.Format = DXGI_FORMAT_D32_FLOAT;
	dcv.DepthStencil.Depth = 1.0f;
	dev_->CreateCommittedResource(
	    &heap, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_DEPTH_WRITE, &dcv, IID_PPV_ARGS(&target.depth));

	// ディスクリプタ
	uint32_t rtvIdx = rtvCursor_++;
	target.rtv = CD3DX12_CPU_DESCRIPTOR_HANDLE(
	    finalRtvHeap_->GetCPUDescriptorHandleForHeapStart(), rtvIdx,
	    dev_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV));
	dev_->CreateRenderTargetView(target.texture.Get(), nullptr, target.rtv);

	uint32_t dsvIdx = dsvCursor_++;
	target.dsv = CD3DX12_CPU_DESCRIPTOR_HANDLE(
	    shadowDsvHeap_->GetCPUDescriptorHandleForHeapStart(), dsvIdx,
	    dev_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV));
	dev_->CreateDepthStencilView(target.depth.Get(), nullptr, target.dsv);

	uint32_t srvIdx = AllocateSrvIndex();
	target.srvGpu = CD3DX12_GPU_DESCRIPTOR_HANDLE(srvHeap_->GetGPUDescriptorHandleForHeapStart(), srvIdx, srvInc_);
	D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
	srvDesc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
	srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	srvDesc.Texture2D.MipLevels = 1;
	dev_->CreateShaderResourceView(target.texture.Get(), &srvDesc, window_->SRV_CPU((int)srvIdx));
	dev_->CreateShaderResourceView(target.texture.Get(), &srvDesc, window_->SRV_CPU_Master((int)srvIdx));

	return target;
}

void Renderer::BeginCustomRenderTarget(const CustomRenderTarget& target) {
	currentCustomTarget_ = &target;

	auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(
	    target.texture.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
	list_->ResourceBarrier(1, &barrier);

	list_->OMSetRenderTargets(1, &target.rtv, FALSE, &target.dsv);

	static const float kClearColor[] = {0.1f, 0.1f, 0.1f, 1.0f};
	list_->ClearRenderTargetView(target.rtv, kClearColor, 0, nullptr);
	list_->ClearDepthStencilView(target.dsv, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

	D3D12_VIEWPORT vp{};
	vp.Width = (float)target.width;
	vp.Height = (float)target.height;
	vp.MaxDepth = 1.0f;

	D3D12_RECT sc{};
	sc.right = target.width;
	sc.bottom = target.height;

	list_->RSSetViewports(1, &vp);
	list_->RSSetScissorRects(1, &sc);
}

void Renderer::EndCustomRenderTarget() {
	if (!currentCustomTarget_)
		return;

	CD3DX12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
	    currentCustomTarget_->texture.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET,
	    D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
	list_->ResourceBarrier(1, &barrier);

	currentCustomTarget_ = nullptr;

	auto rtvBack = window_->GetCurrentRTV();
	list_->OMSetRenderTargets(1, &rtvBack, FALSE, nullptr);

	ResetGameViewport();
	list_->RSSetViewports(1, &viewport_);
	list_->RSSetScissorRects(1, &scissor_);
}

void Renderer::BeginCollisionCheck(uint32_t maxPairs) {
	collisionRequests_.clear();
	collisionDispatchCount_ = 0;

	if (collisionMaxPairs_ != maxPairs) {
		// 各フレームの枠は WindowDX::EndFrame のフェンスで守られている。その読み戻しは
		// 枠を再利用するときに、GPU を止めずに使える。
		for (uint32_t i = 0; i < kFrameCount; ++i) {
			if (collisionReadbackBuffer_[i] && collisionReadbackMapped_[i])
				collisionReadbackBuffer_[i]->Unmap(0, nullptr);
			collisionReadbackMapped_[i] = nullptr;
			collisionResultCount_[i] = 0;
			collisionResultBuffer_[i].Reset();
			collisionReadbackBuffer_[i].Reset();
			collisionRequestBuffer_[i].Reset();
		}
		collisionMaxPairs_ = 0; // 一旦クリア

		if (maxPairs > 0) {
			uint32_t bufferSize = maxPairs * sizeof(Game::ContactInfo);
			uint32_t requestBufferSize = maxPairs * sizeof(CollisionRequest);

			CD3DX12_HEAP_PROPERTIES defaultHeap(D3D12_HEAP_TYPE_DEFAULT);
			CD3DX12_RESOURCE_DESC resDesc =
			    CD3DX12_RESOURCE_DESC::Buffer(bufferSize, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
			CD3DX12_HEAP_PROPERTIES readbackHeap(D3D12_HEAP_TYPE_READBACK);
			CD3DX12_RESOURCE_DESC readbackDesc = CD3DX12_RESOURCE_DESC::Buffer(bufferSize);
			CD3DX12_RESOURCE_DESC reqDesc = CD3DX12_RESOURCE_DESC::Buffer(requestBufferSize);
			for (uint32_t i = 0; i < kFrameCount; ++i) {
				if (FAILED(dev_->CreateCommittedResource(
				        &defaultHeap, D3D12_HEAP_FLAG_NONE, &resDesc, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, nullptr,
				        IID_PPV_ARGS(&collisionResultBuffer_[i]))) ||
				    FAILED(dev_->CreateCommittedResource(
				        &readbackHeap, D3D12_HEAP_FLAG_NONE, &readbackDesc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
				        IID_PPV_ARGS(&collisionReadbackBuffer_[i]))) ||
				    FAILED(dev_->CreateCommittedResource(
				        &defaultHeap, D3D12_HEAP_FLAG_NONE, &reqDesc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
				        IID_PPV_ARGS(&collisionRequestBuffer_[i]))) ||
				    FAILED(collisionReadbackBuffer_[i]->Map(
				        0, nullptr, reinterpret_cast<void**>(&collisionReadbackMapped_[i]))))
					return;
			}

			collisionMaxPairs_ = maxPairs; // 成功した時のみ更新
		}
	}

	// 衝突要求のクリアは EndCollisionCheck が行う。
}

void Renderer::DispatchCollision(
    MeshHandle /*meshA*/, uint32_t meshBHandle, const Transform& trA, const Game::BoxColliderComponent& bcA,
    const Transform& trB, uint32_t resultIndex) {
	if (!psoCollision_ || !rootSigCompute_ || !collisionResultBuffer_[window_->FrameIndex()])
		return;
	auto* modelB = GetModel(meshBHandle);
	if (!modelB)
		return;

	CollisionRequest req{};
	req.worldA = trA.ToMatrix();
	req.worldB = trB.ToMatrix();
	req.resultIndex = resultIndex;

	// --- 座標空間の変換 (重要: BVHはメッシュのモデル空間にあるため、OBBもそれに合わせる) ---
	XMMATRIX worldA = M4ToXM(req.worldA);
	XMMATRIX worldB = M4ToXM(req.worldB);
	XMMATRIX invWorldB = XMMatrixInverse(nullptr, worldB);

	// OBBの中心を B のモデル空間へ
	XMVECTOR cOrig = XMLoadFloat3(&bcA.center);
	XMVECTOR cWorld = XMVector3TransformCoord(cOrig, worldA);
	XMVECTOR cModelB = XMVector3TransformCoord(cWorld, invWorldB);
	XMStoreFloat3(reinterpret_cast<XMFLOAT3*>(&req.obbCenter), cModelB);

	// OBBの各軸（サイズ込み）を B のモデル空間へ
	float ex = bcA.size.x * 0.5f * std::abs(trA.scale.x);
	float ey = bcA.size.y * 0.5f * std::abs(trA.scale.y);
	float ez = bcA.size.z * 0.5f * std::abs(trA.scale.z);

	XMVECTOR scaledAxisX = XMVectorScale(XMVector3Normalize(worldA.r[0]), ex);
	XMVECTOR scaledAxisY = XMVectorScale(XMVector3Normalize(worldA.r[1]), ey);
	XMVECTOR scaledAxisZ = XMVectorScale(XMVector3Normalize(worldA.r[2]), ez);

	XMVECTOR axisXModelB = XMVector3TransformNormal(scaledAxisX, invWorldB);
	XMVECTOR axisYModelB = XMVector3TransformNormal(scaledAxisY, invWorldB);
	XMVECTOR axisZModelB = XMVector3TransformNormal(scaledAxisZ, invWorldB);

	// モデル空間での新しいサイズ（Extents）を取得
	req.obbExtents.x = XMVectorGetX(XMVector3Length(axisXModelB));
	req.obbExtents.y = XMVectorGetX(XMVector3Length(axisYModelB));
	req.obbExtents.z = XMVectorGetX(XMVector3Length(axisZModelB));

	// 正規化した軸を保存
	XMStoreFloat3(reinterpret_cast<XMFLOAT3*>(&req.obbAxisX), XMVector3Normalize(axisXModelB));
	XMStoreFloat3(reinterpret_cast<XMFLOAT3*>(&req.obbAxisY), XMVector3Normalize(axisYModelB));
	XMStoreFloat3(reinterpret_cast<XMFLOAT3*>(&req.obbAxisZ), XMVector3Normalize(axisZModelB));

	req.numBvhNodes = modelB->GetBvhNodeCount();
	req.meshB = meshBHandle;
	req.vertexCount = modelB->GetVertexCount();
	req.indexCount = modelB->GetIndexCount();
	req.bvhIndexCount = static_cast<uint32_t>(modelB->GetData().bvhIndices.size());
	if (req.numBvhNodes == 0 || req.vertexCount == 0 || req.indexCount == 0 || req.bvhIndexCount == 0 ||
	    modelB->GetBvhNodeBufferAddr() == 0 || modelB->GetBvhIndexBufferAddr() == 0 ||
	    modelB->GetVertexBufferAddr() == 0 || modelB->GetIndexBufferAddr() == 0) {
		return;
	}

	collisionRequests_.push_back(req);
}

void Renderer::DispatchCollision(
    MeshHandle meshA, const Transform& trA, const Game::BoxColliderComponent& bcA, uint32_t resultIndex) {
	DispatchCollision(meshA, 0, trA, bcA, Transform(), resultIndex);
}

void Renderer::DispatchCollision(
    MeshHandle meshA, const Transform& trA, MeshHandle meshB, const Transform& trB, uint32_t resultIndex) {
	// 古いコードとの互換用: MeshA の AABB を OBB として扱う
	Game::BoxColliderComponent bcA;
	auto* modelA = GetModel(meshA);
	if (modelA) {
		const auto& data = modelA->GetData();
		bcA.center = {
		    (data.min.x + data.max.x) * 0.5f, (data.min.y + data.max.y) * 0.5f, (data.min.z + data.max.z) * 0.5f};
		bcA.size = {data.max.x - data.min.x, data.max.y - data.min.y, data.max.z - data.min.z};
	}
	DispatchCollision(meshA, meshB, trA, bcA, trB, resultIndex);
}

void Renderer::EndCollisionCheck() {
	const uint32_t fi = window_->FrameIndex();
	auto* result = collisionResultBuffer_[fi].Get();
	auto* readback = collisionReadbackBuffer_[fi].Get();
	auto* requests = collisionRequestBuffer_[fi].Get();
	if (!result || !readback || !requests || collisionMaxPairs_ == 0)
		return;
	if (collisionRequests_.empty()) {
		collisionResultCount_[fi] = 0;
		return;
	}
	collisionDispatchCount_ = static_cast<uint32_t>(collisionRequests_.size());
	collisionResultCount_[fi] = collisionMaxPairs_;

	// 1. ターゲットメッシュ(meshB)ごとに並び替え（グルーピングのため、効率向上のため）
	std::sort(
	    collisionRequests_.begin(), collisionRequests_.end(),
	    [](const CollisionRequest& a, const CollisionRequest& b) { return a.meshB < b.meshB; });

	// 2. 結果バッファのクリア
	uint32_t bufferSize = collisionMaxPairs_ * sizeof(Game::ContactInfo);
	uint32_t clearOff = upload_[fi].Allocate(bufferSize, 256);
	if (clearOff == UINT32_MAX) {
		collisionResultCount_[fi] = 0;
		return;
	}
	{
		std::memset(upload_[fi].mapped + clearOff, 0, bufferSize);
		auto b1 = CD3DX12_RESOURCE_BARRIER::Transition(
		    result, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_DEST);
		list_->ResourceBarrier(1, &b1);
		list_->CopyBufferRegion(result, 0, upload_[fi].buffer.Get(), clearOff, bufferSize);
		auto b2 = CD3DX12_RESOURCE_BARRIER::Transition(
		    result, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
		list_->ResourceBarrier(1, &b2);
	}

	// 3. 全リクエストデータをGPUに転送
	uint32_t reqSize = (uint32_t)(collisionRequests_.size() * sizeof(CollisionRequest));
	uint32_t reqOff = upload_[fi].Allocate(reqSize, 256);
	if (reqOff != UINT32_MAX) {
		std::memcpy(upload_[fi].mapped + reqOff, collisionRequests_.data(), reqSize);
		auto barrierReq = CD3DX12_RESOURCE_BARRIER::Transition(
		    requests, D3D12_RESOURCE_STATE_GENERIC_READ, D3D12_RESOURCE_STATE_COPY_DEST);
		list_->ResourceBarrier(1, &barrierReq);
		list_->CopyBufferRegion(requests, 0, upload_[fi].buffer.Get(), reqOff, reqSize);
		auto barrierReq2 = CD3DX12_RESOURCE_BARRIER::Transition(
		    requests, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_GENERIC_READ);
		list_->ResourceBarrier(1, &barrierReq2);
	} else {
		collisionResultCount_[fi] = 0;
		return;
	}

	// 4. パイプラインとルートシグネチャの設定
	ID3D12DescriptorHeap* heaps[] = {srvHeap_};
	list_->SetDescriptorHeaps(1, heaps);
	list_->SetPipelineState(psoCollision_.Get());
	list_->SetComputeRootSignature(rootSigCompute_.Get());
	list_->SetComputeRootUnorderedAccessView(4, result->GetGPUVirtualAddress());

	// 5. メッシュごとにグループ化して Dispatch
	uint32_t currentStart = 0;
	while (currentStart < (uint32_t)collisionRequests_.size()) {
		uint32_t meshHandle = collisionRequests_[currentStart].meshB;
		uint32_t count = 0;
		while (currentStart + count < (uint32_t)collisionRequests_.size() &&
		       collisionRequests_[currentStart + count].meshB == meshHandle) {
			count++;
		}
		auto* model = GetModel(meshHandle);
		if (model && model->GetBvhNodeCount() > 0 && model->GetVertexCount() > 0 && model->GetIndexCount() > 0 &&
		    model->GetBvhNodeBufferAddr() != 0 && model->GetBvhIndexBufferAddr() != 0 &&
		    model->GetVertexBufferAddr() != 0 && model->GetIndexBufferAddr() != 0) {
			list_->SetComputeRoot32BitConstant(0, count, 0);
			list_->SetComputeRootShaderResourceView(
			    1, requests->GetGPUVirtualAddress() + currentStart * sizeof(CollisionRequest));
			list_->SetComputeRootShaderResourceView(2, model->GetBvhNodeBufferAddr());
			list_->SetComputeRootShaderResourceView(3, model->GetBvhIndexBufferAddr());
			list_->SetComputeRootShaderResourceView(5, model->GetVertexBufferAddr());
			list_->SetComputeRootShaderResourceView(6, model->GetIndexBufferAddr());
			list_->Dispatch((count + 63) / 64, 1, 1);
		}
		currentStart += count;
	}

	// 6. 結果を読み戻し用バッファにコピー
	auto bCopy = CD3DX12_RESOURCE_BARRIER::Transition(
	    result, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
	list_->ResourceBarrier(1, &bCopy);
	list_->CopyBufferRegion(readback, 0, result, 0, collisionMaxPairs_ * sizeof(Game::ContactInfo));
	auto bBack = CD3DX12_RESOURCE_BARRIER::Transition(
	    result, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	list_->ResourceBarrier(1, &bBack);
	// WindowDX がこのコマンドリストをフレームの残りと一緒に実行し、フェンスを置く。

	// 8. リクエストリストをクリア (重要: 漏れると毎フレーム蓄積する)
	collisionRequests_.clear();
}

bool Renderer::GetCollisionResult(uint32_t resultIndex, Game::ContactInfo& outInfo) const {
	const uint32_t fi = window_->FrameIndex();
	if (resultIndex < collisionResultCount_[fi] && collisionReadbackMapped_[fi]) {
		outInfo = collisionReadbackMapped_[fi][resultIndex];
		return outInfo.intersected > 0;
	}
	return false;
}

bool Renderer::GetCollisionResult(uint32_t resultIndex) const {
	Game::ContactInfo ci;
	return GetCollisionResult(resultIndex, ci);
}

Renderer::MeshHandle
    Renderer::CreateDynamicMesh(const std::vector<VertexData>& vertices, const std::vector<uint32_t>& indices) {
	LoadProfile::Scope profile("dynmesh", std::to_string(vertices.size()) + " verts");
	auto model = std::make_shared<Model>();
	model->InitializeDynamic(dev_, vertices, indices);
	models_.push_back(model);
	return (MeshHandle)(models_.size() - 1);
}

void Renderer::UpdateDynamicMesh(MeshHandle handle, const std::vector<VertexData>& vertices) {
	if (handle < models_.size() && models_[handle]) {
		models_[handle]->UpdateVertices(vertices);
	}
}

Renderer::MeshHandle Renderer::CreateRingMesh(float outerRadius, float innerRadius, uint32_t segments) {
	std::vector<VertexData> vertices;
	std::vector<uint32_t> indices;

	if (segments < 3)
		segments = 3;
	float angleStep = DirectX::XM_2PI / segments;

	for (uint32_t i = 0; i <= segments; ++i) {
		float angle = i * angleStep;
		float c = cosf(angle);
		float s = sinf(angle);

		VertexData vOuter{};
		vOuter.position = {outerRadius * c, 0.0f, outerRadius * s, 1.0f};
		vOuter.normal = {0.0f, 1.0f, 0.0f};
		vOuter.texcoord = {(float)i / segments, 0.0f};
		vertices.push_back(vOuter);

		VertexData vInner{};
		vInner.position = {innerRadius * c, 0.0f, innerRadius * s, 1.0f};
		vInner.normal = {0.0f, 1.0f, 0.0f};
		vInner.texcoord = {(float)i / segments, 1.0f};
		vertices.push_back(vInner);
	}

	for (uint32_t i = 0; i < segments; ++i) {
		uint32_t i0 = i * 2;
		uint32_t i1 = i0 + 1;
		uint32_t i2 = i0 + 2;
		uint32_t i3 = i0 + 3;

		indices.push_back(i0);
		indices.push_back(i1);
		indices.push_back(i2);

		indices.push_back(i1);
		indices.push_back(i3);
		indices.push_back(i2);
	}

	return CreateDynamicMesh(vertices, indices);
}

Renderer::MeshHandle Renderer::CreateCylinderMesh(float radius, float height, uint32_t segments) {
	std::vector<VertexData> vertices;
	std::vector<uint32_t> indices;

	if (segments < 3)
		segments = 3;
	float angleStep = DirectX::XM_2PI / segments;
	float halfHeight = height * 0.5f;

	// 側面
	uint32_t sideOffset = (uint32_t)vertices.size();
	for (uint32_t i = 0; i <= segments; ++i) {
		float angle = i * angleStep;
		float c = cosf(angle);
		float s = sinf(angle);

		VertexData vTop{};
		vTop.position = {radius * c, halfHeight, radius * s, 1.0f};
		vTop.normal = {c, 0.0f, s};
		vTop.texcoord = {(float)i / segments, 0.0f};
		vertices.push_back(vTop);

		VertexData vBot{};
		vBot.position = {radius * c, -halfHeight, radius * s, 1.0f};
		vBot.normal = {c, 0.0f, s};
		vBot.texcoord = {(float)i / segments, 1.0f};
		vertices.push_back(vBot);
	}

	for (uint32_t i = 0; i < segments; ++i) {
		uint32_t i0 = sideOffset + i * 2;
		uint32_t i1 = i0 + 1;
		uint32_t i2 = i0 + 2;
		uint32_t i3 = i0 + 3;

		indices.push_back(i0);
		indices.push_back(i1);
		indices.push_back(i2);

		indices.push_back(i1);
		indices.push_back(i3);
		indices.push_back(i2);
	}

	// 上の蓋
	uint32_t topOffset = (uint32_t)vertices.size();
	VertexData vTopCenter{};
	vTopCenter.position = {0.0f, halfHeight, 0.0f, 1.0f};
	vTopCenter.normal = {0.0f, 1.0f, 0.0f};
	vTopCenter.texcoord = {0.5f, 0.5f};
	vertices.push_back(vTopCenter);

	for (uint32_t i = 0; i <= segments; ++i) {
		float angle = i * angleStep;
		float c = cosf(angle);
		float s = sinf(angle);

		VertexData v{};
		v.position = {radius * c, halfHeight, radius * s, 1.0f};
		v.normal = {0.0f, 1.0f, 0.0f};
		v.texcoord = {c * 0.5f + 0.5f, -s * 0.5f + 0.5f};
		vertices.push_back(v);
	}

	for (uint32_t i = 0; i < segments; ++i) {
		indices.push_back(topOffset);
		indices.push_back(topOffset + 1 + i);
		indices.push_back(topOffset + 1 + i + 1);
	}

	// 下の蓋
	uint32_t botOffset = (uint32_t)vertices.size();
	VertexData vBotCenter{};
	vBotCenter.position = {0.0f, -halfHeight, 0.0f, 1.0f};
	vBotCenter.normal = {0.0f, -1.0f, 0.0f};
	vBotCenter.texcoord = {0.5f, 0.5f};
	vertices.push_back(vBotCenter);

	for (uint32_t i = 0; i <= segments; ++i) {
		float angle = i * angleStep;
		float c = cosf(angle);
		float s = sinf(angle);

		VertexData v{};
		v.position = {radius * c, -halfHeight, radius * s, 1.0f};
		v.normal = {0.0f, -1.0f, 0.0f};
		v.texcoord = {c * 0.5f + 0.5f, s * 0.5f + 0.5f};
		vertices.push_back(v);
	}

	for (uint32_t i = 0; i < segments; ++i) {
		indices.push_back(botOffset);
		indices.push_back(botOffset + 1 + i + 1);
		indices.push_back(botOffset + 1 + i);
	}

	return CreateDynamicMesh(vertices, indices);
}

// ====================================================================
// Skybox / 環境マップ
// ====================================================================

Renderer::TextureHandle Renderer::LoadCubeMap(const std::string& ddsPath) {
	LoadProfile::Scope profile("texture", ddsPath);
	if (ddsPath.empty())
		return 0;

	std::string unifiedPath = PathUtils::GetUnifiedPath(ddsPath);
	auto it = textureCache_.find(unifiedPath);
	if (it != textureCache_.end())
		return it->second;

	std::wstring wpath = PathUtils::FromUTF8(unifiedPath);
	DirectX::TexMetadata meta{};
	DirectX::ScratchImage img;
	HRESULT hr = DirectX::LoadFromDDSFile(wpath.c_str(), DirectX::DDS_FLAGS_NONE, &meta, img);
	if (FAILED(hr)) {
		OutputDebugStringA(("[Renderer] LoadCubeMap FAILED: " + unifiedPath + "\n").c_str());
		return 0;
	}

	// キューブマップであることを確認
	if (!meta.IsCubemap()) {
		OutputDebugStringA(("[Renderer] LoadCubeMap: Not a cubemap: " + unifiedPath + "\n").c_str());
		return 0;
	}

	// リソース作成
	ComPtr<ID3D12Resource> tex;
	{
		D3D12_RESOURCE_DESC desc{};
		desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
		desc.Width = (UINT64)meta.width;
		desc.Height = (UINT)meta.height;
		desc.DepthOrArraySize = (UINT16)meta.arraySize; // キューブマップなので 6 面
		desc.MipLevels = (UINT16)meta.mipLevels;
		desc.Format = meta.format;
		desc.SampleDesc.Count = 1;
		desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
		desc.Flags = D3D12_RESOURCE_FLAG_NONE;

		CD3DX12_HEAP_PROPERTIES heapDefault(D3D12_HEAP_TYPE_DEFAULT);
		hr = dev_->CreateCommittedResource(
		    &heapDefault, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&tex));
		if (FAILED(hr))
			return 0;
	}

	// サブリソースデータの準備とアップロード
	std::vector<D3D12_SUBRESOURCE_DATA> subData;
	const DirectX::Image* imgs = img.GetImages();
	size_t nimages = img.GetImageCount();
	subData.reserve(nimages);
	for (size_t i = 0; i < nimages; ++i) {
		D3D12_SUBRESOURCE_DATA sd{};
		sd.pData = imgs[i].pixels;
		sd.RowPitch = (LONG_PTR)imgs[i].rowPitch;
		sd.SlicePitch = (LONG_PTR)imgs[i].slicePitch;
		subData.push_back(sd);
	}

	UINT64 uploadSize = GetRequiredIntermediateSize(tex.Get(), 0, (UINT)subData.size());
	ComPtr<ID3D12Resource> uploadBuf;
	{
		CD3DX12_HEAP_PROPERTIES heapUp(D3D12_HEAP_TYPE_UPLOAD);
		CD3DX12_RESOURCE_DESC bufDesc = CD3DX12_RESOURCE_DESC::Buffer(uploadSize);
		dev_->CreateCommittedResource(
		    &heapUp, D3D12_HEAP_FLAG_NONE, &bufDesc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
		    IID_PPV_ARGS(&uploadBuf));
	}

	// 一時コマンドリストで転送
	ComPtr<ID3D12CommandAllocator> alloc;
	ComPtr<ID3D12GraphicsCommandList> cmd;
	dev_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&alloc));
	dev_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, alloc.Get(), nullptr, IID_PPV_ARGS(&cmd));

	UpdateSubresources(cmd.Get(), tex.Get(), uploadBuf.Get(), 0, 0, (UINT)subData.size(), subData.data());

	auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(
	    tex.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
	cmd->ResourceBarrier(1, &barrier);
	cmd->Close();
	ID3D12CommandList* ppLists[] = {cmd.Get()};
	queue_->ExecuteCommandLists(1, ppLists);
	WaitGPU();

	// SRV作成 (TextureCube)
	Texture t{};
	t.res = tex;
	const uint32_t srvIdx = AllocateSrvIndex();
	t.srvCpu = window_->SRV_CPU((int)srvIdx);
	t.srvCpuMaster = window_->SRV_CPU_Master((int)srvIdx);
	t.srvGpu = window_->SRV_GPU((int)srvIdx);

	D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
	srvDesc.Format = meta.format;
	srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURECUBE;
	srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	srvDesc.TextureCube.MipLevels = (UINT)meta.mipLevels;
	srvDesc.TextureCube.MostDetailedMip = 0;
	dev_->CreateShaderResourceView(tex.Get(), &srvDesc, t.srvCpu);
	dev_->CreateShaderResourceView(tex.Get(), &srvDesc, t.srvCpuMaster);

	TextureHandle handle = (TextureHandle)textures_.size();
	textures_.push_back(t);
	textureCache_[unifiedPath] = handle;

	OutputDebugStringA(
	    ("[Renderer] LoadCubeMap OK: " + unifiedPath + " handle=" + std::to_string(handle) + "\n").c_str());
	return handle;
}

void Renderer::SetSkyboxTexture(TextureHandle cubeMap) {
	skyboxCubeMapHandle_ = cubeMap;
	if (cubeMap > 0 && cubeMap < textures_.size()) {
		envMapSrvGpu_ = textures_[cubeMap].srvGpu;
	}
}

void Renderer::InitSkyboxMesh() {
	// キューブの頂点（内側向き：天球として見る）
	struct SkyboxVertex {
		float x, y, z;
	};
	SkyboxVertex verts[] = {
	    {-1, -1, -1}, {+1, -1, -1}, {+1, +1, -1}, {-1, +1, -1}, // 前面
	    {-1, -1, +1}, {+1, -1, +1}, {+1, +1, +1}, {-1, +1, +1}, // 背面
	};

	// インデックス（内側向き＝表裏反転）
	uint32_t indices[] = {
	    // 前面 (z-)
	    0,
	    2,
	    1,
	    0,
	    3,
	    2,
	    // 背面 (z+)
	    4,
	    5,
	    6,
	    4,
	    6,
	    7,
	    // 左面 (x-)
	    0,
	    4,
	    7,
	    0,
	    7,
	    3,
	    // 右面 (x+)
	    1,
	    2,
	    6,
	    1,
	    6,
	    5,
	    // 上面 (y+)
	    3,
	    7,
	    6,
	    3,
	    6,
	    2,
	    // 下面 (y-)
	    0,
	    1,
	    5,
	    0,
	    5,
	    4,
	};

	skyboxIndexCount_ = _countof(indices);

	// VB作成
	{
		CD3DX12_HEAP_PROPERTIES hp(D3D12_HEAP_TYPE_UPLOAD);
		CD3DX12_RESOURCE_DESC desc = CD3DX12_RESOURCE_DESC::Buffer(sizeof(verts));
		dev_->CreateCommittedResource(
		    &hp, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&skyboxVB_));
		void* mapped;
		skyboxVB_->Map(0, nullptr, &mapped);
		std::memcpy(mapped, verts, sizeof(verts));
		skyboxVB_->Unmap(0, nullptr);
		skyboxVBV_ = {skyboxVB_->GetGPUVirtualAddress(), sizeof(verts), sizeof(SkyboxVertex)};
	}
	// IB作成
	{
		CD3DX12_HEAP_PROPERTIES hp(D3D12_HEAP_TYPE_UPLOAD);
		CD3DX12_RESOURCE_DESC desc = CD3DX12_RESOURCE_DESC::Buffer(sizeof(indices));
		dev_->CreateCommittedResource(
		    &hp, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&skyboxIB_));
		void* mapped;
		skyboxIB_->Map(0, nullptr, &mapped);
		std::memcpy(mapped, indices, sizeof(indices));
		skyboxIB_->Unmap(0, nullptr);
		skyboxIBV_ = {skyboxIB_->GetGPUVirtualAddress(), sizeof(indices), DXGI_FORMAT_R32_UINT};
	}
}

bool Renderer::InitSkyboxPipeline() {
	// Skybox用 RootSignature: b0(CBFrame), t0(TextureCube), s0(Sampler)
	{
		CD3DX12_DESCRIPTOR_RANGE rangeSRV;
		rangeSRV.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0); // t0: キューブテクスチャ

		CD3DX12_ROOT_PARAMETER params[2]{};
		params[0].InitAsConstantBufferView(0);                                        // b0: CBFrame
		params[1].InitAsDescriptorTable(1, &rangeSRV, D3D12_SHADER_VISIBILITY_PIXEL); // t0

		CD3DX12_STATIC_SAMPLER_DESC samp{};
		samp.Init(0, D3D12_FILTER_MIN_MAG_MIP_LINEAR);

		CD3DX12_ROOT_SIGNATURE_DESC rsDesc;
		rsDesc.Init(_countof(params), params, 1, &samp, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);

		ComPtr<ID3DBlob> blob, err;
		if (FAILED(D3D12SerializeRootSignature(&rsDesc, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &err))) {
			if (err)
				OutputDebugStringA((const char*)err->GetBufferPointer());
			return false;
		}
		if (FAILED(dev_->CreateRootSignature(
		        0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&rootSigSkybox_))))
			return false;
	}

	// シェーダーコンパイル
	auto vs = CompileShaderFromFile(L"Resources/Shaders/SkyboxVS.hlsl", "main", "vs_5_0");
	auto ps = CompileShaderFromFile(L"Resources/Shaders/SkyboxPS.hlsl", "main", "ps_5_0");
	if (!vs || !ps) {
		OutputDebugStringA("[Renderer] Skybox shader compile failed\n");
		return false;
	}

	// PSO作成
	D3D12_INPUT_ELEMENT_DESC layout[] = {
	    {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
	};

	D3D12_GRAPHICS_PIPELINE_STATE_DESC pso{};
	pso.InputLayout = {layout, _countof(layout)};
	pso.pRootSignature = rootSigSkybox_.Get();
	pso.VS = {vs->GetBufferPointer(), vs->GetBufferSize()};
	pso.PS = {ps->GetBufferPointer(), ps->GetBufferSize()};
	pso.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
	pso.RasterizerState.CullMode = D3D12_CULL_MODE_NONE; // 内側を描画
	pso.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
	pso.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
	pso.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL; // z=1.0でも描画
	pso.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO; // 深度書き込みOFF
	pso.SampleMask = UINT_MAX;
	pso.NumRenderTargets = 1;
	pso.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
	pso.DSVFormat = DXGI_FORMAT_D32_FLOAT;
	pso.SampleDesc.Count = 1;
	pso.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;

	if (FAILED(dev_->CreateGraphicsPipelineState(&pso, IID_PPV_ARGS(&psoSkybox_)))) {
		OutputDebugStringA("[Renderer] Skybox PSO creation failed\n");
		return false;
	}

	OutputDebugStringA("[Renderer] Skybox pipeline initialized OK\n");
	return true;
}

void Renderer::DrawSkybox() {
	if (!psoSkybox_ || skyboxCubeMapHandle_ == 0 || skyboxCubeMapHandle_ >= textures_.size())
		return;
	if (skyboxIndexCount_ == 0)
		return;

	list_->SetPipelineState(psoSkybox_.Get());
	list_->SetGraphicsRootSignature(rootSigSkybox_.Get());

	// CBFrame バインド
	if (cbFrameAddr_ != 0)
		list_->SetGraphicsRootConstantBufferView(0, cbFrameAddr_);

	// キューブマップテクスチャ バインド
	list_->SetGraphicsRootDescriptorTable(1, textures_[skyboxCubeMapHandle_].srvGpu);

	list_->IASetVertexBuffers(0, 1, &skyboxVBV_);
	list_->IASetIndexBuffer(&skyboxIBV_);
	list_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	list_->DrawIndexedInstanced(skyboxIndexCount_, 1, 0, 0, 0);
}

} // namespace Engine
