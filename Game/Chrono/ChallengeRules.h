// ChallengeRules.h
// 変形チャレンジ (吸収のあとの第 2 フェーズ) の規則。エンジンに依存しない。数値と文章は Resources/Data/challenges.json
//  - 成長 (吸収) とチャレンジで、ステージの制限時間 (devour_stages.json の time) を分け合う
//  - チャレンジはステージを始める前にランダムで 1 つ決まり、成長の間も HUD に出る
//  - 好きなときに長押しでチャレンジへ移れる。残り ChallengeAutoAt 秒になったら自動で移る
//  - 物を使っても体は縮まない。大きさはチャレンジの力 (威力・硬い物を壊せるか) になる
//  - チャレンジのスコアは自己ベストとして残すだけで、次のステージへはいつでも進める
#pragma once
#include "DevourStageRules.h"
#include "DevourBattleRules.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>
namespace Game::Chrono {
// チャレンジの種類 (challenges.json の id と同じ順)
enum class ChallengeKind : uint8_t { Blocks, Tower, Count };
inline constexpr int ChallengeKindCount = int(ChallengeKind::Count);
const char* ChallengeKindId(ChallengeKind kind);
// 画面に出す文章: 名前・ひとこと・遊び方・おすすめの能力 (collection.json の action の名前)
struct ChallengeInfo {
	ChallengeKind kind = ChallengeKind::Blocks;
	std::string id, name, tagline, goal;
	std::vector<std::string> recommend;
};
const std::vector<ChallengeInfo>& Challenges();
inline const ChallengeInfo& ChallengeOf(ChallengeKind kind) {
	return Challenges()[size_t(std::min(int(kind), ChallengeKindCount - 1))];
}
// id からチャレンジ (知らない id なら -1)
int ChallengeIndexOf(const std::string& id);

// ---- 時間 ----
// 残りがこの秒数になったら自動でチャレンジへ移る (最低限チャレンジを遊べるように)
inline constexpr float ChallengeAutoAt = 30;
// 自分で移るときの長押しの秒 (うっかり押して移らないように)
inline constexpr float ChallengeMoveHold = .8f;
// 武器づくりへ進むのに要る材料の数 (建物を除いて飲んだ物。小さい物は束で 1 つ)。少ないと武器を作れずに詰む
inline constexpr int ChallengeMinItems = 3;
// チャレンジの時間: 成長の残り時間 (自動で移ったときは ChallengeAutoAt 秒)。少なすぎると遊べないので下限を付ける
inline constexpr float ChallengeMinTime = 10;
inline float ChallengeTimeFor(float growthLeft) {
	return std::max(ChallengeMinTime, growthLeft);
}
// 始まりの演出の秒
inline constexpr float ChallengeIntro = 2.5f;
// 体の中心の床からの高さ (unit。DevourBattle の歩きと同じ)
inline constexpr float ChallengeBodyGround = 1.25f;

// ---- スコア ----
// 続けて得点するとコンボ: この秒数のうちに次の得点が入れば続く。倍率は 1 回ごとに +0.1 で、上限 2 倍
inline constexpr float ChallengeComboWindow = 3, ChallengeComboStep = .1f, ChallengeComboMax = 2;
inline float ChallengeComboScale(int combo) {
	return std::min(ChallengeComboMax, 1 + ChallengeComboStep * float(std::max(0, combo - 1)));
}
// 自己ベストを覚えるキー (ステージとチャレンジの組ごと)
inline std::string ChallengeBestKey(const std::string& stage, ChallengeKind kind) {
	return stage + "/" + ChallengeKindId(kind);
}

// 遊べるチャレンジ (積み木クラッシャーだけで勝負する)。ランダムでも、--challenge=id でも、タイトルの隠しコマンドの札でも、ここに入っているものだけを選ぶ
// (タワーブレイカーは積み木クラッシャーと似ているので作らない)
inline bool ChallengeReady(ChallengeKind kind) {
	return kind == ChallengeKind::Blocks;
}

// ---- どのチャレンジでも同じ、自分に効く能力 ----
// 回復 (ハート): 残り時間が増える・急須: 少し増える・リモコン: チャレンジの時計を止める (BattlePauseTime 秒)
// 守る・だるま: 体が重く硬くなり、触れた物に当たる (ChallengeHeavyDamage。同じ物には ChallengeHeavyRehit 秒ごと)
// ティッシュ: ふわふわの間はコンボが切れにくい (続けて得点できる秒が ChallengeFluffCombo 倍)
// (時間が増えるのは 1 回のチャレンジで合わせて ChallengeTimeBonusMax 秒まで。変形武器で回復を何度も使っても延びすぎないように)
inline constexpr float ChallengeTimeBonusMax = 12;
inline constexpr float ChallengeHealBonus = 3, ChallengeBrewBonus = 2, ChallengeHeavyDamage = 14,
                       ChallengeHeavyRehit = .5f;
// 回復 (アメ・スイカなど): 時間に加えて「おやつパワー」。ChallengeSnackTime 秒のあいだ、ほかの能力の威力が ChallengeSnackPower 倍
inline constexpr float ChallengeSnackTime = 6, ChallengeSnackPower = 1.5f;
// 投げる (ハト・空き缶など): 投げた物の大きさ (BattleItemScale) で当たる数が増え、床に落ちても転がって当たり続ける
inline int ChallengeThrowHits(float itemScale) {
	return std::clamp(2 + int(std::round(itemScale * 1.5f)), 3, 5);
}
inline constexpr float ChallengeThrowRoll = 1.6f, ChallengeThrowSlow = .75f;
// 守る (バケツ・段ボールなど): 盾を構えて前へ短く突進する「盾タックル」(ChallengeTackleTime 秒)。触れた物に強く当てて押し出す
inline constexpr float ChallengeTackleTime = .45f, ChallengeTackleDamage = 22, ChallengeTackleReach = 1.3f;
// 積み木の塔: 前に物があればその手前に建て、物のある側へ倒れる
inline constexpr float ChallengeTowerGap = .4f;
// まんが: 重い本を広げて前へ落とし、範囲の中の物に当てる (止めるのではなく、押しつぶす)
inline constexpr float ChallengeBookDamage = 18;

// ---- 結果: こわした積み木の山 (チリも積もれば山となる) ----
// こわした積み木を、積み木の街の広場に 1 個ずつ降らせて立体の山に積む (ChallengeBlocksPile.cpp の BlocksPile)。カメラはてっぺんと一緒に上る。
// 山は四角い段を重ねた形で、段の一辺は ChallengePileRowsPerStep 段ごとに 1 つ狭くなる (すらりとした段々の塔)。一番下の段の一辺 base は、
// 全部の段がそろう数がこわした数を越えない一番大きいもの。余った分は山のふもとのまわりに輪にして置く (先に積む)。
// 段の中は決まった順にばらばらに置き (上から降ってくるように見える)、金の積み木は最後に積むので、山のてっぺんが金になる。
// 高さは段の数 x ChallengePileBlockCm。山の積み木 1 個は 1m とみる (山のまわりの家 (高さ 6〜8m ほどに見える) や木と並べて、見た目に合う高さ)
inline constexpr float ChallengePileBlockCm = 100;
// 1 個の置き場所: 山の真ん中からの x・z (積み木の数) と段 (row。0 が地面)
struct PileSlot {
	float x = 0, z = 0;
	int row = 0;
};
// 段の一辺は ChallengePileRowsPerStep 段ごとに 1 つ狭くなる (すらりとした段々の塔。少ない数でも高く積み上がる)
inline constexpr int ChallengePileRowsPerStep = 4;
inline int ChallengePileFull(int base) {
	return ChallengePileRowsPerStep * base * (base + 1) * (2 * base + 1) / 6;
}
int ChallengePileBase(int count);
std::vector<PileSlot> ChallengePileLayout(int count);
int ChallengePileRows(const std::vector<PileSlot>& slots);
// 山のランク: こわした数が ChallengePileRankCount を越えるごとに C → B → A → S (ステージには 2 万個ほどある)
inline constexpr int ChallengePileRankCount[] = {360, 1150, 2650};
int ChallengePileRankIndex(int count);
const char* ChallengePileRank(int count);
// 宇宙まで積もる: こわした積み木を、始めの山 (core。1 個 1 m) と、その山をひと回りずつ包む殻 (shells) に分けて積む。
// 殻の積み木は、前の殻の積み木の grow 倍の大きさ (積むほど積み木が大きくなる。カメラも同じ割合で離れるので、てっぺんの積み木は
// いつも同じくらいの大きさに見え、街や地面だけが下へ遠ざかっていく)。殻は山と同じ形 (段の一辺は ChallengePileRowsPerStep 段ごとに 1 つ狭くなる。
// 坂の傾きが同じなので、どの高さでも前の殻の外側) で、一番下の段は前の殻より積み木 1 個ぶん広い。中は見えないので外側の 1 個分だけ。
// 積み木はどれもこわした積み木 (数は合う)。最後に殻 1 つぶんに足りない積み木は、次の殻の下の段から積む (積みかけの殻)
// grow は、全部積んだ高さが、こわした数で決まる高さ (ChallengePileTargetMeters) になるように選ぶ
// (ランクが上がる数 (360・1150・2650 個) で、空 (300m)・雲の上 (5km)・宇宙 (100km)。7000 個で 2300km を越えて、地球が丸く見える。
//  その先は殻ではなく、山のてっぺんから月へ伸びる塔 (PileSpire))
struct PileShell {
	float size = 1;
	int side = 1, rows = 1, blocks = 0, full = 0;
	float Height() const {
		return float(rows) * size;
	}
	float Width() const {
		return float(side) * size;
	}
	// 積み終わった殻か (積みかけの殻は、中の殻を隠さない)
	bool Complete() const {
		return blocks >= full;
	}
};
// 殻の段 row の一辺と、その段の積み木の数 (外側の輪。2 以下はうめる)
inline int ChallengePileShellSide(const PileShell& s, int row) {
	return std::max(1, s.side - row / ChallengePileRowsPerStep);
}
inline int ChallengePileShellRowBlocks(int side) {
	return side <= 2 ? side * side : 4 * (side - 1);
}
// 少ないうち (ChallengePileGiantFrom 個まで) は殻を作らず、1 個 1 m の山だけ
inline constexpr float ChallengePileGiantFrom = 120;
inline constexpr float ChallengePileTargetCount[] = {ChallengePileGiantFrom, 360, 1150, 2650, 7000},
                       ChallengePileTargetM[] = {16, 300, 5000, 100000, 2300000};
// 殻 1 つで積み木が大きくなる倍率の上限 (急に大きくならないように)
inline constexpr float ChallengePileGrowMax = 2.2f;
inline constexpr float ChallengePileTargetMax = 2300000;
// こわした数で決まる山の高さ (m): 目安の点を、数の対数と高さの対数でなめらかにつなぐ (最後の点より多いときは、最後の区間と同じ伸び方)
float ChallengePileTargetMeters(int count);
// 月へ伸びる塔: 地球がまるく見える高さ (ChallengePileSpireFrom 個) を越えた分の積み木は、山のてっぺんから 2 x 2 の柱にして真上へ積む。
// 段ごとに積み木が grow 倍に大きくなり (どんどん伸びる)、ChallengePileMoonCount 個で月 (ChallengePileMoonM m 先) にとどく。それより多くても月で止まる
inline constexpr int ChallengePileSpireFrom = 7000, ChallengePileMoonCount = 10000;
inline constexpr float ChallengePileMoonM = 3.8e8f, ChallengePileMoonRadiusM = 1.737e6f;
// 積み木の山の上に立つ塔 (積み木の数・段ごとの大きさ)
struct PileSpire {
	int blocks = 0;
	// 塔の下の高さ・一番下の段の積み木の大きさ (どちらも始めの山の積み木 1 個が 1)・段ごとの大きくなる倍率
	float base = 0, size = 1, grow = 1;
	bool moon = false;
	int Layers() const {
		return (blocks + 3) / 4;
	}
	// 段 layer の下の高さと積み木の大きさ
	float Bottom(int layer) const {
		return BottomAt(float(layer));
	}
	// (段の途中も含めた、なめらかな高さ。カメラが段ごとに跳ねないように)
	float BottomAt(float layer) const {
		return base + (grow > 1.0001f ? size * (std::pow(grow, layer) - 1) / (grow - 1) : size * layer);
	}
	float Size(int layer) const {
		return size * std::pow(grow, float(layer));
	}
	// 積み木が landed 個着いたときのてっぺん
	float Top(int landed) const {
		return Bottom((std::min(landed, blocks) + 3) / 4);
	}
};
// 結果の山の分け方: 始めの山の数 (core) と殻と、月へ伸びる塔
struct PilePlan {
	int core = 0;
	std::vector<PileShell> shells;
	PileSpire spire;
};
const PilePlan& ChallengePilePlan(int count);
inline std::vector<PileShell> ChallengePileShells(int count) {
	return ChallengePilePlan(count).shells;
}
// 殻の積み木の置き場所 (殻の真ん中からの x・z (殻の積み木の数) と段)。下の段から、段の中は決まった順にばらばら
std::vector<PileSlot> ChallengePileShellLayout(const PileShell& s, uint32_t seed);
// 殻の積み木が landed 個着いたときの高さ (本当の積み木 1 個が 1。下の段から積むので、最後に着いた積み木の段まで)
float ChallengePileShellTop(const PileShell& s, int landed);

// ---- 積み木クラッシャー ----
// 積み木は 3 種類: 普通 (小さくても壊せる)・硬い (当たりから armor を引いて削る。弱い当たりは効かない)・金色 (高得点。まわりを囲まれている)
// 大きさの基準 unit (チャレンジを始めたときの体の半径) で 1 辺 ChallengeBlockSize の立方体。体が大きいほど威力 (BattlePower) が上がり、硬い積み木を壊しやすい
enum class BlockType : uint8_t { Normal, Hard, Gold };
inline constexpr int ChallengeBlockScore[] = {10, 30, 100};
inline constexpr float ChallengeBlockHp[] = {10, 40, 20}, ChallengeBlockArmor[] = {0, 12, 6};
inline constexpr float ChallengeBlockSize = 1;
// 衝撃の相手としての番号 (この番号から積み木の並びの順)
inline constexpr uint32_t ChallengeBlockIdBase = 0x40000000u;
// ひび (消しゴム・まんが): 受ける当たりが ChallengeFragileTake 倍で、硬さを無視する。色ぬり: 塗った積み木は得点が ChallengePaintScore 倍
// においの雲: 中の積み木を 1 秒に ChallengeSmellDps ずつ削る (硬さは引く)。吸い寄せた積み木は、引き寄せる中心から ChallengeSuckReach (積み木の大きさの倍率) で回収して得点
inline constexpr float ChallengeFragileTake = 2, ChallengePaintScore = 1.5f, ChallengeSmellDps = 14,
                       ChallengeSuckReach = 1.6f;
// 配置: 体の位置 (戦う円の真ん中) から前 (+z) に並べる。pattern は 0 長い壁・1 円形・2 高い塔・3 硬い密集地
// x・z は unit を単位にした位置、level は下から何段目
struct BlockSpot {
	float x = 0, z = 0;
	int level = 0;
	BlockType type = BlockType::Normal;
	// (積み木の街だけ) この高さより下から始まる面に置く (BlocksLandRules.h)
	float y = 1;
	// 普通の積み木の色 (おもちゃの 6 色の番号: 0 赤・1 黄・2 青・3 緑・4 桃・5 白。-1 は番号から決める)。絵や文字を描く並べ方に使う
	int color = -1;
};
// pattern 4 は専用の立体ステージ「積み木の街」(形と配置は BlocksLandRules.h)。ふだんはこれを使い、0〜3 は平らな場の確認用 (--challenge-pattern=番号・実測)
inline constexpr int ChallengeBlockPatterns = 5, ChallengeBlocksStagePattern = 4;
const char* ChallengeBlockPatternName(int pattern);

std::vector<BlockSpot> ChallengeBlockLayout(int pattern);

} // namespace Game::Chrono
