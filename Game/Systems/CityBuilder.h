// CityBuilder.h
// 街の形を材質ごとのメッシュとして組み立てる道具 (CityStage.cpp と吸収モードのステージで使う)。
// 材質の種類・箱や多角形の追加・建物の情報・階の高さ・疑似乱数
#pragma once
#include "ChronoSystemInternal.h"

namespace Game::CityParts {
// 街の材質の種類 (道路・歩道・塗装・コンクリート・ガラス・金属など)
enum CityMaterialId {
	CityRoad,
	CitySidewalk,
	CityAlleyFloor,
	CityPaint,
	CityPaintYellow,
	CityConcrete,
	CityCladding,
	CityFacadeTiles,
	CityDarkTiles,
	CitySlab,
	CityGreyTiles,
	CityShutter,
	CityRustShutter,
	CityGlass,
	CityMetal,
	CityWhiteBrick,
	CityWood,
	CityStoneSkin,
	CityScorch,
	// 吸収モードの輪の町: 家の壁 (レンガ・しっくい・板張り)・屋根 (瓦 2 種・スレート)・歩道 (敷石 2 種)・
	// オフィスのガラスの外壁 4 種・高層ビルの外壁 5 種 (ambientCG)
	CityBrick,
	CityPlaster,
	CitySiding,
	CityRoofClay,
	CityRoofGrey,
	CityRoofSlate,
	CityPaving,
	CityPavingBrick,
	CityOffice1,
	CityOffice2,
	CityOffice3,
	CityOffice4,
	CityTower1,
	CityTower2,
	CityTower3,
	CityTower4,
	CityTower5,
	CityMaterialCount
};
// 吸収モードの材質の色 (写真の材質の代わりに単色で塗り、ローポリの小物と見た目をそろえる)。
// 材質の番号で引くデータテーブル (CityMaterialId の順)
Engine::Vector4 FlatCityColor(int material);
// 材質ごとの頂点と添字
struct CityGeometry {
	std::vector<Engine::VertexData> vertices;
	std::vector<uint32_t> indices;
};
// 大きな形を水平の区画 (cell 四方) ごとに分ける。町全体を 1 つのメッシュにすると、
// 画面や影の外の部分も毎回すべて描くことになるので、区画に分けて範囲外を飛ばせるようにする
std::vector<CityGeometry> SplitCityGeometry(const CityGeometry& g, float cell);
// 街の形を材質ごとのメッシュとして組み立てる
struct CityBuilder {
	// 材質ごとの形と、テクスチャを繰り返す大きさ
	std::array<CityGeometry, CityMaterialCount> geometry;
	// (外壁の写真は 1 枚で数階分。オフィスは 3 階、高層ビルは 4 階で 1 枚になる大きさ)
	std::array<float, CityMaterialCount> tile{30, 10, 16, 6,  6,  20, 8,  12, 14, 18, 8,  8,  8,  8,  6,  10, 8,  22,
	                                          30, 14, 16, 10, 14, 14, 14, 12, 10, 57, 57, 57, 57, 76, 76, 76, 76, 76};
	// UV は面の平面に沿ってワールドの単位で付けるので、繰り返しの大きさが物理的にそろう
	// 多角形を三角形に分けて追加する (法線から UV の向きを決める)
	void Polygon(int material, std::initializer_list<Chrono::Vec> points, Chrono::Vec normal);
	// 箱を作る (bottom なら底面も作る)
	void Box(int material, Chrono::Vec lo, Chrono::Vec hi, bool bottom = false);
	// 屋根や床の無い 4 枚の壁だけの箱 (上は別の材質で塞ぐ)
	void Walls(int material, Chrono::Vec lo, Chrono::Vec hi);
	// 道路に塗った平らな帯 (a から b まで、指定の幅)
	void Strip(int material, Chrono::Vec a, Chrono::Vec b, float width, float y = -.08f);
};
// 建物の種類 (路地・通り・高層ビル) と建物の情報
enum CityStyle { CityStyleAlley, CityStyleStreet, CityStyleTower };
// 街に建てる建物 1 つ (敷地・正面の向き・高さ・見た目の種類)
struct CityBuilding {
	Chrono::CityRect foot;
	Chrono::Vec out;
	float height;
	int style, skin, trim;
	bool allSides;
};
// スキャンしたネズミと大砲: 敵の大きさあたりの長さと、向きに合わせるヨー
constexpr float CityRatWidth = 5.6f, CityRatYaw = 0, CityCannonWidth = 3.4f, CityCannonYaw = 0;
// 1 階と 2 階以上の高さ
// 路面の塗装の高さ (路面は -0.2)。重なる塗装どうしを同じ高さに置くと奥行きの精度が足りずにちらつくので、
// 重なり得る層ごとに高さを分ける: 車線と中央線 < タイヤ痕 < 横断歩道と停止線 < 斜めの横断歩道の片方 < 事故の焦げ跡
// 整数から 0〜1 の疑似乱数を作る
float CityNoise(int seed);
} // namespace Game::CityParts
