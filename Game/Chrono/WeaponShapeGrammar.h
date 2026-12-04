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
#include <vector>
namespace Game::Chrono {
enum class ShapeArchetype : uint8_t { Wheel, Glider, Lance, Brute, Cannon, Count };
const char* ShapeArchetypeName(ShapeArchetype a);
// 型を決める: 転がる > 飛ぶ (追尾・ふわふわ・戻る) > 貫通 > 重い > 大砲
ShapeArchetype ChooseArchetype(const FuseLevels& lv);
// 部品を付ける性質の順 (同じレベルならこの順で選ぶ)。重いは体の大きさだけ (部品にしない)
inline constexpr FuseTrait ShapeTraitOrder[] = {
    FuseTrait::Homing, FuseTrait::Explode, FuseTrait::Spin,  FuseTrait::Split, FuseTrait::Bounce, FuseTrait::Burn,
    FuseTrait::Magnet, FuseTrait::Wall,    FuseTrait::Stun,  FuseTrait::Float, FuseTrait::Return, FuseTrait::Speed,
    FuseTrait::Pierce, FuseTrait::Chain,   FuseTrait::Paint, FuseTrait::Weaken};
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
} // namespace Game::Chrono
