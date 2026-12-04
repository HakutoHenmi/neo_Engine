// UISound.h
// メニューの操作音 (カーソル移動・決定・戻る)。音は Resources/Sound/Devour/ の ui-*.wav。
#pragma once
#include "../../Engine/Core/Audio.h"
#include <chrono>

namespace Game::UI {
// 操作音の種類
enum class UISound { Move, Confirm, Back, Count };

// 操作音を鳴らす。マウスのクリックとキーの決定が同時に届いても 1 回だけ鳴らす
void PlayUISound(UISound sound);
} // namespace Game::UI
