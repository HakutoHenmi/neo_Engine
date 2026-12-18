// ChronoSystemTypes.h
// ChronoSystem が持つデータの型 (スライム・吸収・ギミック・チャレンジ・武器づくり・結果画面)。
#pragma once
#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include "ISystem.h"
#include "../Chrono/ChallengeRules.h"
#include "../Chrono/MotifRules.h"
#include "../Chrono/DevourGimmickRules.h"
#include "../Chrono/DevourSpillRules.h"
#include "../Chrono/RoomRules.h"

namespace Game {
// 坂の町のギミックの様子 (確認用): 種類 (6 こいのぼり・7 電線)・輪の中心・付いている物の見た目・その柱の生きている電線の数・使えなくなったか
struct TownGimmickView {
	int kind = -1;
	Chrono::Vec at{};
	uint32_t anchor = 0xffffffffu;
	int edges = 0;
	bool done = false;
};

// 手応えの設定 (ヒットストップ秒・揺れの秒・揺れの大きさ・揺れの速さ・振動の重い側・軽い側・振動の秒)
struct LifeImpactSpec {
	float stop = 0, shakeTime = 0, shake = 0, frequency = 14, low = 0, high = 0, rumble = 0;
};

// 体の中に見えたまま溶けていく物 (小物の見た目・体の中心からのずれ・経過時間・体に収める縮小)
// dir は体の中心から見た向き (飲んだ方向)、now は今の深さ (1 で表面)、lift は前の物の外へ積む量 (体の半径が単位)。古い順に並ぶ
struct DevourMeal {
	uint32_t visual = 0xffffffffu;
	Chrono::Vec dir{}, tint{};
	float age = 0, fit = 1, radius = 1, now = 1, lift = 0;
	bool orb = false;
};

// 最後の飲み込みからの時間とその重さ (体のつぶれとカメラの引きに使う)
struct DevourGulp {
	float age = 1, weight = 0;
};

// 掃除機: 飛んでくる途中の物 (小物の番号・吸い始めた位置・経過時間)・次に吸い込むまでの時間・吸い込んでいるか
// (触れて飲み込む物は体の中心へ、掃除機で吸う物は吸い口へ飛ぶ)
struct DevourSuck {
	size_t index = 0;
	Chrono::Vec from{};
	float age = 0, flight = .3f;
	bool toBody = false;
	// 掃除機: 吸い口に着いてから、柄とホースの中を通って本体へ入るまでの秒 (flight に含む。0 なら通らない)
	float tube = 0;
};

// 動く物: 道をたどる物 (points が 2 点以上) と、その場で踊る物。index は life_.props の番号 (最初の更新で探す)
// frontZ: 道をたどる物の正面が +z (猫など。ほかは +x の車や犬)
struct DevourMover {
	uint32_t visual = 0;
	int index = -1;
	std::vector<Chrono::Vec> points;
	float speed = 0, phase = 0, age = 0, sway = 0, hop = 0, baseY = 0, baseYaw = 0;
	bool frontZ = false;
};

// 漫画の描き文字: 飲み込んだ所や、ぶつかった所に出して飛び散らせる。kind は 0 飲む音・1 ぶつかる音・2 小さくなった印 (青い下矢印と暗い影)
struct DevourPop {
	Chrono::Vec at{};
	std::string text;
	float age = 0, weight = 0;
	int kind = 0;
	float seed = 0;
};

// 体から飛び出して、弧を描いて落ちる物 (着地すると拾い直せる)
struct DevourFly {
	size_t index = 0;
	Chrono::Vec from{}, to{}, last{}, rotate{};
	float age = 0, time = .7f, height = 0, spin = 0;
};

// ---- 部屋のギミック (DevourGimmick.cpp。種類ごとの動きは DevourGimmickKinds.cpp): 床の輪の中で変形キーを押すと、体が道具の形になって決まった動きをする ----
// parts は動かす見た目 (だるまの輪・ドミノ・ピン)、partProps はその物の番号、partRadius は止めている間の本当の大きさ。
// rewards は成功したときにばらまく物 (最初は隠しておく)。link は液体の道の反対側の端
struct DevourGimmick {
	Chrono::GimmickKind kind = Chrono::GimmickKind::Paint;
	Chrono::Vec at{};
	float radius = 16, minCm = 6;
	Chrono::Vec face{0, 0, 1};
	std::string name;
	std::vector<Chrono::Vec> path;
	std::vector<uint32_t> parts;
	std::vector<int> partProps;
	std::vector<float> partRadius, partAge;
	std::vector<Chrono::Vec> partBase, partRotate;
	std::vector<uint32_t> rewards;
	std::vector<int> rewardProps;
	Chrono::Vec burstAt{};
	uint32_t extra = 0xffffffffu;
	Chrono::Vec extraBase{}, extraRotate{};
	std::vector<Engine::Vector4> colors;
	std::vector<Chrono::Vec> spots;
	int link = -1, state = 0, hits = 0, pending = -1;
	float clock = 0, wobble = 0, scale = 1;
	bool done = false, reversed = false;
	uint32_t ring = 0xffffffffu, sign = 0xffffffffu;
	// 坂の町: anchor はそのギミックが付いている物 (電柱・こいのぼり) の見た目と物の番号。飲まれると使えなくなる。
	// quiet は作動範囲の膜を、範囲に入ったときだけ出す (電柱は数が多い)。clearArea が false なら範囲の中の物を押し出さない。wireNode は電線の柱の番号
	uint32_t anchor = 0xffffffffu;
	int anchorProp = -1, wireNode = -1;
	bool quiet = false, clearArea = true;
	// 使った後に休む残り時間 (おみこし・こま。0 になるまで乗れず、膜も出さない)
	float rest = 0;
	// 坂の町の膜の形: 縁の下の端を地面の高さに合わせた膜を、どの位置と半径で作ったか (違えば作り直す)。curtainSlot は gimmickCurtains_ の番号 (-1 は平らな共通の膜)
	Chrono::Vec curtainAt{0, -1e9f, 0};
	float curtainRadius = 0;
	int curtainSlot = -1;
};

// 乗っている間の状態: どのギミックか・体の形・時間・道の上の距離・横のずれ・形の姿勢 (今と前のフレーム)
// (坂の町: speed はこいのぼりの速さ、node と edge は電線のいる柱と走っている電線、edgeFrom はその電線のどちらの端から来たか)
struct GimmickRide {
	int index = -1, shape = 0;
	float age = 0, s = 0, length = 0, lateral = 0, release = -1;
	Chrono::Vec anchor{}, heading{0, 0, 1}, from{};
	Chrono::GimmickPose pose{}, previous{};
	bool fired = false;
	float speed = 0, top = 0;
	int node = -1, edge = -1, edgeFrom = -1;
	Chrono::Vec look{0, 0, 1};
	// (おみこし・こま: bounces はこまが跳ね返った回数、beat はおみこしのわっしょいの数)
	int bounces = 0, beat = 0;
	// (消火栓: aim は地面の狙いの印)
	Chrono::Vec aim{};
};

// 武器づくりへの門 (部屋は Chrono::RoomExitGates、坂の町は slope_town.json の exitGates): くぐる向き (through) と口の横の向き (across)、
// 口をふさぐ白い積み木 (開くと崩れて飛ぶ: from は置いた所、velocity は飛ぶ速さ)、口をふさぐ敷地の番号。
// size は部屋の門 (Chrono::RoomExitGateOpen など) に対する大きさの倍率 (部屋は 1。坂の町はスライムが大きいので大きくする)
struct ExitGate {
	Chrono::Vec at{}, across{}, through{};
	float size = 1;
	// 口の幅・積み木の 1 辺・柱の高さ・くぐる所の奥行きの半分 (size 倍した値)
	float Open() const {
		return Chrono::RoomExitGateOpen * size;
	}
	float Block() const {
		return Chrono::RoomExitGateBlock * size;
	}
	float Height() const {
		return Chrono::RoomExitGateHeight * size;
	}
	float Mat() const {
		return Chrono::RoomExitGateMat * size;
	}
	std::vector<entt::entity> plugs;
	std::vector<Chrono::Vec> from, velocity;
	size_t plugLot = SIZE_MAX;
};
// ---- 最初のチュートリアル (DevourTutorial.cpp): ベッドの下では文字を出さず、置き方と手応えで進ませる。
// step が 0 以上の間は制限時間を止める ----
// step 0 左の通路の奥で曲がって 1 つ目を飲む・2 段差の大きさ (8cm) まで育つ・3 収納ケースを越えて出る (1 は使わない)
// (pageAge はページを出してからの秒、total は説明を開いてからの秒。時間のヒントの札で使う)
struct DevourTutorial {
	int step = -1, page = 0;
	float age = 0, clear = -1;
	float pageAge = 0, total = 0;
	// 迷っているかを測る秒: 何も飲んでいない・収納ケースの前にいる
	float sinceEat = 0, atCase = 0;
	// 曲がり角の壁の前で止まっている秒・通路の物をすべて飲んで大きさをそろえたか
	// cornerFix は全部飲んだときに足し引きした量 (確認用。置き方が合っていれば 0 に近い)
	float atGate = 0, cornerFix = 0;
	bool corridorDone = false;
	// 巻尺の旗を揺らす強さ (収納ケースにぶつかったとき 1、すぐ 0 へ戻る)
	float flagKick = 0;
	int eaten = 0;
	Chrono::Vec last{};
	// 案内の印: 赤い三角 (目標の真上か、画面の外なら画面の端)・キラッと光る印・移動のキーの絵 (最後の手段)。
	// alpha は出ている濃さ (なめらかに出して消す)。dir が 0 でなければ、下向きではなくその向き (部屋の中の向き) を指す
	// 三角 (曲がり角の目印)
	struct Mark {
		bool want = false;
		float alpha = 0, age = 0;
		Chrono::Vec at{}, dir{};
	} arrow, sparkle, key;
	// placeOnStart: 最初のフレームで体を収納ケースの上へ移す (部屋をチュートリアルなしで始めたとき)
	bool started = false, previousAdvance = true, placeOnStart = false;
};

// ---- 一度だけ出す説明 (時間のヒント・武器づくり・強化・積み木クラッシャー)。見たものは保存する ----
enum TutorialHint : int { HintTime = 1, HintCraft = 2, HintBoost = 4, HintBlocks = 8, HintGate = 16 };

// 武器づくりと積み木クラッシャーの説明: 出している説明 (TutorialHint、0 なら無し)・ページ・ページを出してからの秒・開いてからの秒
struct CoachState {
	int hint = 0, page = 0;
	float age = 0, total = 0;
};

// 水鉄砲の水: 銃口から当たる所まで伸びる液体の管
struct GimmickJet {
	Chrono::Vec from{}, to{};
	float age = 0;
};

// ---- 坂の町のギミック (DevourTownGimmick.cpp): こいのぼりで滑空・電柱を登って電線をつたう ----
// 電線の柱 (電柱の上の点・つながる電線) と電線 (両端の柱・見た目・使えるか)。電柱が飲まれると、その柱の電線は消える
struct WireNode {
	Chrono::Vec top{};
	uint32_t visual = 0xffffffffu;
	std::vector<int> edges;
};

// こいのぼりのワイヤーの辺 1 本 (両端の点・メッシュ・残っているか)
struct WireEdge {
	int a = -1, b = -1;
	uint32_t mesh = 0xffffffffu;
	bool alive = true;
};

// 建物 (背の高い大きな物) の足元と高さ: こいのぼりがぶつかる (飲まれた物はぶつからない)
struct TownSolid {
	float x0 = 0, z0 = 0, x1 = 0, z1 = 0, top = 0;
	uint32_t visual = 0xffffffffu;
	int prop = -1;
};

// 町を作るときに呼ぶ: 電柱 (見た目・足元・道の番号と道の上の順番) をつないで電線を張り、柱ごとに登る輪を置く。こいのぼりごとに飛ぶ輪を置く
struct TownPole {
	uint32_t visual = 0xffffffffu;
	Chrono::Vec at{};
	float height = 0;
	int road = -1, order = 0;
};

// 坂の町の空をすべる物 1 つ (見た目・位置・高さ)
struct TownGlider {
	uint32_t visual = 0xffffffffu;
	Chrono::Vec at{};
	float height = 0;
};

// ---- 消火栓の放水 (DevourHose.cpp): 消火栓に変形して、画面の真ん中へ GPU 流体の水を撃つ。
// 平らな所で当たった物はこちらへ飛んできて飲める。坂の下りへ撃つと、当たった物は坂を流れ落ちて下に溜まる。霧と虹が出る ----
// 押し流している物 (物の番号・速さ・時間)・霧の粒 (位置・速さ・大きさ・時間・寿命・模様の種)
struct HoseWash {
	int prop = -1;
	Chrono::Vec velocity{};
	float age = 0, roll = 0;
};

// 放水の霧の粒 1 つ (位置・速さ・大きさ・寿命)
struct HoseMist {
	Chrono::Vec at{}, velocity{};
	float size = 1, age = 0, life = 1, seed = 0;
};

// 放水の状態: 撃っているか・ノズルと着弾点・水を出す端数・引き寄せる間隔・水を描く範囲 (流体の範囲に入れる球)・
// 水の床を保つ残り時間 (地面に落ちた水が消えるまで)・虹の濃さ・音の間隔
struct HoseState {
	bool spraying = false, washing = false;
	Chrono::Vec nozzle{}, impact{}, flow{}, plane{};
	float budget = 0, pullClock = 0, floorHold = 0, rainbow = 0, talk = 0, sound = 0;
	std::vector<Chrono::Vec> arc;
	std::vector<HoseWash> washes;
	std::vector<HoseMist> mist;
	// 扇の両端の水の道・扇の水が落ちる所 (左から右)・水がある所 (GPU から読み戻した水の粒の場所。流体を描く範囲に入れる)・
	// 地面の高さの表の中心と作り直す時間・高い弧で撃っているか
	std::vector<Chrono::Vec> arcLeft, arcRight, lanes, water;
	Chrono::Vec terrainCenter{};
	float terrainClock = 0;
	bool lob = false;
};

// おみこしの子分: 体から飛び出して小物を取りに行き (phase 0)、担いで戻る (phase 1)。戻ったら飲む
struct MikoshiHelper {
	int prop = -1, phase = 0;
	Chrono::Vec at{}, from{};
	float age = 0, seed = 0;
};

// 高い所から落ちたときのヘリコプター (DevourHeli.cpp): 回転翼を回してゆっくり降りる
struct DevourHeli {
	bool active = false;
	float age = 0;
	Chrono::GimmickPose pose{}, previous{};
};

// 部屋のこぼれた液体の粒子 (DevourSpill.cpp)。visible は近くて動かし・描いているか
struct DevourSpillFlow {
	// こぼれた液体の粒 1 つ (位置・速さ・半径・流れの段階)
	struct Drop {
		Chrono::Vec at{}, velocity{};
		float radius = 1, age = 0, speed = 0, lane = 0;
		int phase = 0;
		uint32_t serial = 0;
	};
	Chrono::SpillKind kind = Chrono::SpillKind::Honey;
	Engine::Vector4 color{1, 1, 1, 1};
	Chrono::Vec source{}, edge{}, foot{}, pool{}, out{}, side{}, low{}, high{};
	float emit = 0;
	uint32_t serial = 0, seed = 1;
	bool visible = false, warmed = false;
	std::vector<Drop> drops;
};

// 大きい物を飲んで育ったときの水しぶき (DevourGrowth.cpp。体の流体とは別に、しずくはメッシュ・霧は四角で描く)。
// kind は 0 しずく・1 細かい飛沫・2 地面のぬれ跡・3 霧。age が負の間はまだ出ていない。drag は空気の抵抗 (1 秒あたり)。
// wait は飛び散るまでの残り (待っていなければ -1)
struct GrowDrop {
	Chrono::Vec at{}, velocity{};
	float radius = .1f, age = 0, life = 1, ground = 0, gravity = 10, drag = 0, phase = 0;
	int kind = 0;
};

// 体が大きくなるときに飛ぶしぶき (粒の列・待ち時間・大きさ)
struct GrowSplash {
	std::vector<GrowDrop> drops;
	float wait = -1, cool = 0, size = 0;
};

// スライムが通った所のぬれ跡 (DevourGrowth.cpp)。古い順に並び、時間がたつと薄れて古い順に消える
struct WetMark {
	Chrono::Vec at{};
	float radius = 1, yaw = 0, seed = 0, age = 0;
};

// バネ: 跳んでいる間の出発点・着地点・経過時間・全体の時間・高さと、次に跳べるまでの時間
struct DevourHop {
	bool active = false, landed = false;
	Chrono::Vec from{}, to{};
	float age = 0, time = 1, height = 0;
	bool step = false;
};

// ---- 変形チャレンジ (DevourBattle.cpp・DevourBattleUpdate.cpp・DevourBattleDraw.cpp。能力は BattleAbility.cpp): 吸収のあと、残り時間で吸収した物を使ってチャレンジに挑む。結果画面からチャレンジだけやり直せる ----
// (Craft は変形武器を作る画面。チャレンジの始まりの演出の前)
enum class BattleStep { None, Craft, Intro, Fight, Over };

// 戦闘に持ち込んだ物 1 つ (見た目・名前・増える量・半径)
struct BattleItem {
	uint32_t visual = 0xffffffffu;
	std::string id;
	float gain = 0, radius = 1;
};

// stun は止まっている残りの秒 (ビー玉で転んだなど)
// 置いた物 (ビー玉・積み木の塔・ドミノ・絵の具の床・ぬいぐるみ)。kind は能力、index はドミノの何枚目か
struct BattlePlaced {
	Chrono::BattleAction kind = Chrono::BattleAction::Marbles;
	Chrono::Vec at{}, dir{}, velocity{};
	float age = 0, life = 1, radius = 1, size = 1, power = 1, itemRadius = 1;
	uint32_t visual = 0xffffffffu, target = 0;
	int index = 0;
	bool landed = false, done = false;
	Engine::Vector4 color{1, 1, 1, 1};
};

// 投げた物・飴玉・水の粒 (style 0 物・1 飴玉・2 水。水は描かない)
// mode は飛び道具の飛び方 (Chrono::BattleAction の Coin〜Pierce。Throw ならふつうに投げる)。by は撃った能力 (衝撃の数え方)。hits は残りの当たれる数、hit は当てた相手 (同じ相手に続けて当てない)
struct BattleShot {
	Chrono::Vec at{}, velocity{};
	float radius = 1, damage = 1, age = 0, push = 1, life = 3, size = 1, hitCool = 0, spin = 0;
	uint32_t visual = 0xffffffffu;
	int style = 0, hits = 1;
	Chrono::BattleAction mode = Chrono::BattleAction::Throw;
	Chrono::BattleAction by = Chrono::BattleAction::Throw;
	std::vector<uint32_t> hit;
	// 変形武器の弾 (WeaponFusedShot.cpp の TickFusedShot で進める): 性質のレベル・床を転がっているか・分かれたか・残りの跳ねる数と跳び移る数・
	// 吸い寄せの時計・威力の倍率・戻り始めたか
	bool fused = false, rolling = false, split = false, returning = false;
	// 戻る: 今の往復のあと、もう一度飛んでいく回数
	int trips = 0;
	Chrono::FuseLevels lv{};
	int bounces = 0, chain = 0;
	float pulse = 0, power = 1;
	// 1 回の当たりで巻き込める積み木の数 (強化の大きさで増える。回る・罠・雪だるまは数の制限なし)
	int touch = 1;
	// 撃ち方 (FusePattern)。衛星: 体のまわりの角度と半径。挟み撃ち: 曲がる速さ (ラジアン/秒)。
	// 槍はまっすぐ (重力なし)、降り注ぎは真下へ落ちる、罠は止まって相手を待つ
	Chrono::FusePattern pattern = Chrono::FusePattern::Single;
	float orbitAngle = 0, orbitRadius = 0, curve = 0;
	// 作る画面の見本の弾 (見本の窓に収まるよう縮めて飛ばし、見える大きさだけ戻してある)
	bool demo = false;
	// 雪だるま: 撃ったときの半径・くっつけた積み木の数とその色 (弾のまわりに描く。多すぎないよう決まった数まで)
	float baseRadius = 0;
	int stuck = 0;
	std::vector<Engine::Vector4> stuckColors;
	// 完全版 飛行機の拡散弾: 重力なしで撃った向き (下向きも) へまっすぐ飛び、地面に着いたら終わる
	bool aerial = false;
};

// 重ねたひび: 当てた所から隣の積み木へ走るひび (今の所・あと割る数・次へ走るまでの秒・当たり)
struct CrackRun {
	Chrono::Vec at{};
	int left = 0;
	float wait = 0, damage = 0;
};

// 完全版 消防車の放水の粒 (流体ではなく、軽い粒を球で描く): 位置・速さ・経った秒・残る秒・大きさ・地面で弾けたしぶきか
struct WaterDrop {
	Chrono::Vec at{}, velocity{};
	float age = 0, life = 1, size = .3f;
	// (fire: ドラゴンの炎の粒)
	bool splash = false, fire = false;
};

// 袋: 準備フェーズで吸収した物の種類ごとの山。absorbed は吸収した数 (引く重み)、items は残り
struct BattleBag {
	std::string id;
	Chrono::BattleAction action = Chrono::BattleAction::Throw;
	int absorbed = 0;
	std::vector<BattleItem> items;
	// 大きい物か (2 つ目の性質を持つ。Chrono::FuseBigItem。変形武器を作る画面を開くときに決める)
	bool big = true;
};

// 拾ったときに出す文字 (画面のその位置に浮かべる)
struct BattlePop {
	Chrono::Vec at{};
	std::string text;
	float age = 0;
	Engine::Vector4 color{1, 1, 1, 1};
};

// 戦闘の当たったときの光 (位置・半径・寿命・色)
struct BattleFx {
	Chrono::Vec at{};
	float radius = 1, age = 0, life = .4f;
	Engine::Vector4 color{1, 1, 1, 1};
};

// 衝撃を受ける相手 (チャレンジの物)。id は相手ごとに違う番号、big は重い物、stopped は止まっている
enum class BattleTargetKind : uint8_t { Block };

// 積み木クラッシャーの積み木 (at は中心)。fragile はひびの残りの秒、painted は色ぬりされた、falling は下が無くなって落ちている、loose は吸い寄せられて滑っている
struct ChallengeBlock {
	uint32_t id = 0;
	// (home はデバッグ実験室で積み木を戻す元の場所)
	Chrono::Vec at{}, velocity{}, home{};
	float size = 1, hp = 1, maxHp = 1, fragile = 0, burn = 0, burnDps = 0, burnTick = 0, flash = 0, tint = 0;
	Chrono::BlockType type = Chrono::BlockType::Normal;
	// 普通の積み木の色の番号 (-1 は id から決める。BlockSpot::color)
	int color = -1;
	bool alive = true, painted = false, falling = false, loose = false;
};

// 全部の能力 x チャレンジの効き方の実測 (--challenge-matrix。ChallengeMatrix.cpp)。trial は今の試し (場面 x (何もしない + 44 能力))
struct MatrixResult {
	int scenario = 0, action = -1, a = 0, b = 0, c = 0;
	float time = 0;
	bool self = false;
};

// チャレンジの組み合わせを順に試すテストの状態 (何番目か・経過時間・結果)
struct ChallengeMatrixState {
	bool active = false, used = false, walk = false;
	int trial = -1;
	float clock = 0;
	std::vector<MatrixResult> results;
};

// 壊れた積み木のかけら (飛んで落ちて消える)
struct ChallengeDebris {
	Chrono::Vec at{}, velocity{}, spin{};
	float size = 1, age = 0, life = 1.2f;
	Engine::Vector4 color{1, 1, 1, 1};
};

// 戦闘の衝撃を受ける相手 1 つ (種類・番号・位置・半径・重いか)
struct BattleTarget {
	BattleTargetKind kind = BattleTargetKind::Block;
	uint32_t id = 0;
	Chrono::Vec at{};
	float radius = 1;
	bool big = false, stopped = false;
};

// 同じ衝撃 (source) が同じ相手に続けて当たらないための残りの秒
struct BattleImpactMemo {
	uint32_t source = 0, target = 0;
	float left = 0;
};

// 変形武器 (WeaponCraft.cpp。規則は Chrono/WeaponCraftRules.h): 名前・材料 (枠の順の物と技)・入っている枠の数・形の番号・
// 性質のレベル (3 つの物の性質の合計)・強化の点 (弾数・威力・連射)・次に撃てるまでの秒
struct BattleWeapon {
	std::string name;
	std::array<std::string, Chrono::CraftParts> ids;
	std::array<Chrono::BattleAction, Chrono::CraftParts> actions{};
	// 部品ごとの大きい物か (2 つ目の性質を持つ。BattleBag::big)
	std::array<bool, Chrono::CraftParts> big{true, true, true};
	std::array<BattleItem, Chrono::CraftParts> items;
	int filled = 0, shape = 0;
	// 組み立てキットの完全版の特別仕様: 0 なし・1 飛行機 (ホバリング飛行と拡散弾)・2 消防車 (放水)
	int special = 0;
	// ロボットの腕のパンチ (撃つたびに前を殴る): 0 なし・0.5 腕だけ・1 完全版
	float punch = 0;
	Chrono::FuseLevels lv{};
	std::array<int, Chrono::CraftBoostCount> points{};
	// 強化の上限の点 (ステージで決まる)
	Chrono::CraftCaps caps = Chrono::CraftDefaultCaps;
	float cool = 0;
	// 連なり撃ち: 残りの数と次の 1 発までの秒。体当たりの次までの秒
	int burstLeft = 0;
	float burstClock = 0, bodyHitClock = 0;
	// 連打で出す撃ち方: 待ちの間に押した分を覚えている残りの秒
	float tapBuffer = 0;
};

// 作る画面で入れた材料: 袋の番号・強化 (負なら枠)
struct CraftPick {
	int bag = -1, boost = -1;
};

// 作る画面: 材料 (袋を大きい順に並べた写し)・袋ごとの使った数・入れた材料 (入れた順)・今の強化と升・開いてからの秒・自動で決めるまでの秒 (負なら自動にしない)
struct CraftState {
	std::vector<BattleBag> bags;
	std::vector<int> used;
	std::vector<CraftPick> picks;
	int boost = 0, cursor = 0;
	float age = 0, hold = -1;
	// 入力を受け始めたか・開いてから何も押していない秒 (成長の間の連打が材料選びに漏れないよう、手が止まるまで待つ)
	bool inputReady = false;
	float inputQuiet = 0;
	// 入れられなかったときの知らせ (最大になった強化など) と、出してからの秒
	std::string notice;
	float noticeAge = 99;
	// 段階: 0 材料を 3 つ選ぶ・1 残りの物を cm (大きさ) に変える演出・2 cm を強化に割り振る。段階に入ってからの秒
	int step = 0;
	float stepAge = 0;
	// cm (決定したときに残りの物を変えた量。1 点 = 1cm) と、強化ごとに入れた量
	int energy = 0;
	std::array<int, Chrono::CraftBoostCount> alloc{};
	// ＋− の長押し: 押している行と向き・押している秒・速く入れる分の貯め。レベルが上がった光の秒 (行ごと)
	int holdRow = -1, holdDir = 0;
	float holdTime = 0, holdCarry = 0;
	std::array<float, Chrono::CraftBoostCount> levelFlash{99, 99, 99};
	// cm を残したまま「挑戦」を押した (もう一度押すと始まる)
	bool warned = false;
	// 文字を使わない誘導: 性質ごとに、レベルが上がってからの秒と、そのとき入れた枠 (札の性質の印が枠から飛んでくる)・
	// 前のフレームのレベル
	std::array<float, Chrono::FuseTraitCount> traitPop{};
	std::array<int, Chrono::FuseTraitCount> traitFrom{}, traitSeen{};
	// 材料を入れ替えずにいる秒 (長いと「おまかせ」が揺れる)・入れた数が前のフレームと変わったか見る数・
	// 材料がそろってから / cm を使い切ってからの秒 (「決定」「これで挑戦」が跳ねて呼ぶ)
	float idle = 0, readyAge = 0, spentAge = 0;
	int idlePicks = 0;
	// ＋で入れた cm が巻尺の先から強化の行へ飛ぶ玉 (行と、飛び始めてからの秒)
	struct Flight {
		int row = 0;
		float age = 0;
	};
	std::vector<Flight> flights;
	// cm を残したまま「これで挑戦」を押したときの確認の窓: 出てからの秒 (負なら出ていない) と、選んでいるボタン
	// (0 割り振る・1 挑戦する)
	float ask = -1;
	int askPick = 0;
	// 材料選びで光らせている性質 (FuseTrait。-1 なら全部の物を普段どおり出す)
	int traitFilter = -1;
	// 割り振りで、札の説明を濃く残している性質 (X・Tab で順に切り替える。-1 なら無し。マウスを乗せた性質が先)
	int cardTrait = -1;
	// 見本の撃ち方: 見本の窓のスライムが、今の材料と強化で撃って見せる弾 (チャレンジの弾とは別に持ち、何にも効かない)・
	// 分かれてできた弾・撃つ時計 (撃つ間と休む間をくり返す)
	std::vector<BattleShot> demoShots, demoNewShots;
	float demoClock = 0;
	// 見本を撃っている形 (材料が変わったら、出ている弾を消して最初から)
	int demoShape = 0;
	// 形の見本: 今の材料で作った形の番号 (実際のスライムをこの形にして、見本の窓に映す)
	int previewShape = 0;
	// 見本の回し方: 横の角度・縦の角度 (ラジアン)・ドラッグ中か・前のマウスの位置・最後に手で回してからの秒
	// (手で回していないときは、ゆっくり自動で回る)
	float previewYaw = 0, previewPitch = .5f, previewIdle = 99;
	bool previewDrag = false;
	std::array<float, 2> previewMouse{};
	// 見本のカメラの位置・向き (CraftPreviewCamera が置く。背景の箱をこの向きに合わせて描く)・スライムの中心と大きさ
	Chrono::Vec previewEye{}, previewView{0, 0, 1}, previewCenter{};
	float previewRadius = 1, previewFloor = 0;
};

// 吸収のあとの戦闘 (武器づくりとチャレンジ) の状態全体
struct DevourBattle {
	BattleStep phase = BattleStep::None;
	// 吸収が終わったときの体と袋 (やり直しはここから)・吸収のランク・物のスロットの数
	Chrono::Vec startAt{}, startForward{0, 0, 1};
	float startMass = 0, unit = 1;
	int rank = 0;
	std::vector<BattleBag> startBag;
	// 今の袋
	std::vector<BattleBag> bag;
	float finalCm = 0, clock = 0, intro = 0, overAge = 0, cooldown = 0, guard = 0;
	// チャレンジ: 種類・コンボ (続いている数と、切れるまでの秒)・このチャレンジの時間 (移ったときの残り)・自己ベスト (始めたとき) と更新したか
	// 衝撃: 次に配る source の番号・今の能力の source・同じ相手に続けて当てないための記録・能力ごとの数 (確認用)
	uint32_t impactSerial = 1, abilitySource = 0;
	std::vector<BattleImpactMemo> impactMemo;
	Chrono::BattleImpactTally tally;
	// 全部の能力の衝撃を確かめる (--challenge-impact-check): 次に使う能力と、使うまでの秒
	bool impactCheck = false;
	int checkNext = 0;
	float checkClock = 0;
	// チャレンジの物: 積み木とかけら・配置の番号・壊した数 (種類ごと)
	std::vector<ChallengeBlock> blocks;
	std::vector<ChallengeDebris> debris;
	int blockPattern = 0;
	std::array<int, 3> broken{};
	// 積み木の街: 崖から落ちている体の下向きの速さ
	float fallSpeed = 0;
	// 進もうとしているのに動けない秒 (積み木の街ではまったときに、近くの空いた所へ出す: UnstickBlocksBody)
	float stuckTime = 0;
	// 積み木の街: 体の下の面の傾き (流体の床に渡す)
	Chrono::Vec groundSlope{};
	// 完全版 飛行機: 地面からの高さ (ホバリング)。完全版 消防車: 放水している残りの秒・水の粒・放水の当たりの番号
	float flyAlt = 0, flyClimb = 0, sprayLeft = 0;
	// 吹き出している物: 1 水・2 炎
	int sprayKind = 1;
	std::vector<WaterDrop> water;
	float sprayCarry = 0;
	uint32_t sprayRand = 12345;
	// 実測 (--challenge-matrix) と、配置を決めて作るときの番号 (負ならランダム)
	ChallengeMatrixState matrix;
	int forcedPattern = -1;
	// 変形武器: 作った武器・作り終えたか・作る画面・武器の形 (番号と見せる残りの秒)
	BattleWeapon weapon;
	bool crafted = false;
	CraftState craft;
	std::vector<BattleShot> newShots;
	// (weaponAge は武器の形になってからの秒)
	int weaponShape = 0;
	float weaponForm = 0, weaponAge = 0;
	// (F5) 武器の形の姿勢 (今と前のフレーム)・撃った反動の強さ (すぐに 0 へ戻る)
	Chrono::GimmickPose weaponPose{}, weaponPosePrevious{};
	float weaponKick = 0;
	// ハンマーを振り下ろし始めてからの秒 (負なら振っていない)
	float weaponSwing = -1;

	// 車輪・履帯の物を回すための、体が前へ進んだ長さ (後ろへ進むと減る。作る画面の見本ではゆっくり進めて回して見せる)
	float wheelTravel = 0;
	// どのチャレンジでも同じ効き目: 時計が止まっている残り (リモコン)・体が重い残り (守る・だるま) とその衝撃の source・このフレームの秒
	// おやつパワー (回復で、しばらく威力が上がる) の残り
	float snack = 0;
	// (timeBonus は回復で足した時間の合計)
	float timeStop = 0, heavy = 0, frameDt = 0, timeBonus = 0;
	uint32_t heavySource = 0;
	Chrono::BattleAction heavyBy = Chrono::BattleAction::Guard;
	Chrono::ChallengeKind challenge = Chrono::ChallengeKind::Blocks;
	int combo = 0, best = 0;
	float comboClock = 0, challengeTime = Chrono::BattleTime;
	bool newBest = false;
	// 自分を強くする効き目の残り秒: 急須・ティッシュ (HUD に出す)
	float regen = 0, fluff = 0;
	int tries = 0;
	uint32_t nextId = 1;
	bool previousFire = false;
	std::vector<BattleShot> shots;
	std::vector<CrackRun> crackRuns;
	std::vector<BattleFx> fx;
	std::vector<BattlePop> pops;
	int spent = 0;
	std::vector<BattlePlaced> placed;
	// 戦闘で戻した建物 (小物の番号)
	std::vector<size_t> buildings;
	std::string message;
	float messageAge = 0;
	float time = Chrono::BattleTime;
	// 変形: 今の形 (Chrono の Battle*Shape / Gimmick*Shape。0 は液体)・形になってからの秒・形でいる残りの秒・姿勢 (今と前のフレーム)
	int toolShape = 0;
	float toolAge = 0, toolLeft = 0;
	Chrono::GimmickPose toolPose{}, toolPrevious{};
	// 今の能力: 種類・残りの秒・強さ (使ったときの大きさで決まる)・物の大きさの倍率・次の当たりまでの秒・ためた当たり (叩く・剣・ばねの瞬間)
	Chrono::BattleAction ability = Chrono::BattleAction::Throw;
	float abilityLeft = 0, abilityAge = 0, abilityPower = 1, abilityItem = 1, abilityTick = 0, abilityHitAt = -1;
	bool abilityHit = false;
	// 突進 (轢く・転がる・飛ぶ・ラジコン) の向き
	Chrono::Vec dashDir{};
	// 移動の速度 (普段の移動と同じ加速と減速)
	Chrono::Vec velocity{};
	// 戦う場所の円 (半径 0 なら場所を決めない)
	Chrono::Vec arenaAt{};
	float arenaRadius = 0;
};

// 音の間引き: at は最後に鳴らした時刻 (life_.age)、load は最近鳴らそうとした数 (時間で減る)。
// Pass は鳴らしてよければ音量の倍率 (続くほど小さい)、間が空いていなければ 0 を返す
struct SoundGate {
	float at = -1, load = 0;
	float Pass(float now, float gap, float fade, float duckPer, float floor);
};

// 宇宙まで積もる殻 (Chrono::ChallengePileShells): 形・積み始める時刻・置き場所 (下の段から)
struct BlocksPileShell {
	Chrono::PileShell shape;
	float at = 0;
	std::vector<Chrono::PileSlot> slots;
};

// 山のまわりの景色の 1 つの部品: ローポリのモデル (mesh。at は原点、half は大きさの倍率、yaw は向き) か、
// 積み木の箱 (mesh が 0。at は真ん中、half は半分の大きさ、color)。size は見える大きさ (半分。小さく見える物は描かない)
struct BlocksPileDecor {
	Chrono::Vec at{}, half{};
	Engine::Vector4 color{1, 1, 1, 1};
	uint32_t mesh = 0;
	float yaw = 0, size = 0;
	// 雲 (カメラと山の間にあるときは描かない)
	bool cloud = false;
	// 地球の面の上向き (物は地球の丸みに沿って傾けて立てる)
	Chrono::Vec up{0, 1, 0};
};

// 結果の積み木の山 (3D。ChallengeBlocksPile.cpp): 広場の地面の真ん中・積み木 1 個の大きさ・置き場所・色と金か・
// 今の山の高さ (地面から、なめらかに追う)・カメラ (位置と見る所・回り込む角度)。結果が始まったときに作る
struct BlocksPileState {
	bool active = false, cameraReady = false;
	Chrono::Vec at{}, cameraAt{}, cameraLook{};
	// (height は今のてっぺん (スライムを乗せる)。top と span は今の高さと裾の広さで、カメラが使う (何倍にも変わるので対数でなめらかに追う))
	float block = 1, height = 0, reach = 0, orbit = 0, top = 1, span = 1, nearClip = .1f, farClip = 2000, space = 0;
	std::vector<Chrono::PileSlot> slots;
	std::vector<Engine::Vector4> colors;
	std::vector<bool> gold;
	std::vector<BlocksPileShell> shells;
	// 景色: 地面の物 (おもちゃの街・木・池。遠い物ほど大きいので、どこまで上っても何かが見える) と雲
	std::vector<BlocksPileDecor> decor;
	// 1 m (本当の積み木 1 個が 4cm) の場の長さ・地球の半径 (場の長さ)・地面の高さ (場の床より少し下)
	float meter = 1, earth = 1, groundY = 0;
	// 積み終わった殻が隠す広さ (半分。中の場の積み木は描かない)
	float cover = 0;
	// 山の積み木 1 個の、1 m のときの大きさ (場の長さ)・山の裾の半分の広さ (積み木の数)。積み木は積もるにつれて大きくなる (block)
	float blockBase = 1, slotHalf = 0;
	// 月へ伸びる塔 (Chrono::PileSpire): 積み始める時刻・かかる秒・てっぺん (場の長さ。なめらかに追う)・カメラが塔の先を追う割合 (0〜1)・
	// 月にとどく前に、カメラが離れて月を待つ割合 (0〜1。途中の惑星はこのとき消す)・速さの演出の強さ (0〜1。塔の先の隕石の炎と画面の縁の暗さ)
	Chrono::PileSpire spire;
	float spireAt = 0, spireTime = 1, tip = 0, follow = 0, approach = 0, rush = 0;
};

// 積み木の街のまわりの景色 (遊んでいる間。ChallengeBlocksLand.cpp): 地面の高さ・近くのモデル (木と家)・積み木の家の箱・遠くの板。
// unit か場の真ん中が変わったら作り直す
struct StageBoard {
	Chrono::Vec at{};
	float size = 1;
	int cell = 0;
};

// チャレンジのステージの背景 (単位・地面の高さ・置く物と看板)
struct StageScenery {
	float unit = 0, groundY = 0;
	Chrono::Vec center{};
	std::vector<BlocksPileDecor> models, cubes;
	std::vector<StageBoard> boards;
};

// 確認用 (--weapon-check。WeaponCraft.cpp): 全部の変形武器の撃ち方を撃って確かめる。list は試す性質、sub は 0 的なし・1 近い列・2 遠い列
struct WeaponCheckState {
	bool active = false, started = false, done = false, fired = false;
	int trial = 0, sub = -1, nearHits = 0, farHits = 0, flagged = 0;
	float clock = 0, spawnH = 0, spawnLow = 0, lowest = 0, maxDist = 0, slopeLife = 0, slopeDist = 0;
	std::array<bool, 21> band{};
	Chrono::Vec spot{}, slope{}, slopeDir{0, 0, 1};
	std::vector<Chrono::FuseLevels> list;
	std::ofstream log;
};

// プレイ記録 (DevourPlayLog.cpp)。飲み方は 0 触れる・1 掃除機・2 飛びかかり・3 バネ・4 ハンマー・5 タイヤ
struct DevourPlayLog {
	// 本当のフレームの長さ (ゲームの dt は 50ms で切られるので、時計で測る)。HitchMs 以上を引っかかりとして時刻と一緒に残す
	struct Frames {
		static constexpr float HitchMs = 100;
		static constexpr size_t HitchKeep = 200;
		double last = 0;
		// 前に測ったフレームの番号 (続いていないとき (ポーズ・確認の窓の間) は空いた時間を数えない)
		uint64_t frame = 0;
		float sum = 0, worst = 0;
		int count = 0, over50 = 0, over100 = 0, over250 = 0;
		// 引っかかり (記録の時刻・長さ ms)
		std::vector<std::array<float, 2>> hitches;
	};
	// プレイの記録の 1 回分の計測 (時刻・大きさ・食べた数・位置・FPS など)
	// (y は体の高さ、left は時計の残り、form は変形の形 (0 液体))
	struct Sample {
		float t, cm, mass;
		int eaten, area;
		float x, z, speed;
		int combo;
		float fps, y, left;
		int form;
	};
	// チャレンジ (吸収の後) の 5 秒ごとの計測: 時計・こわした数・コンボ・位置・FPS
	struct ChallengeSample {
		float t;
		int broken, combo;
		float x, z, fps;
	};
	// チャレンジ 1 回 (やり直すと増える) の記録
	struct ChallengeTry {
		bool active = false;
		float elapsed = 0, nextSample = 0, nextSave = 15, craft = 0;
		int maxCombo = 0;
		Frames frames;
		std::vector<ChallengeSample> samples;
	};
	// プレイの記録に残す出来事 1 つ (時刻・名前・大きさ)
	struct Event {
		float t;
		std::string name;
		float cm;
	};
	bool active = false;
	std::string stamp;
	std::filesystem::path path;
	float elapsed = 0, nextSample = 0, nextSave = 15, moved = 0, sinceEat = 0, longestIdle = 0, frameSum = 0,
	      worstFrame = 0, morphTime = 0, itemTaken = -1, biggest = 0, biggestAt = 0, bestBefore = 0;
	int frames = 0, eaten = 0, total = 0, bounces = 0, hops = 0, morphs = 0, maxCombo = 0;
	Chrono::Vec last{};
	std::array<int, 6> eatBy{};
	std::array<float, 6> gainBy{};
	std::array<int, 8> areaEaten{}, areaTotal{};
	std::array<float, 8> areaGain{}, areaMassTotal{}, areaFirst{};
	std::vector<float> goalTimes, gateSizeTimes, gateOpenTimes;
	std::vector<Sample> samples;
	std::vector<Event> events;
	// 起動ごとの番号 (session は起動した時刻、play は起動してから何回目か)
	std::string session;
	int play = 0;
	// 本当のフレームの長さ・時計が止まっていた秒 (説明・案内・カット)・時計が動き出した時刻
	Frames real;
	float paused = 0, lastLeft = -1, clockStart = -1;
	// 門: 材料がそろった時刻・最後に入った門・確認の窓を出した数と「まだ集める」の数・どうやって移ったか
	float materialsReady = -1;
	int materialsLastEaten = -1, gateIn = -1, asks = 0, stays = 0;
	std::string exitBy;
	// 吸収の記録の JSON (チャレンジの結果を足して書き直す)
	std::string doc;
	ChallengeTry challenge;
};

// 取り込むときに周りへ体の流体をばらまく (本体と同じ流体シミュレーションの粒子)。
// 飛んでいる範囲 (中心・半径・経過時間) は、流体を描く範囲に入れるために覚えておく
struct DevourSplashArea {
	Chrono::Vec at{};
	float radius = 0, age = 0;
};

// ---- 結果画面の「おなかの中」(DevourShelf.cpp): 測ったあと体の中へ入り、飲みこんだ物を種類ごとに並べる ----
// 飲みこんだ物の記録 (図鑑の項目・見た目の番号・色)。ぶつかって飛び出した物は消す
// gain は飲んだときに増えた量、radius は物の大きさ (戦闘で使うと、この量だけ体が縮む)
struct DevourEaten {
	std::string id;
	uint32_t visual = 0xffffffffu;
	Engine::Vector4 tint{1, 1, 1, 1};
	float gain = 0, radius = 1;
};

// 並べる升: 図鑑の項目・今の数・出た時刻・数が増えた時刻
struct ShelfCell {
	int entry = -1;
	int count = 0, total = 0;
	float popAt = -1, kickAt = -1;
	bool fresh = false;
	Engine::Vector4 tint{1, 1, 1, 1};
};

// 吸収した物を並べる棚の画面の状態 (マス・並び順・表示した数)
struct DevourShelf {
	std::vector<ShelfCell> cells;
	std::vector<int> order;
	size_t shown = 0;
	float clock = 0, next = 0, soundAt = -1;
	int detail = -1;
	float detailAt = 0;
	int cols = 1;
	float cell = 96, left = 0, top = 0;
	bool built = false;
};

// 信号機: 横断歩道 (中心・渡る向き・前方向・長さ・経過時間・ダメージの倍率・当てた人影と敵の組)・広がる輪・変形アイテムの足元と大きさ
struct SignalWalk {
	Chrono::Vec center{}, side{}, forward{};
	float length = 14, age = 0, damage = 1, size = 1, dir = 1;
	std::vector<uint64_t> hits;
};

// 信号機の光の輪 1 つ (位置・経過時間・半径・色)
struct SignalPulse {
	Chrono::Vec at{};
	float age = 0, radius = 10;
	Chrono::SignalColor color = Chrono::SignalColor::Red;
};

// 変形の見せ場: 形・経過時間・形が完成した時刻・寄る構図の中心と半径・戻す太陽の強さと被写界深度
struct MorphShowcase {
	bool active = false, morphed = false;
	Chrono::LifeAction form = Chrono::LifeAction::Tire;
	float age = 0, readyAt = -1, radius = 1, sun = 1;
	Chrono::Vec center{}, facing{0, 0, 1};
	float dofFocus = 30, dofRange = 30, dofStrength = 0;
};

// 形が変わったときのカメラの構図のつなぎ (形の種類・進み・始めと今の体からの中心のずれと半径)、消火栓の肩越しの構図の割合
struct LifeCameraBlend {
	int kind = -1;
	float age = 1;
	Chrono::Vec fromOffset{};
	float fromRadius = 1;
	Chrono::Vec offset{};
	float radius = 1;
};

// 吸収モードの音 (Resources/Sound/Devour/)
struct DevourSounds {
	static constexpr uint32_t None = 0xffffffffu;
	uint32_t gulpSmall[4]{None, None, None, None}, gulpMid[2]{None, None},
	    gulpBig = None, note = None, splat = None, pounce = None, bounce = None, hit = None, shatter = None,
	    vacuumLoop = None, rankUp = None, rankTop = None, gateOpen = None, tick = None, hurry = None, timeUp = None,
	    morph = None;
};

// フレーム内の入力と移動結果。更新順を保ったまま各処理へ渡す。
struct LifeFrameInput {
	bool absorb = false, fire = false, firePressed = false, changedForm = false, returned = false;
};

// スライムの移動の前のフレームの値 (位置・地面の高さ・接地していたか)
struct LifeMovement {
	Chrono::Vec previous{};
	float groundHeight = 0;
	bool wasGrounded = false;
};

// 解放した変形 (タイヤ・消火栓・信号機・掃除機・ばね)
struct LifeUnlocks {
	bool tire = false, hydrant = false, signal = false, vacuum = false, spring = false;
};

// 街のステージ (CityStage.inl): 作った建物・CC0 の小物・門・役割ごとの敵
// 街のモデル (メッシュ・テクスチャ・大きさ)
struct CityModel {
	uint32_t mesh = 0, texture = 0;
	std::vector<uint32_t> extra;
	Chrono::Vec lo{}, hi{};
};

// ローポリのモデル (scripts/lowpoly/build_lowpoly.py): メッシュと大きさの範囲。部屋と町で同じ置き方を使う
// pieces はモデルのつながった部分ごとの範囲 (脚・板など。モデルの座標)
// feet: 地面に触れる部分 (一番下から少しの高さまでの頂点を、辺でつながった塊ごとにまとめた範囲)
struct LowModel {
	uint32_t mesh = 0;
	Chrono::Vec lo{}, hi{};
	std::vector<std::array<Chrono::Vec, 2>> pieces, feet;
};

// 街の小物の見た目
struct CityPropVisual {
	uint32_t mesh = 0, texture = 0;
	std::vector<uint32_t> extra;
	Chrono::Vec scale{1, 1, 1}, rotate{}, center{};
	float height = 1;
	std::string shader = "EnvironmentSurface";
	Engine::Vector4 color{1, 1, 1, 1};
	// 皮で包む形: 半分の大きさと角の丸み (0 なら飲み込む大きさの箱にする)
	Chrono::Vec half{};
	float round = 0;
};

// 街の光る看板など (kind: 0 は光り続ける、1 は炎のように揺らぐ、2 は非常灯のように点滅する)
struct CityGlow {
	Chrono::Vec center{}, right{}, up{}, size{};
	Engine::Vector4 color{1, 1, 1, 1};
	int kind = 0;
	float phase = 0;
};

// 街の小物 (触手で取り込める物)
struct CityPropSeed {
	entt::entity entity = entt::null;
	Chrono::Vec at{};
	float required = 0, reward = 0;
	Chrono::LifeMorphItem morphItem = Chrono::LifeMorphItem::None;
	float radius = 1, fill = 1, reach = 0;
	bool beacon = false;
	float foot = 0, height = 0;
	std::vector<Chrono::Vec> feet;
};

// バリケードや塀の部品 (材質: 0 木・1 鉄・2 ブロック・3 金属)・敵の弾・壊れた破片・踏みつけの衝撃
struct CityPlank {
	Chrono::Vec at{}, size{}, rotate{};
	int material = 0;
};

// 街の敵が撃つ弾 1 つ (位置・速さ・経過時間・砲弾か・狙う所)
struct CityShot {
	Chrono::Vec at{}, velocity{};
	float age = 0;
	bool shell = false;
	Chrono::Vec target{};
};

// 壊れた壁から飛ぶ破片 1 つ (位置・速さ・回転・大きさ・材質)
struct CityDebris {
	Chrono::Vec at{}, velocity{}, spin{}, size{}, rotate{};
	float age = 0;
	int material = 0;
};

// 地面を踏みつけたときの衝撃の輪 (位置・経過時間・半径)
struct CityStomp {
	Chrono::Vec at{};
	float age = 0, radius = 30;
};

// 路地裏の壁 (部品・体力・揺れ・最後に当たった攻撃)
struct CityWallState {
	std::vector<CityPlank> pieces;
	float health = 0, shake = 0;
	uint64_t hit = 0;
};

// 火事場の炎 (残りの火の量。0 で消える)・炎に触れた時間
struct CityFire {
	Chrono::Vec at{};
	float radius = 12, health = 0, hiss = 0;
};

// 群れの敵が出す効果 1 つ (位置・経過時間・大きさ・種類)
struct SwarmEffect {
	Chrono::Vec at{};
	float age = 0, size = 1;
	int kind = 1;
};

// 群れの敵のメッシュ (ハンドルと大きさをそろえる値)
struct SwarmMesh {
	uint32_t handle = 0;
	Chrono::Vec inverseExtent{1, 1, 1}, center{};
};

} // namespace Game
