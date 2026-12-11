// InkRules.h
// インク (輪を描く戦闘) のモードの規則。インクの弾道・塗れる面・スライムの量と溜め・接地・飛行の経路・プレイヤーの状態。
#pragma once
#include "ChronoRules.h"
#include "DomainRules.h"
#include "SwarmRules.h"
#include "CinematicRules.h"
#include "../Data/GameData.h"
#include <array>
#include <cstdint>
namespace Game::Chrono {
// インクの弾の重力と速さ / 目標へ届く低い弾道の初速
inline constexpr float InkGravity = 18.f, InkShotSpeed = 58.f;
// 目標への差から、届く低い弾道の初速を求める (届かなければまっすぐ)
Vec InkLaunch(Vec delta);
// ボスの足場の支え (今は使わない)
inline float InkBossSupport(Vec, float) {
	return 0.f;
}
// 残り続ける UV の塗りが、見た目と移動の両方の基準になる
struct InkSurface {
	// 面の始点・2 つの軸・幅・奥行き
	Vec origin{}, u{1, 0, 0}, v{0, 0, 1};
	float width = 1, depth = 1;
	// 塗りの解像度と塗りのマスク
	static constexpr int Resolution = 256;
	std::array<uint8_t, Resolution * Resolution> mask{};
	// 面の法線 / 点の面上の UV / 面へのレイ / 点が塗られているか
	Vec Normal() const {
		return Unit(Vec{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x}) * -1;
	}
	bool UV(Vec p, float& x, float& y) const;
	bool Ray(Vec from, Vec delta, float& fraction, Vec& point) const;
	bool Painted(Vec p) const;
	// 円 (または体の足跡の形) で面を塗る
	void Stamp(Vec p, float radius, const std::array<float, 32>* footprint = nullptr, float footprintScale = 1);
};
// スライムの最大と最小の量・溜められる量・ビームの射程・回避の無敵時間
inline constexpr float SlimeMaximumMass = 800.f, SlimeMinimumMass = 40.f;
inline constexpr float SlimeChargeCapacity = SlimeMaximumMass - SlimeMinimumMass;
inline constexpr float SlimeBeamRange = 700.f;
inline constexpr float SlimeDodgeInvincibility = .45f, SlimePerfectInvincibility = .95f;
// 完璧な回避の演出の強さ (0.4 秒で消える)
float SlimePerfectPulse(float age);
// 歩ける坂は上りも下りも支え続けるが、ジャンプを地面へ吸い付けることはしない
// 地上で次の地面との差が小さければ地面に沿って進み、落ちていて地面より下なら着地する
bool SlimeGrounded(
    float oldY, float nextY, float verticalSpeed, bool grounded, bool jumped, float floor, float nextFloor,
    float travel);
// スライムの色 / 行動の段階 / 溶かせる物 / ボスの羽
inline constexpr float SlimeRed = .4f, SlimeGreen = .8f, SlimeBlue = .1f;
enum class SlimePhase { Roaming, Charging, Firing, Returning };
// スライムが溶かせる物 (中心・大きさ・残りの丈夫さ)
struct SlimeDissolvable {
	Vec center{}, half{2, 2, 2};
	float integrity = 30;
};
// 舞い散る羽 1 枚 (速さと残りの寿命)
struct SlimeFeather {
	Vec velocity{};
	float life = 6;
};
// 広げたアリーナの縁の外の、角の丸い長方形の飛行の経路
Vec SlimeFlightPoint(float angle);
// 残しておく量・使える量・溜めの段階・跡に残す量・白黒の演出・行動の残り時間
inline float SlimeReserve(float total) {
	return std::min(SlimeMinimumMass, std::max(1.f, total * .05f));
}
inline float SlimeCapacity(float total) {
	return std::max(.01f, total - SlimeReserve(total));
}
inline int SlimeTier(float charge, float capacity = SlimeChargeCapacity) {
	return charge <= 0 ? 0 : charge / capacity >= .75f ? 3 : charge / capacity >= .35f ? 2 : 1;
}
float SlimeDeposit(float& body, float distance, float rate, float reserve = SlimeMinimumMass);
inline float SlimeMono(float age) {
	return age < 0 || age >= .2f ? 0 : age < .03f ? age / .03f : age < .08f ? 1 : 1 - (age - .08f) / .12f;
}
inline float SlimeActiveStep(float age, float duration, float dt) {
	return std::min(dt, std::max(0.f, duration - age));
}
// インクのモードのプレイヤーの状態 (群れ・輪・溜めとビーム・液体の見た目・カメラ・回避)
struct InkPlayer {
	// 群れのモードと戦闘の段階
	bool hordeEnabled = true;
	BattlePhase battlePhase = BattlePhase::Horde;
	// 群れの成績
	int swarmKills = 0, swarmAlive = 0, swarmCombo = 0, swarmBestCombo = 0, swarmSpawned = 0, swarmDetonations = 0,
	    swarmStrikes = 0, swarmActiveAttacks = 0;
	float battleAge = 0, swarmComboAge = 0;
	// 描いている線
	DomainPath domainPath;
	// 輪の成績
	int domainVolleys = 0, domainQueued = 0, domainFlying = 0, domainLastCount = 0;
	int domainLastEnclosures = 0;
	float domainLastArea = 0, domainLastLength = 0;
	float cameraDomainView = 0;
	DomainShape domainLastShape = DomainShape::Loop;
	std::array<int, 4> domainSkillUses{};
	// 溜めは体の中に既にある量への貸しであり、追加の体力ではない
	// 溜め・撃った量・跡の量・段階の時間・ビーム
	float tank = 0, shotClock = 0, coreHealth = 100, hitFlash = 0;
	float charge = 0, spent = 0, deployed = 0, phaseAge = 0, beamCharge = 0, beamLength = 0, beamRadius = 0;
	float beamDuration = 0, damageClock = 0, armor = 0, downTimer = 0, effectClock = 0;
	float beamYaw = 0, beamPitch = 0, monoAge = -1;
	// 液体の見た目
	float fluidAspect = 1, fluidAspectVelocity = 0, airBlend = 0;
	// 地面の傾きと高さ
	Vec groundSlope{};
	float groundHeight = 0;
	// 溜められる量と残す量、回復中か
	float capacity = SlimeChargeCapacity, reserve = SlimeMinimumMass;
	bool regenerating = false;
	// 溜めの強さ (0〜1)
	float Power(float amount) const {
		return std::clamp(amount / capacity, 0.f, 1.f);
	}
	// HUD の貯め: 地面に残した跡の量。回収すると減る
	float StoredRatio() const {
		return std::clamp(deployed / std::max(.01f, capacity), 0.f, 1.f);
	}
	// 体が少なく安全なら、少しずつ回復する
	void Recover(float& body, float safeAge, float dt);
	// 液体の向きと動き
	Vec fluidDirection{0, 0, 1};
	float fluidMotion = 0;
	// 体の足跡の大きさと番号
	float footprintRadius = 0;
	uint64_t footprintSerial = 0;
	Vec beamStart{}, beamEnd{};
	// 今の段階
	SlimePhase phase = SlimePhase::Roaming;
	// 泳いでいるか・インクの上か・前の入力・各種の状態
	bool swimming = false, onInk = false, previousAttack = false, limitEligible = false, limitBreak = false,
	     downUsed = false, beamContact = false;
	bool lockedOn = false, previousLock = false;
	bool previousDodge = false, dodgeLiquid = false;
	// カメラの構図の量
	float beamView = 0, heavyView = 0, cameraPullback = 0;
	Vec cameraBeamDirection{0, 0, 1};
	// 回避からの時間・完璧な回避の時間・回避の位置
	float dodgeAge = 10, perfectAge = -1;
	bool perfectUsed = false, perfectBurst = false;
	Vec dodgeOrigin{};
	int perfectDodges = 0;
	// 完璧な回避の判定
	bool TryPerfectDodge(float window = .12f);
	// 撃った数・核に当てた数・段階
	int shots = 0, coreHits = 0, tier = 0;
	float bonusCharge = 0;
	// 溜める / 取り消す / 撃つ / 撃った分を戻す
	void Collect(float& body, float amount, bool bonus = false);
	void Cancel();
	bool Fire(float& body);
	void Return(float& body, float dt);
};
// 移動の速さ (インクの中では速い)
inline float InkMoveSpeed(bool submerged, bool /*painted*/) {
	return submerged ? 27.f : 9.f;
}
} // namespace Game::Chrono
