// GameControls.cpp
// キーボード・マウスとコントローラーの入力を、移動と視点の量にまとめる。
#include "GameControls.h"
#include "../Data/PlayerOptions.h"

namespace Game::Controls {

bool Pad(uint32_t buttons) {
	auto* input = Engine::Input::GetInstance();
	return input && input->PadDown(buttons);
}

void Move(float& x, float& y) {
	x = float(Key('D')) - float(Key('A'));
	y = float(Key('W')) - float(Key('S'));
	if (auto* input = Engine::Input::GetInstance()) {
		x += input->PadLX();
		y += input->PadLY();
	}
	float length = std::sqrt(x * x + y * y);
	if (length > 1) {
		x /= length;
		y /= length;
	}
}

void Look(float dt, float& yaw, float& pitch) {
	yaw = pitch = 0;
	auto* input = Engine::Input::GetInstance();
	if (!input)
		return;
	// 2乗の応答にして、小さな調整は正確に、大きく倒したときは素早く回す
	float rx = input->PadRX(), ry = input->PadRY();
	yaw = rx * std::abs(rx) * 3.2f * dt;
	pitch = -ry * std::abs(ry) * 2.0f * dt;
	// 設定: カメラの速さと、コントローラーの上下反転
	const auto& options = Data::Options();
	yaw *= options.camera;
	pitch *= options.invertY ? -options.camera : options.camera;
}

float MouseLook() {
	return .0025f * Data::Options().camera;
}

} // namespace Game::Controls
