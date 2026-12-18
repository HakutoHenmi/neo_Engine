// GameControls.h
// ゲームの操作 (キーボード/マウスと Xbox コントローラーの共通の入力)。
#pragma once
#include "../../Engine/Core/Input.h"
#include <algorithm>
#include <cmath>

// キーボード/マウスと Xbox コントローラーで共通のゲーム操作
//   移動     : WASD          / 左スティック (アナログ)
//   カメラ   : マウス        / 右スティック
//   射撃     : 左クリック    / RT または X
//   回避     : 右クリック    / B または RB
//   ジャンプ : Space         / A
//   ロックオン: 中クリック   / 右スティック押し込み または LB
//   ポーズ   : Esc           / メニュー
// スライムの生活モード (人差し指で吸収と攻撃、親指はスティックから離さずに済む配置)
//   吸収 / 水の防御 : 右クリック / LT (X でも可)
//   変形攻撃        : 左クリック / RT
//   スライムに戻る  : R          / B
//   変形            : 1〜4       / 十字キー (↑ハンマー →タイヤ ↓消火栓 ←信号機)、LB / RB で前後の形へ
//   カメラを後ろへ  :            / 右スティック押し込み
namespace Game::Controls {
// キーが押されているか (Windows の非同期キー状態) / ゲームパッドのボタンが押されているか
inline bool Key(int vk) {
	return (GetAsyncKeyState(vk) & 0x8000) != 0;
}
bool Pad(uint32_t buttons);
// 各操作が押されているか (射撃・回避・ジャンプ・ロックオン・吸収・変形攻撃・スライムに戻る)
inline bool Fire() {
	return Key(VK_LBUTTON) || Pad(Engine::Input::kPadRT | XINPUT_GAMEPAD_X);
}
inline bool Dodge() {
	return Key(VK_RBUTTON) || Pad(XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_RIGHT_SHOULDER);
}
inline bool Jump() {
	return Key(VK_SPACE) || Pad(XINPUT_GAMEPAD_A);
}
inline bool Absorb() {
	return Key(VK_RBUTTON) || Pad(Engine::Input::kPadLT | XINPUT_GAMEPAD_X);
}
inline bool MorphAttack() {
	return Key(VK_LBUTTON) || Pad(Engine::Input::kPadRT);
}
// 完全版 飛行機の上昇・下降: Space / A で上がる、Shift か C / LB で下がる
inline bool FlyUp() {
	return Key(VK_SPACE) || Pad(XINPUT_GAMEPAD_A);
}
inline bool FlyDown() {
	return Key(VK_SHIFT) || Key('C') || Pad(XINPUT_GAMEPAD_LEFT_SHOULDER);
}
inline bool ReturnToSlime() {
	return Key('R') || Pad(XINPUT_GAMEPAD_B);
}

// x: 右, y: 前。キーボードは 0/1、スティックはアナログの長さのまま (最大 1)
void Move(float& x, float& y);

// 右スティックによるこのフレームのカメラの回転量 (ラジアン。ヨーは右が +、ピッチは下が +)
void Look(float dt, float& yaw, float& pitch);
// マウスの 1 目盛りで回る角度 (設定のカメラの速さを掛けたもの)
float MouseLook();
} // namespace Game::Controls
