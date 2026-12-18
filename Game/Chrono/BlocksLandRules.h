// BlocksLandRules.h
// 積み木クラッシャーの専用ステージ「積み木の街」の形と積み木の配置。エンジンに依存しない。
// 位置は unit (チャレンジを始めたときの体の半径) を単位にした、場の真ん中からの x,z (+z が奥) と、床からの高さ y。
//  - 四角い塔・丸い塔 (まわりをらせんの坂が頂上まで巻く)・塔どうしをつなぐ曲がった橋 (下をくぐれる)・地面から塔の上へ上る S 字の高架の道・
//    丸い丘 (1 つはトンネルが通る)・すり鉢・こぶの並び・登れない縁の柵
//  - 高さは 1 つではない (橋の上と下、トンネルの上と中)。ある x,z には「下の面 bottom から上の面 top まで詰まった物」(LandSolid) がいくつか重なる
//    Support: その高さより下から始まる物の一番上 (物が置かれる面・弾が当たる面)・Stand: 足元から段 (ChallengeBlocksStep) 以内で乗れる一番高い面・
//    Blocked: 足元から段より高く、体の高さより低い所に物がある (そこへは進めない)
//  - 橋・坂・道は中心の線を細かく区切った帯 (LandRibbon)。見た目も当たりも同じ区切りの断面を使い、つなぎ目は前後で同じ断面を共有する (すき間ができない)。
//    らせんの坂の終わりから出る橋は、坂の最後の断面から始める。四角い塔へ渡る橋は、塔の面でちょうど終わる
#pragma once
#include "ChallengeRules.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace Game::Chrono {

inline constexpr float ChallengeBlocksHalf = 115, ChallengeBlocksStartZ = -104, ChallengeBlocksStep = .6f,
                       ChallengeBlocksFence = 1.6f;
// 体の高さ (下をくぐれるか) は体の半径の BlocksBodyHeight 倍。壁に入らない・面に乗るのに調べる体の縁は、体の半径の BlocksBodyEdge 倍
// (体の縁は真ん中より少し高い所にも乗れる: 坂を上るとき、縁が先に高い所へ届くので、縁の距離 x BlocksEdgeRise だけ段を高く見る)
inline constexpr float BlocksBodyHeight = 1.6f, BlocksBodyEdge = .7f, BlocksEdgeRise = .5f;
// 乗る面の高さが傾きから見込める分より急に変わったときに合わせる速さ (1/秒)・面より下がってよい深さ (unit)
inline constexpr float BlocksSettleRate = 25, BlocksSinkMax = .15f;
// カメラを地面 (床・丘・すり鉢・こぶ) からこの高さ (unit) より上に保つ
inline constexpr float BlocksCameraLift = 1.5f;
// 結果の積み木の山 (ChallengeBlocksPile.cpp の BlocksPile): 場所 (広場。スタートの少し奥)・積み木の大きさ (場の積み木の倍率)・
// 落ちてくる高さ (積み木の数)・カメラ (山の裾の広さに対する離れ方と、山の高さに対する離れ方・見る向き (南から西へ)・上からの角度・
// 山を画面の右へ寄せる量・積み終わったあと回る速さ (ラジアン/秒))。カメラは山のてっぺんと一緒に上る
inline constexpr float BlocksPileX = 0, BlocksPileZ = -96, BlocksPileScale = 2.4f, BlocksPileFall = 5;
inline constexpr float BlocksPileNear = 2.3f, BlocksPileAway = 1.f, BlocksPileYaw = -.45f, BlocksPileRise = .34f,
                       BlocksPileShift = .2f, BlocksPileOrbit = .1f;
// 結果の景色の地面 (地球) の高さ: 場の床の板の下の面 (unit の何倍下か。すり鉢の底より上にならないように、板の下に隠す)
inline constexpr float BlocksPileGroundDrop = 4.05f;
// 殻を積む間のカメラ: 本当の山のときより (1 + BlocksPileShellAway) 倍離れる
inline constexpr float BlocksPileShellAway = 1.1f;
// 月へ伸びる塔を積む間のカメラ: 塔の先を、先の高さの BlocksPileTipAway 倍だけ離れて追う。途中の惑星は、そのときのカメラの距離の
// PlanetAhead 倍だけ奥に置く (塔や月より奥。見える大きさは角度で決める)。
// 月は半径 MoonRadiusM (本物 (1737km) の約 20 倍) で描く。塔 (てっぺんの積み木は約 2000km) より月がずっと大きく、
// とどいたとき、月の下の面が画面の端からはみ出す弧になる大きさ。塔の先は、てっぺんの積み木の MoonSink 個分だけ月にめり込む。
// カメラは月の半径の MoonView 倍だけ塔から離れる。月にとどく少し前 (塔の先と月の間がその距離の MoonApproach 倍の 4 倍から
// MoonApproach 倍まで) に、塔の先と月の間が収まるまで離れ、とどいたら塔の先が月にささる所を真横から見る (月が画面の上半分を埋める)
inline constexpr float BlocksPileTipAway = .06f, BlocksPilePlanetAhead = 60.f, BlocksPileMoonRadiusM = 3.5e7f,
                       BlocksPileMoonSink = 1.2f, BlocksPileMoonApproach = 1.f, BlocksPileMoonView = 1.f;
// 塔を伸ばしながら引いて、地球のほぼ全体を映すカメラ: 見下ろす角度・右へ寄せる量・画面の真ん中から塔の先までの上への長さ
// (距離の割合。上の帯の文字に隠れない所) と、地球の下の端までの下への長さ Low (画面の下の端は .48。0 地球を映したまま終わる塔・
// 1 塔へ寄っていくとき。下の端が少し切れる)。
// 塔の先が Full (m) まで伸びる間に引き、Leave[0] から Leave[1] までの間に、塔の先を追うカメラへ寄る (重ねて、止まらずにつなぐ)。
// 塔の最後の高さが Stay (m) までなら寄らない
inline constexpr float BlocksPileEarthRise = .2f, BlocksPileEarthShift = .2f, BlocksPileEarthTip = .23f,
                       BlocksPileEarthLow[] = {.46f, .62f}, BlocksPileEarthFull = 4e6f,
                       BlocksPileEarthLeave[] = {2.8e6f, 1.6e7f}, BlocksPileEarthStay = 2e7f;
// 塔の段を画面でこの点数より細く描かない (小さい段はまとめて 1 個に見せる)
inline constexpr float BlocksPileSpireThin = 9;
// 月へ伸びる塔の先の隕石の炎: 尾の長さ (塔の幅の倍)・炎の球の数・火の粉の数
inline constexpr float BlocksPileMeteorTail = 9.f;
inline constexpr int BlocksPileMeteorPuffs = 18, BlocksPileMeteorSparks = 16;
// 月にささったときの手ごたえ: 月が跳ねる高さ (てっぺんの積み木の倍)・カメラの揺れ (カメラの距離の割合)・飛び散るかけら・月の面を広がる土けむり
inline constexpr float BlocksPileImpactBounce = 1.2f, BlocksPileImpactShake = .035f;
inline constexpr int BlocksPileImpactChunks = 80, BlocksPileImpactDust = 28;
// A ランクと S ランクの結果に見える富士山 (積み木でできた段々の山): 山からの距離 (奥と右。m)・裾の半径・高さ・積み木の大きさ (m)。
// 上から見ても山とわかるよう、本物 (3776m) より高く急にしてある。向きは、積み終わったときのカメラから見て山の奥の右
inline constexpr float PileFujiAhead = 30000, PileFujiRight = 12000, PileFujiRadius = 10000, PileFujiHeight = 5500,
                       PileFujiBlock = 400;
// 積み木の街のまわりの景色 (場の真ん中からの距離。unit の何倍): 近くのモデルを置く輪 (Near〜Mid)・遠くの板を立てる輪 (Mid〜Far)。
// 近くの林と家のかたまりの数と、遠くの板の数
inline constexpr float StageSceneryNear = 135, StageSceneryMid = 300, StageSceneryFar = 1300;
inline constexpr int StageSceneryGroves = 90, StageSceneryBoards = 420;
// 積み木の街のかすみの距離の倍率 (unit の何倍。街の大きさのかすみより遠くからかすみ、近くの木と家は色のまま、遠くの板は少しかすむ)
inline constexpr float StageSceneryFogScale = 2.2f;
// 帯の厚み・手すりの幅と高さ・高架の柱の半径
// (手すりは、体の縁が段より少し高い所に乗れる分 (BlocksEdgeRise) より高くする)
inline constexpr float LandThick = 1, LandRailWidth = .35f, LandRailHeight = 1.2f, LandPillarRadius = .7f;

// 四角い地形 (塔の箱・坂・階段): x0..x1・z0..z1 の四角。rise の向きへ高さが h0 から h1 へ上がる (Flat なら h0 の平ら)。steps があれば階段
enum class BlocksRise : uint8_t { Flat, PlusX, MinusX, PlusZ, MinusZ };
// 積み木ステージの地形の 1 区画 (範囲・高さ・上がり方・段の数)
struct BlocksTerrain {
	float x0, z0, x1, z1, h0, h1;
	BlocksRise rise;
	int steps;
};
float BlocksTerrainHeight(const BlocksTerrain& p, float x, float z);

// 丸い塔 (円柱)・丸い丘 (真ん中の flat の範囲は平ら。tunnelHalf があれば z の向きにトンネルが通る)・すり鉢 (底は平ら)・こぶ
struct LandTower {
	float x, z, r, h;
};
// 積み木ステージの丘 (中心・半径・高さと、中を通るトンネル)
struct LandDome {
	float x, z, r, h, tunnelHalf, tunnelTop;
};
// 積み木ステージのすり鉢状のくぼみ (中心・半径・深さ)
struct LandBowl {
	float x, z, r, depth;
};
// 積み木ステージの小さな盛り上がり (中心・半径・高さ)
struct LandBump {
	float x, z, r, h;
};
// 丘・すり鉢の形: d が flat までは 1、r で 0 になる、なめらかな山
float LandBell(float d, float flat, float r);
inline constexpr float LandDomeFlat = .2f, LandBowlFlat = .3f;
inline float LandDomeHeight(const LandDome& d, float x, float z) {
	return d.h * LandBell(std::hypot(x - d.x, z - d.z), d.r * LandDomeFlat, d.r);
}
// トンネルの屋根があるか (1 unit ごとの区切りで決める。見た目の区切りと同じ)
bool LandTunnelCovered(const LandDome& d, float z);

// 帯 (橋・坂・道): 中心 (x, 高さ, z) と左向き (x,0,z の単位) を細かく並べる。左右の端は中心 ± 左向き x half
// kind: 0 橋・1 らせんの坂・2 高架の道 (色)。手すりは左右別に付ける。pillars は柱を立てる区切りの番号
struct LandRibbon {
	std::vector<Vec> at, left;
	float half = 2.6f;
	int kind = 0;
	bool railLeft = true, railRight = true;
	std::vector<int> pillars;
	float minX = 1e9f, maxX = -1e9f, minZ = 1e9f, maxZ = -1e9f;
	void Bound();
	Vec Tangent(size_t i) const {
		return {left[i].z, 0, -left[i].x};
	}
};

// ある x,z に重なる物 (下の面 bottom から上の面 top まで)
struct LandSolid {
	float bottom, top;
};
// 1 本の縦の線の上にある固い部分 (下と上の高さ) の一覧 (最大 32 個)
struct LandSolids {
	LandSolid s[32];
	int n = 0;
	void Add(float bottom, float top);
};

// 積み木ステージの地形全体 (区画・塔・丘・くぼみ・盛り上がり)
struct BlocksLand {
	std::vector<BlocksTerrain> boxes;
	std::vector<LandTower> towers;
	std::vector<LandDome> domes;
	std::vector<LandBowl> bowls;
	std::vector<LandBump> bumps;
	std::vector<LandRibbon> ribbons;

	// 地面 (床・すり鉢・こぶ・丘) の高さ。トンネルの中は床で、屋根があれば roof に下と上の面を入れる
	float Base(float x, float z, LandSolid* roof = nullptr) const;
	void Solids(float x, float z, LandSolids& q) const;
	// y より下から始まる物の一番上 (物が置かれる面・弾が当たる面)
	float Support(float x, float z, float y) const;
	// 足元 feet から段 step 以内で乗れる一番高い面 (無ければ Support)
	float Stand(float x, float z, float feet, float step) const;
	// 足元 feet・体の高さ height で、そこへは進めないか
	bool Blocked(float x, float z, float feet, float step, float height) const;
};

// ---- 形を作る ----
namespace LandBuild {
// らせんの坂: 丸い塔のまわりを、床から頂上まで laps 周で上る。end は頂上に着く角度 (x から z へ回る向き)。坂の内側は塔の壁に付ける
LandRibbon Spiral(const LandTower& t, float end, float laps, float half);
// 曲がった帯: from (x,高さ,z) を dir0 の向きに出て、to に dir1 の向きで着く (xz は 3 次ベジェ)。高さは両端が水平になるようになめらかに変え、arch だけ真ん中を持ち上げる
// pillarEvery があれば、その区切りごとに柱を立てる (高さが 3 より高い所だけ)
LandRibbon Curve(Vec from, Vec dir0, Vec to, Vec dir1, float arch, float half, int kind, int pillarEvery, bool rails);
} // namespace LandBuild

// 積み木の街の形 (1 回だけ作る)
const BlocksLand& CityLand();

// ---- ステージの種類 ----
// 積み木クラッシャーのステージ: 積み木の街・お菓子の城・スノードームの村 (ふだんはランダム。タイトルの隠しコマンドの札・--blocks-land=id で決められる)。
// どちらも同じ部品 (四角い塔・丸い塔・丘・すり鉢・こぶ・帯) で作るので、体の止め方・弾の当たり方・見た目の作り方は同じ。色と並べ方だけが違う
enum class BlocksLandKind : uint8_t { City, Candy, Snow, Count };
inline constexpr int BlocksLandKindCount = int(BlocksLandKind::Count);
BlocksLandKind& CurrentBlocksLand();
const char* BlocksLandName(BlocksLandKind kind);
const char* BlocksLandId(BlocksLandKind kind);

// お菓子の城の形 (1 回だけ作る)。場の真ん中の少し奥に、チョコの城壁 (高さ 10) で囲んだ城 (x -40〜40・z -10〜70)。
//  - 南の城壁の真ん中は門 (幅 12)。門の両わきに門の塔 (高さ 15) があり、門の上を橋でつなぐ。城壁の上から坂で門の塔へ上れる
//  - 城壁の四すみに丸いキャンディの塔 (高さ 16)。城壁の上の階段で、どの塔のてっぺんへも上れる
//  - 中庭の真ん中に 2 段のケーキの塔 (下の段はらせんの坂で上る)。中庭の西に城壁の上へ上る坂、東に階段 (どちらも上に平らな踊り場)
//  - 南の広場からは、高架のキャンディの道で南の城壁の上 (門の西) へ上れる
//  - 城の外: 西と東に生クリームの丘 (東はトンネル)、南東にチョコの池 (すり鉢)、南の広場にグミのこぶ、北東にビスケットの台地 (階段で上る)、
//    東にらせんの坂で上るキャンディケーンの塔、西にペロペロキャンディの塔
// (階段の 1 段は高さ 0.6 unit (体が上れる段 ChallengeBlocksStep) より低く、奥行き 1 unit 以上にする。体の縁は 0.7 unit 先の高さも見るので、
//  奥行きが短いと 2 段先まで見えて上れない。短い所は段の無い坂にする)
inline constexpr float CandyWallH = 10, CandyGateH = 15, CandyCornerH = 16;
const BlocksLand& CandyLand();
// スノードームの村の形 (1 回だけ作る)。雪の積もった村:
//  - 村の真ん中の少し奥に 3 段のクリスマスツリー (丸い塔を重ねる。下の段はらせんの坂で上り、坂の終わりから橋で東の時計台へ渡る)
//  - 北西に村役場 (平らな屋上。南の階段で上る)・南東にスキー小屋の台 (南の階段と、スタートの東から上る高架のリフトの道)
//  - 東に氷の塔 (らせんの坂)・南西に凍った湖 (すり鉢)・南に雪だるまの塔 (上がれない飾り)
//  - 西にそり山 (丸い丘。てっぺんから東へそりの滑り台 (手すり付きの帯) で地面まで下りる)・南の真ん中にトンネルの通る雪の丘・北東に小さな丘
//  - あちこちに雪の吹きだまり (こぶ)
inline constexpr float SnowTreeH = 10, SnowHallH = 8, SnowLodgeH = 6, SnowClockH = 12;
const BlocksLand& SnowLand();
// 今のステージの形
inline const BlocksLand& Land() {
	switch (CurrentBlocksLand()) {
	case BlocksLandKind::Candy:
		return CandyLand();
	case BlocksLandKind::Snow:
		return SnowLand();
	default:
		return CityLand();
	}
}

// ---- 積み木の遊び場 (広い平らな床を、たくさんの積み木の遊び心のある並べ方で埋める) ----
// 移動ばかりにならないよう、どこへ行っても壊す物があるようにする。置くのは平らな床 (丘・坂・すり鉢・橋の下・高架の道の上を除く) の、
// まだ積み木の無い所だけ (形に重なる所は自動で飛ばす)。スタートのまわり BlocksStartClear は空けておく
//  - 生け垣の迷路 (南東。緑の 2 段の壁、真ん中に金)・虹のジッグラト (南西。段ごとに色が変わる)・積み木の林 (南西の奥。高さがばらばらの柱)
//  - にこにこ顔 (北。黄色の顔に青い目と赤い口)・「SLIME」の文字の壁 (北西)・宝の倉庫 (北西の角。硬い壁の中に金)
//  - うずまき (東。虹色の 2 段)・虹の道 (北の奥)・市松もようのじゅうたん (北東・北西・西・スタートの両わき)
//  - 空いていた所: 積み木の住宅街 (真ん中の帯)・積み木の森 (北)・おもちゃの駐車場 (東)・お花畑 (南の真ん中)・積み木の汽車 (西)。
//    最後に、6 x 6 の区切りに積み木が 1 つも無い所へ小さなおもちゃ箱を置く (ほぼどの床からも、一番近い積み木まで 10 unit 以内)
inline constexpr float BlocksStartClear = 13;
// 積み木を置く道具: 0.5 unit ごとの升で積み木のある所を覚え (重ねて置かない)、平らな床かを調べて柱を置く。決まった乱数も持つ
struct BlocksPlacer {
	static constexpr int G = 500;
	static constexpr float O = 125;
	std::vector<BlockSpot>& out;
	const BlocksLand& land;
	std::vector<uint8_t> taken;
	uint32_t seed;
	BlocksPlacer(std::vector<BlockSpot>& o, const BlocksLand& l, uint32_t s);
	static int Cell(float v) {
		return int(std::floor((v + O) * 2));
	}
	template<class F> bool Each(float x, float z, F&& fn) {
		for (int i = Cell(x - .45f); i <= Cell(x + .45f); ++i)
			for (int j = Cell(z - .45f); j <= Cell(z + .45f); ++j)
				if (i >= 0 && j >= 0 && i < G && j < G && !fn(taken[size_t(j) * G + size_t(i)]))
					return false;
		return true;
	}
	bool Free(float x, float z) {
		return Each(x, z, [](uint8_t& t) { return t == 0; });
	}
	void Mark(float x, float z) {
		Each(x, z, [](uint8_t& t) { return (t = 1), true; });
	}
	// 平らな床か (積み木の四すみも。丘・坂・すり鉢・橋の下・高架の道の上・スタートのまわりは除く)
	bool Flat(float x, float z) const;
	// 1 か所に levels 段の柱を置く。type(段) と color(段) で種類と色を決める。onTop なら床でなく、y より下から始まる一番上の面
	// (塔や壁の上) に置く (平らな床かは調べない)。置けなければ false
	template<class T, class C>
	bool Column(float x, float z, int levels, T&& type, C&& color, bool onTop = false, float y = 100) {
		if (levels <= 0 || (!onTop && !Flat(x, z)) || !Free(x, z))
			return false;
		Mark(x, z);
		for (int l = 0; l < levels; ++l) {
			BlockSpot sp{x, z, l, type(l)};
			sp.color = color(l);
			if (onTop)
				sp.y = y;
			out.push_back(sp);
		}
		return true;
	}
	float Rnd();
};

void BlocksLandPlayground(std::vector<BlockSpot>& out);

// ---- お菓子の城の積み木の配置 ----
// 色はお菓子の 6 色 (BlockSpot::color。お菓子の城では 0 いちご・1 レモン・2 ソーダ・3 ミント・4 チョコ・5 クリーム)
//  - 門: チョコとクリームのしましまの 5 段の壁 (壊して城に入る。高架の道から城壁の上へも行ける)
//  - 中庭: 板チョコ (4 x 2 の 1〜2 段) をすき間を空けて敷きつめる。真ん中の南北の道と東西の道は空ける
//  - 城壁の上: 2 段の凸凹 (いちごとクリーム)。四すみの塔の上: 輪と金のてっぺん。ケーキの塔の上: クリームといちごの 2 段のケーキと、金のいちごとろうそく
//  - 南の広場: ドーナツ (輪)・カップケーキ (レモンの台に桃のクリームの山)・キャンディケーンの柵
//  - 南西: 板チョコの畑 (2 段)。東: カラースプレーの原っぱ (高さ 1〜3 のばらばらの柱)。北の外: 虹のグミの道 (しましま)
//  - 丘の上: クリームのピラミッド。スタートの両わき: ジェリービーンズの市松もよう。南の広場のまん中: グミの林
void BlocksCandyLayout(std::vector<BlockSpot>& out);

// ---- スノードームの村の積み木の配置 ----
// 色は冬の 6 色 (0 赤・1 金色がかった黄・2 氷の青・3 もみの緑・4 木の茶・5 雪の白。硬い積み木は氷)。
// 敷きつめず、かたまりを 10 unit くらいおきに置いて、どこにいても次に壊す物が見えるようにする
//  - ツリー: 段の縁にオーナメント (赤と黄の輪)・てっぺんに金の星。ツリーのまわりにプレゼントの山
//  - 雪だるま (5 x 5。体は白、帽子は茶)・もみの木 (3 x 3。てっぺんは雪)・かまくら (中に金)・雪の積もった家 (茶の壁と白い屋根)
//  - 凍った湖の底に氷の像 (硬い積み木と金)・湖のまわりの柵・スタートの両わきに雪合戦の砦と雪玉の山
//  - 屋上・塔の上・丘の上にも飾り (村役場の屋上の雪の庭・氷の塔の冠・スキー小屋の丸太とスキー・そり山の雪だるま)
void BlocksSnowLayout(std::vector<BlockSpot>& out);

// ---- 積み木の配置 ----
// (BlockSpot の y は、その高さより下から始まる面に置く。ふつうは地面と塔の上 (1)。丘の上やトンネルの屋根の上は高くする)
std::vector<BlockSpot> BlocksLandLayout();

} // namespace Game::Chrono
