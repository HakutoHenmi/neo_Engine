#pragma once
#include "../ECS/System.h"
#include "../ECS/Coordinator.h"

namespace TDEngine {
namespace ECS {

// Transform と Render を持つエンティティどうしの衝突を調べる ECS のシステム
class CollisionSystem : public System {
public:
	void Init(Coordinator* coordinator);

	// TransformComponent と RenderComponent を持つエンティティの衝突判定クエリを発行する。
	void Update(float dt = 0.0f) override;

private:
	Coordinator* coordinator_ = nullptr;
};

} // namespace ECS
} // namespace TDEngine
