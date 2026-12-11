// MotifRules.h
// 姿の型紙と当てはめ (H2。エンジンに依存しない)。3 つの物の組み合わせを、何かの姿 (大砲・戦車・カメ…) に見立てる。
//  - 型紙 (Motif): 姿の名前・種類 (兵器・乗り物・生き物・キャラ)・合う性質・合う意味のタグ・物をはめる「役の枠」(MotifSlot)
//  - 役の枠: ほしい形の種類 (丸・長い・平たい・輪・箱ごとの合い方)・ほしい特徴 (持ち手・立つ・穴)・ほしい大きさ (3 つの中で大きい物か)・
//    主な枠か (1 つ目の物 = 本体を入れたい所)・空いたときの減点 (スライムだけで作る)・左右に 2 つ置くか
//  - 当てはめ: 型紙ごとに、3 つの物を枠に入れる並べ方を全部試し、点数 (形の合い方 + 性質の合い方 + 意味の合い方 + 本体の物を主な枠に入れたか
//    - 使われなかった物 - 空いた枠) の一番高いものを選ぶ。同じ点なら、物の id から作った決まった乱数で選ぶ (いつも同じ姿になる)
//  - 「配慮」の物 (神仏・お墓) は枠に入れない (体の中に浮かべるだけ。使われなくても減点しない)
//  - どの型紙も点数が MotifFallbackScore に届かなければ、型紙を使わない (今の「型 + 部品」の作り方に戻る)
// 型紙は Resources/Data/motifs.json に書く (読むのはゲームの側。ここは読んだ型紙を受け取って当てはめるだけ)
#pragma once
#include "ItemProfileRules.h"
#include "WeaponCraftRules.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
namespace Game::Chrono {
// 役の枠のほしい大きさ (3 つの物の中での大きさの順)
enum class MotifSize : uint8_t { Small, Medium, Big };
// 枠の形の置き方 (H3。使うのは MotifShape.h): 付ける所 at (土台の枠の半分の大きさに対する割合。土台は on の枠、-1 なら主な枠)・
// ずらす量 off (自分の半分の大きさに対する割合)・大きさ scale (主な枠の物の一番長い向きの半分に対する割合)・
// 物の一番長い向き long と一番短い向き thin をどちらへ向けるか (0 x・1 y・2 z・-1 決めない)・keep は物の向きのまま・動き・
// 空いたときにスライムだけで作る形 (fill。half は主な枠の大きさに対する半分の大きさ)
struct MotifPlace {
	Vec at{}, off{};
	float scale = 1;
	int longAxis = -1, thinAxis = -1, on = -1;
	bool keep = false, hasFill = false;
	SdfMotion motion = SdfMotion::None;
	SdfKind fillKind = SdfKind::Ellipsoid;
	Vec fillHalf{.5f, .5f, .5f};
};
// 武器の型の中で物をはめる場所 1 つ (場所・合う形・大きさ)
struct MotifSlot {
	MotifPlace place;
	std::string name;
	std::array<float, size_t(ItemShapeClass::Count)> shapeFit{};
	float handle = 0, upright = 0, hole = 0, emptyPenalty = 0;
	MotifSize size = MotifSize::Medium;
	bool mirror = false, main = false;
};
// (J1) 土台の部品: スライムだけで作る決まった形。中心・世界の向きの半分の大きさ (円すいは 根もとの半径・先の半径・長さの半分)・
// 軸 (カプセルと円すい。0 x・1 y・2 z)・角の丸み (箱)・左右に 2 つ置くか
struct MotifBasePart {
	SdfKind kind = SdfKind::Ellipsoid;
	Vec center{}, half{.5f, .5f, .5f};
	int axis = 2;
	float round = .2f;
	bool mirror = false;
};
// (J1) 物を並べる所: 繰り返し (2 つ目の物を並べる) か紋章 (3 つ目の物を 1 つ)。並べ方は 輪 (中心・軸・2 つの半径・角度の範囲)・
// 列 (from から to)・点。normal が 0 なら土台の面の向きを使う。左右に 2 つ置くか
enum class MotifPattern : uint8_t { Ring, Line, Point };
// 武器の型に物を並べて付ける所 (並べ方・位置・向き・回るか)
struct MotifSocket {
	std::string name;
	// spin: 進むと回る (車輪・履帯)。横 (x) 向きの軸の輪は輪ごと回り、それ以外は物が 1 つずつその場で回る
	bool emblem = false, mirror = false, spin = false;
	MotifPattern pattern = MotifPattern::Point;
	Vec at{}, axis{0, 1, 0}, from{}, to{}, normal{};
	float radius1 = .3f, radius2 = .3f, angle0 = 0, angle1 = 360;
};
// 武器の型 1 つ (名前・はめる場所・土台・付ける所・合う能力)
struct Motif {
	std::string id, name, family, nameFormat;
	std::vector<MotifSlot> slots;
	std::vector<MotifBasePart> base;
	std::vector<MotifSocket> sockets;
	std::array<float, FuseTraitCount> traitFit{};
	std::map<std::string, float> tagFit;
};
// 当てはめに使う物: プロフィール・性質 (2 つまで)・配慮の物か・型紙ごとの意味の合い方 (PrepareMotifItem で作る)
struct MotifItem {
	const ItemProfile* profile = nullptr;
	std::array<FuseTrait, 2> traits{FuseTrait::Count, FuseTrait::Count};
	bool sensitive = false;
	std::vector<float> tagScore;
};
// 当てはめの結果: 型紙の番号 (-1 は型紙なし)・物ごとに入れた枠 (-1 は入れない)・点数とその内わけ
struct MotifChoice {
	int motif = -1;
	std::array<int, 3> slotOf{-1, -1, -1};
	float score = -1e9f, shape = 0, trait = 0, tag = 0;
};
// 点数の重み: 性質・意味・大きさの合い方・本体を主な枠に入れたとき・使われなかった物 1 つ・型紙を使う下限
inline constexpr float MotifTraitWeight = .6f, MotifTagWeight = .5f, MotifSizeWeight = .3f, MotifOrderBonus = .5f,
                       MotifUnusedPenalty = .8f, MotifFallbackScore = 1.2f;

MotifItem
    PrepareMotifItem(const std::vector<Motif>& motifs, const ItemProfile& profile, std::array<FuseTrait, 2> traits);
// 物 1 つを枠に入れたときの合い方 (sizeRank は 3 つの中での大きさの順: 0 小さい・2 大きい)
float MotifSlotFit(const MotifSlot& slot, const ItemProfile& p, int sizeRank);
// 決まった乱数 (同じ点のときに選ぶ)
uint32_t MotifHash(uint32_t a, uint32_t b);
MotifChoice ChooseMotif(const std::vector<Motif>& motifs, const std::array<const MotifItem*, 3>& items, uint32_t seed);
} // namespace Game::Chrono
