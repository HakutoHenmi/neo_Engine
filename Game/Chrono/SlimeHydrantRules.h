// SlimeHydrantRules.h
// 消火栓に変形したスライムの規則 (水の種類・放物線・カメラの位置・形の判定・水の当たり)。
#pragma once
#include "SlimeWeaponRules.h"
namespace Game::Chrono {
// 攻撃の水と防御の水を見分ける種類の値
inline constexpr float HydrantAttackWater = 1.1f, HydrantGuardWater = 1.2f;
// FluidSimCS の水の重力と発射の速さに合わせる。ダメージは引き続き
// シミュレーションの水滴から生じ、ここでは初速を選ぶだけ
inline constexpr float HydrantJetSpeed = 72.f, HydrantGravity = 20.f, HydrantAimRange = 100.f;
// 消火栓の狙いの状態 (目標・初速・着弾点・距離・届くか・遮られるか・敵か)
struct HydrantAim {
	Vec target{}, velocity{}, impact{};
	float distance = 0, flight = 0;
	bool active = false, reachable = false, blocked = false, enemy = false;
};
// 消火栓のときのカメラの位置 (体の右後ろの上)
Vec LifeHydrantCameraOffset(float mass, Vec forward);
// 目標へ届く放物線の初速と飛ぶ時間を求める (届かなければ false)
bool LifeHydrantLaunch(Vec origin, Vec target, Vec& velocity, float& flight);
// 放物線上の time 秒後の位置
inline Vec LifeHydrantTrajectory(Vec origin, Vec velocity, float time) {
	return origin + velocity * time + Vec{0, -.5f * HydrantGravity * time * time, 0};
}
// 点が消火栓の形 (胴・台座・頭・腕・ノズル) の中にあるか
bool LifeInsideHydrant(Vec p);
// ノズルの位置
inline Vec LifeHydrantNozzle(const LifeBody& body) {
	return body.at + Vec{0, -1.25f + 3.1f * LifeScale(body.mass), 0} + body.forward * (2.3f * LifeScale(body.mass));
}
// ゲームの処理と数値のテストで共有する。空中を動いているシミュレーションの
// 水だけが圧力をかける。水たまりは敵を傷つけず、盾にもならない
inline bool LifeHydrantLiveWater(float type, float contactAge, Vec velocity) {
	return type > 1.05f && type < 1.25f && contactAge < .12f && Length(velocity) > 4;
}
// 水の粒子が、このフレームに点の近くを通ったか
inline bool LifeHydrantWaterTouches(Vec water, Vec velocity, Vec point, float radius, float dt) {
	return LifeSegmentDistance(point, water - velocity * std::clamp(dt, 0.f, .05f), water) <= radius;
}
// 2 つの線分の最短距離
float LifeWaterSegmentDistance(Vec a, Vec b, Vec c, Vec d);
} // namespace Game::Chrono
