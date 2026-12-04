// SwarmRules.h
// 群れの敵の規則 (段階・状態・出現位置・カメラでの透明度・1 フレームの更新)。
#pragma once
#include "../../Engine/Core/IState.h"
#include "ChronoRules.h"
#include <cstdint>
#include <iterator>
namespace Game::Chrono {
// 戦闘の段階 / 敵の状態 / 敵の出来事 (自爆)
enum class BattlePhase { Horde, Emerging, Boss };
enum class SwarmPhase { Spawn, Chase, Windup, Dash, Recover, Dead };
enum class SwarmEvent { None, Detonate };
// ボスが出るまでの撃破数と、同時に出せる上限
inline constexpr int SwarmBossKills = 1000, SwarmCapacity = 180;
// 輪はこの高さまでの敵を捕獲する: 歩く敵・急降下する飛ぶ敵・落ちる自爆の敵
inline constexpr float SwarmEmergenceSeconds = 3.2f;
// 群れの敵 1 体の状態
struct SwarmEnemy {
	float scale = 1, maxHealth = 3;
	uint64_t lifeHitRevision = 0;
	uint32_t id = 0, attacks = 0;
	Vec at{}, heading{0, 0, 1}, attackAt{};
	float health = 3, age = 0, clock = 0, reserved = 0, flash = 0, attackDelay = 0, cameraOpacity = 1, corrosion = 0,
	      burn = 0, slow = 0;
	bool inPool = false;
	bool bomber = false, flying = false, struck = false;
	SwarmPhase phase = SwarmPhase::Spawn;
	// 街のステージでの役割: 種類・出現した段階・巡回の経路・遠距離と装甲の状態
	uint8_t kind = 0;
	int8_t step = 0;
	bool alerted = false;
	Vec home{}, patrol{};
	float shotClock = 0, armor = 0, stagger = 0;
	// 信号機: 赤で足を止められた残り時間・青で並ぶ位置 (並ぶ間だけ有効)・黄のマーカーの残り時間とそのときの位置
	float signalStop = 0, signalMark = 0;
	Vec signalLine{}, signalMarkAt{};
	bool signalLined = false;
};
// id から決まる 0〜1 のばらつき
float SwarmVariation(uint32_t id, uint32_t cycle = 0);
// 予告の時間 / 突進の速さ / 役割 (飛ぶ・自爆) を決める
float SwarmWindup(const SwarmEnemy& enemy);
inline float SwarmDashSpeed(const SwarmEnemy& enemy) {
	return ((enemy.flying ? 28.f : 20.f) + SwarmVariation(enemy.id, enemy.attacks) * 4) * std::sqrt(enemy.scale);
}
void SwarmRole(SwarmEnemy& enemy);
// プレイヤーの周りの、遊べる範囲内の出現位置
Vec SwarmSpawnPosition(Vec player, uint32_t id);
// 生きているか
inline bool SwarmAlive(const SwarmEnemy& enemy) {
	return enemy.health > 0 && enemy.phase != SwarmPhase::Dead;
}
// カメラとプレイヤーの間にいる敵を透明にする不透明度
float SwarmCameraOpacity(Vec camera, Vec player, Vec enemy, bool flying);
// 状態を切り替える (時間を 0 に戻す)
void ChangeSwarmPhase(SwarmEnemy& enemy, SwarmPhase next);
// 各状態の定義
#include "SwarmStates.inl"

// 1 フレームの更新: 時間を進め、現在の状態を更新する。自爆したら Detonate を返す
SwarmEvent TickSwarm(SwarmEnemy& enemy, Vec player, float dt, float ground = 0, bool canAttack = true);

// ボスが出る条件 / 外積
inline bool SwarmBossReady(int creditedKills) {
	return creditedKills >= SwarmBossKills;
}
inline Vec SwarmCross(Vec a, Vec b) {
	return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
} // namespace Game::Chrono
