#pragma once
#include <vector>
#include <memory>
#include "../ECS/ECS.h"
#include "../ECS/Components.h"
#include "../Math/Matrix4x4.h"

namespace Engine {

// XZ 平面の長方形 (左下の角 x, z と幅 w・奥行き h)
struct Rect {
	float x, z, w, h;
	bool Contains(const Vector3& pos) const {
		return pos.x >= x && pos.x <= x + w && pos.z >= z && pos.z <= z + h;
	}
};

// ECS のエンティティを XZ 平面で分ける四分木。範囲で近くのエンティティを探す
class QuadTree {
public:
	// 四分木の節 (範囲・中のエンティティ・4 つの子)
	struct Node {
		Rect bounds;
		std::vector<TDEngine::ECS::Entity> entities;
		std::unique_ptr<Node> children[4];
		bool isLeaf = true;

		Node(Rect b) : bounds(b) {}
	};

	QuadTree(Rect bounds, uint32_t maxEntities = 8, uint32_t maxDepth = 5)
	    : maxEntities_(maxEntities), maxDepth_(maxDepth) {
		root_ = std::make_unique<Node>(bounds);
	}

	void Insert(TDEngine::ECS::Entity entity, const Vector3& pos) {
		Insert(root_.get(), entity, pos, 0);
	}

	void Query(Rect range, std::vector<TDEngine::ECS::Entity>& outEntities) const {
		Query(root_.get(), range, outEntities);
	}

	void Clear();

private:
	void Split(Node* node);

	void Insert(Node* node, TDEngine::ECS::Entity entity, const Vector3& pos, uint32_t depth);

	void InsertToChildren(Node* node, TDEngine::ECS::Entity entity, const Vector3& pos, uint32_t depth);

	void Query(Node* node, Rect range, std::vector<TDEngine::ECS::Entity>& outEntities) const;

	bool CheckOverlap(Rect a, Rect b) const {
		return !(a.x + a.w < b.x || b.x + b.w < a.x || a.z + a.h < b.z || b.z + b.h < a.z);
	}

private:
	std::unique_ptr<Node> root_;
	uint32_t maxEntities_;
	uint32_t maxDepth_;
};

} // namespace Engine
