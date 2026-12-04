// SystemManager.cpp
// エンティティの削除やシグネチャの変化を、各システムの対象リストに反映する。
#include "SystemManager.h"

namespace TDEngine::ECS {

void SystemManager::EntityDestroyed(Entity entity) {
	for (auto const& pair : systems_) {
		auto const& system = pair.second;
		system->RemoveEntity(entity);
	}
}

void SystemManager::EntitySignatureChanged(Entity entity, Signature entitySignature) {
	for (auto const& pair : systems_) {
		auto const& type = pair.first;
		auto const& system = pair.second;
		auto const& systemSignature = signatures_[type];

		// エンティティのシグネチャがシステムのシグネチャに合えば一覧に入れる
		if ((entitySignature & systemSignature) == systemSignature) {
			system->AddEntity(entity);
		}
		// 合わなければ一覧から外す
		else {
			system->RemoveEntity(entity);
		}
	}
}

} // namespace TDEngine::ECS
