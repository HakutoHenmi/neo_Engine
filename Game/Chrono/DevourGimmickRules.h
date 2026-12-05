// DevourGimmickRules.h
// 吸収モードの部屋のギミックの形と規則。エンジンに依存しない。
// どのギミックも「床の輪の中で変形キーを 1 回押す」だけで動き、あとは決まった動きを自動で進める。
// 体はその間、液体の粒子で道具の形 (ボール・水鉄砲・ドミノ・紙飛行機・流れる膜・しずく) になる。
// 形の大きさは普段の体と同じくらいの体積にする (粒子の数は決まっているので、大きすぎると表面が途切れる)
#pragma once
#include "DevourRules.h"
#include "SlimeWeaponRules.h"
#include "SlimeHydrantRules.h"
#include <algorithm>
#include <cmath>
#include <array>
#include <string>
#include <vector>
namespace Game::Chrono {
// Glide (こいのぼり)・Wire (電線)・Mikoshi (おみこし)・Koma (こま) は坂の町のギミック (DevourTownGimmick.cpp)、Hose (消火栓の放水) は DevourHose.cpp
enum class GimmickKind { Shoot, Domino, Bowling, Paint, Liquid, Plane, Glide, Wire, Mikoshi, Koma, Hose };
// 体の形の番号 (LifeCloud の番号。武器の形の続き)
// (26 のヘリコプターはギミックではなく、高い所から落ちたときの形。27 こいのぼり・28 電気の玉・29 おみこし・30 こま・31 消火栓は坂の町)
inline constexpr int GimmickBallShape = 20, GimmickGunShape = 21, GimmickDominoShape = 22, GimmickPlaneShape = 23,
                     GimmickSheetShape = 24, GimmickDropShape = 25, GimmickHeliShape = 26, GimmickCarpShape = 27,
                     GimmickSparkShape = 28, GimmickMikoshiShape = 29, GimmickKomaShape = 30, GimmickHoseShape = 31;
// 32〜35 は戦闘フェーズの形 (DevourBattle.cpp): 轢く=車・叩く=ハンマー・守る=盾・回復=ハート
inline constexpr int BattleCarShape = 32, BattleHammerShape = 33, BattleShieldShape = 34, BattleHeartShape = 35;
// 36〜38 は物ごとの能力の形: 剣・ばね・掃除機
inline constexpr int BattleSwordShape = 36, BattleSpringShape = 37, BattleVacuumShape = 38;
// 39 は将棋の駒 (駒の技の間の形)
inline constexpr int BattleShogiShape = 39;
// 40 は消しゴム・41 はだるま
inline constexpr int BattleEraserShape = 40, BattleDarumaShape = 41;
// 100 から先は、変形チャレンジで作った武器の形 (材料 3 つの物のモデルを組み合わせた形。WeaponShapeGrids に作って入れる)
inline constexpr int WeaponShapeFirst = 100;
inline bool GimmickShape(int shape) {
	return shape >= GimmickBallShape && (shape <= BattleDarumaShape || shape >= WeaponShapeFirst);
}
// 形を作る範囲 (x は左右の半分、y は 0 から、z は前後の半分)
struct GimmickBounds {
	float x = 3, y = 6, z = 3;
};
// ---- 戦闘フェーズの形 (普段の体と同じくらいの体積。先が +z) ----
// 車: 車体・屋根・4 つの車輪
bool BattleInsideCar(Vec p);
// ハンマー: 柄と大きな頭 (柄の根もとを支点に振り下ろす)
bool BattleInsideHammer(Vec p);
// 盾: 前に立てた丸い板と、真ん中の出っぱり
bool BattleInsideShield(Vec p);
// 剣: 前 (+z) へ伸ばした刃とつば・柄 (柄の根もと (0,2.2,-1) を軸に左右へ振る)
bool BattleInsideSword(Vec p);
// ばね: 巻いた線 (半径 1.8、1 巻き 0.7) と、上の板
bool BattleInsideSpring(Vec p);
// 掃除機: 本体・持ち手と、前へ伸びる吸い込み口
bool BattleInsideVacuum(Vec p);
// 将棋の駒: 立てた五角形の板 (先が上。前後に厚みがあり、上ほど薄い)
bool BattleInsideShogi(Vec p);
// 消しゴム: 横長の箱と、真ん中に巻いた紙の帯 (前後にこする)
inline bool BattleInsideEraser(Vec p) {
	return std::abs(p.x) < 2.9f && p.y > 0 && p.y < 2.6f && std::abs(p.z) < 1.5f;
}
// だるま: 大きな胴と、上にのった頭
// (形の大きさは普段の体と同じくらいの体積にする。大きすぎると粒子が足りず、ばらばらに見える)
inline bool BattleInsideDaruma(Vec p) {
	return Length(p - Vec{0, 2.1f, 0}) < 2.1f || Length(p - Vec{0, 4.6f, 0}) < 1.4f;
}
// ハート: 立てたハートの形 (厚みあり)
bool BattleInsideHeart(Vec p);
// ボウリングの玉: 指の穴が 3 つある球 (転がると穴が回って、回っているのが分かる)
inline constexpr float GimmickBallRadius = 2.3f;
bool GimmickInsideBall(Vec p);
// 水鉄砲: 胴・前の銃身・下の握り・上の水のタンク (前は +z)
bool GimmickInsideGun(Vec p);
// ドミノ: 立てた 1 枚の板 (前へ倒れる)
inline constexpr float GimmickDominoHalfX = 1.5f, GimmickDominoHeight = 6.4f, GimmickDominoHalfZ = 1.2f;
bool GimmickInsideDomino(Vec p);
// 紙飛行機: 平たい三角の翼と下の折り目 (先が +z)
bool GimmickInsidePlane(Vec p);
// 流れる膜: 薄く広がった楕円 (前後に長い)。液体をつたって壁を登るときの体
bool GimmickInsideSheet(Vec p);
// しずく: 絵の具に飛び込むときの、先のとがった水滴
bool GimmickInsideDrop(Vec p);
// ヘリコプター: 丸い胴・後ろへ伸びる尾・上の軸と、十字の 2 枚の回転翼 (前は +z。翼の高さより上は回る)
inline constexpr float GimmickRotorY = 4.6f, GimmickRotorReach = 5.f;
bool GimmickInsideHeli(Vec p);
// こいのぼり: 前 (+z) が口の太い筒で、後ろへ細くなり、尾びれが上下に開く。横に目
bool GimmickInsideCarp(Vec p);
// 電気の玉: 丸い芯と、外へ伸びる 6 本のとげ (電線を走るときの体)
inline constexpr float GimmickSparkRadius = 1.6f;
bool GimmickInsideSpark(Vec p);
// おみこし: 井の字に組んだ担ぎ棒の上に台・お社の箱・四方へ広がる屋根・てっぺんの鳳凰 (前は +z)。
// 担ぎ棒は前後へ長く突き出し、前後の横棒は左右へ広い (後ろから見て、横棒と屋根でおみこしと分かるように)。
// 全体を GimmickMikoshiLift だけ浮かせ、下に担ぎ手の子分が入る (DrawMikoshiHelpers)
inline constexpr float GimmickMikoshiPoleX = 1.35f, GimmickMikoshiPoleZ = 4.6f, GimmickMikoshiCrossZ = 3.4f,
                       GimmickMikoshiCrossX = 3.2f, GimmickMikoshiLift = 1.2f,
                       GimmickMikoshiTop = 6.1f + GimmickMikoshiLift;
bool GimmickInsideMikoshi(Vec p);
// こま: 下のとがった芯から広がる胴・丸い上の面・上へ伸びる軸。縁に 4 つの切れ込み (回っているのが見えるように)
inline constexpr float GimmickKomaRadius = 2.9f, GimmickKomaWaist = 2.4f, GimmickKomaTop = 5.f;
bool GimmickInsideKoma(Vec p);
// 形の姿勢: 前へ転がる (spin)・前へ倒れる (tip、下の前の角を軸に)・機首の上下 (pitch)・左右の傾き (roll)
// (scale は形全体の大きさ。変形武器の形が出てくるとき (F5) にだけ使い、ほかの形では 1 のまま)
struct GimmickPose {
	float spin = 0, tip = 0, pitch = 0, roll = 0, squash = 0, scale = 1;
	// 振り下ろす部品の角度 (ラジアン。正で前へ倒れる)
	float swing = 0;
	// 歩く足の位相 (進んだ長さで進む)・突き出すこぶしの出方 (0 引いている 〜 1 いっぱいに出す)
	float walk = 0, punch = 0;
};
// 変形武器の形の姿勢 (WeaponShapeGrids の後ろで定義する)
inline Vec WeaponShapePose(int shape, Vec p, const GimmickPose& pose);
Vec GimmickRotateX(Vec p, Vec pivot, float a);
Vec GimmickRotateZ(Vec p, Vec pivot, float a);
Vec GimmickPosePoint(int shape, Vec p, const GimmickPose& pose);

// 作動範囲の膜の高さ: 小さな輪でも体より十分高く、広い輪 (絵の具) は少し高く
inline float GimmickCurtainHeight(float radius) {
	return std::clamp(16 + radius * .2f, 16.f, 26.f);
}

// 形の中の芯: 体の中の物を、形が崩れないように小さくしてここへ集める。center は形の厚い所の真ん中、
// thin はそこでの厚みの半分 (物の大きさの上限と、物を散らす幅に使う)。
// spineA から spineB が長さを持つ形 (こいのぼり) は、物をその線に沿って体全体へ並べる (真ん中に固まって、はみ出さないように)
struct GimmickCore {
	Vec center{};
	float thin = 1;
	Vec spineA{}, spineB{};
};
// ---- 道具の形のデータテーブル (データドリブン) ----
// 形 1 つ分のデータを 1 行にまとめ、形の番号で引く。形を足すときは番号を足してこの表に 1 行足す
struct GimmickShapeData {
	GimmickBounds bounds;
	GimmickCore core;
	bool (*inside)(Vec);
};
const GimmickShapeData& GimmickShapeInfo(int shape);
// ---- 作った武器の形 (WeaponShapeFirst から) ----
// 形の中を細かい箱 (cell の立方体) に分け、埋まっている箱を fill に持つ。lo は箱の並びの一番下の角 (形の座標)。part はどの部品が作った箱か (1 本体・2 前・3 左右。0 は空)
// anchor は材料の物 (1〜3 番目) を体の中に浮かべる所 (形の座標)、anchorFit はそこに収まる半分の大きさ。anchors は入っている数
struct WeaponShapeGrid {
	std::string key;
	GimmickBounds bounds;
	GimmickCore core;
	Vec lo{};
	float cell = 1;
	int nx = 0, ny = 0, nz = 0;
	std::vector<uint8_t> fill, part;
	std::array<Vec, 3> anchor{};
	std::array<float, 3> anchorFit{};
	int anchors = 0;
	// (F5) 箱ごとの部品の番号 (pieces の番号 + 1。0 は空) と、部品ごとの動き (SdfMotion の値) と支点 (右側の部品の座標)
	struct Piece {
		uint8_t motion = 0;
		Vec pivot{};
	};
	std::vector<uint8_t> piece;
	std::vector<Piece> pieces;
	// (H3) 姿の型紙の名前 (空なら型紙を使っていない) と、形の決まりのために部品にしなかった物の数
	std::string motif;
	int motifDrops = 0;
	// (J2) 土台に半分沈めて並べる本物のモデル: 3 つの中の番号・場所 (形の座標)・向き (axes[m] が物の場の向き m の世界の向き)・
	// 物の場の座標から形の座標への倍率・左右に映した物か・紋章か (作り方は Chrono/MotifShape.h)
	struct Model {
		uint8_t item = 0;
		Vec pos{};
		std::array<Vec, 3> axes{Vec{1, 0, 0}, Vec{0, 1, 0}, Vec{0, 0, 1}};
		float scale = 1;
		bool mirrored = false, emblem = false;
		// 進むと回る物か・回る支点 (形の座標。横 (x) 向きの軸がここを通る)・回る半径 (形の座標)
		bool spin = false;
		Vec pivot{};
		float radius = 0;
		// (スライムの型に置く物) いっしょに動く部品 (pieces の番号。-1 は部品の動きなし。部品の動きで場所と向きを回す)・
		// raw なら pos に置くのは物のモデルの点 at (モデルそのものの座標)。でなければ物の範囲の真ん中
		int piece = -1;
		bool raw = false;
		Vec at{};
	};
	std::vector<Model> models;
	// 目の所 (体の中の、目の高さの真ん中の点。形の座標)。hasEye が無ければ、目は形の外の箱から置く
	Vec eye{};
	bool hasEye = false;
	// 目の代わりに口 (怪物の形): eye の点を、目ではなく口の中の暗いかたまりにする
	bool mouth = false;
	// 液体の粒子の密度の倍率: ふつうより大きな形 (組み立てキットの乗り物) は、同じ数の粒子で広い形を埋めるので密度を下げる
	// (下げないと粒子が普段の間隔に固まって、液体の表面ができない)
	float density = 1;
	int PieceAt(Vec p) const;

	bool Inside(Vec p) const;
};
std::vector<WeaponShapeGrid>& WeaponShapeGrids();
const WeaponShapeGrid* WeaponShapeOf(int shape);
GimmickBounds GimmickShapeBounds(int shape);
// 変形武器の形の姿勢: 部品ごとの動き (はばたく: roll・回る: spin・縮む/弾む: tip・ゆらぐ: pitch) のあとに、
// 形全体の反動 (squash: 前後に縮んで横に広がる) と大きさ (scale。床の高さ 0 を中心に)
Vec WeaponShapePose(int shape, Vec p, const GimmickPose& pose);
// 部品を決めて姿勢をつける (その点の箱の部品ではなく piece の動き。-1 なら部品の動きなし)。形に置いた物のモデル用
Vec WeaponShapePoseAs(int shape, int piece, Vec p, const GimmickPose& pose);
bool GimmickInside(int shape, Vec p);
GimmickCore GimmickShapeCore(int shape);
// 物の大きさ (半分の幅) の上限と、芯から散らす幅 (形の倍率をかける前)
inline constexpr float GimmickMealSize = .7f, GimmickMealSpread = .45f;

// ---- 道をたどる (液体・紙飛行機・ボウリング) ----
float GimmickPathLength(const std::vector<Vec>& path);
// 道の上の距離 s の点と、その区間の向き
Vec GimmickPathPoint(const std::vector<Vec>& path, float s, Vec* direction = nullptr);
// 道の向きの水平の成分 (真上へ登る区間は前後の区間の水平の向きを使う)
Vec GimmickPathHeading(const std::vector<Vec>& path, float s);

// ---- 時間と速さ ----
// 変形にかける時間 (形へ寄せきるまで) と、元の体へ戻る時間
inline constexpr float GimmickFormTime = .35f;
// 液体をつたう速さ・紙飛行機の速さ・ボウリングの玉の速さ (1 秒に進む長さ)
inline constexpr float GimmickFlowSpeed = 78, GimmickPlaneSpeed = 95, GimmickBallSpeed = 190;
// 紙飛行機をスティックでずらせる幅 (道の左右)
inline constexpr float GimmickPlaneSteer = 16;
// だるま落とし: 胴の輪の数・狙いの上下の 1 往復の時間・撃ってから当たるまでの時間・成功で出る小物の数
inline constexpr int GimmickDarumaDiscs = 5;
inline constexpr float GimmickAimPeriod = 1.6f, GimmickShotTime = .18f;
// 狙いの高さ (0 が一番下の輪の真ん中、1 がだるまの頭の真ん中)。上下に往復する
float GimmickAim(float clock);
// 狙いの高さから当たる物を決める: 0..discs-1 は胴の輪 (下から)、discs は頭
inline int GimmickAimTarget(float aim, int discsLeft) {
	return std::clamp(int(std::floor(aim * float(discsLeft) + .5f)), 0, discsLeft);
}
// ドミノが次々に倒れる間隔と、1 枚が倒れきる時間・倒れて止まる角度
inline constexpr float GimmickDominoStep = .085f, GimmickDominoFall = .2f, GimmickDominoRest = 1.2f;
// ボウリング: 玉の通り道のピンは直接倒れ (玉の半径の hitShare 倍 + ピンの半径の幅)、倒れたピンは
// 当たった側の外へ向かって後ろのピンを倒す。真ん中を通せばストライク、端を通すと数本しか倒れない。
// ピンの位置は道の上の 2 次元 (x 前・z 横)、lateral は玉の横の位置
inline constexpr float GimmickPinHitShare = .6f, GimmickPinChain = 1.3f;
std::vector<bool>
    GimmickPinsDown(const std::vector<Vec>& pins, float lateral, float ballRadius, float pinRadius, float spacing);
// ヘリコプター: 足元までこの高さ (体の大きさの倍率をかける前) より上で落ち始めたらなる。降りる速さの上限と回転翼の速さ
inline constexpr float GimmickHeliDrop = 9, GimmickHeliFall = 16, GimmickHeliSpin = 20;
inline bool GimmickHeliStarts(float drop, float scale, float fallSpeed, bool grounded) {
	return !grounded && fallSpeed < 0 && drop > GimmickHeliDrop * scale;
}
// ---- 坂の町: こいのぼりで滑空・電線をつたう (単位は 1m = 6) ----
// こいのぼり: 竿を登る時間・飛び出す速さ・ふだんの速さ・遅い/速い上限・下へ引く力・速さを戻す強さ・ふだん下がる速さ・
// 向きを変える速さ (ラジアン/秒)・機首の角度 (何もしない/押し下げ最大/引き上げ最大)・機首を寄せる速さ・飛び出した高さより上へ行ける高さ
inline constexpr float GlideClimbTime = .7f, GlideLaunchSpeed = 90, GlideCruise = 78, GlideMinSpeed = 40,
                       GlideMaxSpeed = 150, GlideGravity = 58.8f, GlideDrag = .35f, GlideSink = 2.4f, GlideTurn = 1.15f,
                       GlidePitchRest = -.08f, GlidePitchDive = -.6f, GlidePitchClimb = .38f, GlidePitchRate = 3,
                       GlideCeiling = 60;
// 機首の角度 (スティックの前後 forward: 前へ倒すと下を向いて速くなり、手前へ引くと上を向いて速さと引き換えに上がる)
float GlidePitchFor(float forward);
// 1 フレーム進める: 機首が下を向くほど速くなり、上を向くほど遅くなる。遅すぎると機首が下がる。上下の速さは機首の向きと、ふだん下がる分
float GlideSpeedStep(float speed, float pitch, float dt);
inline float GlideRise(float speed, float pitch) {
	return speed * std::sin(pitch) - GlideSink;
}
// 電線: 柱を登る時間・電線を走る速さ・たるみ (長さに対する割合)・電柱の高さに対する電線の高さ (電柱の先より少し上: 柱の上で電気の玉が電柱に隠れないように)・登れる輪の半径・つなぐ電柱の最大の間隔・別の道の電柱とつなぐ最大の間隔 (m)
// カメラ: 映す範囲を普段の何倍に広げるか・その最小 (体の大きさの倍率をかける前)・進む向きの先を見る距離・先を見る向きが進む向きへ回る速さ
inline constexpr float WireCameraPull = 2.4f, WireCameraLeast = 12, WireCameraAhead = 10, WireCameraTurn = 4;
inline constexpr float WireClimbTime = .45f, WireSpeed = 150, WireSag = .035f, WireHeight = 1.04f,
                       WireRingRadius = 2.6f, WireSpan = 60, WireBridge = 40;
// 電線の上の点 (t は 0〜1。真ん中ほど下がる)
Vec WirePoint(Vec a, Vec b, float t);
// 分かれ道で進む電線を選ぶ: 行きたい向き (水平) に一番近い電線。近い物が無ければ -1
int WireChoose(const std::vector<Vec>& directions, Vec wish, float least = .35f);
// ---- 坂の町: おみこしとこま (単位は 1m = 6) ----
// おみこし: 担いでいる時間・歩く速さ (ふだんの何倍)・わっしょいの間隔 (秒)・跳ねる高さ (体の大きさの倍率をかける前)・
// 子分の数・子分を出す間隔・子分が探す距離 (体の大きさの倍率をかける前)・子分の走る速さ (同)・体に戻ったとみなす距離 (同)・使った後に休む時間・
// 子分があえて遠くの物を取りに行くときの、探す距離に対する近い側の端 (この割合より遠い物から選ぶ。無ければ一番遠い物)
inline constexpr float MikoshiTime = 14, MikoshiPace = .85f, MikoshiBeat = .62f, MikoshiHop = .55f, MikoshiSend = .1f,
                       MikoshiReach = 34, MikoshiRun = 28, MikoshiHome = 4, MikoshiRest = 6, MikoshiFar = .5f;
inline constexpr int MikoshiHelpers = 8;
// 子分の大きさ (体の大きさの倍率をかける前の半径)
inline constexpr float MikoshiHelperSize = .9f;
// わっしょいの跳ね (0〜1。拍の頭で地面、真ん中で一番高い)
float MikoshiBounce(float age);
// こま: 回っている時間・飛び出す速さ (体の大きさの平方根をかける)・跳ね返るたびに速くなる倍率と上限 (飛び出す速さの何倍)・
// 平らな所で遅くなる割合 (毎秒)・坂で速さが変わる強さ・スティックで曲がる速さ (ラジアン/秒)・これより遅いと倒れる (飛び出す速さの割合)・
// 見た目の回る速さ (ラジアン/秒)・体の大きさに対して当たりを調べる半径 (倍率をかける前)・使った後に休む時間
inline constexpr float KomaTime = 11, KomaLaunch = 75, KomaBounceGain = 1.06f, KomaMaxGain = 1.7f, KomaFriction = .04f,
                       KomaSlope = 40, KomaSteer = 1.3f, KomaFallSpeed = .35f, KomaSpin = 7, KomaReach = 2.6f,
                       KomaRest = 4;
// 壁の向き normal で跳ね返った向き (水平)
Vec KomaReflect(Vec heading, Vec normal);
// ---- 坂の町: 消火栓の放水 (DevourHose.cpp。水は GPU 流体の消火栓の水で、速さと重さは SlimeHydrantRules.h と同じ) ----
// 放水できる時間・1 秒に出す水の粒の数・狙いを探す距離 (m ではなく単位)・水が当たる範囲の半径 (体の大きさの平方根をかける)・
// 引き寄せる物が飛んでくる速さ・1 回に引き寄せる数と間隔・押し流す坂の傾きの下限・水の向きと坂の下りの向きのそろい (内積の下限)・
// 押し流す物の速さの上限と、坂で速くなる強さ・止まる速さ・押し流せる大きさ (覆える大きさに対する倍率)・使った後に休む時間
inline constexpr float HoseTime = 12, HoseRate = 5200, HoseSplash = 22, HosePullSpeed = 55, HosePullEvery = .12f,
                       HoseWashSlope = .06f, HoseWashAlign = .15f, HoseWashMax = 42, HoseWashAccel = 160,
                       HoseWashStop = 2.5f, HoseWashSize = 1.6f, HoseRest = 5;
inline constexpr int HosePullCount = 2, HoseWashLimit = 60;
// 扇: 1 つの口から扇に広げる水の筋の数・扇の半分の開き (ラジアン)・筋ごとの速さのばらつき (外の筋ほど遅い)
// 地面の高さの表: 1 辺のマスの数・1 マスの幅 (単位)・作り直す間隔 (秒)・中心がこれだけ動いたら作り直す (マス)
inline constexpr int HoseFanLanes = 9, HoseTerrainCells = 128;
inline constexpr float HoseFanHalf = .45f, HoseFanSlow = .12f, HoseTerrainCell = 3, HoseTerrainEvery = .5f,
                       HoseTerrainShift = 8;
// 狙いへ届く 2 つの弧 (低い弧と高い弧) の初速と飛ぶ時間。届かなければ false
bool HoseLaunch(Vec origin, Vec target, bool high, Vec& velocity, float& flight);
// 狙い (肩越しのカメラの照準の先): 始めの距離と一番近い距離 (体の大きさの平方根をかける)・一番遠い距離 (水が 45 度で届く 259 の少し内側)
inline constexpr float HoseAimStart = 30, HoseAimLeast = 10, HoseAimMost = 230;
// カメラ: 戦闘の消火栓の肩越しの位置から、さらに上げる高さと右へ寄せる幅 (体の大きさをかける)
inline constexpr float HoseCameraLift = 2.2f, HoseCameraSide = 1.2f;
// 絵の具: 塗った色と同じ色の物を飲むと増える量の倍率
inline constexpr float GimmickPaintBonus = 1.5f;
inline bool GimmickSameColor(float r0, float g0, float b0, float r1, float g1, float b1) {
	return std::abs(r0 - r1) + std::abs(g0 - g1) + std::abs(b0 - b1) < .12f;
}
} // namespace Game::Chrono
