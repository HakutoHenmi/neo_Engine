// RoomRules.cpp
// 部屋の床と家具の上の高さ。
#include "RoomRules.h"

namespace Game::Chrono {

float RoomSurfaceHeight(const RoomSurface& s, Vec p) {
	const auto& f = s.foot;
	if (s.hill > 0) {
		float edge = std::min(std::min(p.x - f.x0, f.x1 - p.x), std::min(p.z - f.z0, f.z1 - p.z));
		return s.base + (s.h0 - s.base) * std::min(1.f, std::max(0.f, edge) / s.hill);
	}
	float u = (p.x - f.x0) / (f.x1 - f.x0);
	return s.h0 + (s.h1 - s.h0) * u;
}

float RoomGround(Vec p) {
	float height = 0;
	for (const auto& s : RoomSurfaces)
		if (RoomOnSurface(s, p))
			height = std::max(height, RoomSurfaceHeight(s, p));
	return height;
}

float RoomTop(Vec p) {
	p.y = 1e6f;
	return RoomGround(p);
}

} // namespace Game::Chrono
