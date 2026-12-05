// WeaponShapeGrammar.h
// 変形武器の形を、武器の「性質」から組み立てる (F3。エンジンに依存しない)。
//  - 型 (体): 一番強い「飛び方」の性質で 1 つ決める。転がる → 車輪の玉・飛ぶ (追尾・ふわふわ・戻る) → 翼のある滑空体・
//    貫通 → 先のとがった槍・重い → どっしりした箱・どれも無い → 前に筒の付いた大砲
//  - 部品: 残りの性質から強い順に CraftShapeTraitParts 個まで、決まった付け所 (上・前・後ろ・横・下) に、性質ごとの部品を付ける。
//    例: 爆発 → 上に導火線と火花・回転 → 上に十字の羽根・分裂 → 上の左右に分身の玉・吸い寄せ → 前に U 字の角・壁 → 前に盾・
//    速い → 後ろに噴射口・跳ねる → 下にばねの足 (体が持ち上がる)。同じ性質が重なると部品が大きくなる
//  - 物ごとの違い: 本体の物の形 (長さ・平たさ) で体の比率を少し変える。部品の番号は、その性質を持ってきた物 (1〜3)
//  - 太さの下限: どの部品も minHalf (半分の太さ) 以上 (WeaponShapeSdf.h の SdfApplyFloor)
//  - 大きさは「設計の長さ」(体の高さ 1.6 くらい)。最後に体積をそろえる (呼ぶ側)
#pragma once
#include "WeaponShapeSdf.h"
#include "WeaponCraftRules.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>
namespace Game::Chrono {
enum class ShapeArchetype : uint8_t { Wheel, Glider, Lance, Brute, Cannon, Count };
const char* ShapeArchetypeName(ShapeArchetype a);
// 型を決める: 転がる > 飛ぶ (追尾・ふわふわ・戻る) > 貫通 > 重い > 大砲
ShapeArchetype ChooseArchetype(const FuseLevels& lv);
// 部品を付ける性質の順 (同じレベルならこの順で選ぶ)。重いは体の大きさだけ (部品にしない)
inline constexpr FuseTrait ShapeTraitOrder[] = {
    FuseTrait::Homing, FuseTrait::Explode, FuseTrait::Spin,     FuseTrait::Split,
    FuseTrait::Bounce, FuseTrait::Burn,    FuseTrait::Magnet,   FuseTrait::Stun,
    FuseTrait::Float,  FuseTrait::Return,  FuseTrait::Speed,    FuseTrait::Pierce,
    FuseTrait::Chain,  FuseTrait::Weaken,  FuseTrait::Snowball, FuseTrait::Momentum};

// 設計の大きさ: 部品の重なり・重い 1 レベルで体が大きくなる割合・ばねの足の長さ (体が持ち上がる)・付ける部品の数
// (ShapePartScale は性質の部品の大きさの倍率。体に比べて小さすぎると見えないので大きめに)
// (ShapeTopReach は体の上に部品が突き出してよい高さ。体の高さの半分 = 半分の大きさの倍率)
inline constexpr float ShapeOverlap = .22f, ShapeHeavyGrow = .18f, ShapeLegLift = .45f, ShapePartScale = 1.3f,
                       ShapeTopReach = .5f, ShapePairReach = .5f, ShapeBodyAspect = 1.4f, ShapeFrontReach = .6f;
inline constexpr int CraftShapeTraitParts = 3;
// 入力: 性質のレベル・性質ごとにそれを持ってきた物 (1〜3。0 は無し)・本体の物を置きかえた基本形 (一番長い向きの半分が 1)
// (partScale・overlap は調整用: 性質の部品の大きさの倍率と、部品の重なり。ふつうは ShapePartScale・ShapeOverlap)
struct ShapeDesignInput {
	FuseLevels lv{};
	std::array<int, FuseTraitCount> owner{};
	SdfPart body;
	float partScale = ShapePartScale, overlap = ShapeOverlap;
};

namespace ShapeGrammarDetail {
inline Vec Cross(Vec a, Vec b) {
	return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
Vec Norm(Vec v);
// 前 (w) を forward に向ける向き。上の目安は up
std::array<Vec, 3> Facing(Vec forward, Vec up = {0, 1, 0});
// y の軸のまわりに a 回した向き (前が +z から回る)
std::array<Vec, 3> TurnY(float a);
inline const std::array<Vec, 3> kForward{Vec{1, 0, 0}, Vec{0, 1, 0}, Vec{0, 0, 1}}, kUp = Facing({0, 1, 0}, {0, 0, -1});
} // namespace ShapeGrammarDetail

// 形の部品を組み立てる。chosen に選んだ型を返す
std::vector<SdfPart> DesignWeaponShape(const ShapeDesignInput& in, float minHalf, ShapeArchetype* chosen = nullptr);
// ---- ガラクタ合体のスライムの型 (WeaponShapeBuild.cpp の BuildWeaponShape。前の作り方は --craft-shape-motif) ----
// 型紙に当てはまらない組み合わせは、このゲームのオリジナルの「スライムの型」になる。型は性質で 1 つ決める:
//  スタンダード (性質なし)・トゲ (貫通)・ウィング (ふわふわ・追尾)・アーマー (重い)・スライダー (速い・勢い)・タワー (跳ねる)・
//  クラッシュ (爆発)・スピア (貫通 + 速い)・リング (戻る・転がる・雪だるま)・キューブ (連鎖)・クラゲ (吸い寄せ・しびれ)・
//  ハンマー (回転)・モンスター (熱・弱らせ)・分裂 (分裂)。ネコ・ドラゴンはスペシャル用。
//  飛行機・消防車は組み立てキット (CraftKits) の部品で作る型
// どの型も部品の番号は 1 (本体)。材料の物は体の中に浮かぶ
enum class SlimeForm : uint8_t {
	Standard,
	Spike,
	Wing,
	Armor,
	Slider,
	Tower,
	Crash,
	Spear,
	Ring,
	Cube,
	Cat,
	Dragon,
	Jelly,
	Hammer,
	Monster,
	Split,
	Plane,
	FireTruck,
	Rocket,
	Robot,
	Snowman,
	Pirate,
	Train,
	Wizard,
	Count
};
// スペシャルな形の組み立てキット: 名前・型・3 つの部品 (物の id)。材料にキットの部品が 1 つでもあれば、その型になる。
// 形には、そろえた部品だけが付く (部品の並びの bit: 1・2・4)。部品が 2 つで main、3 つ (完全版) でさらに extra の性質が 1 つ上がる
//  飛行機: 翼 (1)・プロペラ (2)・胴体 (4)。消防車: タイヤ (1)・車体 (2)・ホース (4)
struct CraftKit {
	const char* name;
	SlimeForm form;
	std::array<const char*, 3> parts;
	FuseTrait main, extra;
};
inline constexpr CraftKit CraftKits[] = {
    {"飛行機", SlimeForm::Plane, {"plane_wing", "plane_propeller", "plane_body"}, FuseTrait::Speed, FuseTrait::Homing},
    {"消防車", SlimeForm::FireTruck, {"fire_tire", "fire_body", "fire_hose"}, FuseTrait::Momentum, FuseTrait::Heavy},
    {"ドラゴン", SlimeForm::Dragon, {"dino_horn", "dino_wing", "dino_tail"}, FuseTrait::Burn, FuseTrait::Explode},
    {"ネコ", SlimeForm::Cat, {"cat_ears", "cat_bell", "cat_tail"}, FuseTrait::Bounce, FuseTrait::Speed},
    {"ロケット",
     SlimeForm::Rocket,
     {"rocket_nose", "rocket_tank", "rocket_nozzle"},
     FuseTrait::Explode,
     FuseTrait::Speed},
    {"ロボット", SlimeForm::Robot, {"robot_head", "robot_arm", "robot_leg"}, FuseTrait::Heavy, FuseTrait::Momentum},
    {"雪だるま",
     SlimeForm::Snowman,
     {"snow_bucket", "snow_carrot", "snow_scarf"},
     FuseTrait::Snowball,
     FuseTrait::Roll},
    {"海賊船",
     SlimeForm::Pirate,
     {"pirate_sail", "pirate_anchor", "pirate_cannon"},
     FuseTrait::Explode,
     FuseTrait::Heavy},
    {"新幹線", SlimeForm::Train, {"train_head", "train_coupler", "train_rail"}, FuseTrait::Chain, FuseTrait::Speed},
    {"魔法使い", SlimeForm::Wizard, {"wizard_hat", "wizard_wand", "wizard_cape"}, FuseTrait::Homing, FuseTrait::Stun}};
// 材料の物から組み立てキットを選ぶ (部品の多いキット。同じなら先に入れた物のキット)。無ければ -1。mask にそろえた部品の bit
int CraftKitOf(const std::string* ids, int filled, int& mask);
inline int CraftKitCount(int mask) {
	return (mask & 1) + (mask >> 1 & 1) + (mask >> 2 & 1);
}
const char* SlimeFormName(SlimeForm f);
// 型を決める: 一番レベルの高い性質の型 (WeaponShapeGrammar.cpp の表)。どれも無ければスタンダード。
// ネコ・ドラゴンは性質では選ばない (レシピのスペシャル用)
SlimeForm ChooseSlimeForm(const FuseLevels& lv);
// 材料の物を置く所 (スライムの型の部品の上。吸収した物が形の一部になって、いっしょに動く):
//  場所・外への向き (物の一番薄い向きを向ける)・並べる向き (長い物を伸ばす向き)・置く大きさ (一番長い辺の半分。設計の長さ)・
//  いっしょに動く部品 (parts の番号。-1 は動かない)・組み立てキットの部品の番号 (-1 はどの物でも。キットの部品は、その部品の物だけ)・
//  左右の 2 つに置くか (右の所。左は鏡)・進むと横の軸のまわりに転がるか (タイヤ)
//  キットの部品は向きを決めて置く (fixed: axes が物のモデルの x y z の向き。モデルの点 at (モデルそのものの座標) を pos に置く)。
//  どの物でもの所は、順に 1 つ目・2 つ目・3 つ目の物を置く (置く所の無い物は、今までどおり体の中に浮かぶ)
struct SlimeSocket {
	Vec pos{}, normal{0, 1, 0}, along{0, 0, 1};
	float size = .45f;
	int piece = -1, kitPart = -1;
	bool mirror = false, roll = false, fixed = false;
	std::array<Vec, 3> axes{Vec{1, 0, 0}, Vec{0, 1, 0}, Vec{0, 0, 1}};
	Vec at{};
};
// eye に目の所 (体の中の、目の高さの点。設計の座標) を返す。kit は組み立てキットの型の、そろえた部品の bit。
// sockets に材料の物を置く所を返す
std::vector<SdfPart> DesignSlimeForm(
    SlimeForm form, float minHalf, Vec* eye = nullptr, int kit = 7, std::vector<SlimeSocket>* sockets = nullptr);
} // namespace Game::Chrono
