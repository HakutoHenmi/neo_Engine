// Transform.cpp
// 位置・回転・拡大からワールド行列を作る。
#include "Transform.h"

namespace Engine {

auto EulerTransform::ToMatrix() const -> Matrix4x4 {
	using namespace DirectX;
	XMMATRIX S = XMMatrixScaling(scale.x, scale.y, scale.z);
	XMMATRIX T = XMMatrixTranslation(translate.x, translate.y, translate.z);
	XMMATRIX M;
	// 回転がほぼゼロなら回転行列の生成をスキップして高速化
	if (std::abs(rotate.x) < 1e-6f && std::abs(rotate.y) < 1e-6f && std::abs(rotate.z) < 1e-6f) {
		M = S * T;
	} else {
		XMMATRIX R = XMMatrixRotationRollPitchYaw(rotate.x, rotate.y, rotate.z);
		M = S * R * T;
	}
	Matrix4x4 out;
	XMStoreFloat4x4(reinterpret_cast<XMFLOAT4X4*>(&out), M);
	return out;
}

auto QuaternionTransform::ToMatrix() const -> Matrix4x4 {
	using namespace DirectX;
	XMMATRIX S = XMMatrixScaling(scale.x, scale.y, scale.z);
	XMMATRIX R = XMMatrixRotationQuaternion(XMLoadFloat4(&rotate));
	XMMATRIX T = XMMatrixTranslation(translate.x, translate.y, translate.z);
	XMMATRIX M = S * R * T;
	Matrix4x4 out;
	XMStoreFloat4x4(reinterpret_cast<XMFLOAT4X4*>(&out), M);
	return out;
}

} // namespace Engine
