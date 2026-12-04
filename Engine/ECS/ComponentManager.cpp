// ComponentManager.cpp
// エンティティが消えたとき、すべてのコンポーネントの配列から取り除く。
#include "ComponentManager.h"

namespace TDEngine::ECS {

void ComponentManager::EntityDestroyed(Entity entity) {
	for (auto const& pair : componentArrays_) {
		auto const& component = pair.second;
		component->EntityDestroyed(entity);
	}
}

} // namespace TDEngine::ECS
