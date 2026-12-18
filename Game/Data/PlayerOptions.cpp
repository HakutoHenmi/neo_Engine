// PlayerOptions.cpp
// プレイヤーの設定の読み込み・保存と、音量の反映。
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "PlayerOptions.h"
#include "Collection.h"
#include "../../Engine/Core/Audio.h"
#include <algorithm>

namespace Game::Data {
namespace {
// 保存の場所 (図鑑や記録と同じフォルダ)
std::filesystem::path OptionsPath() {
	const auto save = Collection::SavePath();
	return save.empty() ? save : save.parent_path() / "options-v1.json";
}

PlayerOptions LoadOptions() {
	PlayerOptions out;
	try {
		std::ifstream file(OptionsPath());
		if (!file)
			return out;
		nlohmann::json json;
		file >> json;
		out.bgm = std::clamp(json.value("bgm", out.bgm), 0.f, 1.f);
		out.se = std::clamp(json.value("se", out.se), 0.f, 1.f);
		out.camera = std::clamp(json.value("camera", out.camera), .5f, 2.f);
		out.invertY = json.value("invertY", out.invertY);
		out.rumble = json.value("rumble", out.rumble);
	} catch (...) {
		return {};
	}
	return out;
}
} // namespace

PlayerOptions& Options() {
	static PlayerOptions options = LoadOptions();
	return options;
}

void ApplyOptions() {
	if (auto* audio = Engine::Audio::GetInstance()) {
		audio->SetMasterBGMVolume(Options().bgm);
		audio->SetMasterSEVolume(Options().se);
	}
}

bool SaveOptions() {
	try {
		const auto path = OptionsPath();
		if (path.empty())
			return false;
		std::filesystem::create_directories(path.parent_path());
		const auto& o = Options();
		const nlohmann::json json = {
		    {"bgm", o.bgm}, {"se", o.se}, {"camera", o.camera}, {"invertY", o.invertY}, {"rumble", o.rumble}};
		std::ofstream file(path);
		file << json.dump(2);
		file.flush();
		return bool(file);
	} catch (...) {
		return false;
	}
}

} // namespace Game::Data
