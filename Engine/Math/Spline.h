#pragma once
#include <vector>
#include <DirectXMath.h>
#include "Matrix4x4.h"

namespace Engine {

// Catmull-Rom スプラインで点の間をなめらかにつなぐ関数をまとめたクラス
class Spline {
public:
	// Vector3 の Catmull-Rom 補間
	// t は p1 と p2 の間の [0, 1]
	static DirectX::XMVECTOR CatmullRom(
	    const DirectX::XMVECTOR& p0, const DirectX::XMVECTOR& p1, const DirectX::XMVECTOR& p2,
	    const DirectX::XMVECTOR& p3, float t) {
		return DirectX::XMVectorCatmullRom(p0, p1, p2, p3, t);
	}

	// 点の並びを補間する
	// t は [0, count-1]
	static DirectX::XMVECTOR Interpolate(const std::vector<DirectX::XMFLOAT3>& points, float t);
};

} // namespace Engine
