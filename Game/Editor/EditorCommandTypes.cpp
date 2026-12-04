// EditorCommandTypes.cpp
// エディタの編集コマンドの適用 (取り消し・やり直しで同じ処理を使う)。
#include "EditorCommandTypes.h"

namespace Game {

void TransformCommand::Apply(const TransformValues& values) const {
	auto& registry = scene_->GetComponents();
	const auto entity = entity_.Get();
	if (!registry.valid(entity) || !registry.all_of<TransformComponent>(entity))
		return;
	auto& t = registry.get<TransformComponent>(entity);
	if (fields_ & TransformTranslate)
		t.translate = values.translate;
	if (fields_ & TransformRotate)
		t.rotate = values.rotate;
	if (fields_ & TransformScale)
		t.scale = values.scale;
}

void KeyframeMoveCommand::Apply(const DirectX::XMFLOAT3& translate) const {
	auto& registry = scene_->GetComponents();
	const auto entity = entity_.Get();
	if (!registry.valid(entity))
		return;
	auto* motion = registry.try_get<MotionComponent>(entity);
	if (!motion)
		return;
	auto clip = motion->clips.find(clip_);
	if (clip == motion->clips.end() || keyframe_ < 0 || keyframe_ >= static_cast<int>(clip->second.keyframes.size()))
		return;
	clip->second.keyframes[static_cast<size_t>(keyframe_)].translate = translate;
}

void RenameCommand::Apply(const std::string& name) const {
	auto& registry = scene_->GetComponents();
	const auto entity = entity_.Get();
	if (registry.valid(entity) && registry.all_of<NameComponent>(entity))
		registry.get<NameComponent>(entity).name = name;
}

void ReparentCommand::Apply(entt::entity parent) const {
	auto& registry = scene_->GetComponents();
	const auto child = child_.Get();
	if (!registry.valid(child) || (parent != entt::null && !registry.valid(parent)))
		return;
	registry.get_or_emplace<HierarchyComponent>(child).parentId = parent;
	scene_->InvalidateWorldMatrices();
}

} // namespace Game
