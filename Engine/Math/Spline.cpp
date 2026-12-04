// Spline.cpp
// 制御点を通る Catmull-Rom 曲線の補間。
#include "Spline.h"

namespace Engine {

auto Spline::Interpolate(const std::vector<DirectX::XMFLOAT3>& points, float t) -> DirectX::XMVECTOR {
	if (points.empty())
		return DirectX::XMVectorZero();
	if (points.size() == 1)
		return DirectX::XMLoadFloat3(&points[0]);

	int count = static_cast<int>(points.size());
	int i = static_cast<int>(t);
	if (i >= count - 1)
		return DirectX::XMLoadFloat3(&points[count - 1]);
	if (i < 0)
		return DirectX::XMLoadFloat3(&points[0]);

	float localT = t - static_cast<float>(i);

	DirectX::XMVECTOR p0 = DirectX::XMLoadFloat3(&points[i == 0 ? 0 : i - 1]);
	DirectX::XMVECTOR p1 = DirectX::XMLoadFloat3(&points[i]);
	DirectX::XMVECTOR p2 = DirectX::XMLoadFloat3(&points[i + 1]);
	DirectX::XMVECTOR p3 = DirectX::XMLoadFloat3(&points[i + 2 >= count ? count - 1 : i + 2]);

	return CatmullRom(p0, p1, p2, p3, localT);
}

} // namespace Engine
