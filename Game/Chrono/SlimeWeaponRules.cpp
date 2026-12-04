// SlimeWeaponRules.cpp
// 武器への変形と戻り、武器の向き・カメラの距離、タイヤの形の判定。
#include "SlimeWeaponRules.h"

namespace Game::Chrono {

void LifeStopWeaponAttack(LifeBody& body) {
	bool ready = body.weapon.ready;
	body.weapon = {};
	body.weapon.ready = ready;
}

void LifeRetargetWeapon(LifeBody& body) {
	// 分裂の後に既にできた消火栓の大きさを変えても、GPU の新しい粒子の持ち主が
	// そろうまで、押している放水を止めてはいけない
	// 形ができた消火栓の放水中か
	bool flowing = body.action == LifeAction::Hydrant && body.weapon.ready;
	body.weapon = {};
	body.weapon.ready = flowing;
	if (!flowing)
		body.actionAge = 0;
}

void LifeReturnToSlime(LifeBody& body) {
	const auto tuning = Data::SlimeSettings();
	body.restoreDuration = body.action == LifeAction::Engulf ? tuning->engulfRestoreSeconds : tuning->restoreSeconds;
	body.action = LifeAction::Restore;
	body.actionAge = 0;
	body.target = 0xffffffffu;
	body.grabs.clear();
	body.weapon = {};
}

bool LifeEnterWeapon(LifeBody& body, LifeAction form, Vec facing) {
	// 大きさが足りないか、倒れているか、体力が無ければ変形できない
	if (!LifeCanMorph(body, form) || body.down || body.health <= 0)
		return false;
	body.action = form;
	body.actionAge = 0;
	body.forward = body.previousForward = facing;
	body.committed = false;
	body.weapon = {};
	return true;
}

Vec LifeWeaponFacing(Vec facing, Vec desired, float dt) {
	// 今のヨーと目標の角度の差
	float yaw = std::atan2(facing.x, facing.z),
	      delta = std::remainder(std::atan2(desired.x, desired.z) - yaw, 6.2831853f);
	const auto tuning = Data::SlimeSettings();
	const float limit = tuning->turnRadiansPerSecond * dt;
	yaw += std::clamp(delta * (1 - std::exp(-tuning->turnResponse * dt)), -limit, limit);
	return {std::sin(yaw), 0, std::cos(yaw)};
}

bool LifeFacesCamera(LifeAction form) {
	return form == LifeAction::Hammer || form == LifeAction::Plane || form == LifeAction::Hydrant ||
	       form == LifeAction::Signal || form == LifeAction::Vacuum;
}

void LifeUpdateFacing(LifeBody& body, Vec movement, Vec cameraForward, float dt) {
	if (LifeFacesCamera(body.action))
		body.forward = LifeWeaponFacing(body.forward, cameraForward, dt);
	else if (Length(movement) > .05f) {
		// 液体なら移動の向きをそのまま向く
		if (!LifeWeaponForm(body.action))
			body.forward = Unit(movement);
		else if (body.action == LifeAction::Tire) {
			// タイヤは大きいほどゆっくり曲がる
			float yaw = std::atan2(body.forward.x, body.forward.z), goal = std::atan2(movement.x, movement.z);
			float rate = 2.2f / (1 + .12f * LifeScale(body.mass));
			yaw += std::clamp(std::remainder(goal - yaw, 6.2831853f), -rate * dt, rate * dt);
			body.forward = {std::sin(yaw), 0, std::cos(yaw)};
			// それ以外の武器は攻撃中でなければ移動の向きへ
		} else if (!body.weapon.active)
			body.forward = LifeWeaponFacing(body.forward, Unit(movement), dt);
	}
}

bool LifeInsideTire(Vec point) {
	// タイヤの断面の中か
	float radial =
	    std::sqrt((point.y - LifeTireRadius) * (point.y - LifeTireRadius) + point.z * point.z) - LifeTireMajor;
	return point.x * point.x + radial * radial <= LifeTireTube * LifeTireTube;
}

Vec LifeTirePose(Vec point, float angle) {
	// タイヤの中心のまわりに回す
	float y = point.y - LifeTireRadius, c = std::cos(angle), s = std::sin(angle);
	return {point.x, LifeTireRadius + y * c - point.z * s, y * s + point.z * c};
}

Vec LifeTireMoveVelocity(
    const LifeBody& body, Vec velocity, Vec wish, const SlimeRecipe& recipe, bool grounded, float dt,
    float speedScale) {
	// 入力の量と最高速
	float amount = std::min(1.f, Length(wish));
	const auto tuning = Data::SlimeSettings();
	float top = recipe.Speed() *
	            (tuning->tireSpeedScale +
	             std::min(tuning->tireSizeSpeedMax, tuning->tireSizeSpeedRate * LifeScale(body.mass))) *
	            speedScale;
	// 加速の速さ (空中は弱い)
	float rate = amount > .05f ? tuning->tireAcceleration : tuning->tireBraking;
	rate *= grounded ? 1.f : tuning->tireAirControl;
	// 前方向の目標の速度へ近づける
	float blend = 1 - std::exp(-rate * dt);
	Vec goal = body.forward * (top * amount);
	velocity.x += (goal.x - velocity.x) * blend;
	velocity.z += (goal.z - velocity.z) * blend;
	return velocity;
}

float LifeTireDashDuration(float power) {
	const auto s = Data::SlimeSettings();
	return s->tireDashSeconds + s->tireDashChargeSeconds * power;
}

float LifeTireDashSpeed(const LifeBody& body, const SlimeRecipe& recipe, float power, float speedScale) {
	const auto s = Data::SlimeSettings();
	return recipe.Speed() *
	       (s->tireSpeedScale + std::min(s->tireSizeSpeedMax, s->tireSizeSpeedRate * LifeScale(body.mass))) *
	       (s->tireDashSpeed + s->tireDashChargeSpeed * power) * speedScale;
}

float LifeTireDashDamage(const LifeBody& body, float power) {
	const auto s = Data::SlimeSettings();
	return (s->tireDashDamage + s->tireDashChargeDamage * power) * LifeScale(body.mass);
}

float LifeTireDashGateDamage(float power) {
	const auto s = Data::SlimeSettings();
	return s->tireGateDamage + s->tireGateChargeDamage * power;
}

bool LifeTickTireCharge(LifeBody& body, bool held, float dt) {
	auto& w = body.weapon;
	w.dash = std::max(0.f, w.dash - dt);
	if (body.action != LifeAction::Tire || !w.ready) {
		w.charging = false;
		w.charge = 0;
		return false;
	}
	// 突進の最中は溜め直せない
	if (held && w.dash <= 0) {
		w.charging = true;
		w.charge = std::min(1.f, w.charge + dt / Data::SlimeSettings()->tireChargeSeconds);
		return false;
	}
	if (!held && w.charging) {
		w.charging = false;
		float power = w.charge;
		w.charge = 0;
		if (power >= Data::SlimeSettings()->tireMinCharge) {
			w.dashPower = power;
			w.dash = LifeTireDashDuration(power);
			return true;
		}
	}
	return false;
}

Vec LifeTireChargeVelocity(
    LifeBody& body, Vec velocity, Vec wish, const SlimeRecipe& recipe, bool grounded, float dt, float speedScale) {
	const auto& w = body.weapon;
	if (w.charging) {
		float brake = 1 - std::exp(-9 * dt);
		velocity.x -= velocity.x * brake;
		velocity.z -= velocity.z * brake;
		return velocity;
	}
	if (w.dash > 0) {
		if (Length(wish) > .05f) {
			float yaw = std::atan2(body.forward.x, body.forward.z),
			      delta = std::remainder(std::atan2(wish.x, wish.z) - yaw, 6.2831853f);
			yaw += std::clamp(delta, -1.6f * dt, 1.6f * dt);
			body.forward = {std::sin(yaw), 0, std::cos(yaw)};
		}
		float speed = LifeTireDashSpeed(body, recipe, w.dashPower, speedScale) * std::min(1.f, .35f + w.dash / .25f);
		return {body.forward.x * speed, velocity.y, body.forward.z * speed};
	}
	return LifeTireMoveVelocity(body, velocity, wish, recipe, grounded, dt, speedScale);
}

float LifeTireSpinRate(const LifeBody& body, float dt) {
	float goal = body.weapon.charging ? Data::SlimeSettings()->tireSpinMax * (.25f + .75f * body.weapon.charge) : 0;
	return body.tireSpin + (goal - body.tireSpin) * (1 - std::exp(-(body.weapon.charging ? 6.f : 3.f) * dt));
}

float LifeCameraDistance(float radius, float fovY, float aspect) {
	// 対象全体を、調整した画面の占有率の中に収める
	// 画角と比率から、対象が収まる距離
	float tangent = std::tan(fovY * .5f) * std::min(1.f, std::max(.1f, aspect));
	const auto s = Data::SlimeSettings();
	float halfAngle = std::atan(tangent * s->cameraFrameFraction);
	return std::max(s->cameraMinDistance, (radius + s->cameraPadding) / std::sin(halfAngle));
}

float LifeWeaponDuration(LifeAction form) {
	const size_t i = size_t(form) < std::size(Data::WeaponKeys) ? size_t(form) : 0;
	return Data::SlimeSettings()->weapons[i].duration;
}

bool LifeTickWeapon(SlimeLife& life, LifeBody& body, float dt, bool pressed, bool held, bool formed) {
	if (!LifeWeaponForm(body.action))
		return false;
	// タイヤと消火栓は攻撃の時間が無い (形ができたかだけ記録する)
	if (body.action == LifeAction::Tire || body.action == LifeAction::Hydrant || body.action == LifeAction::Signal ||
	    body.action == LifeAction::Vacuum || body.action == LifeAction::Spring) {
		body.weapon.ready |= formed;
		return false;
	}
	auto& attack = body.weapon;
	attack.ready |= formed;
	// 先行入力は調整した時間だけ残る
	attack.buffer = pressed ? Data::SlimeSettings()->attackBufferSeconds : std::max(0.f, attack.buffer - dt);
	attack.previousAge = attack.age;
	// 攻撃中なら時間を進め、終わったら止める
	if (attack.active) {
		attack.age += dt;
		if (attack.age >= LifeWeaponDuration(body.action))
			attack.active = false;
	}
	// 攻撃していなくて、形ができていて、先行入力があるかハンマーを押し続けていれば攻撃を始める
	if (!attack.active && attack.ready && (attack.buffer > 0 || (body.action == LifeAction::Hammer && held))) {
		attack.active = true;
		attack.age = attack.previousAge = 0;
		attack.buffer = 0;
		body.attackSerial = ++life.nextAttack;
		return true;
	}
	return false;
}

float LifeWeaponSwing(float age, float duration, float start, float end, float rest) {
	float u = age / duration;
	// 構え → 振り抜き → 戻り を 18% と 65% で切り替える
	return u < .18f   ? rest + (start - rest) * LifeSmooth(u / .18f)
	       : u < .65f ? start + (end - start) * LifeSmooth((u - .18f) / .47f)
	                  : end + (rest - end) * LifeSmooth((u - .65f) / .35f);
}

Vec LifeWeaponPoseAt(LifeAction form, Vec point, bool attacking, float age, float fluidAge) {
	// 頂点ごとのばらばらな揺れではなく、ゆっくりそろったずれと呼吸の動き。
	// 断面の拡大を逆数にして体積を保ち、シルエットを保つ
	// 呼吸と断面のゆっくりした変化
	float breath = 1 + .022f * std::sin(fluidAge * 1.5f),
	      cross = 1 + .035f * std::sin(fluidAge * 1.8f - point.y * .65f);
	point.x *= cross / std::sqrt(breath);
	point.z /= cross * std::sqrt(breath);
	point.y *= breath;
	point.z += .075f * std::sin(fluidAge * 1.8f - point.y * .65f) * LifeSmooth(point.y / 4);
	// 攻撃の長さ
	float duration = LifeWeaponDuration(form);
	if (form == LifeAction::Hammer) {
		// 打つ軸は前と上の振りの平面にある。元のメッシュの頭は
		// 左右に向いているので、ハンマー全体を 90 度回す
		float x = point.x;
		point.x = -point.z;
		point.z = x;
		// 振りの角度と、当たった瞬間のつぶれ
		float angle = attacking ? LifeWeaponSwing(age, duration, -.55f, 1.05f, -.18f) : -.18f;
		float squash = attacking ? 1 - .24f * std::exp(-std::pow((age - duration * .65f) / .045f, 2.f)) : 1;
		if (point.y > 3.5f) {
			point.y = 4.7f + (point.y - 4.7f) * squash;
			point.x /= std::sqrt(squash);
			point.z /= std::sqrt(squash);
		}
		// 柄の根元を中心に回す
		float y = point.y - .35f, c = std::cos(angle), s = std::sin(angle);
		return {point.x, .35f + y * c - point.z * s, y * s + point.z * c};
	}
	if (form == LifeAction::Sword) {
		// 剣は横に振る
		float yaw = attacking ? LifeWeaponSwing(age, duration, -1.1f, 1.15f, -.15f) : -.15f;
		float pitch = 0; // 水平に 1 回薙ぐだけ。斜めや回転の連撃は無い
		float y = .6f + (point.y - .6f) * std::cos(pitch) - point.z * std::sin(pitch),
		      z = (point.y - .6f) * std::sin(pitch) + point.z * std::cos(pitch);
		return {point.x * std::cos(yaw) + z * std::sin(yaw), y, -point.x * std::sin(yaw) + z * std::cos(yaw)};
	}
	return point;
}

Vec LifeWeaponPose(const LifeBody& body, Vec point, float age) {
	if (body.action == LifeAction::Spring) {
		float wide = 1 / std::sqrt(body.springStretch);
		point = {point.x * wide, point.y * body.springStretch, point.z * wide};
	}
	return body.action == LifeAction::Tire
	           ? LifeTirePose(point, body.tireAngle)
	           : LifeWeaponPoseAt(body.action, point, body.weapon.active, age, body.age - (body.weapon.age - age));
}

Vec LifeWeaponVelocity(const LifeBody& body, Vec point, float dt) {
	if (dt <= 1e-5f)
		return body.velocity;
	// 体の前方向でローカルからワールドへ回す
	auto world = [](Vec p, Vec f) { return Vec{f.z * p.x + f.x * p.z, p.y, -f.x * p.x + f.z * p.z}; };
	Vec current, previous;
	// タイヤは転がる角度から、前後のフレームの位置を求める
	if (body.action == LifeAction::Tire) {
		float angular = Dot(body.velocity, body.forward) / (LifeTireRadius * LifeScale(body.mass)) + body.tireSpin;
		current = LifeTirePose(point, body.tireAngle);
		previous = LifeTirePose(point, body.tireAngle - angular * dt);
		// それ以外は攻撃の姿勢から前後のフレームの位置を求める
	} else {
		current = LifeWeaponPoseAt(body.action, point, body.weapon.active, body.weapon.age, body.age);
		previous = LifeWeaponPoseAt(body.action, point, body.weapon.active, body.weapon.previousAge, body.age - dt);
	}
	// 体の速度に、姿勢の変化による速度を足す
	return body.velocity +
	       (world(current, body.forward) - world(previous, body.previousForward)) * (LifeScale(body.mass) / dt);
}

bool LifeWeaponHitInterval(const LifeBody& body, int pulse, float& from, float& to) {
	// 攻撃中で最初の当たりだけ
	if (!body.weapon.active || pulse != 0)
		return false;
	float begin = 0, end = 0;
	// 武器ごとの当たりの時間の範囲
	if (body.action != LifeAction::Hammer && body.action != LifeAction::Sword && body.action != LifeAction::Plane)
		return false;
	const auto settings = Data::SlimeSettings();
	const auto& weapon = settings->weapons[size_t(body.action)];
	begin = weapon.hitBegin;
	end = weapon.hitEnd;
	// 前のフレームから今のフレームまでの範囲と重なる部分
	from = std::max(begin, body.weapon.previousAge);
	to = std::min(end, body.weapon.age);
	return to >= from;
}

float LifeSegmentDistance(Vec point, Vec a, Vec b) {
	Vec line = b - a;
	float t = std::clamp(Dot(point - a, line) / std::max(1e-6f, Dot(line, line)), 0.f, 1.f);
	return Length(point - (a + line * t));
}

bool LifeWeaponTouches(const LifeBody& body, Vec target, float targetRadius, int pulse) {
	float from, to;
	if (!LifeWeaponHitInterval(body, pulse, from, to))
		return false;
	// 武器の当たりのカプセル (2 点と半径)
	Vec a, b;
	float radius;
	if (body.action == LifeAction::Hammer) {
		a = {-2.2f, 4.8f, 0};
		b = {2.2f, 4.8f, 0};
		radius = 1.2f;
	} else if (body.action == LifeAction::Sword) {
		a = {0, .9f, .5f};
		b = {0, .9f, 7.8f};
		radius = .7f;
	} else {
		a = {0, .8f, -2};
		b = {0, .8f, 3.6f};
		radius = 1.5f;
	}
	// 大きさの倍率と、時間を細かく分けた数
	float scale = LifeScale(body.mass);
	int samples = std::max(1, int(std::ceil((to - from) * 180)));
	// 各時刻の体の位置と姿勢でカプセルを置き、対象に触れたか調べる
	for (int i = 0; i <= samples; ++i) {
		float age = from + (to - from) * float(i) / samples;
		Vec origin = body.at - body.velocity * (body.weapon.age - age);
		origin.y -= 1.25f;
		auto world = [&](Vec point) {
			point = LifeWeaponPose(body, point, age) * scale;
			return origin + Vec{body.forward.z * point.x + body.forward.x * point.z, point.y,
			                    -body.forward.x * point.x + body.forward.z * point.z};
		};
		if (LifeSegmentDistance(target, world(a), world(b)) <= radius * scale + targetRadius)
			return true;
	}
	return false;
}

float LifeWeaponDamage(const LifeBody& body) {
	const size_t i = size_t(body.action) < std::size(Data::WeaponKeys) ? size_t(body.action) : 0;
	return Data::SlimeSettings()->weapons[i].damage * LifeScale(body.mass);
}

} // namespace Game::Chrono
