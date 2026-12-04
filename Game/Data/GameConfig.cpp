// GameConfig.cpp
// game.json の読み込みと、本編のステージかの判定。
#include "GameConfig.h"

namespace Game::Data {

const GameConfig& Config() {
	static const GameConfig config = [] {
		const char* file = "game.json";
		const auto& json = Load(file);
		GameConfig out;
		out.initialScene = Require(json, "initialScene", file).get<std::string>();
		out.mainStage = Require(json, "mainStage", file).get<std::string>();
		out.fallbackStage = Require(json, "fallbackStage", file).get<std::string>();
		out.logFile = Require(json, "logFile", file).get<std::string>();
		out.fullRendererScenes = ReadStrings(Require(json, "fullRendererScenes", file));
		for (const auto& option : Require(json, "launchOptions", file)) {
			LaunchOption o;
			o.flag = option.at("flag").get<std::string>();
			o.scene = option.at("scene").get<std::string>();
			o.log = option.value("log", std::string());
			o.debugOnly = option.value("debugOnly", false);
			out.launchOptions.push_back(std::move(o));
		}
		return out;
	}();
	return config;
}

bool IsMainStage(const std::string& stagePath) {
	if (stagePath.empty())
		return true;
	const std::string name = std::filesystem::path(MainStagePath()).filename().string();
	return stagePath.size() >= name.size() && stagePath.compare(stagePath.size() - name.size(), name.size(), name) == 0;
}

} // namespace Game::Data
