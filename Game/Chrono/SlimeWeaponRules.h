// SlimeWeaponRules.h
// スライムの武器の変形の規則 (変形・戻る・向き・タイヤ・カメラの距離・攻撃の時間と振り・当たり・ダメージ)。
#pragma once
#include "SlimeLifeRules.h"

namespace Game::Chrono {
// 武器の形か / 攻撃を止める (形ができているかは残す)
inline bool LifeWeaponForm(LifeAction form) {
	return LifeRequiredMass(form) > 0;
}
void LifeStopWeaponAttack(LifeBody& body);
void LifeRetargetWeapon(LifeBody& body);
// スライムに戻る (取り込み中なら早く戻る)
void LifeReturnToSlime(LifeBody& body);
// 武器に変形する (大きさが足りなければ false)
bool LifeEnterWeapon(LifeBody& body, LifeAction form, Vec facing);
// 武器の向きを目標の向きへ回す (回る速さに上限がある)
Vec LifeWeaponFacing(Vec facing, Vec desired, float dt);
// カメラの向きを向く形か / 体の向きを更新する (タイヤはゆっくり曲がる)
bool LifeFacesCamera(LifeAction form);
// カメラを向く形ならカメラの向きへ
void LifeUpdateFacing(LifeBody& body, Vec movement, Vec cameraForward, float dt);
// タイヤの大きさと、点がタイヤの形の中にあるか
inline constexpr float LifeTireMajor = 2.1f, LifeTireTube = .77f, LifeTireRadius = LifeTireMajor + LifeTireTube;
bool LifeInsideTire(Vec point);
// タイヤを転がした角度の姿勢
Vec LifeTirePose(Vec point, float angle);
// タイヤの移動の速さ (速く、ゆっくり加速し、空中では曲がりにくい)
Vec LifeTireMoveVelocity(
    const LifeBody& body, Vec velocity, Vec wish, const SlimeRecipe& recipe, bool grounded, float dt,
    float speedScale = 1);
// タイヤの溜めと突進: 溜めきる時間・突進できる最小の溜め・溜めたときの最高の回転の速さ
// 調整値は Data::SlimeSettings() から取得する。
// 突進の長さと速さ (溜めが強いほど長く速い)
float LifeTireDashDuration(float power);
float LifeTireDashSpeed(const LifeBody& body, const SlimeRecipe& recipe, float power, float speedScale = 1);
// 突進が敵に与えるダメージ / バリケードや門に与えるダメージ
float LifeTireDashDamage(const LifeBody& body, float power);
float LifeTireDashGateDamage(float power);
// タイヤの溜めを進める。押している間はその場で回転を溜め、離したら溜めの分だけ突進を始める (始めたら true)
bool LifeTickTireCharge(LifeBody& body, bool held, float dt);
// 溜めている間は止まり、突進中は前へ一気に進む (向きは少しだけ曲げられる)。それ以外は普通に転がる
// speedScale は吸収モードの大きさに合わせた速さの倍率
Vec LifeTireChargeVelocity(
    LifeBody& body, Vec velocity, Vec wish, const SlimeRecipe& recipe, bool grounded, float dt, float speedScale = 1);
// その場の回転の速さ: 溜めている間は溜めに合わせて上がり、離すと落ちる
float LifeTireSpinRate(const LifeBody& body, float dt);
// カメラが映す対象と、それが画面に収まるカメラの距離
struct LifeCameraSubject {
	Vec center{};
	float radius = 1;
};
// スライムの生活モードのカメラの手前の距離。0.1 では遠くの奥行きの精度が足りず、路面の塗装や建物の飾りがちらつく
// (カメラは壁や体から 0.5 以上離れるので、0.3 でも手前が欠けない)
inline constexpr float LifeCameraNear = .3f;
// 液体と武器の形を行き来するときに、カメラの構図をつなぐ時間
// 構図の切り替え時間は Data::SlimeSettings()->cameraBlendSeconds。
float LifeCameraDistance(float radius, float fovY, float aspect);
// 武器ごとの攻撃の長さ
float LifeWeaponDuration(LifeAction form);
// 変形の完成と攻撃の時間は別。先行入力は回復の時間の間だけ残る。
// ハンマーは押し続ければ、押し直さなくても繰り返す
bool LifeTickWeapon(SlimeLife& life, LifeBody& body, float dt, bool pressed, bool held, bool formed);
// 武器の振り (構え → 振り抜き → 戻り)
float LifeWeaponSwing(float age, float duration, float start, float end, float rest);
// GPU の目標と当たりのカプセルで共有する (正規化したメッシュの座標)
Vec LifeWeaponPoseAt(LifeAction form, Vec point, bool attacking, float age, float fluidAge);
inline Vec LifeWeaponPose(LifeAction form, Vec point, bool attacking, float age) {
	return LifeWeaponPoseAt(form, point, attacking, age, 0);
}
Vec LifeWeaponPose(const LifeBody& body, Vec point, float age);
// 武器の点の速度 (体の速度と、振りやタイヤの回転の分)
Vec LifeWeaponVelocity(const LifeBody& body, Vec point, float dt);
// 攻撃の当たりを調べる時間の範囲
bool LifeWeaponHitInterval(const LifeBody& body, int pulse, float& from, float& to);
// 点と線分の距離
float LifeSegmentDistance(Vec point, Vec a, Vec b);
// 武器が対象に当たったか (攻撃中の時間を細かく分けて調べる)
bool LifeWeaponTouches(const LifeBody& body, Vec target, float targetRadius, int pulse);
// 武器のダメージ (体の大きさに比例する)
float LifeWeaponDamage(const LifeBody& body);
} // namespace Game::Chrono
