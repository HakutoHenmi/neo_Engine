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
	// スノードームの村: 赤・金色がかった黄・氷の青・もみの緑・木の茶・雪の白 (硬い積み木は濃い氷)
	static constexpr Engine::Vector4 winter[] = {{.90f, .26f, .28f, 1}, {.99f, .82f, .36f, 1}, {.64f, .84f, .98f, 1},
	                                             {.24f, .58f, .38f, 1}, {.60f, .40f, .26f, 1}, {.97f, .98f, 1.f, 1}};
	const auto land = CurrentBlocksLand();
	const bool candy = land == BlocksLandKind::Candy, snow = land == BlocksLandKind::Snow;
	const auto* palette = candy ? sweets : snow ? winter : toys;
	switch (type) {
	case BlockType::Hard:
		return candy  ? Engine::Vector4{.30f, .18f, .11f, 1}
		       : snow ? Engine::Vector4{.36f, .58f, .80f, 1}
		              : Engine::Vector4{.42f, .48f, .58f, 1};
	case BlockType::Gold:
		return {1, .78f, .18f, 1};
	default:
		return palette[color >= 0 ? color % 6 : id % 6];
	}
}

} // namespace Game
