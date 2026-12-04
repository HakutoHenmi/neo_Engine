// Coordinator.cpp
// ECS の初期化・エンティティの削除と、システムの並列更新。
#include "Coordinator.h"

namespace TDEngine::ECS {

void Coordinator::Init() {
	componentManager_ = std::make_unique<ComponentManager>();
	entityManager_ = std::make_unique<EntityManager>();
	systemManager_ = std::make_unique<SystemManager>();
}

void Coordinator::DestroyEntity(Entity entity) {
	entityManager_->DestroyEntity(entity);

	componentManager_->EntityDestroyed(entity);
	systemManager_->EntityDestroyed(entity);
}

void Coordinator::ParallelUpdate(const std::vector<std::shared_ptr<System>>& systems, float dt) {
	for (auto& system : systems) {
		Engine::JobSystem::Execute([system, dt]() { system->Update(dt); });
	}
	Engine::JobSystem::Wait();
}

} // namespace TDEngine::ECS
