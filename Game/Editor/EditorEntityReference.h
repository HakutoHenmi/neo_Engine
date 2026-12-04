#pragma once
#include "../ObjectTypes.h"
#include "../SceneComponents.h"
#include "../../externals/entt/entt.hpp"
#include <cstdint>
#include <map>
#include <memory>
#include <utility>
#include <vector>

namespace Game {

// 同じシーンの同じエンティティを指す履歴は、復元後の ID を共有する。
// シーンは参照の識別にだけ使い、このクラスからアクセスしない。
class EditorEntityReference {
public:
	EditorEntityReference(const void* scene, entt::entity entity);
	entt::entity Get() const {
		return *value_;
	}
	void Rebind(entt::entity entity);

private:
	const void* scene_;
	std::shared_ptr<entt::entity> value_;
	inline static std::map<std::pair<const void*, uint32_t>, std::weak_ptr<entt::entity>> references_;
};

// 単体のスナップショットに含まれない、既存の親と直属の子への接続を保持する。
class EditorEntityRelationships {
public:
	EditorEntityRelationships(const void* scene, SceneComponents& registry, entt::entity entity)
	    : scene_(scene), parent_(scene, ParentOf(registry, entity)) {}
	void Detach(SceneComponents& registry, entt::entity entity);
	void Restore(SceneComponents& registry, entt::entity entity) const;

private:
	static entt::entity ParentOf(SceneComponents& registry, entt::entity entity);
	const void* scene_;
	EditorEntityReference parent_;
	std::vector<EditorEntityReference> children_;
};

} // namespace Game
