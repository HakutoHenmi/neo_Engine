#include "ScriptLifecycle.h"
#include <algorithm>

namespace Game {

void NotifyScriptClick(entt::registry& registry, entt::entity entity, GameScene* scene, std::string callbackName) {
	if (!registry.valid(entity))
		return;
	const auto* component = registry.try_get<ScriptComponent>(entity);
	if (!component || !component->enabled)
		return;
	std::vector<std::shared_ptr<IScript>> targets;
	for (const auto& entry : component->scripts)
		if (entry.instance && entry.isStarted)
			targets.push_back(entry.instance);
	for (const auto& instance : targets) {
		if (!registry.valid(entity))
			break;
		component = registry.try_get<ScriptComponent>(entity);
		if (!component || !component->enabled)
			break;
		const bool attached = std::any_of(component->scripts.begin(), component->scripts.end(), [&](const auto& entry) {
			return entry.instance == instance && entry.isStarted;
		});
		if (attached)
			instance->OnClick(entity, scene, callbackName);
	}
}

} // namespace Game

namespace Game {

void StopScript(ScriptEntry& entry, entt::entity entity, GameScene* scene) {
	auto instance = std::move(entry.instance);
	const bool started = std::exchange(entry.isStarted, false);
	if (instance && started)
		instance->OnDestroy(entity, scene);
}

void StopScripts(ScriptComponent& component, entt::entity entity, GameScene* scene) {
	std::vector<std::shared_ptr<IScript>> startedScripts;
	for (auto& entry : component.scripts) {
		auto instance = std::move(entry.instance);
		if (std::exchange(entry.isStarted, false) && instance) {
			startedScripts.push_back(std::move(instance));
		}
	}
	// コールバックがコンポーネントを書き換える可能性があるので、切り離した後は触らない
	for (const auto& instance : startedScripts)
		instance->OnDestroy(entity, scene);
}

void StopAllScripts(entt::registry& registry, GameScene* scene) {
	auto view = registry.view<ScriptComponent>();
	std::vector<entt::entity> entities(view.begin(), view.end());
	for (auto entity : entities) {
		if (!registry.valid(entity))
			continue;
		if (auto* component = registry.try_get<ScriptComponent>(entity))
			StopScripts(*component, entity, scene);
	}
}

} // namespace Game
