// ItemProfileRules.h
// 物のプロフィール (H1。エンジンに依存しない)。186 万通りの組み合わせを自動で「意味のある姿」にするための、物ごとの材料表。
//  - 形のパーツ: 物のモデル (三角形) を細かい箱に分け、つながった部分ごとに、なめらかな基本形 (WeaponShapeSdf.h) 1〜4 個で近似する。
//    物を基本形 1 個にすると個性が消えるので、だるま = 大きな球と小さな球、傘 = ドームと柄、のように部分を残す。
//    小さすぎる部分は近くの大きな部分にまとめ、1 つの部分で形が合わないとき (重なりの割合 fit が低い) は、主軸の向きに 2 つに割る
//  - 形の種類: 丸・長い・平たい・輪・箱 (物全体の主軸の長さと、詰まり具合と、穴で決める)
//  - 形の特徴: 穴がある・持ち手がある (細長い小さな部分)・立っている (一番長い向きが上下)
//  - 意味のタグ: Resources/Data/item_profiles.json に手で書く (分類と、その物でできること)。「配慮」は神仏・お墓に関わる物 (武器の部品にしない)
// 座標: 物の一番長い辺を 2 (半分が 1) にそろえ、左右前後の真ん中を 0、一番下を y=0 にする。向きはモデルのまま (y が上)
#pragma once
#include "WeaponShapeSdf.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
namespace Game::Chrono {
enum class ItemShapeClass : uint8_t { Round, Long, Flat, Ring, Box, Count };
const char* ItemShapeClassName(ItemShapeClass c);
// 形の特徴 (ビット)
enum ItemFeature : uint32_t { ItemHasHole = 1, ItemHasHandle = 2, ItemUpright = 4 };
// 意味のタグに使ってよい言葉 (item_profiles.json の確かめに使う)
const std::vector<std::string>& ItemTagWords();
bool ItemTagKnown(const std::string& tag);

// 箱の大きさ (一番長い辺を何個に分けるか)・パーツの数の上限・まとめる小さな部分の大きさ (全体の体積に対する割合)・割るかどうかの重なりの割合
inline constexpr int ItemProfileCells = 40, ItemPartMax = 4;
// 物の形の距離の場: まわりに足す空きの箱の数・ならす回数 (3x3x3 の平均。1 回で角が 1 箱ぶんほど丸くなる)・外へ太さを伝える回数
inline constexpr int ItemFieldPad = 16, ItemFieldSmooth = 2, ItemFieldSpread = 16;
inline constexpr float ItemFieldSmoothThick = 4;
inline constexpr float ItemPartMinShare = .06f, ItemSplitFit = .68f, ItemSplitGain = .04f;
// 輪の穴の大きさ (影絵の面積に対する割合) と、穴の真ん中が影絵の真ん中からずれてよい割合・持ち手の大きさの上限 (一番大きなパーツに対する体積の割合)・
// 細い骨組みを除いたあとに残す割合の下限 (これより減るなら除かない)
inline constexpr float ItemRingHole = .25f, ItemRingCenter = .25f, ItemHandleShare = .35f, ItemHandleLength = .4f,
                       ItemOpenKeep = .5f;
// 細い部分を細長いパーツとして戻す長さの下限 (半分の長さ。物の一番長い辺が 2)
inline constexpr float ItemRodLength = .45f;

// 飲み込める物 1 つの形の特徴 (形の分類・特徴・部品の SDF)。武器の形を決めるのに使う
struct ItemProfile {
	std::string id;
	ItemShapeClass shape = ItemShapeClass::Round;
	uint32_t features = 0;
	std::vector<SdfPart> parts;
	float fit = 0;
	Vec size{1, 1, 1};
	std::vector<std::string> tags;
	// 物の形そのもの (H1 の作り直し): 距離の場の番号 (SdfFields)・その場を物の座標に置いた部品 (見た目に使う。parts は役の判定に使う)
	int field = -1;
	SdfPart look;
	// モデルの元の大きさ (範囲の対角線。物どうしの大きさの比べに使う)
	float realSize = 1;
	bool Has(ItemFeature f) const {
		return (features & f) != 0;
	}
};

namespace ItemProfileDetail {
// 箱の並び: lo・cell・nx ny nz・つながった部分の番号 (0 は空、1 から)
struct Grid {
	Vec lo{};
	float cell = 1;
	int nx = 0, ny = 0, nz = 0;
	std::vector<uint16_t> label;
	size_t At(int x, int y, int z) const {
		return size_t((z * ny + y) * nx + x);
	}
	Vec Center(int x, int y, int z) const {
		return lo + Vec{float(x) + .5f, float(y) + .5f, float(z) + .5f} * cell;
	}
};
// 三角形を箱に分ける: つながった部分ごとに x の向きの線で偶奇を数えて中を埋め、部分の番号を付ける (先に埋めた部分が勝つ)
Grid Voxelize(const std::vector<Vec>& pts, const std::vector<uint32_t>& idx, int cells, int& parts);
// 入れ物の中を埋める: 横の断面で外とつながらない空き (壁に囲まれた所) のうち、同じ縦の列の下に底がある所 (湯のみ・バケツの中)。
// 下に底の無い穴 (タイヤの穴) は埋めない
void FillContainers(Grid& g);
// 細すぎる骨組みを除く: 1 箱ぶん削って戻す。除いた結果が元の ItemOpenKeep より少なければ除かない (鉛筆・剣のような細い物)
void OpenThin(Grid& g);
// 箱の集まりの、表面までの距離 (箱の数。26 近傍の 2 パスのチャンファー)。seed の箱が 0
// (cube なら、斜めも 1 と数える (立方体の距離))
std::vector<float> Chamfer(int nx, int ny, int nz, const std::vector<uint8_t>& seed, bool cube = false);
// 物の形の距離の場を作る: まわりに空きを足し、外と中の距離から表面までの距離を作ってならす。太さは、中に入る一番大きな球の直径を
// その球の中に配り、外へも近くの物の太さを伝える。座標は物の範囲の真ん中が 0 (center に、物の座標での真ん中を返す)
SdfField BuildField(const Grid& g, Vec& center);
// 面影: 物の元の形 (箱) と、部品の並び (太さの下限 minHalf をかけたあと) を、正面・横・上の影絵で比べた重なりの割合の平均
float Resemblance(const Grid& g, std::vector<SdfPart> parts, float minHalf);
// 点の集まりに、向きを持った基本形を 1 つ合わせる (中心・主軸・広がり)。詰まり具合で箱・カプセル・板・だ円体を選ぶ
SdfPart FitOriented(const std::vector<Vec>& pts, float cell);
// 基本形の並びが、箱の集まりにどれだけ重なるか (共通部分 / 合わせた部分)
float Fit(const Grid& g, const std::vector<SdfPart>& parts);
// 点の集まりを主軸の向きに 2 つに割る (重心より前と後ろ。2 回の平均の寄せ直し)
std::array<std::vector<Vec>, 2> Split(const std::vector<Vec>& pts);
} // namespace ItemProfileDetail

// 手直し (item_profiles.json の overrides): 形の種類 (名前。空なら変えない) と特徴 (書いた物だけにする。hasFeatures が false なら変えない)
void ApplyItemOverride(
    ItemProfile& prof, const std::string& shape, const std::vector<std::string>& features, bool hasFeatures);
// 箱の三角形 (中心 center・半分の大きさ half) を足す。モデルの無い物の代わり (トランプは平たいカード) と、確かめのテストに使う
void ItemBoxMesh(std::vector<Vec>& pts, std::vector<uint32_t>& idx, Vec center, Vec half);
// 物のモデル (頂点と三角形) からプロフィールの形の部分を作る (意味のタグは別に入れる)
// (gridOut に、そろえた大きさの箱の並びを返す。確かめの絵に使う)
ItemProfile BuildItemProfile(
    const std::string& id, const std::vector<Vec>& pts, const std::vector<uint32_t>& idx,
    ItemProfileDetail::Grid* gridOut = nullptr);
} // namespace Game::Chrono
