// EditorInspectorShared.h
// インスペクター (EditorInspector*.cpp) の、PLAY 中かの状態と、構造を変えるボタン。
#pragma once
#include "EditorInternal.h"

namespace Game {
namespace EditorInternal {

// Inspector の補助
// Inspector を描いている間、PLAY 中かどうか
inline bool s_inspectorPlaying = false;
// コンポーネントの追加・削除など構造を変えるボタン。PLAY 中は値の調整だけを許可する (停止時に元へ戻るため)
inline bool StructureButton(const char* label) {
	// PLAY 中は押せないようにする
	ImGui::BeginDisabled(s_inspectorPlaying);
	const bool pressed = ImGui::Button(label);
	ImGui::EndDisabled();
	return pressed;
}

} // namespace EditorInternal
} // namespace Game
