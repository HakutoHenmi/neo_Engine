#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace Engine::FluidVolumeDomain {
// 再構成の半径と、フィルター / クロスフェード用のセル 4 つ分を確保する。
// 粒子数が一定のまま、半径と解像度を一緒に大きくする。
float FitCell(
    float width, float height, float depth, uint32_t columns, uint32_t rows, float radius = 1.5f, float minimum = .18f);
float StableCell(float required, float previous);
inline float Origin(float low, float high, float cell, uint32_t size) {
	// 体に合わせたローカルのボリュームは連続的に追従させる。原点をワールドのボクセルに
	// 合わせると、大きな武器でサンプリングの位相が目に見える段差で変わってしまった。
	// TemporalDensity はすでに任意の前回 / 今回の原点の間で再投影している。
	return (low + high) * .5f - float(size) * cell * .5f;
}
} // namespace Engine::FluidVolumeDomain
