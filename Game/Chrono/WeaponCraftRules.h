// WeaponCraftRules.h
// 変形武器づくり (準備フェーズのあと、チャレンジの前) の規則。エンジンに依存しない。
//  - 集めた物から 3 つ選んで、武器を 1 本だけ作る (どちらのチャレンジでも同じ)
//  - 3 つの物の技は、順に出るのではなく混ざって 1 つの新しい武器になる (合成)。
//    物ごとに「性質」(追尾・貫通・重い・跳ねる・爆発…) を持ち、3 つの性質を全部あわせ持った弾を撃つ。
//    例: 鉛筆 (貫通・速い) + ボウリングの玉 (転がる・重い) + 紙飛行機 (追尾) = 重い玉が転がって追いかけ、突き抜ける
//    同じ性質が重なると強くなる (性質のレベル)。1 つ目の物 (本体) は、撃ち出す物の見た目と、体の変形の形の土台になる
//  - 体の形は 3 つの物のモデルを組み合わせて作るので、材料が 1 つでも違えば (並べる順が違っても) 違う形になる
//  - 回数の制限はない。枠が埋まったあとに入れた物は強化 (弾数・威力・連射) の点になり、大きい物ほど点が高い (入れなかった物は使わない)。
//    強化の伸びは大きく、1 つに極端に振ると 1 回で何十発・巨大な弾・機関銃のような連射になる (上限は動きが重くならない所で止める)
#pragma once
#include "DevourBattleRules.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>
namespace Game::Chrono {
inline constexpr int CraftParts = 3;
// 作る画面が開いているか (開いている間は、プレイ中でもマウスカーソルを真ん中に固定しない: GameScene)
bool& CraftScreenOpen();
// 武器づくりへ進む前の確認の窓が開いているか (開いている間も、マウスカーソルを真ん中に固定しない: GameScene)
bool& ExitAskOpen();
const char* CraftPartRole(int part);

// ---- 性質 ----
// Homing 追いかける・Pierce 突き抜ける・Bounce 跳ねる・Roll 床を転がる・Heavy 重い (大きく強いが遅い)・Split 当たると分かれる・
// Explode 当たる/落ちると爆発・Chain 次の相手へ跳び移る・Spin 回って当たりが広い・Stun 揺らす (当たった所のまわりの積み木にも当たる)・
// Burn 熱い (当てた積み木を焦がして少しずつ崩す)・
// Magnet まわりを吸い寄せる・Speed 速い・Float ふわふわ長く浮く・Weaken ひび (当てた積み木とそのまわりにひびを入れ、次の当たりを強くする)・Return ブーメランのように戻ってくる・
// Momentum 勢い (コンボが続くほど連射が速くなる)・Snowball 雪だるま (連射は遅いが、床を転がって積み木をくっつけて大きくなり、壁で崩れる)
// (どの性質も、積み木を崩すための物。相手を止める・弱らせるような、生き物の相手に向けた効き目は無い)
enum class FuseTrait : uint8_t {
	Homing,
	Pierce,
	Bounce,
	Roll,
	Heavy,
	Split,
	Explode,
	Chain,
	Spin,
	Stun,
	Burn,
	Magnet,
	Speed,
	Float,
	Weaken,
	Return,
	Momentum,
	Snowball,
	Count
};
inline constexpr int FuseTraitCount = int(FuseTrait::Count);
const char* FuseTraitName(FuseTrait t);
// 武器の名前に付ける言葉
const char* FuseTraitWord(FuseTrait t);
// 性質 1 つだけで何が起きるか (材料を選ぶときの説明)
std::string FuseTraitEffect(FuseTrait t);
// 物の技ごとの性質 (2 つまで。Count は無し)。ふつうに投げる物は性質なし (本体の大きさだけ効く)
// big が偽 (大きくない物) なら 1 つ目の性質だけ。大きい物だけが 2 つ目も持つ (FuseTwoTraitValue)
std::array<FuseTrait, 2> FuseTraitsOf(BattleAction a, bool big = true);
// 2 つ目の性質を持つ大きさ: 材料 1 つの cm (CraftValue。1〜3) がこれ以上の物
inline constexpr int FuseTwoTraitValue = 3;
inline bool FuseBigItem(int craftValue) {
	return craftValue >= FuseTwoTraitValue;
}
using FuseLevels = std::array<int, FuseTraitCount>;
// big は部品ごとの「大きい物か」(FuseTraitsOf)。省略はすべて大きい物
FuseLevels FuseLevelsOf(
    const std::array<BattleAction, CraftParts>& actions, int filled,
    const std::array<bool, CraftParts>& big = {true, true, true});
// 武器の名前: 強い順に性質の言葉を 3 つまで + 本体の名前 (性質が無ければ本体の名前だけ)
std::string FuseWeaponName(const FuseLevels& lv, const std::string& body);

// ---- 弾の強さ (性質のレベルで決まる。unit は戦闘の大きさの基準) ----
// 速さ (unit/秒)・残る秒・大きさ (半径。unit に対する倍率)・当たり・当たれる数
inline constexpr float FuseSpeed = 14, FuseSpeedStep = .35f, FuseHeavySlow = .22f, FuseFloatSlow = .45f;
inline constexpr float FuseLife = 2.6f, FuseFloatLife = 1.6f, FuseBounceLife = .8f, FuseReturnLife = 1.2f;
inline constexpr float FuseRadius = .32f, FuseHeavyGrow = .4f, FuseSpinGrow = .45f;
// 撃ち出す高さ (撃つ所の地面から。unit の何倍。地面の積み木 1 段の真ん中あたり)・山なりの弾の一番高い所 (撃ち出した高さから。
// 速い弾ほど高く上がって、間の積み木の上を越えないように)・ふわふわの弾の浮く高さ (宙を飛ぶ弾の高さに足す) と揺れ
// 戻る弾が戻り始める距離 (体から。unit の何倍。遅い弾でも、ここまでは行く。重ねると 1 レベルごとに FuseReturnReachStep 伸びる。届かないうちに残りの 7 割の時間が過ぎたら戻る)
inline constexpr float FuseReturnReach = 20, FuseReturnReachStep = 4;
inline constexpr float FuseLaunchHeight = .55f, FuseArcApex = .85f, FuseFloatHeight = .35f, FuseFloatWave = .2f;
inline constexpr float FuseDamageHeavy = .6f;
inline constexpr int FusePierceHits = 3, FuseBounces = 3, FuseChainHops = 3, FuseSplitPieces = 3;
// 追尾の曲がる速さ (ラジアン/秒、レベルごと)・爆発の半径 (unit)・吸い寄せの半径 (unit)・重力 (unit/秒^2)
inline constexpr float FuseHomingTurn = 3.f, FuseExplodeReach = 1.6f, FuseExplodeStep = 1.1f, FuseMagnetReach = 3.5f,
                       FuseGravity = 9;
// 揺らす: 当たった積み木のまわりの届く距離 (unit。レベルが上がるごとに FuseShakeStep 広がる) と、まわりへの当たり (弾の当たりに対する割合)。
// ひび: まわりの積み木にも入れる距離 (unit)
inline constexpr float FuseShakeReach = 1.4f, FuseShakeStep = .6f, FuseShakeShare = .45f, FuseCrackReach = 1.3f;
// ひびを重ねたとき: ひびの範囲の伸び (1 レベルごと)・当てた所から隣の積み木へひびが走って割る数 (レベル 2・3)・
// 次の積み木へ走る間 (秒) と届く距離 (unit)
inline constexpr float FuseCrackGrow = .5f, FuseCrackRunGap = .06f, FuseCrackRunReach = 1.6f;
inline int FuseCrackRun(int level) {
	return level >= 3 ? 14 : level == 2 ? 7 : 0;
}
// 戻る: 行きと帰りのそれぞれで当たれる数 (これだけ当たったら、行きは戻り始め、帰りは当たらずに戻る)・
// 重ねたときの弾の大きさの伸び (1 レベルごと)。往復の数はレベルと同じ
inline constexpr int FuseReturnHits = 4;
inline constexpr float FuseReturnGrow = .25f;
// 転がる: 重ねたときに 1 つの弾が当たれる数 (レベルと同じ。レベルごとに何個も増やすと、列がまるごと消えて強すぎる)・重ねたときに転がりながら速くなる割合 (1 秒・1 レベルごと) と上限 (最初の速さの何倍)・
// 残る秒の伸び (1 レベルごと)
inline int FuseRollHits(const FuseLevels& lv) {
	// (爆発・分裂と合わせたときは増やさない: 当たるたびに爆発・分裂して強すぎる)
	const int level = lv[size_t(FuseTrait::Roll)];
	return lv[size_t(FuseTrait::Explode)] || lv[size_t(FuseTrait::Split)] ? std::min(level, 1) : level;
}
inline constexpr float FuseRollRush = .2f, FuseRollRushMax = 1.6f, FuseRollLife = .3f;
// 分かれた弾の大きさ・場に出せる弾の数の上限 (重くならないように)
inline constexpr float FuseSplitScale = .6f;
// 雪だるま: 連射の間隔の倍率 (1 レベルごとに足す)・速さの倍率・残る秒の伸び (レベルごと)・
// くっつけた積み木 1 つで大きくなる割合 (最初の大きさに対して。レベルごと)・最大の大きさ (最初の何倍)・
// 壁で崩れたときのまわりへの当たり (今の当たりに対する割合) と届く距離 (今の半径の何倍)
inline constexpr float FuseSnowSlow = 1.6f, FuseSnowSpeed = .8f, FuseSnowLife = 1.4f, FuseSnowGrow = .06f,
                       FuseSnowMax = 3.2f, FuseSnowCrumble = .6f, FuseSnowCrumbleReach = 2.2f;
// 勢い: このコンボ数で最大・1 レベルごとの連射の伸び (最大で 1 秒に撃つ回数が 1 + この値 倍)・勢いで縮める間隔の下限 (秒)
inline constexpr float FuseMomentumCombo = 60, FuseMomentumStep = .5f, FuseMomentumFloor = .06f;
// 性質で変わる連射の間隔の倍率 (雪だるまで遅くなる。勢いはコンボで変わるので、撃つときに掛ける)
float FuseIntervalScale(const FuseLevels& lv);
// (2026-12-07: 220 → 600。近い相手探し (NearestBattleTarget) を升目で引くようにして、追いかける弾 800 発でも
//  弾の更新は約 0.8 ms。--shot-perf --shot-limit=N --shot-stress=N で測れる)
inline constexpr int FuseShotLimit = 600;

// ---- 撃ち方 (性質の組み合わせで決まる) ----
// Single 1 発を前へ・Fan 扇に広げる・Burst 同じ向きへ続けて撃つ・Ring 体のまわり全部へ・Orbit 体のまわりを回り続ける・
// Mortar 山なりに遠くへ落とす・Rain 近くの物の上から降らせる・Lance まっすぐ速く突き抜ける・Mine 前の床に置いて近くの物ごと壊す・
// Twin 左右から弧を描いて挟む
enum class FusePattern : uint8_t { Single, Fan, Burst, Ring, Orbit, Mortar, Rain, Lance, Mine, Twin, Count };
// 上から順に、当てはまった撃ち方になる (組み合わせの撃ち方を先に、1 つの性質で決まる撃ち方を後に)
FusePattern FusePatternOf(const FuseLevels& lv);
const char* FusePatternName(FusePattern p);
const char* FusePatternPhrase(FusePattern p);
// 撃ち方ごとの 1 回の数 (強化の弾数は、この上に足す)・間隔の倍率・同時に場に出せる数 (衛星と罠)
int FusePatternBase(FusePattern p);
float FusePatternInterval(FusePattern p);
inline constexpr int FuseOrbitLimit = 10, FuseMineLimit = 8;
// 連打で出す撃ち方 (衛星・置き罠): 場に残る物を出すので、押し続けると出し続けて上限で入れ替わり続ける。押した瞬間だけ出す
// (待ちの間に押した分は FuseTapBuffer 秒だけ覚えて、待ちが明けたら出す。連打が空振りしないように)
inline bool FusePatternTap(FusePattern p) {
	return p == FusePattern::Orbit || p == FusePattern::Mine;
}
inline constexpr float FuseTapBuffer = .45f;
// 連なり撃ちの 1 発ごとの間 (秒)・衛星の回る速さ (ラジアン/秒) と半径 (体の半径に対する倍率)・衛星の残る秒・
// 大砲の飛ぶ秒と届く距離 (unit)・降り注ぎの高さ (unit)・挟み撃ちの曲がる速さ (ラジアン/秒)・罠が効く距離 (unit) と残る秒
inline constexpr float FuseBurstGap = .07f, FuseOrbitTurn = 4.2f, FuseOrbitRadius = 2.2f, FuseOrbitLife = 4.5f,
                       FuseMortarTime = .95f, FuseMortarReach = 11, FuseRainHeight = 9, FuseTwinCurve = 1.9f,
                       FuseMineReach = 1.8f, FuseMineLife = 9;
// 狙いの補正 (追尾の体の特徴): 前のこの角度 (ラジアン) の中の、一番近い相手へ向けて撃つ
inline constexpr float FuseAimCone = .6f;

// ---- 体の特徴 (性質でスライム自身も変わる) ----
// 動く速さの倍率 (速い・転がるで速く、重いで少し遅く)
float FuseMoveScale(const FuseLevels& lv);
// 体当たり: 回る・重い・熱い・揺らす があると、触れた積み木に当たる (間隔の秒・強さは投げる弾に対する倍率)
inline constexpr float FuseBodyHitEvery = .3f, FuseBodyHitDamage = .35f;
bool FuseBodyHits(const FuseLevels& lv);
// 体の特徴の説明 (画面の説明に続けて並べる)
std::vector<std::string> FuseBodyPhrases(const FuseLevels& lv);

// 武器の動きの説明。画面側は、返された句を幅に合わせて並べる。
std::vector<std::string> FuseWeaponDescriptionPhrases(const FuseLevels& levels);
// 説明の句と、その句を生んだ性質 (撃ち方・体の特徴など、1 つの性質から来ない句は Count)。画面で性質の色に塗り分ける
struct FusePhrase {
	std::string text;
	FuseTrait trait = FuseTrait::Count;
};
std::vector<FusePhrase> FuseWeaponDescription(const FuseLevels& levels);

// ---- 材料の点と強化 ----
// 材料の点: 物の大きさ (半径。unit に対する割合) で 1〜3 点
inline constexpr float CraftValueMid = .45f, CraftValueBig = .9f;
int CraftValue(float radius, float unit);
// 強化の種類: 弾数 (1 回で撃つ数)・大きさ (弾の大きさ・巻き込む積み木の数・当たり)・連射 (撃つ間隔)
// (enum の名前は Power のまま。画面に出す名前は CraftBoostName)
enum class CraftBoost : uint8_t { Shots, Power, Rate, Count };
inline constexpr int CraftBoostCount = int(CraftBoost::Count);
const char* CraftBoostName(int boost);
// 強化の上限: 最大になる点 (弾数・威力・連射)。ステージごとに決める (devour_stages.json の craftMax)。
// そのステージの物をほぼ全部 (約 9 割) 集めて、3 つに分けて入れたときに 3 つとも最大になるようにする
// (部屋: 全部で 718 点 → 各 215 点。坂の町: 全部で 2806 点 → 各 840 点。数え方は --devour-battle-all --craft-census)
using CraftCaps = std::array<int, CraftBoostCount>;
inline constexpr CraftCaps CraftDefaultCaps{215, 215, 215};
// 強化のレベル: 集めた物を変えた cm (大きさ。1 点 = 1cm) を入れて、Lv0 から CraftLevels まで上げる。能力が上がるのはレベルが上がったときだけ
// (途中の cm は次のレベルへの貯め)。レベル n までに要る cm の合計は cap * n(n+1) / (L(L+1)):
// 始めのレベルは安く (部屋の Lv1 は 4)、後のレベルほど 1 つ上げるのに多く要る (部屋の Lv10 は 39)。最後のレベルでちょうど cap
inline constexpr int CraftLevels = 10;
int CraftLevelNeed(int level, int cap);
int CraftLevelOf(int points, int cap);
// 強化の伸び: レベルの割合で、最大までまっすぐ伸びる。弾数 1→11 発 (1 レベルで必ず 1 発増える)・威力 1→2.2 倍
// (1 レベルで 0.12 倍ずつ)・連射 (1 秒の回数) 約 1.8→5 回。どの強化も 1 レベル上げれば必ず値が上がる
// (弾数・威力・連射は掛け算で効くので、どれも控えめにする。1 秒あたりの強さは Lv5 で約 18 倍・Lv10 で約 67 倍)
inline constexpr int CraftShotsMax = 1 + CraftLevels;
inline constexpr float CraftPowerMax = 2.2f, CraftIntervalBase = .55f, CraftIntervalMin = .2f;
// 完全版 (組み立てキット。BattleWeapon::special が 0 でない) に効く強化の割合
// (以前は .3 で、Lv10 でもふつうの Lv3 くらいにしか伸びず、ガラクタ合体より弱くなっていた。今はふつうと同じだけ伸びる)
inline constexpr float KitBoostShare = 1.f;

// 強化の効く割合 (0〜1)。special は BattleWeapon::special (完全版なら KitBoostShare 倍)
inline float CraftShare(int points, int cap, int special = 0) {
	return float(CraftLevelOf(points, cap)) / float(CraftLevels) * (special ? KitBoostShare : 1.f);
}
inline bool CraftBoostFull(int points, int cap) {
	return CraftLevelOf(points, cap) >= CraftLevels;
}
inline int CraftShots(int points, int cap, int special = 0) {
	return 1 + int(float(CraftShotsMax - 1) * CraftShare(points, cap, special) + 1e-4f);
}
// 1 回で撃つ数 (強化の弾数の点から)。強化していなければ撃ち方の数のまま
inline int FuseShotCount(FusePattern p, int shotPoints, int cap, int special = 0) {
	return FusePatternBase(p) + CraftShots(shotPoints, cap, special) - 1;
}
// 性質も入れた 1 回の数: 雪だるまは 1 つずつ大きく育てるので、数を FuseSnowShots 分の 1 に減らす
inline constexpr int FuseSnowShots = 6;
inline int FuseShotCount(const FuseLevels& lv, int shotPoints, int cap, int special = 0) {
	const int n = FuseShotCount(FusePatternOf(lv), shotPoints, cap, special);
	return lv[size_t(FuseTrait::Snowball)] > 0 ? 1 + (n - 1) / FuseSnowShots : n;
}
// 連なり撃ちの 1 発ごとの間の倍率 (雪だるまは 1 つずつ見えるように離す)
inline constexpr float FuseSnowBurstGap = 4;

// 強化の「大きさ」(2 つ目の強化): 当たりの強さ (CraftPower) と一緒に、弾がはっきり大きくなり、1 回で巻き込む積み木が増える。
// (前は「威力」で当たりの強さだけ上げていたが、普通の積み木は強化なしでも 1 発で壊れるので、違いが見えなかった)
inline float CraftPower(int points, int cap, int special = 0) {
	return 1 + (CraftPowerMax - 1) * CraftShare(points, cap, special);
}
// 弾の大きさ (半径の倍率): Lv0 の 1 倍から最大 CraftSizeMax 倍まで、まっすぐ伸びる
inline constexpr float CraftSizeMax = 2.5f;
inline float CraftSize(int points, int cap, int special = 0) {
	return 1 + (CraftSizeMax - 1) * CraftShare(points, cap, special);
}
// 1 回の当たりで巻き込める積み木の数 (ふつうの弾は 1 つ。最大で 1 + CraftSizeHits)
inline constexpr int CraftSizeHits = 4;
inline int CraftSizeTouch(int points, int cap, int special = 0) {
	return 1 + int(float(CraftSizeHits) * CraftShare(points, cap, special) + 1e-4f);
}
// 連射: 1 秒に撃つ回数を割合でまっすぐ伸ばす (重い物は始めが遅いが、最大では同じ)
float CraftInterval(int points, int heavy, int cap, int special = 0);
// 何発も撃つときの扇の広がり (ラジアン、1 発ごと・最大)
inline constexpr float CraftSpreadStep = .11f, CraftSpreadMax = 1.4f;
// 体が武器の形でいる秒 (撃つたびに延びる)
inline constexpr float CraftFormTime = .5f;
// (F5) 形が出てくる (ぽんと大きくなる) 秒・1 発の反動 (前後に縮む割合)
// (CraftFlap は翼のはばたきの角度 (ラジアン)。後ろからのカメラでも見えるよう大きめ)
inline constexpr float CraftPopTime = .28f, CraftKick = .14f, CraftFormHold = .4f, CraftFlap = .55f;
// ハンマーの振り下ろし: 振りかぶり終わる秒・床をたたく秒・たたいたまま止まる秒・戻る秒・振りかぶる角度・振り下ろす角度 (ラジアン)
inline constexpr float CraftSwingWind = .1f, CraftSwingHit = .19f, CraftSwingHold = .1f, CraftSwingReturn = .22f,
                       CraftSwingBack = .45f, CraftSwingDown = 2.15f;

// ---- 形の組み合わせ方 (形の座標。先が +z、下が y=0) ----
// 本体はモデルの一番長い辺を CraftBaseSize にそろえる。材料の部品は本体に対する大きさ
//  2 つ目: 本体の前 (+z) の上の方に、少し重ねて付ける
//  3 つ目: 本体の左右に 1 つずつ (左は鏡に映す)、高さの真ん中に付ける
inline constexpr float CraftBaseSize = 1, CraftFrontScale = .72f, CraftSideScale = .56f, CraftOverlap = .22f,
                       CraftFrontHeight = .55f, CraftSideHeight = .45f;
// (F2) なめらかな基本形で作るとき: 太さの下限 (最後の大きさ。F1 で測った「液体の表面で消える太さ」1.6 より少し太く)・
// つなぎ目の丸み (本体の一番長い辺を 1 とした長さ)・前の部品を本体の高さの何割上げるか・左右の部品を本体の長さの何割後ろへずらすか
inline constexpr float CraftMinThick = 1.9f, CraftBlend = .06f, CraftFrontLift = .25f, CraftSideBack = .15f;
// 組み合わせた形の体積 (粒子の数は決まっているので、どの形もこの体積にそろえる)・形を作る箱の細かさ (一番長い辺を何個に分けるか)
// (体積は液体の体 (半径 2.55・1.8・2.55 のだ円体 = 約 49) に合わせる。小さいと、液体の体より小ぢんまりした形になる)
// (CraftShapeLongest は一番長い辺の上限。翼や履帯を大きく張り出した形も、体積をそろえた大きさまで出せるように)
inline constexpr float CraftShapeVolume = 48, CraftShapeLongest = 12;
// (スライムの型 (ガラクタ合体) の一番長い辺の上限。大きな羽や長いしっぽで体が小さくならないよう、広くとる。見本のカメラは形の大きさに合わせて引く)
inline constexpr float CraftSlimeLongest = 20;
// ドラゴンの型の量 (ふつうの型の何倍。大きな特別な型)
inline constexpr float CraftDragonVolume = 1.5f;
// 組み立てキットの乗り物 (飛行機・消防車) の、本体の部品があるときの量 (ふつうの型の何倍)
// (翼や車輪は太さの下限より太くなるので、大きくしないと形が玉になる。大きな特別な型)
inline constexpr float CraftKitVolume = 3.f;
// 完全版の特別仕様 (BattleWeapon::special = 組み立てキットの番号 + 1。CraftKits の並び)。ネコと雪だるまは性質だけ (撃ち方は普通)
// 宙を飛ぶキットの弾 (飛行機・ロケット・新幹線): 撃ち出す高さの下限と、狙う着地点の高さ (どちらも弾の半径の倍)。
// 宙の弾は地面から半径の .3 より下で終わるので、出す所はそれより上、狙う所はそれより下にする
inline constexpr float KitAerialLift = .6f, KitAerialLand = .15f;
enum KitSpecial : int {
	KitNone,
	KitPlane,
	KitFireTruck,
	KitDragon,
	KitCat,
	KitRocket,
	KitRobot,
	KitSnowman,
	KitPirate,
	KitTrain,
	KitWizard
};
// 普通の撃ち方の代わりに、特別な撃ち方をするか (ロボットは普通の弾にパンチを足す)
inline bool KitOwnShot(int s) {
	return s == KitPlane || s == KitFireTruck || s == KitDragon || s == KitRocket || s == KitPirate || s == KitTrain ||
	       s == KitWizard;
}
// 押し続けて吹き出す撃ち方 (放水・炎)
inline bool KitSprays(int s) {
	return s == KitFireTruck || s == KitDragon;
}
// 飛行機: いつも浮いている (地面からの高さ KitPlaneHoverMin〜KitPlaneCeiling unit)。上下の速さ (unit/秒)・移動の速さの倍率。
// 拡散弾: 弾の数 (強化の分は足す)・広がり (ラジアン)・弾が地面に届く前の距離 (unit。下へ向けて撃つ)
// (飛行機の移動の速さは KitMoveSpeed にさらに掛ける)
inline constexpr float KitPlaneHoverMin = 1.2f, KitPlaneCeiling = 11, KitPlaneClimb = 7, KitPlaneSpeed = 1.4f;
inline constexpr int KitPlaneFanShots = 5;
inline constexpr float KitPlaneFanSpread = 1.0f, KitPlaneFanReach = 20;
// 完全版の体の動く速さの倍率 (どのキットも、ガラクタ合体より速く動く)・性質の速さと掛けたときの上限
inline constexpr float KitMoveSpeed = 1.3f, KitMoveMax = 2.2f;
// 消防車: 放水の間隔 (秒)・水の速さ (unit/秒)・上向きの角度 (ラジアン)・水の重力 (unit/秒²)・当たりの太さ (unit)・
// 落ちた所のしぶきの半径 (unit)・1 回の当たりの強さ (投げる弾の何倍)・押す強さ
// (水の届く距離はおよそ 速さ² × sin(2 × 上向き) / 重力。30 で約 24 unit)
inline constexpr float KitSprayGap = .08f, KitSpraySpeed = 30, KitSprayLift = .32f, KitSprayGravity = 22,
                       KitSprayWidth = 1.8f, KitSpraySplash = 4.5f, KitSprayDamage = 1.4f, KitSprayPush = 2.5f;
// ドラゴン: 口から吹く炎 (速さ unit/秒・粒の届く秒・浮き上がる強さ unit/秒²・当たりの強さ・当たりの届く距離 (unit)・広がり (cos))
// (見える炎 (速さ × 秒 = 約 17 unit) と当たりの届く距離をそろえる)
inline constexpr float KitFireSpeed = 20, KitFireTime = .85f, KitFireRise = 4, KitFireDamage = 1.8f, KitFireReach = 14,
                       KitFireCone = .75f;
// ロケット: 間隔の倍率・速さの倍率・大きさ・威力・爆発の倍率・狙う距離 (unit)
inline constexpr float KitRocketGap = 1.8f, KitRocketSpeed = 1.3f, KitRocketLaunch = .9f, KitRocketSide = 1.6f,
                       KitRocketLift = 1.6f, KitRocketSize = 1.6f, KitRocketDamage = 3.5f, KitRocketBlast = 4,
                       KitRocketReach = 24;
// 変形チャレンジのカメラ: 武器の形を包む球の何倍を映すか・連射の速さで引く量 (この回/秒から、1 回/秒ごとに半径を何割
// 大きくするか・最大で何割)
inline constexpr float CraftCameraFit = 1.15f, CraftCameraRateFrom = 2, CraftCameraRateStep = .06f,
                       CraftCameraRateMax = .45f;
// ロケットの弾の見た目の長さ (弾の大きさの何倍。噴射口・燃料タンク・先のモデルをつないだ長さ)
inline constexpr float KitRocketShotLength = 2.2f;
// ロボット: パンチの届く距離 (unit)・広がり (cos)・強さ (投げる弾の何倍)。腕だけなら半分
inline constexpr float KitPunchReach = 3.5f, KitPunchCone = .45f, KitPunchDamage = 2.2f;
// 海賊船: 玉の数・横の間隔 (unit)・届く距離 (unit)・飛ぶ秒・間隔の倍率
inline constexpr int KitPirateBalls = 5;
inline constexpr float KitPirateSpacing = 1.6f, KitPirateReach = 19, KitPirateTime = .95f, KitPirateGap = 1.15f;
// 新幹線: 車両の数・車両の間隔 (unit)・跳び移る数・速さの倍率・走る秒
inline constexpr int KitTrainCars = 4, KitTrainChain = 3;
inline constexpr float KitTrainSpacing = 1.7f, KitTrainSpeed = 1.25f, KitTrainLife = 2.8f;
// 魔法使い: 光の弾の数・広がり (ラジアン)・追いかける強さに足すレベル
inline constexpr int KitWizardOrbs = 3, KitWizardHoming = 2;
inline constexpr float KitWizardSpread = .9f;
// 特別な撃ち方の 1 回の弾の数 (普通の撃ち方なら shots のまま)。強化の弾数 2 発ごとに 1 つ増える
inline int KitSpecialShots(int s, int shots) {
	const int extra = shots > 1 ? (shots - 1) / 2 : 0;
	switch (s) {
	case KitPlane:
		return std::min(KitPlaneFanShots + extra, 11);
	case KitRocket:
		return 1;
	case KitPirate:
		return std::min(KitPirateBalls + extra, 11);
	case KitTrain:
		return std::min(KitTrainCars + extra, 9);
	case KitWizard:
		return std::min(KitWizardOrbs + extra, 9);
	default:
		return shots;
	}
}
// 特別な撃ち方の名前 (普通の撃ち方なら nullptr)
inline const char* KitShotName(int s) {
	switch (s) {
	case KitPlane:
		return "拡散弾";
	case KitFireTruck:
		return "放水";
	case KitDragon:
		return "炎の息";
	case KitRocket:
		return "ロケット弾";
	case KitPirate:
		return "横並びの大砲";
	case KitTrain:
		return "連結弾";
	case KitWizard:
		return "光の弾";
	default:
		return nullptr;
	}
}

inline constexpr int CraftItemCells = 12, CraftShapeCells = 44;
} // namespace Game::Chrono
