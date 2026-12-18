// GameRumble.cpp
// コントローラーの振動を重ねて鳴らし、時間で止める。
// Windows.h の min / max マクロを止める (std::min / std::max と衝突するため)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "GameRumble.h"
#include "../Data/PlayerOptions.h"

namespace Game::Rumble {

std::array<Pulse, 8>& Pulses() {
	static std::array<Pulse, 8> pulses{};
	return pulses;
}

void Play(float low, float high, float seconds) {
	if (seconds <= 0 || (low <= 0 && high <= 0))
		return;
	auto& pulses = Pulses();
	Pulse* slot = &pulses[0];
	float weakest = 2;
	for (auto& pulse : pulses) {
		float left = pulse.duration > 0 ? 1 - pulse.age / pulse.duration : 0;
		if (left < weakest) {
			weakest = left;
			slot = &pulse;
		}
	}
	*slot = {std::clamp(low, 0.f, 1.f), std::clamp(high, 0.f, 1.f), 0, seconds};
}

void Update(float dt, bool enabled) {
	float low = 0, high = 0;
	for (auto& pulse : Pulses()) {
		if (pulse.duration <= 0)
			continue;
		pulse.age += dt;
		if (pulse.age >= pulse.duration) {
			pulse = {};
			continue;
		}
		// 最初は強く、終わりへ向かって弱める
		float fade = 1 - pulse.age / pulse.duration;
		fade *= fade;
		low = std::max(low, pulse.low * fade);
		high = std::max(high, pulse.high * fade);
	}
	if (!enabled || !Data::Options().rumble) {
		low = high = 0;
	}
	if (auto* input = Engine::Input::GetInstance())
		input->SetPadVibration(low, high);
}

void Stop() {
	Pulses().fill({});
	if (auto* input = Engine::Input::GetInstance())
		input->SetPadVibration(0, 0);
}

} // namespace Game::Rumble
