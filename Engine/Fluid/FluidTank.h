#pragma once
#include "../Math/Matrix4x4.h"
#include <array>

namespace Engine {
// 水槽の 1 枚のガラス板 (中心と大きさ)
struct FluidTankPanel {
	Vector3 center;
	Vector3 size; // 外寸 (標準の立方体は [-1, 1] にまたがる)。
};
std::array<FluidTankPanel, 5> MakeFluidTankPanels(float width, float height, float depth, float thickness);
} // namespace Engine
