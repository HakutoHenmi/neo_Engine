#pragma once
#include "ECS.h"
#include "System.h"
#include <unordered_map>
#include <memory>
#include <cassert>
#include <typeinfo>

namespace TDEngine {
namespace ECS {

// システムを登録し、エンティティの構成が変わったら各システムの対象を更新する
class SystemManager {
public:
	template<typename T> std::shared_ptr<T> RegisterSystem() {
		const char* typeName = typeid(T).name();

		assert(systems_.find(typeName) == systems_.end() && "Registering system more than once.");

		auto system = std::make_shared<T>();
		systems_.insert({typeName, system});
		return system;
	}

	template<typename T> void SetSignature(Signature signature) {
		const char* typeName = typeid(T).name();

		assert(systems_.find(typeName) != systems_.end() && "System used before registered.");

		signatures_.insert({typeName, signature});
	}

	void EntityDestroyed(Entity entity);

	void EntitySignatureChanged(Entity entity, Signature entitySignature);

private:
	std::unordered_map<const char*, Signature> signatures_{};
	std::unordered_map<const char*, std::shared_ptr<System>> systems_{};
};

} // namespace ECS
} // namespace TDEngine
