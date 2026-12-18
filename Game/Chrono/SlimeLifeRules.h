// SlimeLifeRules.h
// スライムの生活モードの規則 (調合・体の動き・取り込み・成長・被弾と分裂)。エンジンに依存しない。
#pragma once
#include "ChronoRules.h"
#include "../Data/SlimeTuning.h"
#include <array>
#include <cstdint>
#include <vector>
#include <string>
namespace Game::Chrono {
// 開始と最大の量・変形に必要な量・接触吸収できる量・体の数 (本体 1 + 子 12)
inline constexpr float LifeStartMass = 100, LifeMaxMass = 6000;
inline constexpr float LifeInitialGroupMass = LifeStartMass;
inline constexpr float LifeHammerMass = 180, LifeSwordMass = 300, LifePlaneMass = 480;
inline constexpr float LifeContactAbsorbMass = 180;
inline constexpr size_t LifeBodyCount = 13;
// 子分の行動範囲: 本体から離れて狩れる距離・索敵の距離・本体へ戻り始める距離・見失って呼び戻す距離・撤退する体力の割合
inline constexpr float LifeChildHuntRange = 48, LifeChildSight = 36, LifeChildLeash = 62, LifeChildLostRange = 120,
                       LifeChildRetreatHealth = .35f;
// 体の行動 (待機・取り込み・各武器・回復) と、変形を解放するアイテム
enum class LifeAction { Idle, Engulf, Hammer, Sword, Plane, Tire, Hydrant, Restore, Signal, Vacuum, Spring };
enum class LifeMorphItem { None, Tire, Hydrant, Signal, Vacuum, Spring };
// ---- 体の行動ごとのデータテーブル (データドリブン) ----
// 必要量・攻撃時間・ダメージ・形・表示名・アイコン・案内を行動ごとにまとめる。
// 各処理は LifeAction をキーにこの表を参照する。行動を増やすときは enum と表を更新する。
struct LifeActionDefinition {
	const char* name;            // 表示名 (HUD・デバッグ表示)
	float requiredMass;          // 変形に必要な量 (0 なら変形ではない)
	int fluidShape;              // 流体の形の番号 (0: 液体)
	const char* icon;            // 変形アイテムのアイコン (HUD)
	const char* lockedHint;      // 未解放のときの案内 (%d に必要な量が入る。nullptr なら出さない)
	const char* enterHint;       // 変形したときの案内 (戦闘モード)
	const char* enterHintDevour; // 変形したときの案内 (吸収モード。nullptr なら enterHint)
};
// 変形 1 つの固定のデータに、JSON で調整する攻撃の長さとダメージを足したもの
struct LifeActionData : LifeActionDefinition {
	float weaponDuration; // JSONで調整する攻撃の長さ (秒)
	float weaponDamage;   // JSONで調整するダメージ (大きさ1)
};
// LifeAction と同じ順に並べる。識別子・表示文・解放条件は固定、戦闘の調整値はJSON。
inline constexpr std::array<LifeActionDefinition, 11> LifeActionTable{{
    {"通常", 0, 0, "", nullptr, nullptr, nullptr},
    {"取り込み中", 0, 0, "", nullptr, nullptr, nullptr},
    {"ハンマー", LifeHammerMass, 1, "", "ゴミを吸い込んで本体%dまで育つと、ハンマーに変形できる",
     "ハンマー変形！ 左クリック・RTで叩きつけ (押し続けると連続) / R・Bで戻る",
     "ハンマー変形！ 左クリック・RTで大きな物を砕く / R・Bで戻る"},
    {"剣", LifeSwordMass, 2, "", "本体%dまで育つと変形できる", "剣変形！ 左クリック・RTで横なぎ / R・Bで戻る", nullptr},
    {"飛行機", LifePlaneMass, 3, "", "本体%dまで育つと変形できる", "飛行機変形！ 左クリック・RTで突撃 / R・Bで戻る",
     nullptr},
    {"タイヤ", 1, 4, "form_tire", "大通りの金色に光るタイヤを吸収すると、タイヤ変形が解放される",
     "タイヤ変形！ 左クリック・RT長押しで回転を溜め、離して突進 / R・Bで戻る",
     "タイヤ変形！ 転がるだけで通り道を吸い込む / 溜め突進で大きな物を砕く"},
    {"消火栓", 1, 5, "", "火事場の金色に光る消火栓を吸収すると、放水攻撃と防御を解放",
     "消火栓変形！ 左クリック・RTで放水 / 右クリック・LTで水の防御 / R・Bで戻る", nullptr},
    {"復元中", 0, 0, "", nullptr, nullptr, nullptr},
    {"信号機", 1, 6, "", "交差点の金色に光る信号機を吸収すると、信号機変形を解放",
     "信号機変形！ 左クリック・RTで 赤 → 青 → 黄 の順に信号を出す / R・Bで戻る", nullptr},
    {"掃除機", 1, 7, "form_vacuum", "住宅街の大通りの金色に光る掃除機を吸収すると、掃除機変形が解放される",
     "掃除機変形！ 左クリック・RT長押しで前の小物を吸い込む", nullptr},
    {"バネ", 1, 8, "form_spring", "商店街の大通りの金色に光るバネを吸収すると、バネ変形が解放される",
     "バネ変形！ 左クリック・RT長押しで溜めて、離すと建物を飛び越える", nullptr},
}};
LifeActionData LifeActionInfo(LifeAction action);
// 変形したときの案内 (モードで違う場合は吸収モード用を使う)
const char* LifeEnterHint(LifeAction action, bool devour);
// 変形に必要な量 / 量が足りるか
float LifeRequiredMass(LifeAction action);
inline bool LifeCanMorph(float mass, LifeAction action) {
	return LifeRequiredMass(action) > 0 && mass >= LifeRequiredMass(action);
}
// スライムの色 (HSV)。RGB との変換と、古い保存形式の色
struct SlimeColor {
	float h = .26190476f, s = .875f, v = .8f;
	// HSV から RGB へ変換する
	Vec ToRGB() const;
	// RGB から HSV へ変換する
	static SlimeColor FromRGB(Vec rgb);
	// 古い番号の色
	static SlimeColor Legacy(int index);
};
// 調合のレシピ (水・ホウ砂水・洗濯のり・泡の割合と色)。割合から各性能を計算する
struct SlimeRecipe {
	// 材料の配合 (水・ホウ砂水・洗濯のり・泡)
	std::array<int, 4> mix{40, 35, 25, 0};
	SlimeColor color;
	// 材料の割合 (合計に対する)
	float RecipeValue(Data::RecipeParameter parameter) const;
	float RecipeValue(const Data::RecipeCurve& curve) const;
	float Ratio(int i) const {
		return float(mix[size_t(i)]) / float(std::max(1, mix[0] + mix[1] + mix[2] + mix[3]));
	}
	// 移動の速さ・加速・減速・重力・跳ねる高さ・反発
	float Speed() const;
	float Acceleration() const {
		return RecipeValue(Data::RecipeParameter::Acceleration);
	}
	float Braking() const {
		return RecipeValue(Data::RecipeParameter::Braking);
	}
	float Gravity() const {
		return RecipeValue(Data::RecipeParameter::Gravity);
	}
	float Bounce() const {
		return RecipeValue(Data::RecipeParameter::Bounce);
	}
	float Rebound() const;
	// 取り込みの時間・距離・正面の広さ・つかみ続ける余裕
	float AbsorbDuration() const {
		return RecipeValue(Data::RecipeParameter::AbsorbDuration);
	}
	float AbsorbRange() const {
		return RecipeValue(Data::RecipeParameter::AbsorbRange);
	}
	float AbsorbDot() const {
		return RecipeValue(Data::RecipeParameter::AbsorbDot);
	}
	float AbsorbHold() const {
		return RecipeValue(Data::RecipeParameter::AbsorbHold);
	}
	// 踏みつけのダメージと範囲
	float StompDamage() const {
		return RecipeValue(Data::RecipeParameter::StompDamage);
	}
	float StompRadius() const {
		return RecipeValue(Data::RecipeParameter::StompRadius);
	}
	// 被ダメージの倍率・分裂の量・子の速さ・子の攻撃
	float DamageMultiplier() const {
		return RecipeValue(Data::RecipeParameter::DamageMultiplier);
	}
	float SplitCap() const {
		return RecipeValue(Data::RecipeParameter::SplitCap);
	}
	float SplitRatio() const {
		return RecipeValue(Data::RecipeParameter::SplitRatio);
	}
	float ChildSpeed() const {
		return Speed() * RecipeValue(Data::RecipeParameter::ChildSpeedMultiplier);
	}
	float ChildCooldown() const;
	float ChildDamage() const {
		return RecipeValue(Data::RecipeParameter::ChildDamage);
	}
	// 一番多い材料で決まる型・名前・得意・注意
	int Style() const;
	// 型ごとの名前・得意・注意 (データテーブル。先頭がバランス型、以降は Style() の 0〜3)
	struct StyleText {
		const char* name;
		const char* strength;
		const char* weakness;
	};
	const StyleText& StyleInfo() const;
	const char* StyleName() const {
		return StyleInfo().name;
	}
	const char* Strength() const {
		return StyleInfo().strength;
	}
	const char* Weakness() const {
		return StyleInfo().weakness;
	}
	// 液体の見た目の値 (広がり・粘性・減衰・まとまり・表面張力・揺れ)
	float Spread() const {
		return RecipeValue(Data::RecipeParameter::Spread);
	}
	float Viscosity() const {
		return RecipeValue(Data::RecipeParameter::Viscosity);
	}
	float Damping() const {
		return RecipeValue(Data::RecipeParameter::Damping);
	}
	float Cohesion() const {
		return RecipeValue(Data::RecipeParameter::Cohesion);
	}
	float SurfaceTension() const {
		return RecipeValue(Data::RecipeParameter::SurfaceTension);
	}
	float Slosh() const {
		return RecipeValue(Data::RecipeParameter::Slosh);
	}
};
// 武器の攻撃の状態 (時間・先行入力・攻撃中か・形ができたか)
struct LifeWeaponAttack {
	// 攻撃の経過時間・前フレームの経過時間・先行入力
	float age = 0, previousAge = 0, buffer = 0;
	bool active = false, ready = false;
	// タイヤ: その場で溜めた回転 (0〜1)・突進の残り時間・突進の強さ・溜めているか
	float charge = 0, dash = 0, dashPower = 0;
	bool charging = false;
};
// 触手でつかんだ対象 (対象・位置・報酬・確定・取り消し)
struct LifeGrab {
	uint32_t target = 0xffffffffu;
	Vec at{};
	float reward = 0;
	float cancelAge = 0;
	bool committed = false, cancelled = false;
};
// スライムの体 1 つの状態 (位置・向き・液体の形・量・体力・行動・武器・つかみ・粒子数・解放)
struct LifeBody {
	// 位置・前方向・液体の前方向・取り込みの位置・速度
	Vec at{}, forward{0, 0, 1}, liquidForward{0, 0, 1}, engulfPoint{}, velocity{};
	Vec previousForward{0, 0, 1}; // 前フレームの武器の基準の向き (角速度に使う)
	// ワールド空間の水平のひずみ (xx-zz, xz)。長い体を回すのではなく形を混ぜて、
	// 古い伸びが新しい向きへ緩むようにする
	Vec flowShape{};
	// 液体のずれ・核の先行・核の速度
	Vec fluidOffset{}, coreLead{}, coreVelocity{};
	// 縦横比・空中の割合・動きの量
	float aspect = 1, aspectVelocity = 0, air = 0, motion = 0;
	// 操作を待っている間の盛り上がり (0: 普段の平たい形、1: ドーム型)
	float dome = 0;
	// 量・体力・待ち時間・時間・行動の時間・成長の予約・戻る長さ
	float mass = 0, health = 0, maxHealth = 0, cooldown = 0, age = 0, actionAge = 0, pendingGrowth = 0,
	      restoreDuration = Data::SlimeSettings()->restoreSeconds;
	// 取り込みの目標
	uint32_t target = 0xffffffffu;
	LifeAction action = LifeAction::Idle;
	// 攻撃の番号
	uint64_t attackSerial = 0;
	LifeWeaponAttack weapon;
	std::vector<LifeGrab> grabs;
	// つかみ始めた位置
	Vec grabOrigin{};
	// 割り当てられた粒子数
	uint32_t particles = 0;
	// 倒れたか・取り込みを確定したか・反発できるか
	bool down = false, committed = false, reboundAvailable = false;
	bool tireUnlocked = false;
	bool hydrantUnlocked = false;
	bool signalUnlocked = false;
	bool vacuumUnlocked = false, springUnlocked = false;
	// バネの縦の伸び (1 が普段。溜めると縮み、跳ぶと伸びる)
	float springStretch = 1;
	float tireAngle = 0;
	float tireSpin = 0; // その場で溜めているタイヤの回転の速さ (ラジアン/秒)
	// 子分の自律行動: 狙っている敵・巡回の目標と残り時間・撤退中か
	uint32_t hunt = 0xffffffffu;
	Vec patrol{};
	float patrolClock = 0;
	bool retreating = false;
};
// 体が変形できるか (タイヤ・消火栓・信号機は解放が必要)
bool LifeCanMorph(const LifeBody& body, LifeAction action);
// 開始の大きさより上では強く成長する。小さな破片は小さな体積のまま
float LifeScale(float mass);
// 量あたりの粒子の密度
float LifeDensity(float mass, uint32_t particles, uint32_t totalParticles);
// 取り込める条件: 量が足り、相手の体力が 3 割以下
inline bool LifeCanAbsorb(float mass, float required, float health = 0, float maxHealth = 1) {
	return mass >= required && health <= maxHealth * .3f;
}
// なめらかな 0〜1 / 水平の距離
float LifeSmooth(float t);
float LifeDistance(Vec a, Vec b);
// 移動の速度を目標へ近づける (加速と減速、空中では弱い)
Vec LifeMoveVelocity(Vec velocity, Vec wish, const SlimeRecipe& recipe, bool grounded, float dt, float speedScale = 1);
// 体の動きの更新: 液体の向き・中心の遅れ・流れによる伸び・着地のつぶれ・空中の割合
void LifeTickMotion(
    LifeBody& b, const SlimeRecipe& recipe, Vec velocity, bool grounded, bool landed, float dt, Vec facing = {});
// 体の半径 (広がり・高さの比・空中の丸さ・大きさ)
// ドーム型で操作を待つときの縦横比 (普段は 1)
inline constexpr float LifeDomeAspect = 1.55f;
Vec LifeRadii(const LifeBody& b, const SlimeRecipe& recipe);
// 対象が口の前の取り込み範囲にあるか
bool LifeInMouth(
    Vec from, Vec forward, Vec target, float mass, float extra = 0, const SlimeRecipe& recipe = SlimeRecipe{});
// 調合室の試し / 取り込める物 (位置・必要な量・報酬・見た目・変形アイテム)
enum class SlimeTrial { None, Move, Absorb, Hit };
// radius は吸収モードで覆えるかを決める大きさ、reach は塀のように長い物を覆える距離の余裕
struct LifeCollectible {
	Vec at{};
	float required = 20, reward = 12;
	bool active = true;
	uint32_t visual = 0xffffffffu;
	bool orb = false;
	LifeMorphItem morphItem = LifeMorphItem::None;
	float radius = 1, reach = 0;
	// 砕けて飛んだ欠片: 描く半径 (0 なら普通の球)・飛び始めた位置と時刻
	float shard = 0, shardStart = 0;
	Vec shardFrom{};
	// 吸収モードで手が届かないか (飛んでいる途中など)・目印を立てる物か
	bool sealed = false, beacon = false;
	// 吸収モードで飲めないときに体を止める足元の半径 (0 なら止めない) と高さ
	float foot = 0, height = 0;
	// 地面に立つ部分ごとの丸 (x, z は at からのずれ、y は半径)。空なら foot の丸 1 つで止める。
	// 木の幹・電柱の柱・鳥居の 2 本の柱のように、上に広がる部分では止めない
	std::vector<Vec> feet;
};
// 報酬の大きさ別の段階・球の半径・色
inline int LifeOrbTier(float reward) {
	return reward >= 30 ? 2 : reward >= 18 ? 1 : 0;
}
float LifeOrbRadius(float reward);
Vec LifeOrbColor(float reward);
// 信号機の色と状態: 次に出す色・次に使えるまでの待ち時間 (とその長さ)・光らせる残り時間と色。
// 色は赤 → 青 → 黄の順にしか進まず、黄の後は長く点検する
enum class SignalColor : uint8_t { Red, Green, Yellow };
// 信号機の状態 (次の色・待ち時間・点滅)
struct SignalState {
	SignalColor next = SignalColor::Red, flashed = SignalColor::Red;
	float wait = 0, waitTotal = 0, flash = 0;
};
// スライムの生活の全体の状態 (体・取り込める物・レシピ・調合室の見本・成績・段階・入力の前回値)
struct SlimeLife {
	// 本体・子 (13 体)
	std::array<LifeBody, LifeBodyCount> bodies{};
	// 取り込める物
	std::vector<LifeCollectible> props;
	// 調合のレシピ
	SlimeRecipe recipe;
	// 調合室の見本と子
	LifeBody preview;
	LifeBody previewChild;
	// 試しの状態
	SlimeTrial trial = SlimeTrial::None;
	float trialAge = 0, trialDistance = 0, trialMessageAge = 0;
	float previewImpact = 0;
	std::string trialMessage;
	// 調合室の時間・ジャンプの時間・材料の滴
	float labAge = 0, previewJumpClock = 0, previewMix = 0;
	bool previewAuto = true, previewPoke = false, previewJump = false;
	int colorDrag = 0;
	// 選んでいる変形
	LifeAction form = LifeAction::Tire;
	// 時間・メッセージ・待ち時間・変形の時間
	float age = 0, messageAge = 0, stompCooldown = 0, contactCooldown = 0, morphAge = 0;
	// 取り込んだ量・タックル・タイヤのお知らせ
	float absorbedMass = 0, tackleTime = 0, tireNotice = 0, signalNotice = 0;
	// 信号機の色の順と待ち時間
	SignalState signal;
	// 消火栓のお知らせ・水の発射の残り
	float hydrantNotice = 0, waterAttackBudget = 0, waterGuardBudget = 0, waterHitClock = 0;
	bool waterAttack = false, waterGuard = false;
	// 水の命中と防御の数
	int waterHits = 0, waterBlocks = 0;
	int waterGuardRow = 0;
	// 成績
	int absorbed = 0, childHits = 0, stomps = 0, hammerHits = 0, splits = 0;
	int step = 0; // 街のステージの段階 (CityStageRules.h)
	float stepDelay = 2;
	// 変形の版と攻撃の番号
	uint64_t revision = 1;
	uint64_t nextAttack = 1;
	// 調合室・前フレームの入力
	bool lab = true, previousAbsorb = false, previousFire = false, previousReturn = false;
	bool chargeLocked = false; // 変形に使った押下では、離すまでタイヤの溜めを始めない
	bool previousLab = false, stomping = false, deployRequested = false;
	// メッセージ
	std::string message;
	// 全体の量 / 予約中を含む量
	float TotalMass() const;
	float ReservedMass() const;
	// 子の上限 (成長で増える) / 子の数
	int ChildLimit() const;
	int ChildCount() const;
};
// 解放は取り込みが確定したときだけ (触手でも接触でも)。子が
// 集めても本体の形が解放される。予約や取り消しでは解放しない
void LifeUnlockMorphItem(SlimeLife& life, uint32_t target);
// 対象が既に触手でつかまれているか
bool LifeTargetReserved(const SlimeLife& life, uint32_t target);
// 接触吸収できるか (十分に大きく、相手が小さい)
bool LifeCanContactAbsorb(
    const LifeBody& body, Vec from, Vec target, float required, float hp, float maxHp, const SlimeRecipe& recipe);
// 触れた物をすぐ吸収して成長する
bool LifeCollectTouch(
    SlimeLife& life, uint32_t target, Vec at, float required, float hp, float maxHp, float reward, Vec from);
// 取り込みの触手でつかむ対象を追加する
bool LifeAddGrab(
    SlimeLife& life, LifeBody& body, uint32_t target, Vec at, float required, float hp, float maxHp, float reward);
// つかんだ対象を持ち続けられるか
bool LifeHoldGrab(const LifeBody& body, Vec at, const SlimeRecipe& recipe);
// つかんだ対象の取り込みを確定する (成長は回復の後)
bool LifeCommitGrab(SlimeLife& life, LifeBody& body, LifeGrab& grab);
// 取り込みを始めたいか / 行動中の移動の速さの倍率
inline bool LifeWantsAbsorb(bool held, const LifeBody& body) {
	return held && body.action == LifeAction::Idle && !body.down;
}
float LifeTravelScale(const LifeBody& body);
// 体を初期化する (本体だけ)
void LifeInitializeBodies(SlimeLife& life, uint32_t particles);
// プレイヤーと子のどちらが取り込んでも本体が成長する。成長は
// 回復の後で確定し、待っている報酬も上限に数える
float LifeCompleteGrowth(SlimeLife& life, LifeBody& collector);
// 受けた攻撃はすべて体力を減らす (子の上限でも)。生きている破片は
// 本体からまとまりを奪う。最低体力の保護は無い
int LifeTakeHit(SlimeLife& life, float damage);
} // namespace Game::Chrono
