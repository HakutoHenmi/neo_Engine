// WeaponShapeMetrics.h
// 変形武器の形の見やすさを測る (F1。エンジンに依存しない)。形は細かい箱 (ボクセル) の並びで受け取る。
//  - 細すぎ: 太さが minThick より細い所の体積の割合 (液体の表面でならされて消える部分)。
//    半径 minThick/2 の球で削ってから戻す (モルフォロジーのオープニング) と消える部分を数える
//  - 塊の数: 半径 massRadius の球で削って戻したあとに残る、つながった塊の数 (遠くから見て読める大きなかたまり)。小さすぎる塊は数えない
//  - 離れた部品: 元の形の中で、つながっていない塊の数 (1 が正しい。2 以上は宙に浮いた部品)
//  - 部品の割合: 箱ごとにどの部品 (本体・材料・材料) が作ったかを持っていれば、部品ごとの体積の割合。小さすぎる部品は見えない
//  - 影絵: 横・正面・上から見た影絵の、囲む四角に対する面積の割合と、輪郭の込み具合 (周の長さの 2 乗 / (4π 面積)。円で 1) と、
//    凸包 (影絵を輪ゴムで囲んだ形) に対する面積の割合 (へこみの少なさ。1 に近いほど、どこから見ても 1 つの塊)。
//    「塊が 1 つだけ」は、塊が 1 つで、しかもどの向きの影絵にもへこみが少ないとき (太くつながった部品でも、影絵のへこみで読めれば良い)
//  - 判定: 上の数を基準と比べて、問題ごとに印を付ける (WeaponShapeIssue)。点数は 100 点から問題ごとに引く
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
namespace Game::Chrono {
// 基準 (形の座標の長さ。体の形は高さ 6 くらい)
struct WeaponShapeLimits {
	float minThick = .8f;         // これより細い所は消える (呼ぶ側が流体の升と粒の間隔から決める)
	float massRadius = .9f;       // 塊を数えるときに削る半径
	float massShare = .04f;       // 全体のこれより小さい塊は数えない
	float thinMax = .15f;         // 細すぎの割合の上限
	int massMin = 2, massMax = 5; // 読める塊の数の範囲
	float partMin = .1f;          // 部品の体積の割合の下限 (材料の部品がこれより小さいと見えない)
	float baseMax = .85f;         // 本体の割合の上限 (これより大きいと、ほかの材料がほとんど見えない)
	float pillarWidth = .45f;     // 柱: 端の部分の幅が、一番広い所の幅のこの割合より狭く
	float pillarHeight = .25f;    //      その細い部分が、その向きの長さのこの割合より長く、
	float pillarAspect = 1.6f;    //      しかも細い部分の長さが、その幅のこの倍より長いと「柱」
	float solidMax = .88f;        // 影絵の凸包に対する割合の上限 (どの向きもこれより大きいと、ただの塊)
};
// (Pillar は、影絵の上に細い柱が長く突き出している形。形として良くないので、必ず直す (大きく減点))
enum class WeaponShapeIssue : uint8_t { Thin, Blob, Busy, Floating, TinyPart, BaseOnly, Pillar, Count };
const char* WeaponShapeIssueName(WeaponShapeIssue i);
// 武器の形を調べた結果 (ボクセルの数・塊の数・細い部分の割合など)
struct WeaponShapeReport {
	int voxels = 0, masses = 0, pieces = 0;
	float thinShare = 0;
	std::array<float, 3> partShare{};
	std::array<float, 3> fill{}, outline{}, solid{};
	float pillar = 0;
	int pillarFrom = -1; // (pillarFrom: どの影絵のどの端か。影絵 x 4 + 端 (0 上・1 下・2 後ろ・3 前))
	std::array<bool, size_t(WeaponShapeIssue::Count)> issues{};
	int score = 100;
	bool Has(WeaponShapeIssue i) const {
		return issues[size_t(i)];
	}
};
// 箱の並び: nx ny nz・箱の大きさ cell・埋まっているか (並びは (z*ny+y)*nx+x)・どの部品か (0 は無し、1〜3。空でもよい)
struct WeaponShapeVoxels {
	int nx = 0, ny = 0, nz = 0;
	float cell = 1;
	const std::vector<uint8_t>* fill = nullptr;
	const std::vector<uint8_t>* part = nullptr;
};

namespace ShapeMetricsDetail {
inline size_t Index(const WeaponShapeVoxels& v, int x, int y, int z) {
	return size_t((z * v.ny + y) * v.nx + x);
}
// 距離 (箱の数): seed の箱からの近似のユークリッド距離 (26 近傍の 2 パスのチャンファー)。seed でない箱へ広げる
std::vector<float> Distance(const WeaponShapeVoxels& v, const std::vector<uint8_t>& seed);
// 半径 r (箱の数) のオープニング: 中から r より深い箱を残し、そこから r 以内に戻す (元の形の中だけ)
std::vector<uint8_t> Open(const WeaponShapeVoxels& v, float r);
// つながった塊 (6 近傍か 26 近傍) の大きさの一覧
std::vector<int> Components(const WeaponShapeVoxels& v, const std::vector<uint8_t>& set, bool corners);
// axis 0: 横 (z, y)、1: 正面 (x, y)、2: 上 (x, z)。輪郭と柱の評価で同じ影絵を使う。
struct SilhouetteImage {
	int width = 0;
	int height = 0;
	std::vector<uint8_t> pixels;

	bool Filled(int column, int row) const {
		return column >= 0 && row >= 0 && column < width && row < height && pixels[size_t(row * width + column)] != 0;
	}
};

SilhouetteImage ProjectSilhouette(const WeaponShapeVoxels& voxels, int axis);

// 埋まった升の四隅を囲む凸包の面積 (単調連鎖法)。
float SilhouetteHullArea(const SilhouetteImage& image);

void Silhouette(const SilhouetteImage& image, float& fill, float& outline, float& solid);

// transpose が false のときは縦の段、true のときは横の段ごとの幅を返す。
std::vector<int> SilhouetteRowWidths(const SilhouetteImage& image, bool transpose);

// 端から続く細い部分を評価する。幅に対して短い頭や肩は柱とみなさない。
float PillarShare(const std::vector<int>& widths, int first, int last, bool fromLast, const WeaponShapeLimits& limits);

void MeasurePillars(const SilhouetteImage& image, int axis, const WeaponShapeLimits& limits, WeaponShapeReport& report);

void MeasurePartShares(const WeaponShapeVoxels& voxels, WeaponShapeReport& report);

void ApplyShapeIssues(const WeaponShapeVoxels& voxels, const WeaponShapeLimits& limits, WeaponShapeReport& report);
} // namespace ShapeMetricsDetail

WeaponShapeReport MeasureWeaponShape(const WeaponShapeVoxels& voxels, const WeaponShapeLimits& limits = {});
} // namespace Game::Chrono
