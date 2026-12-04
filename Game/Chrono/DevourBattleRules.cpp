// DevourBattleRules.cpp
// 物の種類から決まる能力の名前・時間・突進の強さと、当たりの効果。
#include "DevourBattleRules.h"

namespace Game::Chrono {

BattleKind BattleKindOf(const std::string& name, bool& building) {
	building = name == "building";
	if (name == "ride")
		return BattleKind::Ride;
	if (name == "smash")
		return BattleKind::Smash;
	if (name == "guard")
		return BattleKind::Guard;
	if (name == "heal")
		return BattleKind::Heal;
	return BattleKind::Throw;
}

const char* BattleActionName(BattleAction a) {
	static constexpr const char* names[] = {"投げる",       "轢く",       "叩く",           "守る",       "回復",
	                                        "回る翼",       "水鉄砲",     "転がる",         "こま",       "剣",
	                                        "飛ぶ",         "ばね",       "吸い込む",       "ラジコン",   "歩の突き",
	                                        "香車の突進",   "桂馬跳び",   "銀の突き",       "金の突き",   "角のビーム",
	                                        "飛車のビーム", "王の威光",   "ばらまき",       "積み木の塔", "ドミノ倒し",
	                                        "色ぬり",       "おとり",     "はじく",         "円盤",       "はねる",
	                                        "追いかける",   "扇投げ",     "突き抜ける",     "一時停止",   "読みふける",
	                                        "閉じ込める",   "貼り付ける", "消して弱らせる", "熱いお茶",   "起き上がり",
	                                        "招く",         "お茶で回復", "ふわふわ",       "におい"};
	return names[std::min(int(a), int(BattleAction::Count) - 1)];
}

BattleAction BattleActionOf(const std::string& action, const std::string& category) {
	static constexpr const char* keys[] = {
	    "throw",   "ride",   "smash",  "guard",  "heal",  "heli", "water", "roll",   "spin",   "sword", "fly",
	    "spring",  "vacuum", "rc",     "fu",     "kyo",   "kei",  "gin",   "kin",    "kaku",   "hi",    "ou",
	    "marbles", "tower",  "domino", "paint",  "decoy", "coin", "disc",  "bounce", "homing", "fan",   "pierce",
	    "pause",   "read",   "cage",   "sticky", "erase", "tea",  "roly",  "beckon", "brew",   "fluff", "smell"};
	for (int i = 0; i < int(BattleAction::Count); ++i)
		if (action == keys[i])
			return BattleAction(i);
	if (category == "ride")
		return BattleAction::Ride;
	if (category == "smash")
		return BattleAction::Smash;
	if (category == "guard")
		return BattleAction::Guard;
	if (category == "heal")
		return BattleAction::Heal;
	return BattleAction::Throw;
}

float BattleActionTime(BattleAction a) {
	static constexpr float t[] = {0,    1.f, .74f, 5,   .9f,  1.6f, 1.4f, 1.4f, 2.f, .5f,  1.1f, 1.f, 1.6f, 1.8f, .4f,
	                              1.2f, .6f, .45f, .5f, .55f, .55f, 3.f,  .3f,  .4f, 1.1f, .5f,  .4f, 0,    0,    0,
	                              0,    0,   0,    0,   0,    0,    0,    .6f,  0,   4.f,  0,    0,   0,    0};
	return t[std::min(int(a), int(BattleAction::Count) - 1)];
}

float BattleDashBoost(BattleAction a) {
	return a == BattleAction::Roll  ? 2.2f
	       : a == BattleAction::Fly ? 3.4f
	       : a == BattleAction::Rc  ? 3.f
	       : a == BattleAction::Kyo ? 3.6f
	       : a == BattleAction::Kei ? 4.2f
	       : a == BattleAction::Fu  ? 2.4f
	                                : 2.6f;
}

const char* ImpactEffectName(ImpactEffect e) {
	static constexpr const char* names[] = {"hit",    "pull", "push_out", "wall", "stun",
	                                        "weaken", "burn", "capture",  "zone", "self"};
	return names[std::min(int(e), int(ImpactEffect::Count) - 1)];
}

bool BattleImpactTouches(const BattleImpact& i, Vec p, float radius) {
	Vec d = p - i.at;
	if (i.flat)
		d.y = 0;
	switch (i.shape) {
	case ImpactShape::Sphere:
		return Length(d) <= i.reach + radius;
	case ImpactShape::Cone: {
		const float dist = Length(d);
		if (dist > i.reach + radius)
			return false;
		if (dist <= .01f)
			return true;
		Vec aim = i.dir;
		if (i.flat)
			aim.y = 0;
		return Dot(d * (1 / dist), Unit(aim)) >= i.cone;
	}
	case ImpactShape::Segment: {
		Vec a = i.at, b = i.to;
		if (i.flat) {
			a.y = b.y = p.y;
		}
		const Vec ab = b - a;
		const float t = std::clamp(Dot(p - a, ab) / std::max(1e-6f, Dot(ab, ab)), 0.f, 1.f);
		return Length(p - (a + ab * t)) <= i.width + radius;
	}
	case ImpactShape::Strip: {
		Vec f = i.dir;
		f.y = 0;
		f = Unit(f);
		const Vec side{f.z, 0, -f.x};
		const float along = Dot(d, f);
		return std::abs(Dot(d, side)) <= i.width + radius && along >= -i.back && along <= i.reach;
	}
	}
	return false;
}

} // namespace Game::Chrono
