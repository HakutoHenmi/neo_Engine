// EditorEntityReference.cpp
// 履歴の中のエンティティの参照を、消して戻したあとも同じ物につなぎ直す。
#include "EditorEntityReference.h"

namespace Game {

EditorEntityReference::EditorEntityReference(const void* scene, entt::entity entity) : scene_(scene) {
	for (auto it = references_.begin(); it != references_.end();) {
		if (it->second.expired())
			it = references_.erase(it);
		else
			++it;
	}
	auto& reference = references_[{scene_, entt::to_integral(entity)}];
	value_ = reference.lock();
	if (!value_) {
		value_ = std::make_shared<entt::entity>(entity);
		reference = value_;
	}
}

void EditorEntityReference::Rebind(entt::entity entity) {
	const auto old = references_.find({scene_, entt::to_integral(*value_)});
	if (old != references_.end() && old->second.lock() == value_)
		references_.erase(old);
	*value_ = entity;
	references_[{scene_, entt::to_integral(entity)}] = value_;
}

void EditorEntityRelationships::Detach(SceneComponents& registry, entt::entity entity) {
	children_.clear();
	for (auto child : registry.view<HierarchyComponent>()) {
		auto& hierarchy = registry.get<HierarchyComponent>(child);
		if (hierarchy.parentId == entity) {
			children_.emplace_back(scene_, child);
			hierarchy.parentId = entt::null;
		}
	}
}

void EditorEntityRelationships::Restore(SceneComponents& registry, entt::entity entity) const {
	const auto parent = parent_.Get();
	registry.get_or_emplace<HierarchyComponent>(entity).parentId =
	    registry.valid(parent) && parent != entity ? parent : entt::null;
	for (const auto& reference : children_) {
		const auto child = reference.Get();
		if (registry.valid(child))
			registry.get_or_emplace<HierarchyComponent>(child).parentId = entity;
	}
}

auto EditorEntityRelationships::ParentOf(SceneComponents& registry, entt::entity entity) -> entt::entity {
	if (registry.valid(entity))
		if (auto* hierarchy = registry.try_get<HierarchyComponent>(entity))
			return hierarchy->parentId;
	return entt::null;
}

} // namespace Game
