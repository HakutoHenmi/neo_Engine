// WeaponShapeSdf.h
// 変形武器の形を、なめらかな基本形 (球・だ円体・カプセル・角の丸い箱) で作る (F2。エンジンに依存しない)。
//  - 形は「距離の関数」(SDF: 外なら正、中なら負の、表面までの距離) で表し、部品どうしはなめらかにつなぐ (smooth union)。
//    つなぎ目が丸くふくらむので、液体のスライムらしく、表面でならされても形が崩れにくい
//  - 物の形 (モデルを箱に分けたもの) は、主軸 (分散の向き) で 1 つの基本形に置きかえる:
//    長い物はカプセル、平たい物は角の丸い板、それ以外はだ円体。一番長い向きを前 (+z)、一番短い向きを上下 (y) にそろえる
//  - 太さの下限: どの部品も、最後の大きさで太さ minThick 以上にする (細い所は液体の表面で消えるため。F1 で測った値)
#pragma once
#include "ChronoRules.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
namespace Game::Chrono {
// (Cone は w の向きの円すい台: 根もと (-half.z) の半径 half.x、先 (+half.z) の半径 half.y。先は丸める)
// (Item は物の形そのもの: 物のモデルから作った距離の場 (SdfFields の field 番目) を scale 倍して置く。H1 の作り直し)
enum class SdfKind : uint8_t { Ellipsoid, Capsule, RoundBox, Cone, Item };
// 物の形の距離の場: 箱の並び (lo・cell・nx ny nz)・表面までの距離 (外が正、中が負)・その所の太さ (中に入る一番大きな球の直径。外は近くの物の太さ)。
// 場の座標は、物の範囲の真ん中が 0 (half は範囲の半分の大きさ)
struct SdfField {
	Vec lo{}, half{};
	float cell = 1;
	int nx = 0, ny = 0, nz = 0;
	std::vector<float> dist, thick;
	float maxThick = 1;
	size_t At(int x, int y, int z) const {
		return size_t((z * ny + y) * nx + x);
	}
	// なめらかに (8 つの箱から) 引く。範囲の外は、範囲のふちの値に、ふちまでの距離を足す
	void Sample(Vec p, float& d, float& t) const;
};
// 物の形の、細い所を太らせる量 (太さの下限に対する割合。1 なら下限まで)
inline constexpr float SdfItemThicken = .5f;
std::vector<SdfField>& SdfFields();
// 部品の動き (F5): 無し・はばたく (翼。支点の前後の軸のまわりに上下)・回る (羽根。支点の上下の軸のまわり)・
// 縮む (ばねの足。支点 (床) へ向けて縮む)・ゆらぐ (炎。支点のまわりに大きさが揺れる)・弾む (分身の玉。上下に揺れる)・
// 振り下ろす (ハンマー。撃つたびに、支点の左右の軸のまわりに前へ振り下ろす。左右に鏡で置かない部品だけ)・
// 斜めにはばたく (ドラゴンの羽。はばたくと同じ角度で、軸を前後から SdfStrokeTilt だけ上へ傾ける。
// 羽の先は上と後ろ・下と前を斜めに行き来する)・
// かむ (怪物の上あご。支点 (後ろ。鏡に映さない) の左右の軸のまわりに、前を上へ開いては閉じる。
// いつも少し開いていて (SdfChompRest ラジアン)、さらに SdfChompWide まで開く)・
// プロペラ (飛行機の前の羽根。支点の前後の軸のまわりに回る)
enum class SdfMotion : uint8_t { None, Flap, Rotor, Leg, Flicker, Bob, Swing, Stroke, Chomp, Prop, Walk, Punch };
inline constexpr float SdfStrokeTilt = .8f, SdfChompRest = .1f, SdfChompWide = .28f;

// 基本形: 種類・中心・向き (右 u・上 v・前 w の単位ベクトル)・半分の大きさ (u v w の向き。カプセルは w が長さの半分 (端の球を含む)、半径は u)・
// 角の丸み (箱)・部品の番号 (1 本体・2 前・3 左右)・左右に鏡で 1 つずつ置くか
// (front は体の前の端に付く太く短い先 (ドリル・砲口)、flat は低く平たい部品 (水たまり)。どちらも真ん中の線上で体の外へ出てよい部品)
struct SdfPart {
	SdfKind kind = SdfKind::Ellipsoid;
	Vec center{};
	std::array<Vec, 3> axes{Vec{1, 0, 0}, Vec{0, 1, 0}, Vec{0, 0, 1}};
	Vec half{1, 1, 1};
	float round = .1f;
	int part = 1;
	bool mirror = false, front = false, flat = false;
	SdfMotion motion = SdfMotion::None;
	Vec pivot{};
	// (物の形 (Item) だけ: 場の番号・場の座標から置く大きさへの倍率・太らせる下限 (半分の太さ。場の座標))
	int field = -1;
	float scale = 1, thicken = 0;
	Vec stretch{1, 1, 1};
	float Thickness() const {
		return 2 * std::min({half.x, half.y, half.z});
	}
};
inline float SdfLength(Vec v) {
	return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
}
// 部品 1 つの距離 (mirror は呼ぶ側で p.x を反転して 2 回呼ぶ)
float SdfPartDistance(const SdfPart& s, Vec p);
// 部品の、ワールドの向きごとの半分の大きさ (向きを回した部品は少し大きめに見積もる)
Vec SdfExtent(const SdfPart& s);
// 太さの下限 (半分の大きさ minHalf): 円すいは根もとの半径と長さだけ (先は細くてよい。丸めて残る)
void SdfApplyFloor(SdfPart& s, float minHalf);
// なめらかなつなぎ (多項式の smooth min)。k が大きいほど、つなぎ目が太く丸くなる
float SdfSmoothMin(float a, float b, float k);
// 全部の部品をつないだ距離と、一番近い部品の番号
// (index に一番近い部品の並びの番号)
float SdfShapeDistance(
    const std::vector<SdfPart>& parts, Vec p, float blend, int* owner = nullptr, int* index = nullptr);

// ---- 物の形を基本形 1 つに置きかえる ----
// 対称な 3x3 の行列の固有ベクトル (ヤコビ法)。values は大きい順、vectors[i] がその向き
void SdfEigen(std::array<std::array<float, 3>, 3> a, std::array<float, 3>& values, std::array<Vec, 3>& vectors);
// 長さの割合の境目: 一番長い向きが 2 番目の何倍より長ければカプセル、一番短い向きが一番長い向きの何倍より短ければ板
inline constexpr float SdfLongRatio = 2.2f, SdfFlatRatio = .42f;
// 物の箱 (埋まった箱の真ん中の点) から基本形を 1 つ作る。大きさは一番長い向きの半分が 1 になるようにそろえる (置くときに倍率をかける)。
// 中心は原点、向きは前 (w) が一番長い向き・上 (v) が一番短い向き
SdfPart SdfFitPoints(const std::vector<Vec>& points);
} // namespace Game::Chrono
