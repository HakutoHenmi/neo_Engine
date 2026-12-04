// SwarmRules.cpp
// 群れの敵の段階の切り替え・役割・出現位置と、毎フレームの更新。
#include "SwarmRules.h"

namespace Game::Chrono {

float SwarmVariation(uint32_t id, uint32_t cycle) {
	uint32_t hash = id * 747796405u + cycle * 2891336453u + 277803737u;
	hash = (hash ^ (hash >> 16)) * 2246822519u;
	return float(hash & 65535u) / 65535.f;
}

float SwarmWindup(const SwarmEnemy& enemy) {
	return (enemy.bomber   ? 3.3f
	        : enemy.flying ? 1.3f
	                       : 1.1f) +
	       SwarmVariation(enemy.id, enemy.attacks) * (enemy.bomber ? .7f : .5f);
}

void SwarmRole(SwarmEnemy& enemy) {
	enemy.flying = enemy.id % 10 != 0;
	enemy.bomber = enemy.flying && enemy.id % 3 == 0;
	enemy.attackDelay = 1.5f + SwarmVariation(enemy.id) * 3;
}

Vec SwarmSpawnPosition(Vec player, uint32_t id) {
	float radius = 85 + SwarmVariation(id) * 35;
	for (int attempt = 0; attempt < 32; ++attempt) {
		float angle = float(id) * 2.399963f + attempt * 2.399963f;
		Vec at = player + Vec{std::cos(angle) * radius, 0, std::sin(angle) * radius};
		if (at.x >= -300 && at.x <= 300 && at.z >= -310 && at.z <= 350)
			return at;
	}
	return {0, player.y, 20};
}

float SwarmCameraOpacity(Vec camera, Vec player, Vec enemy, bool flying) {
	float radius = flying ? 4.8f : 3.f;
	auto ease = [](float value) {
		value = std::clamp(value, 0.f, 1.f);
		return value * value * (3 - 2 * value);
	};
	float opacity = ease((Length(enemy - camera) - radius - 1) / 6);
	Vec segment = player + Vec{0, 1.5f, 0} - camera;
	float lengthSquared = Dot(segment, segment);
	if (lengthSquared > .01f) {
		float along = Dot(enemy - camera, segment) / lengthSquared;
		if (along > 0 && along < 1) {
			float side = Length(enemy - (camera + segment * along));
			opacity = std::min(opacity, .03f + .97f * ease((side - radius) / 2));
		}
	}
	return opacity;
}

void ChangeSwarmPhase(SwarmEnemy& enemy, SwarmPhase next) {
	enemy.phase = next;
	enemy.clock = 0;
}

SwarmEvent TickSwarm(SwarmEnemy& enemy, Vec player, float dt, float ground, bool canAttack) {
	if (!SwarmAlive(enemy))
		return SwarmEvent::None;
	dt = std::clamp(dt, 0.f, .05f);
	enemy.age += dt;
	enemy.clock += dt;
	enemy.flash = std::max(0.f, enemy.flash - dt);
	Vec delta = player - enemy.at;
	Vec planar = delta;
	planar.y = 0;
	float distance = Length(planar);
	if (!enemy.flying)
		delta.y = 0;
	SwarmStates::Context context{enemy, player, delta, distance, dt, ground, canAttack};
	SwarmStates::Get(enemy.phase).Update(context);
	if (context.event == SwarmEvent::Detonate)
		return context.event;
	if (enemy.flying)
		enemy.at.y = std::max(ground + 1.2f, enemy.at.y);
	return context.event;
}

} // namespace Game::Chrono
