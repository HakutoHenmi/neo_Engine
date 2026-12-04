// MotifShape.h
// 姿の型紙に当てはめた 3 つの物から、武器の形の部品を作る (H3。エンジンに依存しない)。
//  - 枠に入った物は、物の形そのもの (ItemProfile の距離の場) を、枠の置き方 (MotifPlace) の向きと大きさで置く。
//    主な枠の物の一番長い向きの半分を 1 とし、ほかの枠は scale 倍。向きは、物の一番長い向き・一番短い向きを long・thin の向きへ回す
//    (keep の枠は物の向きのまま: 立った物 (だるま・招き猫) を胴や頭にするとき)
//  - 空いた枠は、fill の形 (だ円・カプセル・箱) をスライムだけで作る。fill の無い枠は作らない (主な枠はいつも作る)
//  - 置く所: 土台の枠 (on。無ければ主な枠) の真ん中から、土台の半分の大きさ x at、自分の半分の大きさ x off だけずらす。左右の枠は右に置いて鏡で 2 つ
//  - 太さの下限は SdfApplyFloor (物の形は薄い向きの引き伸ばしと細い所の太らせ)
//  - 形の決まり (WeaponShapeGrammar.h と同じ考え。形として良くない並びを作らない):
//    1. 真ん中の線上の部品は、体の前後の端から出る長さを、体の半分の大きさの ShapeFrontReach 倍と、その部品の太さまでにする (細い棒を前後に長く出さない)
//    2. 上への突き出しは、体の上から体の高さの半分まで (左右の部品で土台のある物は、土台の上から土台の高さの半分まで)
//    3. 左右の組の部品は、体の前後の真ん中寄り (前後 ShapePairReach x 体の長さの半分まで) に置く
//  - 最後に一番低い所を床 (y = 0) にそろえる
#pragma once
#include "MotifRules.h"
#include "WeaponShapeGrammar.h"
#include <algorithm>
#include <array>
#include <vector>
namespace Game::Chrono {
namespace MotifShapeDetail {
inline Vec AxisVec(int a) {
	return a == 0 ? Vec{1, 0, 0} : a == 1 ? Vec{0, 1, 0} : Vec{0, 0, 1};
}
inline float Comp(Vec v, int a) {
	return a == 0 ? v.x : a == 1 ? v.y : v.z;
}
inline Vec Mul(Vec a, Vec b) {
	return {a.x * b.x, a.y * b.y, a.z * b.z};
}
// 物の場の向き (場の x y z) を、世界のどの向きにするか。axes[m] が場の向き m の世界の向き
// (立つ物 (盆栽・だるま・消火栓) は、上下を保って、前後左右だけ回す。枠が一番長い向きを上下にしたいときだけ倒す)
std::array<Vec, 3> Orient(const MotifPlace& pl, Vec h, bool upright);
// スライムだけで作る形 (half は世界の向きの半分の大きさ)。カプセルは一番長い向きを軸にする
SdfPart Fill(SdfKind kind, Vec half);
} // namespace MotifShapeDetail

// 型紙に当てはめた物から部品を作る。items は 3 つの物のプロフィール (無い物は nullptr)。
// 部品の part は、その部品になった物の番号 (1〜3)。スライムだけの部品は 0。parts[0] は主な枠
std::vector<SdfPart> BuildMotifParts(
    const Motif& motif, const MotifChoice& choice, const std::array<const ItemProfile*, 3>& items, float minHalf);
// ---- (J1) 型紙の土台と、物を並べる所 ----
// 土台: 型紙ごとに決まったスライムの形。1 つ目の物は、土台の比率 (幅・高さ・長さ) だけを ±MotifBaseFlex まで変える (外形がぶれないように)
inline constexpr float MotifBaseFlex = .15f;
// 1 つ目の物の比率から、土台の向きごとの倍率 (3 つをかけると 1)。物の前後左右の長い方を長さ (z)、短い方を幅 (x) とみる
Vec MotifBaseScale(const ItemProfile* body);
// 土台の部品を作る (scale は MotifBaseScale。部品の part は 0 = スライム)。太さの下限は呼ぶ側で SdfApplyFloor
std::vector<SdfPart> BuildMotifBase(const Motif& motif, Vec scale);
// 並べる所の 1 つの点: 場所・外への向き (面の法線)・並びの向き
struct MotifSocketPoint {
	Vec pos{}, normal{0, 1, 0}, tangent{1, 0, 0};
};
// 並べる所に count 個の点を作る (右側。mirror の所は呼ぶ側で x を反転して左にも置く)。
// 点は土台の面に寄せる (データの点が少しずれていても面の上に乗る)
std::vector<MotifSocketPoint>
    MotifSocketPoints(const MotifSocket& socket, int count, Vec scale, const std::vector<SdfPart>& base, float blend);
// ---- (J2) 並べる所に物を並べて埋め込む ----
//  スライムの面は粗い (体積 CraftShapeVolume に太さの下限 CraftMinThick なので、体の幅に読める出っぱりは 2 つくらい)。
//  そこで、スライムは土台の決まった形だけを作り、並べる物は本物のモデル (細かさが流体に縛られない) を、土台の面に半分沈めて置く。
//  ここでは置き方 (場所・向き・大きさ) だけを決める (描くのはゲームの側。J3)
//  - 役は並べた順で決まる: 1 つ目 = 土台の比率・2 つ目 = 繰り返し (並べる所に何個も)・3 つ目 = 紋章 (1 つ)。配慮の物は置かない (nullptr)
//  - 個数と大きさ: 1 つ目の物に比べて小さい物ほど多く (4・5・7 個)。並べる所の長さを個数で割り、間隔は大きさの MotifPitch 倍。
//    大きさ (並びの向きの半分の大きさ) は MotifModelMin〜Max
//  - 向き: 長い物は、輪では外へ放射 (車輪のスポーク)・列では列を横切る向き。そのほかの物は一番薄い向きを外 (面の向き) へ、一番長い向きを並びの向きへ。
//    立つ物を横向きの面 (紋章) に置くときは、上下を保つ。どれも面に沿って寝かせるので、面から出るのは物の厚みの半分まで
//  - 埋め込み: 物の真ん中を、太さの下限を入れた土台の面から、外への向きの半分の厚みの MotifModelOut 倍だけ外に置く (6〜7 割が沈む)
inline constexpr float MotifPitch = 1.15f, MotifModelMin = .15f, MotifModelMax = .34f, MotifEmblemSize = .3f,
                       MotifModelOut = .4f;
inline constexpr int MotifRepeatMin = 3, MotifRepeatMax = 8;
// (J3) 並べたモデルを出す時: 形になってからの秒 (液体が形に寄るのを待つ) と、出てくるまでの秒
inline constexpr float MotifModelDelay = .35f, MotifModelFade = .3f;
// (J3) 液体の見える面は、表面張力で形の面より少し内側になる (特に左右の端)。並べる所の面を、太さの下限の半分の MotifSurfaceInset 倍だけ内側とみる
inline constexpr float MotifSurfaceInset = .5f;
// 置く物 1 つ: 3 つの中の番号・場所・向き (axes[m] が物の場の向き m の世界の向き)・場の座標から世界への倍率・
// 左右に映した物か (向きが鏡になる)・繰り返しか紋章か
struct MotifModel {
	int item = 0;
	Vec pos{};
	std::array<Vec, 3> axes{Vec{1, 0, 0}, Vec{0, 1, 0}, Vec{0, 0, 1}};
	float scale = 1;
	bool mirrored = false, emblem = false;
	// 進むと回る物か: 横 (x) 向きの軸のまわりに、pivot を通って回る (その場で回る物は pivot = pos)。radius は回る半径 (進んだ長さ ÷ 半径 = 回る角度)
	bool spin = false;
	Vec pivot{};
	float radius = 0;
};
namespace MotifShapeDetail {
inline float VecDot(Vec a, Vec b) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}
// 物の場の向き m を、世界のどの向きにするか (n は外、spread は長い物を伸ばす向き、along は並びの向き)
std::array<Vec, 3> ItemAxes(Vec h, bool longItem, bool upright, Vec n, Vec spread, Vec along);
} // namespace MotifShapeDetail
// 並べる所の長さ (輪は弧の長さ、列は端から端)
float MotifSocketLength(const MotifSocket& s, Vec scale);
// 土台の部品を作り (part 1・太さの下限を入れる)、並べる物の置き方を models に返す。items は 3 つの物 (置かない物は nullptr。
// items[0] は土台の比率だけ)。左右の所の物は、右と左 (鏡) の 2 つを返す。最後に一番低い所を床 (y = 0) にそろえる (物も一緒に)
std::vector<SdfPart> BuildSocketParts(
    const Motif& motif, const std::array<const ItemProfile*, 3>& items, float minHalf,
    std::vector<MotifModel>* models = nullptr);
} // namespace Game::Chrono
