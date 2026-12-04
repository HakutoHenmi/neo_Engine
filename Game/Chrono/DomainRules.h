// DomainRules.h
// 描いた輪 (領域) の規則。線の記録・閉じた輪の検出・形の認識 (三角・四角・8 の字)・弾の数・届く範囲・内側の判定・誘導弾の速度。
#pragma once
#include "ChronoRules.h"
#include <vector>
#include <array>
#include <map>
#include <set>

namespace Game::Chrono {
// 水平の距離 / XZ 平面の外積
float DomainDistance(Vec a, Vec b);
inline float DomainCross(Vec a, Vec b) {
	return a.x * b.z - a.z * b.x;
}
// 輪の形と、その技の名前
enum class DomainShape { Loop, Triangle, Square, Infinity };
// 技の名前のデータテーブル (DomainShape の順)
const char* DomainSkillName(DomainShape shape);
// 点と線分の水平の距離
float DomainPointEdgeDistance(Vec p, Vec a, Vec b);
// 線を単純化する (Douglas-Peucker 法)
void DomainSimplify(const std::vector<Vec>& points, size_t first, size_t last, float tolerance, std::vector<Vec>& out);
// 閉じた輪 (点・囲んだ領域・角・形・長さ・面積)
struct DomainLoop {
	// 点の列
	std::vector<Vec> points;
	// 今の一続きの線で囲まれた面。共有する辺は 1 回だけ数える
	std::vector<std::vector<Vec>> regions;
	// 四角・三角の角
	std::array<Vec, 4> corners{};
	// 形と、長さ・面積
	DomainShape shape = DomainShape::Loop;
	float length = 0, area = 0;
	// 囲んだ領域の数 / 発動できる大きさか
	int Enclosures() const {
		return regions.empty() ? 1 : int(regions.size());
	}
	bool Ready() const {
		return points.size() >= 4 && length >= 12 && area >= 8;
	}
	// 長さと面積を求める
	void Measure();
	// 中心
	Vec Center() const;
	// 形を認識する: 単純化して 3 つか 4 つの角になり、同じ向きに曲がり、辺の長さがそろっていれば三角か四角
	void Recognize();
};
// 弾の数は囲んだ面積に従う: 最小の輪 (8 m2) は 6 発、群れを
// 囲む大きな輪 (約 540 m2, 直径 26 m の円) は最大の 180 発
inline int DomainAreaAmmo(float area) {
	return std::clamp(int(std::round(area / 3.f)), 6, 180);
}
// 囲んだ数による弾の威力 / 輪の弾の数 (形で倍率をかける)
inline float DomainBulletPower(int enclosures) {
	return 1 + .45f * std::sqrt(float(std::clamp(enclosures - 1, 0, 13)));
}
// 8 の字は 1.3 倍、四角は 1.15 倍
int DomainAmmo(const DomainLoop& loop);
// 弾は撃った輪の近くの敵だけを追う: 届く範囲は輪の大きさで広がるので、
// どこで (何の周りに) 描くかが大切になる
struct DomainReachArea {
	Vec center{};
	float radius = 0;
};
DomainReachArea DomainReach(const DomainLoop& loop);
// 点が輪の内側にあるか (偶奇の判定)
bool DomainContains(const DomainLoop& loop, Vec p);
// 平面のグラフを作り、交差と重なる線を分けてから、囲まれた面をたどる。
// 同じ辺の繰り返しや、既にある領域を囲んでも報酬は重複しない
std::vector<DomainLoop> DomainStrokeRegions(const std::vector<Vec>& stroke);
// 描いている線: 点を記録し、自分の線と交わったら閉じた輪を候補にする
struct DomainPath {
	// 記録できる点の上限・閉じたとみなす距離
	static constexpr size_t MaxPoints = 1536;
	size_t pointLimit = MaxPoints;
	static constexpr float ClosureRadius = 1.45f; // 見える液体の幅の半分の 2 つ分 (.72m)
	// 点・候補の輪・最後の輪・最後に閉じた長さ・全体の長さ
	std::vector<Vec> points;
	DomainLoop candidate;
	DomainLoop lastLoop;
	float lastClosure = -100;
	float length = 0;
	// 消す / 空中で線を切る / 長さを数え直す
	void Clear();
	void BreakTrail();
	void Recount();
	void Damage();
	// 点を追加する (1 m ごとに区切り、交差や近い端点で閉じたかを調べる)
	void Append(Vec at);
};
// まっすぐ上へ撃ち、外へ広がってから、動くボスへ向かう
Vec DomainMissileVelocity(Vec position, Vec velocity, Vec target, float age, float seed, float dt);
} // namespace Game::Chrono
