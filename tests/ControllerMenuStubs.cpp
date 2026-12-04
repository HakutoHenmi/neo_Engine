// ControllerMenuStubs.cpp
// ControllerMenuTests は窓も GPU も使わずにメニューの入力だけを確かめる。
// UI の .cpp が呼ぶ描画と音の関数を、ここで「何もしない」形にして差し替える (テストでは画面に何も描かない)。
#include "../Engine/Core/WindowDX.h"
#include "../Engine/Graphics/Renderer.h"
#include "../Game/UI/UISound.h"

namespace Engine {

Renderer::TextureHandle Renderer::LoadTexture2D(const std::string&, bool) {
	return 0;
}
void Renderer::DrawSprite(TextureHandle, const SpriteDesc&) {}
void Renderer::DrawString(const std::string&, float, float, float, const Vector4&, const std::string&) {}
float Renderer::MeasureTextWidth(const std::string& text, float scale, const std::string&) {
	// 文字の幅は 1 文字 16 ピクセルとみなす (並びの確かめには十分)
	return float(text.size()) * 16 * scale;
}

// マウスカーソルの見た目は窓がないので変えない
void WindowDX::RefreshCursor() {}

} // namespace Engine

namespace Game::UI {

void PlayUISound(UISound) {}

} // namespace Game::UI
