// EditorUI.cpp
// エディタのドラッグ操作の始まりと終わり。
#include "EditorUI.h"

namespace Game {

void EditorUI::GizmoState::BeginDrag(int axis) {
	dragging_ = true;
	axis_ = axis;
}

void EditorUI::GizmoState::EndDrag() {
	dragging_ = false;
	axis_ = -1;
}

} // namespace Game
