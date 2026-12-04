#pragma once
#include "Matrix4x4.h"
#include <cmath>

namespace Engine {

struct EulerTransform {
	Vector3 scale{1, 1, 1};
	Vector3 rotate{0, 0, 0};
	Vector3 translate{0, 0, 0};

	Matrix4x4 ToMatrix() const;
};

struct QuaternionTransform {
	Vector3 scale{1, 1, 1};
	DirectX::XMFLOAT4 rotate{0, 0, 0, 1};
	Vector3 translate{0, 0, 0};

	Matrix4x4 ToMatrix() const;
};

// 後方互換性のため
using Transform = EulerTransform;

} // namespace Engine
