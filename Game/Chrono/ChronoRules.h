// ChronoRules.h
// ゲームの基本の計算 (ベクトル・追従・当たり判定・コンボの流れ・成績)。エンジンに依存しない。
#pragma once
#include <algorithm>
#include <cmath>

// ゲームの処理と決まった結果のテストで共有する、エンジンに依存しない規則
namespace Game::Chrono {
// 3 次元のベクトル
struct Vec {
	// 成分と、足し算・引き算・スカラー倍
	float x = 0, y = 0, z = 0;
	Vec operator+(Vec b) const {
		return {x + b.x, y + b.y, z + b.z};
	}
	Vec operator-(Vec b) const {
		return {x - b.x, y - b.y, z - b.z};
	}
	Vec operator*(float s) const {
		return {x * s, y * s, z * s};
	}
};
// 内積・長さ・単位ベクトル・線形補間
inline float Dot(Vec a, Vec b) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline float Length(Vec a) {
	return std::sqrt(Dot(a, a));
}
Vec Unit(Vec a);
inline Vec Lerp(Vec a, Vec b, float t) {
	return a + (b - a) * t;
}
// 0〜1 をなめらかにつなぐ (smoothstep)
float Ease(float x);
// 指数の減衰はフレームレートに依存しない。遅れの上限があるので、
// 速い引き寄せがカメラを追い越さず、背景の動きは和らげられる
Vec Follow(Vec current, Vec goal, float dt, float maxLag);
// 引き寄せの速さ / 重力 (浮いている間は弱い) / 着地のつぶれ
inline float PullSpeed(float remaining) {
	return 30 + 85 * std::clamp(remaining / 7.0f, 0.0f, 1.0f);
}
inline float Gravity(float vy, bool hanging) {
	return hanging ? 6.0f : std::abs(vy) < 2.2f ? 17.0f : vy < 0 ? 38.0f : 30.0f;
}
inline float LandingSquash(float age, float strength) {
	return 1 - 0.42f * strength * std::exp(-age * 5) * std::sin(std::min(age * 16, 3.141593f));
}
// 軸に沿った箱
struct Bounds {
	Vec min, max;
};
// 線分と、広げた箱の判定。最も早い割合を返す (始点が中にある場合も含む)。
// そのため大きさのある体は薄い壁をすり抜けない
bool Sweep(Vec p, Vec delta, Bounds b, Vec half, float& fraction, Vec& normal);
// レイと球の交差 (t に距離を返す)
bool RaySphere(Vec origin, Vec direction, Vec center, float radius, float maxDistance, float& t);
// コンボの流れ: 連続で倒すと世界の時間が遅くなる
struct Flow {
	// コンボ・最大コンボ・撃破数
	int combo = 0, maxCombo = 0, kills = 0;
	// 猶予・スローの残り・時間の倍率・スローの合計
	float grace = 0, remaining = 0, scale = 1, slowSeconds = 0;
	// 猶予が切れたらコンボを 0 に。スローの時間を数える
	void Tick(float dt);
	// コンボを増やし、3 以上で倒したらスローを延ばす
	void Hit(bool defeated);
};
// 量から決まる届く距離と体の大きさ
inline float Reach(float mass) {
	return 12.0f + 6.0f * std::clamp(mass / 100.0f, 0.0f, 2.0f);
}
inline float BodyScale(float mass) {
	return std::cbrt(std::clamp(mass, 1.0f, 200.0f) / 100.0f);
}
// 狙っている間は時間を遅くする
inline float AimTimeScale(float current, bool aiming, float dt) {
	return current + ((aiming ? 0.20f : 1.0f) - current) * (1 - std::exp(-(aiming ? 24.0f : 10.0f) * dt));
}
inline float WorldTimeScale(float comboScale, float aimScale) {
	return std::min(comboScale, aimScale);
}
// 鎖の負担 / 負担が 100 を超えたら崩れて量を失う
inline float StrainCost(float mass, float distance) {
	return (2.0f + distance * 0.35f) * std::max(0.6f, mass / 100.0f);
}
bool Overload(float& instability, float& mass);
// 成績 (時間・被弾・反撃など) と点数・ランク
struct Stats {
	// 時間・最大の量・吸収した量
	float seconds = 0, maxMass = 100, absorbed = 0;
	// 被弾・崩れ・反撃・機会・弾
	int hitsTaken = 0, collapses = 0, counters = 0, opportunities = 0, projectiles = 0;
	// 空中撃破・最大・手動・自動
	int airKills = 0, maxAirKills = 0, manual = 0, automatic = 0;
	// ランクには上限の無い撃破数やスロー時間の報酬をあえて入れない
	float Score(int maxCombo) const;
};
} // namespace Game::Chrono
