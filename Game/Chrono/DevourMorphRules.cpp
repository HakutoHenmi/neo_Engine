// DevourMorphRules.cpp
// 掃除機とばねに変形した体の形の判定と、掃除機の吸い込みが届く範囲。
#include "DevourMorphRules.h"

namespace Game::Chrono {

bool DevourVacuumBody(Vec p) {
	constexpr float bx = DevourVacuumBodyX;
	if (LifeSegmentDistance(p, {bx, 1.9f, -3.2f}, {bx, 1.9f, -1.2f}) < 1.9f)
		return true;
	float dy = p.y - 1.2f, dz = p.z + 2.2f;
	return std::abs(std::abs(p.x - bx) - 2.5f) < .45f && dy * dy + dz * dz < 1.2f * 1.2f;
}

bool DevourInsideVacuum(Vec p) {
	if (DevourVacuumBody(p))
		return true;
	constexpr float bx = DevourVacuumBodyX, mx = DevourVacuumMouthX;
	// ホース (本体の上から前へ弧を描く)
	Vec a{bx, 3.6f, -.9f}, b{.6f, 7.6f, 1.4f}, c{mx, 3.4f, 3.8f}, previous = a;
	for (int i = 1; i <= 10; ++i) {
		float t = float(i) / 10, u = 1 - t;
		Vec q = a * (u * u) + b * (2 * u * t) + c * (t * t);
		if (LifeSegmentDistance(p, previous, q) < .6f)
			return true;
		previous = q;
	}
	// 柄
	if (LifeSegmentDistance(p, c, {mx, 1, 5.6f}) < .56f)
		return true;
	// 吸い口
	return std::abs(p.x - mx) < 3.2f && p.y < 1.1f && p.z > 5.4f && p.z < 6.8f;
}

bool DevourInsideSpring(Vec p) {
	float radius = std::sqrt(p.x * p.x + p.z * p.z);
	if ((p.y < DevourSpringPlate || p.y > DevourSpringHeight - DevourSpringPlate) && radius < DevourSpringPlateRadius)
		return true;
	// コイルは高さとともに回る。同じ向きの巻きを順に調べる
	float turn = std::atan2(p.z, p.x) / 6.2831853f + .5f;
	for (int k = 0; k < DevourSpringTurns; ++k) {
		float y = DevourSpringPlate + DevourSpringPitch * (turn + float(k)), dr = radius - DevourSpringCoil,
		      dy = p.y - y;
		if (dr * dr + dy * dy < DevourSpringTube * DevourSpringTube)
			return true;
	}
	return false;
}

bool DevourVacuumReaches(Vec mouth, Vec forward, Vec at, float mass, float radius) {
	Vec delta = at - mouth;
	delta.y = 0;
	float distance = Length(delta);
	return DevourCanCover(mass, radius) && distance <= DevourVacuumRange(mass) &&
	       (distance < .5f || Dot(Unit(delta), forward) >= DevourVacuumCone);
}

} // namespace Game::Chrono
