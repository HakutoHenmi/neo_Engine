// OptionsUI.h
// 設定画面 (BGM・効果音の音量、カメラの速さ、コントローラーの上下反転と振動、映像設定への入口)。
// タイトルとゲーム中のポーズから開く。文字は ui_text.json の options。
#pragma once
#include "ScaleUI.h"

namespace Game::UI {

// 設定画面の操作の結果
enum class OptionsResult { Stay, Back, Graphics };
// 上下で行を選び、左右で値を変える。クリック / A で切り替え。変えたらすぐ反映して保存する。
// graphicsRow は映像設定の行を出すか (タイトルでは出さない)。保存の結果は saveFailed に入れる
OptionsResult UpdateOptions(Canvas& ui, int& row, bool graphicsRow, bool& saveFailed);
void DrawOptions(Canvas& ui, int row, bool graphicsRow, bool saveFailed);

} // namespace Game::UI
