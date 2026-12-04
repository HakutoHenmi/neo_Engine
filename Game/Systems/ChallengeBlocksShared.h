// ChallengeBlocksShared.h
// チャレンジの積み木 (ChallengeBlocks*.cpp) の色。
#pragma once
#include "ChronoSystemInternal.h"
#include <chrono>
#include <future>
#include <thread>
#include <random>

namespace Game {

// 積み木の色: 普通はおもちゃの色を並べる。硬いは青灰色、金色は金
inline Engine::Vector4 BlockColor(BlockType type, uint32_t id, int color = -1) {
	static constexpr Engine::Vector4 toys[] = {{.95f, .42f, .38f, 1}, {.98f, .78f, .3f, 1}, {.4f, .72f, .95f, 1},
	                                           {.5f, .85f, .45f, 1},  {.95f, .6f, .85f, 1}, {.98f, .95f, .88f, 1}};
	// お菓子の城: いちご・レモン・ソーダ・ミント・チョコ・クリーム (硬い積み木はビターチョコ)
	static constexpr Engine::Vector4 sweets[] = {{.96f, .45f, .52f, 1}, {.99f, .86f, .42f, 1}, {.55f, .80f, .98f, 1},
	                                             {.58f, .90f, .74f, 1}, {.50f, .30f, .18f, 1}, {.99f, .95f, .88f, 1}};
	const bool candy = CurrentBlocksLand() == BlocksLandKind::Candy;
	const auto* palette = candy ? sweets : toys;
	switch (type) {
	case BlockType::Hard:
		return candy ? Engine::Vector4{.30f, .18f, .11f, 1} : Engine::Vector4{.42f, .48f, .58f, 1};
	case BlockType::Gold:
		return {1, .78f, .18f, 1};
	default:
		return palette[color >= 0 ? color % 6 : id % 6];
	}
}

} // namespace Game
