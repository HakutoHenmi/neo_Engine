// LiquidTrail.h
// 描いた線に沿った液体の見た目 (高さと横のずれを波として動かす)。
#pragma once
#include "ChronoRules.h"
#include <array>
#include <map>
#include <vector>

namespace Game::Chrono {
// 決まったゲームの線に沿った、粘りのある浅い液体。隣との
// 圧力で波が伝わり、付着で横の動きと厚みを抑える
struct LiquidTrail {
	// 線の点ごとの液体の状態 (高さ・速さ・横のずれ)
	struct Sample {
		Vec anchor;
		float height = 0, velocity = 0, side = 0, sideVelocity = 0;
	};
	// 点ごとの状態
	std::vector<Sample> samples;
	// 時間
	float time = 0;
	// 線の点と同期する (同じ点の状態は残す)
	void Sync(const std::vector<Vec>& points);
	static bool DomainSame(Vec a, Vec b) {
		return a.x == b.x && a.y == b.y && a.z == b.z;
	}
	// 隣との差で波を伝え、元に戻る力と減衰をかけて進める (1/120 秒刻み)
	void Step(float elapsed);
	// 点の見た目の位置 (横のずれと高さを足す)
	Vec Position(size_t i) const;
};
} // namespace Game::Chrono
