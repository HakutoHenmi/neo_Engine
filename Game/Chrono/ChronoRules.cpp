// ChronoRules.cpp
// ベクトル・イージング・追従・当たり判定 (光線と球・掃引) など、基本の計算。
#include "ChronoRules.h"

namespace Game::Chrono {

Vec Unit(Vec a) {
	float n = Length(a);
	return n > 0.00001f ? a * (1 / n) : Vec{};
}

float Ease(float x) {
	x = std::clamp(x, 0.f, 1.f);
	return x * x * (3 - 2 * x);
}

Vec Follow(Vec current, Vec goal, float dt, float maxLag) {
	// 目標へなめらかに近づける
	Vec next = Lerp(current, goal, 1 - std::exp(-14 * dt));
	// 遅れが上限を超えたら上限まで詰める
	Vec lag = goal - next;
	float length = Length(lag);
	return length > maxLag ? goal - lag * (maxLag / length) : next;
}

bool Sweep(Vec p, Vec delta, Bounds b, Vec half, float& fraction, Vec& normal) {
	// 箱を体の半分の大きさだけ広げる
	b.min = b.min - half;
	b.max = b.max + half;
	float lo = 0, hi = 1;
	Vec hit{};
	const float origins[] = {p.x, p.y, p.z}, dirs[] = {delta.x, delta.y, delta.z};
	const float mins[] = {b.min.x, b.min.y, b.min.z}, maxs[] = {b.max.x, b.max.y, b.max.z};
	// 各軸で入る時刻と出る時刻を求め、重なる範囲を狭める
	for (int i = 0; i < 3; ++i) {
		// 動かない軸は、その範囲の外なら当たらない
		if (std::abs(dirs[i]) < 1e-7f) {
			if (origins[i] <= mins[i] || origins[i] >= maxs[i])
				return false;
			continue;
		}
		// 入る時刻と出る時刻 (向きで入れ替える)
		float a = (mins[i] - origins[i]) / dirs[i], c = (maxs[i] - origins[i]) / dirs[i];
		float sign = -1;
		if (a > c) {
			std::swap(a, c);
			sign = 1;
		}
		// 最も遅く入った軸を当たった面の法線にする
		if (a >= lo) {
			lo = a;
			hit = {};
			if (i == 0)
				hit.x = sign;
			if (i == 1)
				hit.y = sign;
			if (i == 2)
				hit.z = sign;
		}
		hi = std::min(hi, c);
		if (lo > hi)
			return false;
	}
	// 範囲外なら当たらない
	if (hi <= 0 || lo > 1)
		return false;
	fraction = std::max(0.0f, lo);
	normal = hit;
	return true;
}

bool RaySphere(Vec origin, Vec direction, Vec center, float radius, float maxDistance, float& t) {
	// 二次方程式の判別式
	Vec oc = origin - center;
	float b = Dot(oc, direction), c = Dot(oc, oc) - radius * radius;
	float disc = b * b - c;
	if (disc < 0)
		return false;
	t = std::max(0.0f, -b - std::sqrt(disc));
	return -b + std::sqrt(disc) >= 0 && t <= maxDistance;
}

void Flow::Tick(float dt) {
	grace = std::max(0.0f, grace - dt);
	if (grace == 0)
		combo = 0;
	if (remaining > 0)
		slowSeconds += std::min(dt, remaining);
	remaining = std::max(0.0f, remaining - dt);
	// スロー中は撃破数に応じて遅く (最低 0.25)
	float goal = remaining > 0 ? std::max(0.25f, 0.45f - 0.04f * static_cast<float>(kills - 1)) : 1.0f;
	scale += (goal - scale) * (1 - std::exp(-16 * dt));
	if (remaining == 0)
		kills = 0;
}

void Flow::Hit(bool defeated) {
	++combo;
	maxCombo = std::max(maxCombo, combo);
	grace = 2.0f;
	if (defeated && combo >= 3) {
		++kills;
		remaining = std::min(3.0f, remaining + 1.6f);
	}
}

bool Overload(float& instability, float& mass) {
	if (instability < 100)
		return false;
	instability = 40;
	mass = std::max(1.0f, mass - 15);
	return true;
}

float Stats::Score(int maxCombo) const {
	// チェイン・反撃・速さ・操作の点の合計
	float chain = 35 * std::min(1.0f, static_cast<float>(maxCombo) / 12);
	float counter = 35 * std::min(1.0f, static_cast<float>(counters) / 3);
	float speed = 20 * std::clamp((360 - seconds) / 240, 0.0f, 1.0f);
	float control = std::max(0.0f, 10 - 0.8f * static_cast<float>(hitsTaken) - 2 * static_cast<float>(collapses));
	return chain + counter + speed + control;
}

} // namespace Game::Chrono
