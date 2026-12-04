// GameConfig.h
// ゲーム全体の設定 (Resources/Data/game.json): 最初のシーン・本編のシーンファイル・
// 予備のシーン・ログのファイル名・起動オプション (コマンドライン引数 → シーン)。
#pragma once
#include "GameData.h"
#include <filesystem>
#include <string>
#include <vector>

namespace Game::Data {

// コマンドライン引数で起動シーンを差し替える設定
struct LaunchOption {
	std::string flag, scene, log;
	bool debugOnly = false;
};

// game.json の中身
struct GameConfig {
	std::string initialScene, mainStage, fallbackStage, logFile;
	std::vector<std::string> fullRendererScenes;
	std::vector<LaunchOption> launchOptions;
};

// game.json を読み込む (最初に使われたときに 1 回だけ)
const GameConfig& Config();

// 本編のシーンファイル
inline const std::string& MainStagePath() {
	return Config().mainStage;
}

inline constexpr const char* SlimePlayerDemoStage = "Resources/Scenes/slime_player_demo.json";
inline bool IsSlimePlayerDemoStage(const std::string& path) {
	return std::filesystem::path(path).filename() == "slime_player_demo.json";
}

// 本編のシーンか (空ならシーンの指定なし = 本編)。ファイル名で比べるので絶対パスでもよい
bool IsMainStage(const std::string& stagePath);

} // namespace Game::Data
