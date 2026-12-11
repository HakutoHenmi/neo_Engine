#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace Engine::FluidShape {
// 変形の形を作るときの 3D の点
struct Point {
	float x = 0, y = 0, z = 0;
};
uint32_t Spread(uint32_t n);
uint32_t Morton(Point p);
float Halton(uint32_t n, uint32_t base);
inline Point Cross(Point a, Point b) {
	return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline Point Sub(Point a, Point b) {
	return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline float Dot(Point a, Point b) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}
// 変形の形の元にする OBJ のメッシュ (頂点・面・範囲)
struct Mesh {
	std::vector<Point> vertices;
	std::vector<std::array<int, 3>> faces;
	Point lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
	float scale = 1;
	explicit Mesh(const std::string& path);
	bool Contains(Point p) const;
};
std::vector<Point> Sample(const Mesh* mesh, uint32_t count);
} // namespace Engine::FluidShape
