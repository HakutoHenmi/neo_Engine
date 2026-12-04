// DevourBattleShared.h
// 変形チャレンジ (DevourBattle*.cpp・BattleAbility.cpp) の乱数・能力の名前と色・突進の判定。
#pragma once
#include "ChronoSystemInternal.h"
#include "../Data/Collection.h"
#include "../Chrono/MotifShape.h"
#include "CityBuilder.h"
#include <random>

namespace Game {

inline std::mt19937& BattleRandom() {
	static std::mt19937 random{12345u};
	return random;
}
inline float BU(float low, float high) {
	return std::uniform_real_distribution<float>(low, high)(BattleRandom());
}
// 図鑑の id から能力 (建物なら building=true)
inline BattleAction ActionOfId(const std::string& id, bool& building) {
	const int index = Collection::IndexOf(id);
	building = false;
	if (index < 0)
		return BattleAction::Throw;
	const auto& entry = Collection::Entries()[size_t(index)];
	BattleKindOf(entry.battle, building);
	return BattleActionOf(entry.action, entry.battle);
}
// 図鑑の名前と絵 (無ければ id)
inline std::string NameOfId(const std::string& id) {
	const int index = Collection::IndexOf(id);
	return index < 0 ? id : Collection::Entries()[size_t(index)].name;
}
// 能力の色 (仮の見た目と HUD)
inline Engine::Vector4 ActionColor(BattleAction a) {
	static constexpr Engine::Vector4 colors[] = {
	    {.95f, .62f, .2f, 1},
	    {.35f, .7f, 1, 1},
	    {.95f, .32f, .28f, 1},
	    {.65f, .65f, .72f, 1},
	    {.45f, .9f, .4f, 1},
	    {.9f, .8f, .35f, 1},
	    {.3f, .75f, 1, 1},
	    {.55f, .4f, .85f, 1},
	    {.95f, .5f, .3f, 1},
	    {.8f, .85f, .95f, 1},
	    {1, 1, 1, 1},
	    {1, .6f, .85f, 1},
	    {.75f, .3f, .3f, 1},
	    {.3f, .6f, .95f, 1},
	    // 将棋の駒 (歩・香車・桂馬・銀・金・角・飛車・王): 駒の木の色から、強い駒ほど金色に
	    {.93f, .78f, .48f, 1},
	    {.93f, .72f, .4f, 1},
	    {.93f, .68f, .36f, 1},
	    {.85f, .85f, .9f, 1},
	    {1, .82f, .3f, 1},
	    {.95f, .55f, .3f, 1},
	    {.95f, .4f, .3f, 1},
	    {1, .9f, .35f, 1},
	    // 置く・まく物 (ビー玉・積み木の塔・ドミノ・絵の具・ぬいぐるみ)
	    {.55f, .85f, 1, 1},
	    {.95f, .75f, .3f, 1},
	    {.95f, .95f, .9f, 1},
	    {.9f, .4f, .75f, 1},
	    {.85f, .65f, .45f, 1},
	    // 飛び道具 (十円玉・輪・ゴムボール・紙飛行機・トランプ・鉛筆)
	    {.85f, .55f, .3f, 1},
	    {.9f, .5f, .4f, 1},
	    {.95f, .35f, .35f, 1},
	    {.95f, .95f, 1, 1},
	    {.9f, .3f, .35f, 1},
	    {.4f, .75f, .4f, 1},
	    // 止める・弱らせる (リモコン・まんが・かご・ノート・消しゴム・湯のみ) と自分を強くする (だるま・招き猫・急須・ティッシュ・靴下)
	    {.5f, .5f, .6f, 1},
	    {.95f, .6f, .3f, 1},
	    {.8f, .65f, .4f, 1},
	    {.95f, .95f, .85f, 1},
	    {.6f, .7f, 1, 1},
	    {.6f, .8f, .4f, 1},
	    {.9f, .25f, .2f, 1},
	    {1, .9f, .5f, 1},
	    {.5f, .75f, .45f, 1},
	    {1, 1, 1, 1},
	    {.6f, .75f, .4f, 1}};
	return colors[std::min(int(a), int(BattleAction::Count) - 1)];
}
// 突進する能力か (轢く・転がる・飛ぶ・ラジコン)
inline bool DashAction(BattleAction a) {
	return a == BattleAction::Guard || a == BattleAction::Ride || a == BattleAction::Roll || a == BattleAction::Fly ||
	       a == BattleAction::Rc || a == BattleAction::Kyo || a == BattleAction::Kei;
}
// 桂馬は跳んでいる間 (最初の 0.42 秒) だけ進む
inline constexpr float kKeiJump = .42f;

} // namespace Game
