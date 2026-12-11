// RoomStageShared.h
// 部屋のステージ (RoomStage*.cpp) の大きさの単位・区画の境目・色。
#pragma once
#include "CityBuilder.h"
#include "../Chrono/RoomRules.h"
#include "../Chrono/RoomStageData.h"
#include "../Chrono/SlopeTownRules.h"
#include <stdexcept>
#include <tuple>

namespace Game {

using Chrono::Vec;
// 1cm の大きさ
inline constexpr float kUnit = 1.2f;
// 区画の境目: ベッドの下 (ここから始まる)・和室との間の壁
inline constexpr float kBedX = -72, kBedZ = -192, kWallZ = 40, kWallDepth = 12;
// 散らす小物が避ける物: 足元の半径が小物の余白のこの倍より大きい物・その物との間を空ける長さ・ミニカーの道との間を空ける長さ
inline constexpr float kScatterBigShare = 2.5f, kScatterBigGap = 3, kScatterRouteGap = 8;
// 色
inline constexpr Engine::Vector4 kPlain{1, 1, 1, 1}, kRed{.92f, .28f, .24f, 1}, kYellow{.98f, .8f, .25f, 1},
    kGreen{.32f, .72f, .4f, 1}, kBlue{.3f, .55f, .92f, 1}, kPink{.96f, .5f, .66f, 1}, kSky{.45f, .75f, .95f, 1};
// room_stage.json の色の名前 → 色 (名前は読み込み時に確かめている)
inline Engine::Vector4 RoomTint(const std::string& name) {
	static const std::pair<const char*, Engine::Vector4> table[] = {
	    {"plain", kPlain}, {"red", kRed},   {"yellow", kYellow}, {"green", kGreen},
	    {"blue", kBlue},   {"pink", kPink}, {"sky", kSky}};
	for (const auto& [key, color] : table)
		if (name == key)
			return color;
	return kPlain;
}

} // namespace Game
