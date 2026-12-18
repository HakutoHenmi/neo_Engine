// DevourRules.cpp
// 飲み込んだ物の価値・成長・消化と、飛びかかりの進み方。
#include "DevourRules.h"

namespace Game::Chrono {

float DevourMassToCover(float radius) {
	float scale = std::max(1.f, radius / (DevourStartRadius * DevourCoverRatio));
	return LifeStartMass * scale * scale;
}

bool DevourTrappedAmongFeet(const std::vector<Vec>& feet, float x, float z, float reach) {
	if (feet.size() < 3)
		return false;
	// 丸の中心を囲む凸の多角形 (上から見て反時計回り。Andrew の方法)
	std::vector<Vec> points = feet;
	std::sort(points.begin(), points.end(), [](const Vec& a, const Vec& b) {
		return a.x < b.x || (a.x == b.x && a.z < b.z);
	});
	const auto cross = [](const Vec& o, const Vec& a, const Vec& b) {
		return (a.x - o.x) * (b.z - o.z) - (a.z - o.z) * (b.x - o.x);
	};
	std::vector<Vec> hull(points.size() * 2);
	size_t k = 0;
	for (size_t i = 0; i < points.size(); ++i) {
		while (k >= 2 && cross(hull[k - 2], hull[k - 1], points[i]) <= 0)
			--k;
		hull[k++] = points[i];
	}
	for (size_t i = points.size() - 1, lower = k + 1; i-- > 0;) {
		while (k >= lower && cross(hull[k - 2], hull[k - 1], points[i]) <= 0)
			--k;
		hull[k++] = points[i];
	}
	hull.resize(k - 1);
	if (hull.size() < 3)
		return false;
	// 多角形の中にいるか・一番広いすき間 (となりの丸の縁と縁の間)
	const Vec at{x, 0, z};
	float widest = 0;
	for (size_t i = 0; i < hull.size(); ++i) {
		const Vec& a = hull[i];
		const Vec& b = hull[(i + 1) % hull.size()];
		if (cross(a, b, at) < 0)
			return false;
		widest = std::max(widest, std::hypot(b.x - a.x, b.z - a.z) - a.y - b.y);
	}
	return widest < reach * 2;
}

float DevourReward(float radius) {
	float k = radius / DevourStartRadius;
	return DevourGrowth * k * k;
}

float DevourLeapProgress(float age) {
	float u = std::clamp((age - DevourWindup) / (DevourLeap + DevourCover), 0.f, 1.f);
	return 1 - (1 - u) * (1 - u);
}

float DevourStiffness(float age, float wall) {
	auto smooth = [](float a, float b, float x) {
		float u = std::clamp((x - a) / (b - a), 0.f, 1.f);
		return u * u * (3 - 2 * u);
	};
	float mouth =
	    12 + 10 * smooth(DevourWindup, DevourLandAt, age) - 14 * smooth(DevourCoverEnd, DevourPounceTime, age);
	return DevourBodyStiffness + std::max(0.f, mouth - DevourBodyStiffness) * std::clamp(wall, 0.f, 1.f);
}

float DevourFormBlend(float age) {
	float u = std::clamp(age / (DevourWindup + DevourLeap * .7f), 0.f, 1.f);
	return u * u * (3 - 2 * u);
}

float DevourGrow(LifeBody& body, float amount) {
	float gain = std::clamp(amount, 0.f, std::max(0.f, DevourMaxMass - body.mass));
	body.mass += gain;
	body.maxHealth += gain;
	body.health += gain;
	return gain;
}

float DevourSwallow(float mass, float& pending, float amount) {
	float gain = std::clamp(amount, 0.f, std::max(0.f, DevourMaxMass - mass - pending));
	pending += gain;
	return gain;
}

void DevourDigest(LifeBody& body, float& pending, float dt) {
	if (pending <= 0)
		return;
	float step = pending <= body.mass * 1e-3f ? pending : pending * (1 - std::exp(-DevourDigestRate * dt));
	DevourGrow(body, step);
	pending -= step;
}

float DevourComboPitch(int combo) {
	constexpr int scale[] = {0, 2, 4, 7, 9, 12};
	int step = std::max(0, combo - 1);
	return std::pow(2.f, float(scale[step < 6 ? step : 3 + (step - 3) % 3]) / 12);
}

float DevourFoodValue(float mass, float radius, float knee) {
	if (knee <= 0)
		return 1;
	float size = radius / (DevourBodyRadius(mass) * DevourCoverRatio), u = size / knee;
	if (size > DevourBigFrom)
		return 1 + (DevourBigBonus - 1) * std::min(1.f, (size - DevourBigFrom) / (1 - DevourBigFrom));
	return std::clamp(u * u, .1f, 1.f);
}

float DevourHeavyTime(float mass, float radius) {
	float size = radius / (DevourBodyRadius(mass) * DevourCoverRatio);
	return size <= DevourBigFrom ? 0 : .5f + 1.f * std::min(1.f, (size - DevourBigFrom) / (1 - DevourBigFrom));
}

float DevourSquash(float age, float weight) {
	constexpr float down = .07f;
	if (age < 0 || age >= .7f)
		return 0;
	float peak = .12f + .22f * weight;
	if (age < down) {
		float u = age / down;
		return peak * u * (2 - u);
	}
	float t = age - down;
	return peak * std::exp(-7 * t) * std::cos(14 * t);
}

} // namespace Game::Chrono
