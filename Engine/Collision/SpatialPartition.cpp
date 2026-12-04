// SpatialPartition.cpp
// 四分木への登録・分割と、範囲に入る物の検索。
#include "SpatialPartition.h"

namespace Engine {

void QuadTree::Clear() {
	Rect b = root_->bounds;
	root_ = std::make_unique<Node>(b);
}

void QuadTree::Split(Node* node) {
	float hw = node->bounds.w * 0.5f;
	float hh = node->bounds.h * 0.5f;
	float x = node->bounds.x;
	float z = node->bounds.z;

	node->children[0] = std::make_unique<Node>(Rect{x, z, hw, hh});
	node->children[1] = std::make_unique<Node>(Rect{x + hw, z, hw, hh});
	node->children[2] = std::make_unique<Node>(Rect{x, z + hh, hw, hh});
	node->children[3] = std::make_unique<Node>(Rect{x + hw, z + hh, hw, hh});
	node->isLeaf = false;

	// 分割前の要素は親に残す。検索時は親と子の両方を走査するため、再配置は不要。
}

void QuadTree::Insert(Node* node, TDEngine::ECS::Entity entity, const Vector3& pos, uint32_t depth) {
	if (!node->bounds.Contains(pos))
		return;

	if (node->isLeaf) {
		if (node->entities.size() < maxEntities_ || depth >= maxDepth_) {
			node->entities.push_back(entity);
		} else {
			Split(node);
			InsertToChildren(node, entity, pos, depth);
		}
	} else {
		InsertToChildren(node, entity, pos, depth);
	}
}

void QuadTree::InsertToChildren(Node* node, TDEngine::ECS::Entity entity, const Vector3& pos, uint32_t depth) {
	for (int i = 0; i < 4; ++i) {
		if (node->children[i]->bounds.Contains(pos)) {
			Insert(node->children[i].get(), entity, pos, depth + 1);
			break;
		}
	}
}

void QuadTree::Query(Node* node, Rect range, std::vector<TDEngine::ECS::Entity>& outEntities) const {
	if (!CheckOverlap(node->bounds, range))
		return;

	for (auto entity : node->entities) {
		outEntities.push_back(entity);
	}

	if (!node->isLeaf) {
		for (int i = 0; i < 4; ++i) {
			Query(node->children[i].get(), range, outEntities);
		}
	}
}

} // namespace Engine
