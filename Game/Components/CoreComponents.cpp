// CoreComponents.cpp
// タグと文字の変換、Transform の行列、体力の回復と消費。
#include "CoreComponents.h"

namespace Game {

auto TransformComponent::GetTransform() const -> Engine::Transform {
	Engine::Transform t;
	t.translate = {translate.x, translate.y, translate.z};
	t.rotate = {rotate.x, rotate.y, rotate.z};
	t.scale = {scale.x, scale.y, scale.z};
	return t;
}

auto TransformComponent::ToMatrix() const -> Engine::Matrix4x4 {
	using namespace DirectX;
	XMMATRIX S = XMMatrixScaling(scale.x, scale.y, scale.z);
	XMMATRIX R = XMMatrixRotationRollPitchYaw(rotate.x, rotate.y, rotate.z);
	XMMATRIX T = XMMatrixTranslation(translate.x, translate.y, translate.z);
	Engine::Matrix4x4 out;
	XMStoreFloat4x4(reinterpret_cast<XMFLOAT4X4*>(&out), S * R * T);
	return out;
}

const char* TagToString(TagType tag) {
	const size_t index = static_cast<size_t>(tag);
	return index < std::size(kTagNames) ? kTagNames[index] : kTagNames[0];
}

TagType StringToTag(const std::string& s) {
	for (size_t i = 0; i < std::size(kTagNames); ++i)
		if (s == kTagNames[i])
			return static_cast<TagType>(i);
	return TagType::Untagged;
}

bool HealthComponent::TryConsumeHp(float cost) {
	if (hp_ >= cost) {
		hp_ -= cost;
		return true;
	}
	return false;
}

void HealthComponent::RestoreHpIfDepleted() {
	if (hp_ <= 0)
		hp_ = maxHp_;
}

float VariableComponent::GetValue(const std::string& key, float defaultVal) const {
	auto it = values.find(key);
	return (it != values.end()) ? it->second : defaultVal;
}

MotionComponent::MotionComponent() {
	type = ComponentType::Motion;
	// 最初から1つ「Default」クリップを用意しておく
	MotionClip defaultClip;
	defaultClip.name = "Default";
	defaultClip.keyframes.push_back({0.0f, {0, 0, 0}, {0, 0, 0}, {1, 1, 1}});
	defaultClip.keyframes.push_back({1.0f, {5, 0, 0}, {0, 0, 0}, {1, 1, 1}});
	clips["Default"] = defaultClip;
}

} // namespace Game
