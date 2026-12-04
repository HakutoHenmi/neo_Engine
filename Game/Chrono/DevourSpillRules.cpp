// DevourSpillRules.cpp
// こぼれた液体の種類ごとの重さ・粘りと、落ちきるまでの時間。
#include "DevourSpillRules.h"

namespace Game::Chrono {

const SpillParams& SpillParamsOf(SpillKind kind) {
	static const SpillParams table[] = {
	    {7, 9, 40, 7, .7f, 1.3f, 8, 3, 2.6f, 7, 0, .88f, 1.6f},      // 蜂蜜
	    {5, 7, 34, 6, .55f, 1.15f, 7, 2.4f, 2.2f, 6, 0, .82f, 1.6f}, // のり
	    {22, 75, 240, .4f, 0, .5f, 26, 13, .8f, 0, 2, .62f, 3}};     // ジュース
	const size_t index = size_t(kind);
	return table[index < std::size(table) ? index : std::size(table) - 1];
}

float SpillFallTime(const SpillParams& k, float height) {
	float speed = 0, y = height, t = 0;
	const float dt = 1.f / 120;
	while (y > 0 && t < 60) {
		speed = SpillWallSpeed(k, speed, dt);
		y -= speed * dt;
		t += dt;
	}
	return t;
}

} // namespace Game::Chrono
