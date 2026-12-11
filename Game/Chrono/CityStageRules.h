// CityStageRules.h
// 街のステージの規則 (歩ける範囲・壁に沿った移動・敵の種類と能力・段階ごとの出現・弾道)。
// 床の配置・門・敵の能力・段階と出現の位置などの数値は Resources/Data/city_stage.json に置く。
#pragma once
#include "SwarmRules.h"
#include "SlimeLifeRules.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "../Data/GameData.h"
// スライムの大きさで進む、1 つにつながった現代の街のステージ (Docs/SlimeLife.md)。
// 脱出路地 (塀とフェンス, ハンマー) → 都心大通り (道路封鎖のバリケード, タイヤ)
// → 大火事現場 (鋼鉄のシャッターの門, 消火栓) → 事故多発交差点と守護者。ワールドの単位は
// 約 6 単位で 1 メートル (交差点は約 127 m 四方)。遊べる床は y=0 で平ら
namespace Game::Chrono {
// 街のエリアと、敵の種類
enum class CityArea : uint8_t { Alley, Avenue, Fire, Crossing };
inline constexpr int CityAreaCount = 4;
enum class CityEnemy : uint8_t { Rat, Guard, Archer, Shield, Knight, Cannon, Soldier, Guardian };
// XZ 平面の矩形
struct CityRect {
	float x0, z0, x1, z1;
	bool Contains(Vec p) const {
		return p.x >= x0 && p.x <= x1 && p.z >= z0 && p.z <= z1;
	}
	Vec Center() const {
		return {(x0 + x1) * .5f, 0, (z0 + z1) * .5f};
	}
};
// 路地裏をふさぐ壁の種類 (板塀・ブロック塀・金網フェンス) と情報
enum class CityWallKind : uint8_t { Wood, Block, Fence };
// 街のステージの壊せる壁 (種類・名前・範囲・体力)
struct CityWall {
	CityWallKind kind = CityWallKind::Wood;
	std::string name;
	CityRect rect{};
	float health = 0;
	// 壁の中心と、壁が延びる向き (長い辺の向き) と長さ
	Vec Center() const {
		return rect.Center();
	}
	bool AlongX() const {
		return rect.x1 - rect.x0 >= rect.z1 - rect.z0;
	}
	Vec Axis() const {
		return AlongX() ? Vec{1, 0, 0} : Vec{0, 0, 1};
	}
	float Span() const {
		return AlongX() ? rect.x1 - rect.x0 : rect.z1 - rect.z0;
	}
};
// 敵の能力 (大きさ・体力・取り込みに必要な量・報酬・装甲)
struct CityEnemyStats {
	float scale, health, required, reward, armor;
};
// 出現の情報 / 段階の情報 (エリア・題名・目標)
struct CitySpawn {
	CityEnemy kind;
	Vec at, patrol;
};
// 街のステージの段階 1 つ (区域・題名・目標の文)
struct CityStep {
	CityArea area;
	const char* title;
	const char* goal;
};
// 火事場の炎 (位置と半径)
struct CityFireSpot {
	Vec at;
	float radius;
};
// 段階の数と敵の種類の数 (JSON もこの数にする)
inline constexpr int CityStepCount = 8;
inline constexpr int CityEnemyKindCount = 8;
// city_stage.json の中身
struct CityStageData {
	std::vector<CityRect> walk;
	std::vector<CityWall> walls;
	CityRect barricade{}, ironGate{};
	Vec barricadeCenter{}, gateCenter{}, crossing{}, start{}, tireItem{}, signalItem{};
	float roadHalf = 0;
	std::array<float, CityAreaCount - 1> areaEnds{};
	std::array<std::string, CityAreaCount> areaNames;
	float barricadeHealth = 0, gateHealth = 0, gateAbsorbMass = 0, gateReward = 0, arrowDamage = 0, shellDamage = 0,
	      fireDamage = 0, fireHealth = 0;
	std::vector<CityFireSpot> fires;
	std::array<CityEnemyStats, CityEnemyKindCount> stats{};
	std::array<float, CityEnemyKindCount> damage{}, alertRange{}, standoff{};
	std::array<std::string, CityEnemyKindCount> names;
	std::array<std::string, CityStepCount> titles, goals;
	std::array<CityStep, CityStepCount> steps{};
	std::array<std::vector<CitySpawn>, CityStepCount> spawns;
};
// city_stage.json を読み込む (最初に使われたときに 1 回だけ)
const CityStageData& CityData();
// 床の範囲。外側の端にはすべて建物が並ぶ。重なりで隣の範囲とつながる
inline const std::vector<CityRect>& CityWalk() {
	return CityData().walk;
}
// 路地裏の壁 (ハンマーで壊す)
inline const std::vector<CityWall>& CityWalls() {
	return CityData().walls;
}
// バリケードと鉄の門の範囲・中心・交差点・開始位置・変形アイテムの位置
inline const CityRect& CityBarricade() {
	return CityData().barricade;
}
inline const CityRect& CityIronGate() {
	return CityData().ironGate;
}
inline Vec CityBarricadeCenter() {
	return CityData().barricadeCenter;
}
inline Vec CityGateCenter() {
	return CityData().gateCenter;
}
inline Vec CityCrossing() {
	return CityData().crossing;
}
inline Vec CityTireItem() {
	return CityData().tireItem;
}
inline Vec CitySignalItem() {
	return CityData().signalItem;
}
inline Vec CityStart() {
	return CityData().start;
}
// バリケードと門の体力、門を取り込むのに必要な量と報酬
inline float CityBarricadeHealth() {
	return CityData().barricadeHealth;
}
inline float CityGateHealth() {
	return CityData().gateHealth;
}
inline float CityGateAbsorbMass() {
	return CityData().gateAbsorbMass;
}
// 火事場の炎: 位置と半径・触れたときのダメージ・消すのに必要な水の量
inline const std::vector<CityFireSpot>& CityFires() {
	return CityData().fires;
}
inline float CityFireDamage() {
	return CityData().fireDamage;
}
inline float CityFireHealth() {
	return CityData().fireHealth;
}
// 位置からエリアを求める / エリアの名前
CityArea CityAreaAt(Vec p);
// 門が開いているか。路地の壁は壊れたものの番号のビット
struct CityGates {
	bool barricadeOpen = false, gateOpen = false;
	uint32_t wallsOpen = 0;
	bool WallOpen(size_t i) const {
		return (wallsOpen >> i) & 1u;
	}
	// 路地の壁がすべて壊れたか
	bool AlleyOpen() const;
	// すべて開いた状態 (確認用)
	static CityGates AllOpen();
};
// 半径 margin の円が床の上にあること: 中心と縁の 8 点を調べるので、
// 重なった範囲のつなぎ目は通れ、壁と閉じた門はふさぐ
bool CityWalkable(Vec p, float margin, CityGates gates);
// 軸ごとに壁に沿って滑らせる。壁に触れたまま大きくなった体は今取れる
// 最大の余裕を使うので、必ず滑って抜けられ、深く埋まることはない
// walkable(位置, 余裕) で歩けるかを決める。街の床以外 (吸収モードの輪の町) でも同じ滑り方を使う
template<class Walkable> inline Vec CityConstrainWith(Vec from, Vec to, float margin, Walkable&& walkable) {
	auto CityWalkable = [&](Vec p, float m, int) { return walkable(p, m); };
	const int gates = 0;
	margin = std::clamp(margin, .5f, 18.f);
	while (margin > .5f && !CityWalkable(from, margin, gates))
		margin = std::max(.5f, margin * .85f);
	if (CityWalkable(to, margin, gates))
		return to;
	// ふさがれた: その一歩の向きに最も進める、歩ける候補を選ぶ。
	// 軸の滑りはまっすぐな壁に沿い、接線や全長の軸の移動は角を回る
	Vec step{to.x - from.x, 0, to.z - from.z};
	float length = Length(step);
	if (length < 1e-5f)
		return {from.x, to.y, from.z};
	// 目標の位置で、縁のふさがれた部分から離れる向き
	Vec push{};
	for (int i = 0; i < 8; ++i) {
		float a = float(i) * .7853982f;
		Vec rim{std::cos(a), 0, std::sin(a)};
		if (!CityWalkable(Vec{to.x, 0, to.z} + rim * margin, .01f, gates))
			push = push - rim;
	}
	Vec n = Length(push) > 1e-4f ? Unit(push) : Vec{};
	Vec best{from.x, to.y, from.z};
	float bestProgress = 0;
	auto consider = [&](Vec candidate) {
		candidate.y = to.y;
		Vec moved{candidate.x - from.x, 0, candidate.z - from.z};
		float progress = Dot(moved, step) / length;
		// 一歩をふさいだ壁の方へは戻らない (角で行ったり来たりするため)
		if (Dot(moved, n) < -1e-4f)
			return;
		if (progress > bestProgress && CityWalkable(candidate, margin, gates)) {
			best = candidate;
			bestProgress = progress;
		}
	};
	consider({to.x, 0, from.z});
	consider({from.x, 0, to.z});
	for (Vec axis : {Vec{1, 0, 0}, Vec{-1, 0, 0}, Vec{0, 0, 1}, Vec{0, 0, -1}})
		consider(from + axis * length);
	if (Length(n) > 0) {
		Vec tangent{n.z, 0, -n.x};
		consider(from + Unit(Unit(step) + n) * length);
		consider(from + tangent * length);
		consider(from - tangent * length);
		// どれも進めない: 壁からまっすぐ離れる (後ろではなく) ので、次の一歩で進める
		Vec away = from + n * length;
		away.y = to.y;
		if (best.x == from.x && best.z == from.z && Dot(n, step) > -.8f * length && CityWalkable(away, margin, gates))
			return away;
	}
	return best;
}
inline Vec CityConstrain(Vec from, Vec to, float margin, CityGates gates) {
	return CityConstrainWith(from, to, margin, [&](Vec p, float m) { return CityWalkable(p, m, gates); });
}
// 敵の能力 (city_stage.json の enemies)
inline CityEnemyStats CityStats(CityEnemy kind) {
	return CityData().stats[size_t(kind)];
}
// 砲弾と矢のダメージ / 敵の名前
inline float CityShotDamage(bool shell) {
	return shell ? CityData().shellDamage : CityData().arrowDamage;
}
inline const char* CityEnemyName(CityEnemy kind) {
	return CityData().names[size_t(kind)].c_str();
}
// 群れの敵のデータから街の敵の種類を取り出す
inline CityEnemy CityKind(const SwarmEnemy& enemy) {
	return CityEnemy(enemy.kind);
}
// 盾持ちは剣以外のすべてを正面で防ぐ。守護者の装甲はハンマーでしか削れない
bool CityShieldBlocks(const SwarmEnemy& enemy, Vec from, bool sword);
// 段階ごとの題名と目標
inline const CityStep& CityStepInfo(int step) {
	return CityData().steps[size_t(std::clamp(step, 0, CityStepCount - 1))];
}
// 段階ごとの敵の出現 (種類・位置・巡回の地点)
std::vector<CitySpawn> CityStepSpawns(int step);
// 全段階の敵の合計
int CityEnemyTotal();
// 出現の情報から街の敵を作る
SwarmEnemy CitySpawnEnemy(const CitySpawn& spawn, uint32_t id, int step);
// 落とす物と取り込みの条件は、出現の順ではなく敵の役割で決まる
inline float CityEnemyRequired(const SwarmEnemy& enemy) {
	return CityStats(CityKind(enemy)).required;
}
inline float CityEnemyReward(const SwarmEnemy& enemy) {
	return CityStats(CityKind(enemy)).reward;
}
inline LifeCollectible CityEnemyDrop(const SwarmEnemy& enemy) {
	return {enemy.at, CityEnemyRequired(enemy), CityEnemyReward(enemy), true, 0xffffffffu, true};
}
// 放物線の砲弾: from の砲口から flight 秒後に target に落ちる
Vec CityShellVelocity(Vec from, Vec target, float flight, float gravity = 30);
} // namespace Game::Chrono
