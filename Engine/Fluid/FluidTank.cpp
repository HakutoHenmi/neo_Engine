// FluidTank.cpp
// 水槽の底と 4 枚の壁の板の位置と大きさを作る。
#include "FluidTank.h"

namespace Engine {

std::array<FluidTankPanel, 5> MakeFluidTankPanels(float width, float height, float depth, float thickness) {
	// 原点は内側の床。高さが正の水が底の上に乗る。
	return {
	    {{{0, -thickness * .5f, 0}, {width + 2 * thickness, thickness, depth + 2 * thickness}},
	     {{-(width + thickness) * .5f, height * .5f, 0}, {thickness, height, depth + 2 * thickness}},
	     {{(width + thickness) * .5f, height * .5f, 0}, {thickness, height, depth + 2 * thickness}},
	     {{0, height * .5f, -(depth + thickness) * .5f}, {width, height, thickness}},
	     {{0, height * .5f, (depth + thickness) * .5f}, {width, height, thickness}}}};
}

} // namespace Engine
