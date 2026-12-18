// SceneMusic.cpp
// シーンの BGM の読み込みと再生。
#include "SceneMusic.h"
#include "../Data/PlayerOptions.h"

namespace Game::Music {

Track TrackFromName(const std::string& name) {
	for (int i = 0; i < TrackCount; ++i)
		if (name == TrackNames[i])
			return Track(i);
	return Battle;
}

const std::array<TrackInfo, TrackCount>& Tracks() {
	static const std::array<TrackInfo, TrackCount> tracks = [] {
		const auto& json = Data::Require(Data::Load("music.json"), "tracks", "music.json");
		std::array<TrackInfo, TrackCount> out;
		for (int i = 0; i < TrackCount; ++i) {
			const auto& track = Data::Require(json, TrackNames[i], "music.json tracks");
			out[size_t(i)] = {track.at("path").get<std::string>(), track.at("volume").get<float>()};
		}
		return out;
	}();
	return tracks;
}

void Preload(Track track) {
	if (auto* audio = Engine::Audio::GetInstance())
		audio->PreloadBGMAsync(Path(track));
}

void Play(Track track) {
	// 保存した音量を反映してから鳴らす (どのシーンも最初にここを通る)
	Data::ApplyOptions();
	if (auto* audio = Engine::Audio::GetInstance())
		audio->PlayBGM(Path(track), Tracks()[size_t(track)].volume);
}

} // namespace Game::Music
