// ModelBvh.cpp
// モデルの当たり判定用の BVH と、光線との交差。
#include "ModelShared.h"

// Assimp のヘッダー

using Microsoft::WRL::ComPtr;
using namespace DirectX;

namespace Engine {

void Model::BuildBVH() {
	if (data_.indices.empty())
		return;

	data_.bvhNodes.clear();
	data_.bvhIndices.clear();

	uint32_t numTriangles = (uint32_t)data_.indices.size() / 3;
	data_.bvhIndices.reserve(numTriangles);
	for (uint32_t i = 0; i < numTriangles; ++i)
		data_.bvhIndices.push_back(i);

	// ルートノード
	BVHNode root{};
	root.firstTriangle = 0;
	root.triangleCount = numTriangles;
	data_.bvhNodes.push_back(root);

	UpdateNodeBounds(0);
	SubdivideBVH(0);

	// GPU用バッファの構築と転送
	if (!data_.bvhNodes.empty()) {
		// UPLOAD ヒープへ CPU から書き込み、GPU は GENERIC_READ 状態で参照する。
		vbBvhNodes_ = CreateBufferResource(nullptr, data_.bvhNodes.size() * sizeof(BVHNode));
		if (vbBvhNodes_) {
			void* nodePtr = nullptr;
			if (SUCCEEDED(vbBvhNodes_->Map(0, nullptr, &nodePtr))) {
				std::memcpy(nodePtr, data_.bvhNodes.data(), data_.bvhNodes.size() * sizeof(BVHNode));
				vbBvhNodes_->Unmap(0, nullptr);
			}
		}

		vbBvhIndices_ = CreateBufferResource(nullptr, data_.bvhIndices.size() * sizeof(uint32_t));
		if (vbBvhIndices_) {
			void* indexPtr = nullptr;
			if (SUCCEEDED(vbBvhIndices_->Map(0, nullptr, &indexPtr))) {
				std::memcpy(indexPtr, data_.bvhIndices.data(), data_.bvhIndices.size() * sizeof(uint32_t));
				vbBvhIndices_->Unmap(0, nullptr);
			}
		}
	}
}

void Model::UpdateNodeBounds(uint32_t nodeIdx) {
	BVHNode& node = data_.bvhNodes[nodeIdx];
	node.min = {FLT_MAX, FLT_MAX, FLT_MAX};
	node.max = {-FLT_MAX, -FLT_MAX, -FLT_MAX};

	for (uint32_t i = 0; i < node.triangleCount; ++i) {
		uint32_t triIdx = data_.bvhIndices[node.firstTriangle + i];
		for (int v = 0; v < 3; ++v) {
			const auto& pos = data_.vertices[data_.indices[triIdx * 3 + v]].position;
			node.min.x = (std::min)(node.min.x, pos.x);
			node.min.y = (std::min)(node.min.y, pos.y);
			node.min.z = (std::min)(node.min.z, pos.z);
			node.max.x = (std::max)(node.max.x, pos.x);
			node.max.y = (std::max)(node.max.y, pos.y);
			node.max.z = (std::max)(node.max.z, pos.z);
		}
	}
}

void Model::SubdivideBVH(uint32_t nodeIdx) {
	// ノードの参照を取得（注意：bvhNodesの再確保により無効になる可能性があるため、分割後に再取得する）
	if (data_.bvhNodes[nodeIdx].triangleCount <= 4)
		return;

	// 分割軸の決定 (最も長い軸を選択)
	Vector3 extent = data_.bvhNodes[nodeIdx].max - data_.bvhNodes[nodeIdx].min;
	int axis = 0;
	if (extent.y > extent.x)
		axis = 1;
	if (extent.z > (axis == 0 ? extent.x : extent.y))
		axis = 2;

	float splitPos = ((axis == 0 ? data_.bvhNodes[nodeIdx].min.x
	                             : (axis == 1 ? data_.bvhNodes[nodeIdx].min.y : data_.bvhNodes[nodeIdx].min.z)) +
	                  (axis == 0 ? data_.bvhNodes[nodeIdx].max.x
	                             : (axis == 1 ? data_.bvhNodes[nodeIdx].max.y : data_.bvhNodes[nodeIdx].max.z))) *
	                 0.5f;

	// 三角形を左右に分ける (in-place partitioning)
	int i = data_.bvhNodes[nodeIdx].firstTriangle;
	int j = data_.bvhNodes[nodeIdx].firstTriangle + data_.bvhNodes[nodeIdx].triangleCount - 1;
	while (i <= j) {
		uint32_t triIdx = data_.bvhIndices[i];
		Vector3 center = (Vector3{
		                      data_.vertices[data_.indices[triIdx * 3]].position.x,
		                      data_.vertices[data_.indices[triIdx * 3]].position.y,
		                      data_.vertices[data_.indices[triIdx * 3]].position.z} +
		                  Vector3{
		                      data_.vertices[data_.indices[triIdx * 3 + 1]].position.x,
		                      data_.vertices[data_.indices[triIdx * 3 + 1]].position.y,
		                      data_.vertices[data_.indices[triIdx * 3 + 1]].position.z} +
		                  Vector3{
		                      data_.vertices[data_.indices[triIdx * 3 + 2]].position.x,
		                      data_.vertices[data_.indices[triIdx * 3 + 2]].position.y,
		                      data_.vertices[data_.indices[triIdx * 3 + 2]].position.z}) /
		                 3.0f;

		float val = (axis == 0 ? center.x : (axis == 1 ? center.y : center.z));
		if (val < splitPos)
			i++;
		else {
			std::swap(data_.bvhIndices[i], data_.bvhIndices[j]);
			j--;
		}
	}

	uint32_t leftCount = i - data_.bvhNodes[nodeIdx].firstTriangle;
	if (leftCount == 0 || leftCount == data_.bvhNodes[nodeIdx].triangleCount)
		return;

	uint32_t firstTri = data_.bvhNodes[nodeIdx].firstTriangle;
	uint32_t triCount = data_.bvhNodes[nodeIdx].triangleCount;

	// 子ノードを作成
	int leftIdx = (int)data_.bvhNodes.size();
	BVHNode left{};
	left.firstTriangle = firstTri;
	left.triangleCount = leftCount;
	data_.bvhNodes.push_back(left);

	int rightIdx = (int)data_.bvhNodes.size();
	BVHNode right{};
	right.firstTriangle = i;
	right.triangleCount = triCount - leftCount;
	data_.bvhNodes.push_back(right);

	// 親ノードを更新
	data_.bvhNodes[nodeIdx].leftChild = leftIdx;
	data_.bvhNodes[nodeIdx].rightChild = rightIdx;
	data_.bvhNodes[nodeIdx].triangleCount = 0;

	UpdateNodeBounds(leftIdx);
	UpdateNodeBounds(rightIdx);

	SubdivideBVH(leftIdx);
	SubdivideBVH(rightIdx);
}

bool Model::RayIntersectsAABB(
    const DirectX::XMVECTOR& rayOrig, const DirectX::XMVECTOR& rayDir, const Vector3& bmin, const Vector3& bmax,
    float& tOut) {
	XMFLOAT3 orig;
	XMStoreFloat3(&orig, rayOrig);
	XMFLOAT3 dir;
	XMStoreFloat3(&dir, rayDir);
	float tmin = -FLT_MAX, tmax = FLT_MAX;
	float mn[3] = {bmin.x, bmin.y, bmin.z};
	float mx[3] = {bmax.x, bmax.y, bmax.z};
	float o[3] = {orig.x, orig.y, orig.z};
	float d[3] = {dir.x, dir.y, dir.z};
	for (int i = 0; i < 3; ++i) {
		if (std::fabs(d[i]) < 1e-8f) {
			if (o[i] < mn[i] || o[i] > mx[i])
				return false;
		} else {
			float t1 = (mn[i] - o[i]) / d[i];
			float t2 = (mx[i] - o[i]) / d[i];
			if (t1 > t2)
				std::swap(t1, t2);
			if (t1 > tmin)
				tmin = t1;
			if (t2 < tmax)
				tmax = t2;
			if (tmin > tmax)
				return false;
		}
	}
	if (tmax < 0)
		return false;
	tOut = tmin > 0 ? tmin : tmax;
	return true;
}

bool Model::RayCast(
    const DirectX::XMVECTOR& rayOrig, const DirectX::XMVECTOR& rayDir, const Matrix4x4& worldTransform, float& outDist,
    Vector3& outHitPoint) const {
	if (data_.bvhNodes.empty() || data_.indices.empty())
		return false;

	// XMMATRIXに変換
	DirectX::XMMATRIX worldMat = DirectX::XMLoadFloat4x4(reinterpret_cast<const DirectX::XMFLOAT4X4*>(&worldTransform));
	DirectX::XMMATRIX invWorld = DirectX::XMMatrixInverse(nullptr, worldMat);

	// ワールド空間のRayをローカル空間に変換
	DirectX::XMVECTOR localOrig = DirectX::XMVector3TransformCoord(rayOrig, invWorld);
	DirectX::XMVECTOR localDir = DirectX::XMVector3Normalize(DirectX::XMVector3TransformNormal(rayDir, invWorld));

	float minDistLocal = FLT_MAX;
	bool hit = false;

	std::vector<uint32_t> stack;
	stack.push_back(0);

	while (!stack.empty()) {
		uint32_t nodeIdx = stack.back();
		stack.pop_back();

		const BVHNode& node = data_.bvhNodes[nodeIdx];
		float tBox;
		if (!RayIntersectsAABB(localOrig, localDir, node.min, node.max, tBox)) {
			continue;
		}
		if (tBox >= minDistLocal) {
			continue; // これ以上近い結果は望めない
		}

		if (node.leftChild == -1) {
			// 葉ノード: 三角形と交差判定
			for (uint32_t i = 0; i < node.triangleCount; ++i) {
				uint32_t triIdx = data_.bvhIndices[node.firstTriangle + i];

				DirectX::XMVECTOR v0 = DirectX::XMLoadFloat3(
				    reinterpret_cast<const DirectX::XMFLOAT3*>(&data_.vertices[data_.indices[triIdx * 3]].position));
				DirectX::XMVECTOR v1 = DirectX::XMLoadFloat3(reinterpret_cast<const DirectX::XMFLOAT3*>(
				    &data_.vertices[data_.indices[triIdx * 3 + 1]].position));
				DirectX::XMVECTOR v2 = DirectX::XMLoadFloat3(reinterpret_cast<const DirectX::XMFLOAT3*>(
				    &data_.vertices[data_.indices[triIdx * 3 + 2]].position));

				// DirectXMathのTriangleTests機能を使う (bvhで代用)
				// Möller–Trumbore intersection algorithm
				DirectX::XMVECTOR edge1 = DirectX::XMVectorSubtract(v1, v0);
				DirectX::XMVECTOR edge2 = DirectX::XMVectorSubtract(v2, v0);
				DirectX::XMVECTOR h = DirectX::XMVector3Cross(localDir, edge2);
				float a = DirectX::XMVectorGetX(DirectX::XMVector3Dot(edge1, h));

				if (a > -1e-6f && a < 1e-6f)
					continue; // 平行

				float f = 1.0f / a;
				DirectX::XMVECTOR s = DirectX::XMVectorSubtract(localOrig, v0);
				float u = f * DirectX::XMVectorGetX(DirectX::XMVector3Dot(s, h));
				if (u < 0.0f || u > 1.0f)
					continue;

				DirectX::XMVECTOR q = DirectX::XMVector3Cross(s, edge1);
				float v = f * DirectX::XMVectorGetX(DirectX::XMVector3Dot(localDir, q));
				if (v < 0.0f || u + v > 1.0f)
					continue;

				float t = f * DirectX::XMVectorGetX(DirectX::XMVector3Dot(edge2, q));
				if (t > 1e-6f && t < minDistLocal) {
					minDistLocal = t;
					hit = true;
				}
			}
		} else {
			// 子ノードをスタックに積み、深さ優先で走査する。
			stack.push_back(node.leftChild);
			stack.push_back(node.rightChild);
		}
	}

	if (hit) {
		// ローカル上の交差座標を計算
		DirectX::XMVECTOR hitLocal = DirectX::XMVectorAdd(localOrig, DirectX::XMVectorScale(localDir, minDistLocal));
		// ワールド座標に戻す
		DirectX::XMVECTOR hitWorld = DirectX::XMVector3TransformCoord(hitLocal, worldMat);
		DirectX::XMStoreFloat3(reinterpret_cast<DirectX::XMFLOAT3*>(&outHitPoint), hitWorld);
		// 距離を計算 (ワールド空間上)
		outDist = DirectX::XMVectorGetX(DirectX::XMVector3Length(DirectX::XMVectorSubtract(hitWorld, rayOrig)));
		return true;
	}

	return false;
}

} // namespace Engine
