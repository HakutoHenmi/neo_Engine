// InkRules.cpp
// インクの発射・回収・塗った量と、スライムに戻す処理。
#include "InkRules.h"

namespace Game::Chrono {

Vec InkLaunch(Vec delta) {
	float horizontal = std::sqrt(delta.x * delta.x + delta.z * delta.z), v2 = InkShotSpeed * InkShotSpeed;
	float discriminant = v2 * v2 - InkGravity * (InkGravity * horizontal * horizontal + 2 * delta.y * v2);
	if (horizontal < .01f || discriminant < 0)
		return Unit(delta) * InkShotSpeed;
	float tangent = (v2 - std::sqrt(discriminant)) / (InkGravity * horizontal);
	float planar = InkShotSpeed / std::sqrt(1 + tangent * tangent);
	return {delta.x / horizontal * planar, tangent * planar, delta.z / horizontal * planar};
}

bool InkSurface::UV(Vec p, float& x, float& y) const {
	Vec d = p - origin;
	x = Dot(d, u) / width;
	y = Dot(d, v) / depth;
	return x >= 0 && x <= 1 && y >= 0 && y <= 1;
}

bool InkSurface::Ray(Vec from, Vec delta, float& fraction, Vec& point) const {
	Vec n = Normal();
	float den = Dot(delta, n);
	if (den >= -.00001f)
		return false;
	fraction = Dot(origin - from, n) / den;
	if (fraction < 0 || fraction > 1)
		return false;
	point = from + delta * fraction;
	float x, y;
	return UV(point, x, y);
}

bool InkSurface::Painted(Vec p) const {
	float x, y;
	if (!UV(p, x, y) || std::abs(Dot(p - origin, Normal())) > .3f)
		return false;
	int ix = std::clamp(int(x * Resolution), 0, Resolution - 1),
	    iy = std::clamp(int(y * Resolution), 0, Resolution - 1);
	return mask[iy * Resolution + ix] >= 128;
}

void InkSurface::Stamp(Vec p, float radius, const std::array<float, 32>* footprint, float footprintScale) {
	float x, y;
	if (!UV(p, x, y))
		return;
	// 塗る範囲の矩形 (UV のピクセル)
	int x0 = std::max(0, int((x - radius * 1.25f / width) * Resolution)),
	    x1 = std::min(Resolution - 1, int((x + radius * 1.25f / width) * Resolution));
	int y0 = std::max(0, int((y - radius * 1.25f / depth) * Resolution)),
	    y1 = std::min(Resolution - 1, int((y + radius * 1.25f / depth) * Resolution));
	// 各ピクセルの中心からの距離
	for (int j = y0; j <= y1; ++j)
		for (int i = x0; i <= x1; ++i) {
			float dx = ((i + .5f) / Resolution - x) * width, dy = ((j + .5f) / Resolution - y) * depth;
			float a = std::atan2(dy, dx), edge = radius;
			// 足跡の形があれば角度で補間して縁の距離にする
			if (footprint) {
				float bin = (a + 3.14159265f) * 32 / 6.2831853f;
				int k = int(bin) % 32;
				edge = ((*footprint)[k] * (1 - (bin - int(bin))) + (*footprint)[(k + 1) % 32] * (bin - int(bin))) *
				       footprintScale;
			}
			// 無ければ少し揺らした円
			else
				edge *= 1 + .13f * std::sin(a * 7 + x * 31) + .08f * std::sin(a * 11 + y * 27);
			// 縁を柔らかくした塗りの量を、今の値より大きければ書く
			float coverage = std::clamp((edge - std::sqrt(dx * dx + dy * dy)) / .28f + .5f, 0.f, 1.f);
			auto& m = mask[j * Resolution + i];
			m = std::max(m, static_cast<uint8_t>(coverage * 255));
		}
}

float SlimePerfectPulse(float age) {
	if (age < 0 || age >= .4f)
		return 0;
	return age < .06f ? age / .06f : 1 - (age - .06f) / .34f;
}

bool SlimeGrounded(
    float oldY, float nextY, float verticalSpeed, bool grounded, bool jumped, float floor, float nextFloor,
    float travel) {
	bool follow = grounded && !jumped && std::abs(nextFloor - floor) <= .15f + travel * .65f;
	return follow || (verticalSpeed <= 0 && nextY <= nextFloor + 1.25f && nextFloor <= oldY + .1f);
}

Vec SlimeFlightPoint(float angle) {
	float x = std::sin(angle), z = std::cos(angle);
	// 楕円の半径
	float radius = 1 / std::max(std::abs(x) / 270.f, std::abs(z) / 290.f);
	return {x * radius, 64.f + std::sin(angle * 2) * 7, 20 + z * radius};
}

float SlimeDeposit(float& body, float distance, float rate, float reserve) {
	float amount = std::min(std::max(0.f, body - reserve), std::max(0.f, distance) * rate);
	body -= amount;
	return amount;
}

void InkPlayer::Recover(float& body, float safeAge, float dt) {
	regenerating =
	    body > 0 && safeAge >= 4 && phase == SlimePhase::Roaming && body + deployed + spent < SlimeMaximumMass * .25f;
	if (regenerating)
		body += std::min(32.f * dt, SlimeMaximumMass * .25f - body - deployed - spent);
}

bool InkPlayer::TryPerfectDodge(float window) {
	if (dodgeAge > window || perfectUsed)
		return false;
	perfectUsed = true;
	perfectAge = 0;
	perfectBurst = false;
	++perfectDodges;
	return true;
}

void InkPlayer::Collect(float& body, float amount, bool bonus) {
	if (bonus)
		bonusCharge += amount;
	else
		body += amount;
	charge += amount;
}

void InkPlayer::Cancel() {
	charge = 0;
	bonusCharge = 0;
	tier = 0;
	phase = SlimePhase::Roaming;
	phaseAge = 0;
	limitEligible = false;
}

bool InkPlayer::Fire(float& body) {
	charge = std::min(charge, std::max(0.f, body - reserve) + bonusCharge);
	if (charge < .1f) {
		Cancel();
		return false;
	}
	beamCharge = charge;
	tier = SlimeTier(charge, capacity);
	spent = std::max(0.f, charge - bonusCharge);
	body -= spent;
	charge = 0;
	bonusCharge = 0;
	limitBreak = limitEligible && tier == 3;
	downUsed = false;
	phase = SlimePhase::Firing;
	phaseAge = 0;
	float q = Power(beamCharge);
	beamDuration = .35f + q * .85f;
	beamRadius = .28f + q * q * 2.6f;
	damageClock = 0;
	effectClock = 0;
	monoAge = tier == 3 ? 0.f : -1.f;
	++shots;
	return true;
}

void InkPlayer::Return(float& body, float dt) {
	float amount = std::min(spent, SlimeChargeCapacity * dt / .45f);
	spent -= amount;
	body += amount;
	if (spent <= .0001f) {
		spent = 0;
		Cancel();
	}
}

} // namespace Game::Chrono
