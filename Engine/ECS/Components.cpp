// Components.cpp
// Transform コンポーネントから行列を作る。
#include "Components.h"

namespace TDEngine::ECS {

auto TransformComponent::ToMatrix() const -> Engine::Matrix4x4 {
	using namespace DirectX;
	XMMATRIX S = XMMatrixScaling(scale.x, scale.y, scale.z);
	XMMATRIX R = XMMatrixRotationRollPitchYaw(rotate.x, rotate.y, rotate.z);
	XMMATRIX T = XMMatrixTranslation(translate.x, translate.y, translate.z);
	Engine::Matrix4x4 out;
	XMStoreFloat4x4(reinterpret_cast<XMFLOAT4X4*>(&out), S * R * T);
	return out;
}

} // namespace TDEngine::ECS
