// WeaponCraftRules.cpp
// 武器づくりのレベル・強化の名前と、合体した弾の当たり。
#include "WeaponCraftRules.h"

namespace Game::Chrono {

bool& CraftScreenOpen() {
	static bool open = false;
	return open;
}

const char* CraftPartRole(int part) {
	static constexpr const char* names[] = {"本体", "材料", "材料"};
	return names[std::clamp(part, 0, CraftParts - 1)];
}

const char* FuseTraitName(FuseTrait t) {
	static constexpr const char* names[] = {"追尾", "貫通", "跳ねる", "転がる",   "重い", "分裂",
	                                        "爆発", "連鎖", "回転",   "揺らす",   "熱い", "吸い寄せ",
	                                        "速い", "塗り", "壁",     "ふわふわ", "ひび", "戻る"};
	return names[std::min(int(t), FuseTraitCount - 1)];
}

const char* FuseTraitWord(FuseTrait t) {
	static constexpr const char* words[] = {"追いかける", "突き抜ける",   "跳ねる",    "転がる",       "重い",
	                                        "分かれる",   "爆発する",     "跳び移る",  "回る",         "揺さぶる",
	                                        "熱い",       "吸い寄せる",   "速い",      "たっぷり塗る", "壁を建てる",
	                                        "ふわふわ",   "ひびを入れる", "戻ってくる"};
	return words[std::min(int(t), FuseTraitCount - 1)];
}

std::array<FuseTrait, 2> FuseTraitsOf(BattleAction a) {
	using T = FuseTrait;
	constexpr T N = T::Count;
	switch (a) {
	case BattleAction::Ride:
		return {T::Speed, T::Roll};
	case BattleAction::Rc:
		return {T::Speed, T::Homing};
	case BattleAction::Fly:
		return {T::Homing, T::Speed};
	case BattleAction::Smash:
		return {T::Heavy, T::Explode};
	case BattleAction::Guard:
		return {T::Bounce, T::Wall};
	case BattleAction::Heal:
		return {T::Paint, T::Float};
	case BattleAction::Heli:
		return {T::Return, T::Float};
	case BattleAction::Water:
		return {T::Paint, T::Speed};
	case BattleAction::Roll:
		return {T::Roll, T::Heavy};
	case BattleAction::Spin:
		return {T::Spin, N};
	case BattleAction::Sword:
		return {T::Pierce, T::Spin};
	case BattleAction::Spring:
		return {T::Bounce, N};
	case BattleAction::Vacuum:
		return {T::Magnet, N};
	case BattleAction::Fu:
		return {T::Pierce, N};
	case BattleAction::Kyo:
		return {T::Pierce, T::Speed};
	case BattleAction::Kei:
		return {T::Bounce, T::Split};
	case BattleAction::Gin:
		return {T::Split, N};
	case BattleAction::Kin:
		return {T::Split, T::Heavy};
	case BattleAction::Kaku:
		return {T::Pierce, T::Split};
	case BattleAction::Hi:
		return {T::Pierce, T::Speed};
	case BattleAction::Ou:
		return {T::Explode, T::Heavy};
	case BattleAction::Marbles:
		return {T::Split, T::Roll};
	case BattleAction::Tower:
		return {T::Wall, N};
	case BattleAction::Domino:
		return {T::Chain, T::Wall};
	case BattleAction::Paint:
		return {T::Paint, N};
	case BattleAction::Decoy:
		return {T::Explode, T::Magnet};
	case BattleAction::Coin:
		return {T::Chain, T::Speed};
	case BattleAction::Disc:
		return {T::Roll, T::Bounce};
	case BattleAction::Bounce:
		return {T::Bounce, N};
	case BattleAction::Homing:
		return {T::Homing, N};
	case BattleAction::Fan:
		return {T::Split, T::Speed};
	case BattleAction::Pierce:
		return {T::Pierce, T::Speed};
	case BattleAction::Pause:
		return {T::Stun, N};
	case BattleAction::Read:
		return {T::Stun, T::Heavy};
	case BattleAction::Cage:
		return {T::Stun, T::Magnet};
	case BattleAction::Sticky:
		return {T::Stun, N};
	case BattleAction::Erase:
		return {T::Weaken, N};
	case BattleAction::Tea:
		return {T::Burn, N};
	case BattleAction::Roly:
		return {T::Bounce, T::Heavy};
	case BattleAction::Beckon:
		return {T::Magnet, N};
	case BattleAction::Brew:
		return {T::Burn, T::Paint};
	case BattleAction::Fluff:
		return {T::Float, N};
	case BattleAction::Smell:
		return {T::Burn, T::Float};
	default:
		return {N, N};
	}
}

FuseLevels FuseLevelsOf(const std::array<BattleAction, CraftParts>& actions, int filled) {
	FuseLevels lv{};
	for (int i = 0; i < filled; ++i)
		for (FuseTrait t : FuseTraitsOf(actions[size_t(i)]))
			if (t != FuseTrait::Count)
				++lv[size_t(t)];
	return lv;
}

std::string FuseWeaponName(const FuseLevels& lv, const std::string& body) {
	std::vector<int> order;
	for (int t = 0; t < FuseTraitCount; ++t)
		if (lv[size_t(t)] > 0)
			order.push_back(t);
	std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return lv[size_t(a)] > lv[size_t(b)]; });
	std::string name;
	for (size_t i = 0; i < order.size() && i < 3; ++i)
		name += (i ? "・" : "") + std::string(FuseTraitWord(FuseTrait(order[i])));
	return name.empty() ? body : name + " " + body;
}

FusePattern FusePatternOf(const FuseLevels& lv) {
	auto L = [&](FuseTrait t) { return lv[size_t(t)]; };
	using T = FuseTrait;
	using P = FusePattern;
	if (L(T::Spin) && (L(T::Return) || L(T::Float) || L(T::Magnet) || L(T::Spin) >= 2))
		return P::Orbit;
	if (L(T::Float) && (L(T::Homing) || L(T::Split) || L(T::Float) >= 2))
		return P::Rain;
	if (L(T::Explode) && (L(T::Heavy) || L(T::Explode) >= 2))
		return P::Mortar;
	if (L(T::Wall) || (L(T::Stun) && (L(T::Explode) || L(T::Magnet) || L(T::Paint))))
		return P::Mine;
	if (L(T::Return))
		return P::Twin;
	if (L(T::Pierce) >= 2 || (L(T::Pierce) && L(T::Speed)))
		return P::Lance;
	if ((L(T::Bounce) && (L(T::Split) || L(T::Explode))) || L(T::Bounce) >= 2 || (L(T::Spin) && L(T::Burn)))
		return P::Ring;
	if (L(T::Speed) && (L(T::Chain) || L(T::Homing) || L(T::Speed) >= 2))
		return P::Burst;
	if (L(T::Split))
		return P::Fan;
	return P::Single;
}

const char* FusePatternName(FusePattern p) {
	static constexpr const char* names[] = {"一発", "扇撃ち",   "連なり撃ち", "全方位", "衛星",
	                                        "大砲", "降り注ぎ", "槍",         "置き罠", "挟み撃ち"};
	return names[std::min(int(p), int(FusePattern::Count) - 1)];
}

const char* FusePatternPhrase(FusePattern p) {
	static constexpr const char* phrases[] = {
	    "前へ 1 発ずつ投げる",      "扇に広げて撃つ",         "同じ向きへ続けて撃つ",
	    "体のまわり全部へ撃つ",     "体のまわりを回り続ける", "山なりに遠くへ落とす",
	    "近くの物の上から降らせる", "まっすぐ速く突き抜ける", "前の床に置き、近くの物ごと壊す",
	    "左右から弧を描いて挟む"};
	return phrases[std::min(int(p), int(FusePattern::Count) - 1)];
}

int FusePatternBase(FusePattern p) {
	static constexpr int base[] = {1, 3, 3, 6, 3, 1, 3, 1, 1, 2};
	return base[std::min(int(p), int(FusePattern::Count) - 1)];
}

float FusePatternInterval(FusePattern p) {
	// (衛星と置き罠は連打で出すので、押す速さが間隔になる。待ちは短め: 長いと連打が空振りする)
	static constexpr float k[] = {1, 1.1f, 1.4f, 1.6f, 1.f, 1.7f, 1.5f, .8f, .8f, 1.2f};
	return k[std::min(int(p), int(FusePattern::Count) - 1)];
}

float FuseMoveScale(const FuseLevels& lv) {
	auto L = [&](FuseTrait t) { return float(lv[size_t(t)]); };
	return std::clamp(
	    (1 + .2f * L(FuseTrait::Speed) + .1f * L(FuseTrait::Roll) + .06f * L(FuseTrait::Float)) /
	        (1 + .1f * L(FuseTrait::Heavy)),
	    .7f, 1.9f);
}

bool FuseBodyHits(const FuseLevels& lv) {
	return lv[size_t(FuseTrait::Spin)] || lv[size_t(FuseTrait::Heavy)] || lv[size_t(FuseTrait::Burn)] ||
	       lv[size_t(FuseTrait::Stun)];
}

std::vector<std::string> FuseBodyPhrases(const FuseLevels& lv) {
	auto L = [&](FuseTrait t) { return lv[size_t(t)]; };
	std::vector<std::string> phrases;
	const float move = FuseMoveScale(lv);
	if (move > 1.01f)
		phrases.push_back("体が " + std::to_string(int(std::lround((move - 1) * 100))) + "% 速く動く");
	else if (move < .99f)
		phrases.push_back("体が少し重い");
	if (FuseBodyHits(lv))
		phrases.push_back(L(FuseTrait::Spin) ? "体が回って触れた物を壊す" : "体当たりで触れた物をはじく");
	if (L(FuseTrait::Homing))
		phrases.push_back("近くの物へ狙いを合わせる");
	if (L(FuseTrait::Paint))
		phrases.push_back("歩いた跡も塗る");
	return phrases;
}

std::vector<std::string> FuseWeaponDescriptionPhrases(const FuseLevels& levels) {
	auto level = [&](FuseTrait trait) { return levels[size_t(trait)]; };
	std::vector<std::string> phrases;
	const FusePattern pattern = FusePatternOf(levels);
	if (pattern != FusePattern::Single) {
		phrases.push_back(
		    std::string("【") + FusePatternName(pattern) + (FusePatternTap(pattern) ? "・連打" : "") + "】" +
		    FusePatternPhrase(pattern));
	} else if (level(FuseTrait::Roll)) {
		phrases.push_back("床を転がり");
	} else if (level(FuseTrait::Homing) || level(FuseTrait::Float)) {
		phrases.push_back("宙を飛び");
	} else {
		phrases.push_back("放物線で飛び");
	}

	auto append = [&](FuseTrait trait, const std::string& phrase) {
		if (level(trait)) {
			phrases.push_back(phrase);
		}
	};
	// (チャレンジに相手はいない: 積み木に何が起きるかと、弾がどう動くかだけを書く)
	append(FuseTrait::Homing, "近くの物を追いかけ");
	append(FuseTrait::Speed, "とても速く");
	append(FuseTrait::Heavy, "大きく重く");
	append(FuseTrait::Pierce, std::to_string(FusePierceHits * level(FuseTrait::Pierce) + 1) + "個まで突き抜け");
	append(FuseTrait::Bounce, std::to_string(FuseBounces * level(FuseTrait::Bounce)) + "回跳ね");
	append(FuseTrait::Chain, "次の物へ跳び移り");
	append(FuseTrait::Spin, "回ってまとめて壊し");
	append(FuseTrait::Magnet, "まわりの物を吸い寄せ");
	append(FuseTrait::Return, "戻ってきて");
	append(FuseTrait::Paint, "通った跡を塗り");
	append(FuseTrait::Split, "当たると分かれ");
	append(FuseTrait::Stun, "当たった所のまわりを揺さぶって崩し");
	append(FuseTrait::Weaken, "当てた所にひびを入れて次の当たりを 2 倍にし");
	append(FuseTrait::Burn, "当てた積み木を焦がして崩し");
	append(FuseTrait::Explode, "爆発する");
	append(FuseTrait::Wall, "止まった所に積み木の壁を建てる");
	for (auto& p : FuseBodyPhrases(levels))
		phrases.push_back(p);
	return phrases;
}

int CraftValue(float radius, float unit) {
	const float r = radius / std::max(.01f, unit);
	return r < CraftValueMid ? 1 : r < CraftValueBig ? 2 : 3;
}

const char* CraftBoostName(int boost) {
	static constexpr const char* names[] = {"弾数", "威力", "連射"};
	return names[std::clamp(boost, 0, CraftBoostCount - 1)];
}

int CraftLevelNeed(int level, int cap) {
	const int n = std::clamp(level, 0, CraftLevels);
	return int(std::lround(float(cap) * float(n * (n + 1)) / float(CraftLevels * (CraftLevels + 1))));
}

int CraftLevelOf(int points, int cap) {
	int level = 0;
	while (level < CraftLevels && points >= CraftLevelNeed(level + 1, cap))
		++level;
	return level;
}

float CraftInterval(int points, int heavy, int cap) {
	const float slow = 1 / (CraftIntervalBase * (1 + .25f * float(heavy))), fast = 1 / CraftIntervalMin;
	return 1 / (slow + (fast - slow) * CraftShare(points, cap));
}

} // namespace Game::Chrono
