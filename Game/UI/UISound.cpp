// UISound.cpp
// メニューの操作音を鳴らす。
#include "UISound.h"

namespace Game::UI {

void PlayUISound(UISound sound) {
	auto* audio = Engine::Audio::GetInstance();
	if (!audio)
		return;
	static const uint32_t handles[] = {
	    audio->Load("Resources/Sound/Devour/ui-move.wav"), audio->Load("Resources/Sound/Devour/ui-confirm.wav"),
	    audio->Load("Resources/Sound/Devour/ui-back.wav")};
	static std::chrono::steady_clock::time_point last[int(UISound::Count)];
	const auto now = std::chrono::steady_clock::now();
	auto& played = last[int(sound)];
	if (now - played < std::chrono::milliseconds(60))
		return;
	played = now;
	audio->Play(handles[int(sound)], false, .7f * audio->GetMasterSEVolume());
}

} // namespace Game::UI
