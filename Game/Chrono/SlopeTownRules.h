// SlopeTownRules.h
// 吸収モードの坂の町 (ステージ 2) の地面の高さと置く物の決まり。エンジンに依存しない。
// 南の川と線路から北の神社の山へ約 45m 上がる斜面の町。坂道は斜面に沿って曲がりながら上り、道の外は家の敷地 (ひな壇) と、
// 等高線に沿った段々畑・庭の段になる。石段は坂道の近道。段差は飛び降りられるが、上るには段差ジャンプ (体の直径まで) が要る。
// 地形は scripts/terrain/slope_town_design.py が作る Resources/Data/slope_town_terrain.json (1m のマスの高さと種類・道・石段・敷地・境内)。
// 置く物・色・塀は Resources/Data/slope_town.json。どちらもメートルで書き、読み込むときにゲームの単位 (unit 倍) へ直す
#pragma once
#include "CityStageRules.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>
namespace Game::Chrono {
// カメラを地面より上に保つ高さ (部屋の床と同じ) と、擁壁の面にめり込まないよう周りの地面を調べる半径
inline constexpr float SlopeCameraLift = .7f, SlopeCameraReach = 1.5f;
// マスの種類 (slope_town_terrain.json の kinds の数字)
enum class SlopeKind : uint8_t { Ground, Lot, Road, Stairs, Water, Rail, Field, Plaza };
inline constexpr int SlopeKindCount = 8;
// 隣のマスと角をならす高さの差 (これより大きいと擁壁になる。メートル)
inline constexpr float SlopeSmoothStep = .7f;
// 石段の両側の平らな肩の幅 (石段の箱をこの幅まで広げ、地面の高さもこの幅まで石段にする。地形の STAIRS_SHOULDER と同じ値。メートル)
inline constexpr float SlopeStairsOverlap = 1.5f;
// 石段の箱を石段のマスより広げる量 (1m のマスの対角の半分。斜めの石段を 1m のマスに分けたときのはみ出しを覆う。メートル)
inline constexpr float SlopeStairsCover = .75f;
// 坂の町のカメラの手前の面 (単位。部屋は 0.3): カメラから体の表面 (半径 × SlopeCameraNearBody) までの距離の半分にする。下限と上限
inline constexpr float SlopeCameraNear = .8f, SlopeCameraNearMax = 12, SlopeCameraNearBody = 1.4f;
// 石段のマスの面を、段の上の面より下げる量 (上に重なる石段の箱と同じ高さで面がちらつかないように。メートル)
inline constexpr float SlopeStairsDrop = .3f;
// 道: 名前・種類・幅と、2m ごとの点 (y は道の高さ)
struct SlopeRoad {
	std::string id, name, kind;
	float width = 0;
	std::vector<Vec> path;
};
// 石段: 下の端・上の端 (y は高さ)・幅・段の数
// side は段ごとの箱の左右の広がり (石段の軸から左・右。単位)、back と ahead は一番下の段を手前へ・一番上の段を奥へ伸ばす長さ。
// どれも石段のマスを覆うだけの広さ (読み込むときに決める。道のマスの上へははみ出さない)
struct SlopeStairs {
	std::string id, name;
	Vec from{}, to{};
	float width = 0;
	int steps = 1;
	std::vector<std::array<float, 2>> side;
	float back = 0, ahead = 0;
};
// 家の敷地: 中心 (y は敷地の高さ)・正面の向き (道の方。0 で +z)・面する道・間口と奥行き
struct SlopeLot {
	Vec at{};
	float yaw = 0, width = 0, depth = 0;
	std::string road;
};
// 境内: 中心 (y は高さ) と半径
struct SlopePlaza {
	std::string name;
	Vec at{};
	float radius = 0;
};
// 記録に使う区画 (高さで分ける): 名前とその区画の上の端の高さ
struct SlopeArea {
	std::string id, name;
	float below = 0;
};
// 1 つずつ置く物: モデル・位置 (y は地面)・向き (ラジアン。0 で正面が +z)・吸収の量の割合 (0 は飲めない飾り)・実寸に対する倍率。
// fit が 0 より大きければ、上から見た長い辺がその長さになる大きさにする。landmark は、その足元に重なる家の敷地に家を建てない目印
struct SlopeProp {
	std::string id;
	Vec at{};
	float yaw = 0, fill = 0, mult = 1, fit = 0;
	bool landmark = false;
};
// 線に沿って並べる物: from から to まで step ごとに、ids を順に使う。skip の割合で間を空け、jitter だけ前後にずらす
struct SlopeRow {
	std::vector<std::string> ids;
	Vec from{}, to{};
	float step = 1, yaw = 0, fill = 0, mult = 1, skip = 0, jitter = 0;
};
// 範囲にばらまく物: 範囲・数・吸収の量の割合・倍率の範囲・置いてよいマスの種類 (ビットの組)
// sets があれば、1 つの代わりにその中から選んだ組 (SlopeSet) を置く
struct SlopeScatter {
	std::vector<std::string> ids, sets;
	CityRect rect{};
	int count = 0;
	float fill = 1, multLow = 1, multHigh = 1;
	uint32_t kinds = 0;
};
// 組で置く物 (玄関まわり・物置まわり・ごみ置き場など): 組の向きに合わせた位置 (x は右、z は前。y は使わない)・向き (ラジアン)・実寸に対する倍率
struct SlopeSetItem {
	std::string id;
	Vec at{};
	float yaw = 0, mult = 1;
};
// 坂の町にまとめて置く物の組 (名前と中の物)
struct SlopeSet {
	std::string name;
	std::vector<SlopeSetItem> items;
};
// 家の敷地に置く組: 家のモデルごと・面する道の種類ごとの候補 (家のモデルの組は必ず 1 つ置く)。count は 1 軒に置く組の数 (前の左右の角、後ろの左右の角の順)
struct SlopeLotSets {
	std::vector<std::pair<std::string, std::vector<std::string>>> byHouse, byRoad;
	std::vector<std::string> fallback;
	int count = 0;
	float fill = 1;
};
// 道ぞいに置く組 (ごみ置き場・自販機など): 道の種類 (空なら全部)・間隔・始まりの距離・道の端からのずれ。組の前 (+z) を道へ向けて、左右交互に置く
// onRoad は道のマスの上に置いてよい組 (路上駐車)。ほかは道のマスにかかる物を置かない
struct SlopeRoadSets {
	std::vector<std::string> sets, kinds;
	float step = 1, start = 0, offset = 0, fill = 1;
	bool onRoad = false;
};
// 決まった所に置く組 (公園の遊び道具など)
struct SlopeSpot {
	std::string set;
	Vec at{};
	float yaw = 0, fill = 1;
};
// その場で動く物 (鳥がついばむ・犬が跳ねる・風鈴や洗濯物や木が揺れる): モデルごとの速さ・左右の揺れ (ラジアン)・跳ねる高さ (単位)
struct SlopeMotion {
	std::string id;
	float speed = 1, sway = 0, hop = 0;
};
// 道を歩く物 (犬・自転車): 道の種類 (空なら全部)・数・速さ (単位/秒)・往復する長さ・道の端から内へ寄せる量 (単位)
struct SlopeWalker {
	std::string id;
	std::vector<std::string> kinds;
	int count = 0;
	float speed = 1, length = 1, inset = 0, fill = 1;
};
// その場を回って歩く物 (鳥・猫・犬): 輪の大きさ (単位)・速さ (単位/秒)・回る割合・正面が +z のモデルか (ほかは +x)
struct SlopeWander {
	std::string id;
	float radius = 1, speed = 1, chance = 1;
	bool frontZ = false;
};
// 道ぞいに置く物 (電柱など): 道の名前 (空なら全部)・間隔・道の端からのずれ
struct SlopeRoadside {
	std::vector<std::string> ids, roads;
	float step = 1, offset = 0, fill = 0;
};
// 道の上に並べる物 (スタートの前のおやつの列など): 道・始まりと終わりの距離・間隔
struct SlopeTrail {
	std::string road;
	std::vector<std::string> ids;
	float from = 0, to = 0, step = 1, fill = 1;
};
// 往復する物 (電車・バス): 通る点 [x, z] か道の名前・速さ (単位/秒)。道の上を走る物は地面の高さに合わせて上り下りする
struct SlopeMover {
	std::string id, road;
	std::vector<Vec> path;
	float speed = 0, fill = 0;
};
// 家の敷地に建てる家: 面する道の種類ごとのモデルの候補・敷地に収める間口の割合・吸収の量の割合。塀 (庭の小物は lotSets の組で置く)
// sink は家を地面へ沈める深さ (単位。敷地の縁は隣とならして少し下がるので、家の下にすき間を見せない)
struct SlopeHouses {
	std::vector<std::pair<std::string, std::vector<std::string>>> byRoad;
	std::vector<std::string> fallback, fences;
	float fit = .9f, fill = .5f, fenceFill = .8f, sink = 0;
};
// 町の端の塀: 高さ・厚さ・地面に合わせる区切りの長さ・控え柱の間隔 (単位) と色の名前
struct SlopeBorder {
	float height = 0, thick = 0, step = 1, post = 0;
	std::string color, cap;
};
// 武器づくりへの門の置き場所: 口のまん中 (y は使わない) と、くぐる向きが x か (false なら z)
struct SlopeGateSpot {
	Vec at{};
	bool alongX = false;
};
// slope_town.json と地形のファイルから読んだ坂の町のデータ全体
struct SlopeTownData {
	float unit = 6, cell = 6, halfX = 0, halfZ = 0, outside = 0;
	int n = 0, halfCells = 0;
	SlopeBorder border;
	// 地形: マスの高さ (単位)・種類・ならした 4 つの角の高さ (-x-z, +x-z, +x+z, -x+z の順)
	std::vector<float> height;
	std::vector<uint8_t> kind;
	std::vector<std::array<float, 4>> corner;
	std::vector<SlopeRoad> roads;
	std::vector<SlopeStairs> stairs;
	std::vector<SlopeLot> lots;
	std::vector<SlopePlaza> plazas;
	std::vector<SlopeArea> areas;
	std::vector<SlopeProp> props;
	std::vector<SlopeRow> rows;
	std::vector<SlopeScatter> scatters;
	std::vector<SlopeRoadside> roadside;
	std::vector<SlopeTrail> trails;
	std::vector<SlopeMover> movers;
	SlopeHouses houses;
	std::vector<SlopeSet> sets;
	SlopeLotSets lotSets;
	std::vector<SlopeRoadSets> roadSets;
	std::vector<SlopeSpot> spots;
	// fronts は正面 (+z) のある物: 正面のすぐ前が塀・家・高い段なら後ろ向きに置き直す (自販機の正面が壁を向かないように)
	std::vector<SlopeMotion> motions;
	std::vector<SlopeWalker> walkers;
	std::vector<std::string> fronts, glideThrough;
	std::vector<SlopeWander> wanders;
	// 町の乗り物の輪の場所 (おみこし・こま)。近くの平らな所へ寄せて置く
	std::vector<Vec> mikoshi, koma, hydrants;
	// 武器づくりへの門 (置き場所と、部屋の門に対する大きさの倍率)
	std::vector<SlopeGateSpot> gates;
	float gateSize = 1;
	const SlopeWander* Wander(const std::string& id) const;
	const SlopeMotion* Motion(const std::string& id) const;
	const SlopeSet& Set(const std::string& name) const;
	// 色の名前 → 色。マスの種類ごとの地面の色と、擁壁の色 (道に面する所とそれ以外)
	std::vector<std::pair<std::string, Vec>> colors;
	std::array<std::string, SlopeKindCount> kindColor;
	std::string roadWall, wall;
	Vec Color(const std::string& name) const;
	float H(int i, int j) const {
		return height[size_t(j) * size_t(n) + size_t(i)];
	}
	SlopeKind K(int i, int j) const {
		return SlopeKind(kind[size_t(j) * size_t(n) + size_t(i)]);
	}
	const std::array<float, 4>& Corner(int i, int j) const {
		return corner[size_t(j) * size_t(n) + size_t(i)];
	}
	const SlopeRoad* Road(const std::string& id) const;
};
// マスの種類の名前 (slope_town.json の kinds などで使う)
int SlopeKindIndex(const std::string& name);
// slope_town.json と slope_town_terrain.json を読み込む (最初に使われたときに 1 回だけ)
const SlopeTownData& SlopeData();
// 位置のマスの番号 (町の外は端のマス)
int SlopeCellX(float x);
int SlopeCellZ(float z);
inline SlopeKind SlopeKindAt(Vec p) {
	return SlopeData().K(SlopeCellX(p.x), SlopeCellZ(p.z));
}
// 石段の上なら、その段の高さ (石段の外は負の無限大)。段は石段の向きに平らで、下の端から一段ずつ上がる
float SlopeStairsHeight(const SlopeStairs& s, Vec p, float margin = 0);
// その点の地面の高さ: 石段の上は段の高さ、ほかはマスの 4 つの角の高さを補間する (描く地面と同じ形)
float SlopeGround(Vec p);
// 擁壁の近くか (半径 margin の中で地面の高さが急に変わる。物をばらまくときに避ける)
bool SlopeNearWall(Vec p, float margin);
// 石段の上か (物をばらまくときに避ける)
// 歩く体が乗る地面の高さ: 石段の上だけは、段の高さではなく下の端から上の端へまっすぐ上がる坂にする (見た目の段はそのまま)。
// 段の高さのままだと、段を 1 つ上るたびに体が約 0.18m ずつ跳ね上がり、カメラも一緒にガクガクしていた
inline constexpr bool SlopeStairsRamp = true;
// 石段の坂として上れる傾き (高さ ÷ 長さ。神社の石段は約 0.7)。体の前の端を調べるとき、この傾きで上がる分は段差に数えない
inline constexpr float SlopeStairsGrade = 1.f;
float SlopeWalkGround(Vec p);
bool SlopeOnStairs(Vec p, float margin);
// 記録に使う区画の番号 (地面の高さで分ける)
int SlopeAreaAt(Vec p);
// カメラの一番低い高さ: 周りの地面 (擁壁のきわでは上の段) より少し上。下の段では床まで下げられる
float SlopeCameraFloor(Vec p);
// 注視点からカメラまでの視線が地面の下をくぐらない、カメラの一番低い高さ (視線上の点を調べて、地面の上を通るまで持ち上げる)。
// skip より注視点に近い所 (体の中) は調べない。体のすぐ近くの地面で調べると、少しの段差でもカメラが大きく跳ね上がる
inline constexpr int SlopeCameraSamples = 24;
// 地形でカメラを持ち上げる・下ろす速さ (1/秒。上げるのは速く、下ろすのはゆっくり)
inline constexpr float SlopeCameraRise = 10, SlopeCameraFall = 3;
// カメラの注視点が体の粒子の中心を追う速さ (1/秒。坂で体が傾いて中心が揺れても、カメラが横に揺れないように)
inline constexpr float SlopeCameraFocusRate = 6;
float SlopeCameraOver(Vec focus, Vec eye, float skip);
// カメラの置き場所: 地面に視線をさえぎられないように、まず上げる (距離の SlopeCameraMaxLift 倍まで)。
// それでも足りない所 (体のすぐ後ろに高い段がある所) は、真上から見下ろすほど上げる代わりに、さえぎる段の手前までカメラを体へ寄せる。
// 寄せる先は、体のすぐ後ろの段も含めて調べる (体の大きさの内側を飛ばすと、体の真後ろの壁を見落として、壁の上からカメラが地面の中を見ていた)。
// 体へ寄せるのは、体の大きさの半分 (skip の半分) まで
inline constexpr float SlopeCameraMaxLift = .6f;
Vec SlopeCameraResolve(Vec focus, Vec eye, float skip);
// 歩ける範囲 (町の端)
bool SlopeInside(Vec p, float margin);
// 道の長さと、始まりから s だけ進んだ点 (y は道の高さ)。dir に進む向き (水平) を返す
float SlopeRoadLength(const SlopeRoad& road);
Vec SlopeRoadPoint(const SlopeRoad& road, float s, Vec* dir = nullptr);
} // namespace Game::Chrono
