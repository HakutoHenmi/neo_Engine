// FluidVolumeDomain.cpp
// 流体の体積を作るときの格子の大きさを、範囲と粒の間隔から決める。
#include "FluidVolumeDomain.h"

namespace Engine::FluidVolumeDomain {

float FitCell(float width, float height, float depth, uint32_t columns, uint32_t rows, float radius, float minimum) {
	return (std::max)(
	    {minimum, (width + 2 * radius) / float(columns - 8), (depth + 2 * radius) / float(columns - 8),
	     (height + 2 * radius) / float(rows - 8)});
}

float StableCell(float required, float previous) {
	// 呼吸や向きの変化のような小さな変化で、毎フレーム格子全体の大きさを変えてはいけない。
	// 大きくするのはすぐ、小さくするのは十分に縮んだときだけにする。
	if (previous >= required && required > previous * .85f)
		return previous;
	return std::ceil((required - 1e-6f) / .01f) * .01f;
}

} // namespace Engine::FluidVolumeDomain
