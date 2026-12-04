// GameRumble.h
// コントローラーの振動。短い振動を重ねて受け付け、毎フレーム一番強いものをパッドへ送る。
#pragma once
#include "../../Engine/Core/Input.h"
#include <algorithm>
#include <array>

namespace Game::Rumble {
// 1 回分の振動 (左の重いモーター・右の軽いモーター・経過時間・長さ)
struct Pulse {
	float low = 0, high = 0, age = 0, duration = 0;
};
std::array<Pulse, 8>& Pulses();
// 振動を足す。空きが無ければ一番弱まったものと入れ替える
void Play(float low, float high, float seconds);
// 時間を進めてパッドへ送る。enabled が false (ポーズ中など) の間は止める
void Update(float dt, bool enabled);
// すぐに止める (シーンを抜けるときなど)
void Stop();
} // namespace Game::Rumble
