// DevourMorphRules.h
// 吸収モードの変形 (掃除機・バネ) の形と規則。エンジンに依存しない。
// 形は液体の粒子で作るので、細い部分は太く、隙間は広くして、スライムのままでも形が読めるようにする
#pragma once
#include "DevourRules.h"
#include "SlimeWeaponRules.h"
namespace Game::Chrono {
// 掃除機の形の範囲 (x は左右の半分、y は 0 から、z は後ろから前)
inline constexpr float DevourVacuumHalf = 6.4f, DevourVacuumTop = 6.6f, DevourVacuumBack = -5, DevourVacuumFront = 7.2f;
// 本体の左右のずれと吸い口の左右の位置。カメラはいつも後ろから見るので、本体を横へずらして
// ホースが斜めに横切り、吸い口が見えるようにする
inline constexpr float DevourVacuumBodyX = 2.8f, DevourVacuumMouthX = -1.2f;
// 太い本体に粒子を取られるとホースがやせてちぎれて見えるので、本体の粒子はこの割合に減らす
inline constexpr float DevourVacuumBodyDensity = .8f;
// 掃除機の本体と車輪
bool DevourVacuumBody(Vec p);
// 掃除機の形: 車輪の付いた本体・上へ弧を描くホース・まっすぐな柄・床を吸う幅広の吸い口
bool DevourInsideVacuum(Vec p);
// バネの形: 上下の板と、隙間の広いコイル。
// 粒子の数は決まっているので、形の体積が普段の体より大きいと表面が途切れる (細い部分から消える)
inline constexpr float DevourSpringCoil = 2.2f, DevourSpringTube = .58f, DevourSpringPitch = 2.7f,
                       DevourSpringPlate = .3f, DevourSpringPlateRadius = 2.7f;
inline constexpr int DevourSpringTurns = 3;
inline constexpr float DevourSpringHeight = 2 * DevourSpringPlate + DevourSpringPitch * DevourSpringTurns;
bool DevourInsideSpring(Vec p);
// 掃除機: 吸い込める大きさはタイヤと同じ。届く距離 (吸い口から)・前の広がり (内積)・吸い込む間隔・飛んでくる時間・吸い込む間の移動の速さ
inline constexpr float DevourVacuumCone = .72f, DevourVacuumInterval = .06f, DevourVacuumFlight = .32f,
                       DevourVacuumSlow = .45f;
// 設置型の掃除機 (部屋の台座): 輪の半径と、掃除機を使った後にまた使えるまでの休み時間 (秒。変形が終わってから数える)
inline constexpr float DevourVacuumStationRadius = 18, DevourVacuumStationRest = 20;
// 掃除機で吸った物が、吸い口から柄とホースの中を通って本体へ入るまでの秒
inline constexpr float DevourVacuumTubeTime = .45f;
// 吸い口からホースを通って本体へ入る道 (体の向きの座標。x は右、y は足元から上、z は前。DevourInsideVacuum の形に合わせる)。t は 0〜1
Vec DevourVacuumTubePoint(float t);
inline float DevourVacuumRange(float mass) {
	return 15 * LifeScale(mass);
}
bool DevourVacuumReaches(Vec mouth, Vec forward, Vec at, float mass, float radius);
// バネ: 溜めきる時間・溜めなくても出る強さ・着地の後に待つ時間
inline constexpr float DevourSpringChargeTime = .6f, DevourSpringMinPower = .5f, DevourSpringCooldown = .8f;
// 跳ぶ距離・高さ・時間 (溜めるほど遠く高く。大きさに比例するので、どの輪でも建物を越えられる)
inline float DevourSpringRange(float mass, float power) {
	return (8 + 16 * power) * LifeScale(mass);
}
inline float DevourSpringRise(float mass, float power) {
	return (10 + 14 * power) * LifeScale(mass);
}
inline float DevourSpringTime(float power) {
	return .75f + .35f * power;
}
// 着地の衝撃で飲み込む広さ
inline float DevourSpringShock(float mass) {
	return 1.8f * DevourBodyRadius(mass);
}
} // namespace Game::Chrono
