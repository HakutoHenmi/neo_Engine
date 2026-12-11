#pragma once
#include "FluidMorphShape.h"

namespace Engine::FluidShape {
// 後ろの体・丸い 2 本の腕・くぼんだ手のひら・幅広い指 3 本と向かい合う親指を、
// 決まった粒子で表す。描画だけの手は追加しない。
enum class EngulfPart { Body, Arm, Palm, Finger, Thumb };
// スライムが物を包む形の 1 つの点 (元の位置・部位・指の番号など)
struct EngulfSample {
	Point rest;
	EngulfPart part;
	float side, u, v, w;
	int finger;
};
float EngulfSmooth(float t);
inline Point EngulfMix(Point a, Point b, float t) {
	return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}
inline Point EngulfBezier(Point a, Point b, Point c, float t) {
	return EngulfMix(EngulfMix(a, b, t), EngulfMix(b, c, t), t);
}
Point EngulfTube(Point a, Point b, Point c, float along, float disc, float angle, float radius);
std::vector<EngulfSample> SampleEngulf(const std::vector<Point>& rest);
Point EngulfPose(const EngulfSample& p, float phase, Point target);
} // namespace Engine::FluidShape
