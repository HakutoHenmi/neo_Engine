// SlimeSignalRules.cpp
// 信号機の形・ランプの位置と色の順番、照らした敵を止める処理。
#include "SlimeSignalRules.h"

namespace Game::Chrono {

bool LifeInsideSignal(Vec p) {
	float radial = p.x * p.x + p.z * p.z;
	bool base = radial <= 1.2f * 1.2f && p.y >= 0 && p.y <= .4f;
	bool pole = radial <= .42f * .42f && p.y >= .4f && p.y <= 5.2f;
	bool housing = std::abs(p.x) <= 2.3f && std::abs(p.y - SignalHousingY) <= .8f && std::abs(p.z) <= .55f;
	return base || pole || housing;
}

Vec SignalLampLocal(SignalColor color, float side) {
	float x = color == SignalColor::Green ? -SignalLampSpacing : color == SignalColor::Yellow ? 0.f : SignalLampSpacing;
	return {x, SignalHousingY, .62f * side};
}

Vec SignalColorRGB(SignalColor color) {
	return color == SignalColor::Red     ? Vec{1, .16f, .1f}
	       : color == SignalColor::Green ? Vec{.15f, 1, .55f}
	                                     : Vec{1, .78f, .12f};
}

void SignalTick(SignalState& s, float dt) {
	s.wait = std::max(0.f, s.wait - dt);
	s.flash = std::max(0.f, s.flash - dt);
}

bool SignalFire(SignalState& s, SignalColor& fired) {
	if (s.wait > 0)
		return false;
	fired = s.next;
	s.next = SignalColor((int(fired) + 1) % 3);
	s.waitTotal = s.wait = fired == SignalColor::Yellow ? SignalRestTime : SignalStepWait;
	s.flash = .5f;
	s.flashed = fired;
	return true;
}

bool SignalInCone(Vec from, Vec forward, Vec target, float range) {
	Vec d = target - from;
	d.y = 0;
	float length = Length(d);
	return length < range && (length < 3 || Dot(d * (1 / length), forward) > .5f);
}

int SignalStopEnemies(std::vector<SwarmEnemy>& enemies, Vec at, float radius) {
	int count = 0;
	for (auto& e : enemies) {
		if (!SwarmAlive(e))
			continue;
		Vec d = e.at - at;
		d.y = 0;
		if (Length(d) > radius + e.scale)
			continue;
		e.signalStop = SignalStopTime;
		e.signalLined = false;
		if (e.phase == SwarmPhase::Windup || e.phase == SwarmPhase::Dash)
			ChangeSwarmPhase(e, SwarmPhase::Chase);
		++count;
	}
	return count;
}

std::vector<Vec> SignalLinePositions(Vec center, Vec side, int count, float spacing) {
	std::vector<Vec> out;
	out.reserve(size_t(count));
	for (int i = 0; i < count; ++i)
		out.push_back(center + side * ((float(i) - .5f * float(count - 1)) * spacing));
	return out;
}

bool SignalWalkerAt(Vec center, Vec side, Vec forward, float length, float size, float dir, int i, float age, Vec& at) {
	float start = SignalWalkDelay + float(i) * SignalWalkerGap, t = (age - start) / SignalWalkTime;
	if (t < 0 || t > 1)
		return false;
	float lane = (-SignalCrossNear + (float(i % 3) - 1) * 1.f) * size, half = SignalCrossHalf(length, size);
	at = center + side * (dir * (-half + 2 * half * t)) + forward * lane;
	return true;
}

int SignalTickMark(SwarmEnemy& e, float dt) {
	if (e.signalMark <= 0)
		return 0;
	Vec d = e.at - e.signalMarkAt;
	d.y = 0;
	if (Length(d) > SignalMarkMove) {
		e.signalMark = 0;
		return 2;
	}
	e.signalMark -= dt;
	if (e.signalMark <= 0) {
		e.signalMark = 0;
		return 1;
	}
	return 0;
}

} // namespace Game::Chrono
