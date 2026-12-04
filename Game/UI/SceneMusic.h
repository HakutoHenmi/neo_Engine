// SceneMusic.h
// シーンごとの BGM の再生。曲のファイルと音量は Resources/Data/music.json に置く。
#pragma once
#include "../../Engine/Core/Audio.h"
#include "../Data/GameData.h"
#include <array>
#include <string>

namespace Game::Music {
// 曲の種類 (タイトル・セレクト・戦闘・街のステージ・勝利・敗北)
enum Track { Title, Select, Battle, City, Victory, Defeat, TrackCount };

// 曲の名前 (music.json・ステージのデータで使う。Track の順のテーブル)
inline constexpr const char* TrackNames[TrackCount] = {"Title", "Select", "Battle", "City", "Victory", "Defeat"};
// 名前から曲へ。知らない名前は戦闘の曲
Track TrackFromName(const std::string& name);

// 曲のファイルと音量
struct TrackInfo {
	std::string path;
	float volume = 0;
};

// music.json を読み込む (最初に使われたときに 1 回だけ)
const std::array<TrackInfo, TrackCount>& Tracks();

// 曲のファイルのパス
inline const std::string& Path(Track track) {
	return Tracks()[size_t(track)].path;
}

// 次に流す曲を裏で読んでおく (MP3 の展開に数百ミリ秒かかるので、切り替えの瞬間に止まらないようにする)
void Preload(Track track);

// 曲を music.json の音量で再生する (同じ曲なら続きから)
void Play(Track track);
} // namespace Game::Music
