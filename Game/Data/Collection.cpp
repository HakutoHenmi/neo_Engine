// Collection.cpp
// 図鑑の読み込み・保存と、飲み込んだ物の記録。
// Windows.h の min / max マクロを止める (std::min / std::max と衝突するため)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Collection.h"

namespace Game::Collection {

const std::vector<Entry>& Entries() {
	static const std::vector<Entry> entries = [] {
		std::vector<Entry> out;
		try {
			for (const auto& e : Data::Require(Data::Load("collection.json"), "entries", "collection.json")) {
				Entry entry;
				entry.id = e.at("id").get<std::string>();
				entry.name = e.at("name").get<std::string>();
				entry.text = e.value("text", std::string());
				entry.image = e.value("image", entry.id);
				// 3D は画像と同じモデルで見せる (トランプは赤い札、町のたてものは家)
				entry.model = entry.image;
				entry.stand = e.value("stand", false);
				entry.battle = e.value("battle", entry.battle);
				entry.action = e.value("action", std::string());
				entry.bundle = std::max(1, e.value("bundle", 1));
				if (e.contains("ids"))
					for (const auto& id : e.at("ids"))
						entry.ids.push_back(id.get<std::string>());
				else
					entry.ids.push_back(entry.id);
				out.push_back(std::move(entry));
			}
		} catch (const std::exception& error) {
			OutputDebugStringA((std::string("Collection: ") + error.what() + "\n").c_str());
		}
		return out;
	}();
	return entries;
}

int IndexOf(const std::string& id) {
	const auto& list = Entries();
	for (size_t i = 0; i < list.size(); ++i)
		if (list[i].id == id)
			return int(i);
	return -1;
}

std::string KeyOfName(const std::string& name) {
	static const std::map<std::string, std::string> byModel = [] {
		std::map<std::string, std::string> out;
		for (const auto& e : Entries())
			for (const auto& id : e.ids)
				out[id] = e.id;
		return out;
	}();
	std::string model;
	const std::string lowpoly = "Chrono Lowpoly ";
	if (name.compare(0, lowpoly.size(), lowpoly) == 0)
		model = name.substr(lowpoly.size());
	else if (name.find("ring building") != std::string::npos)
		model = "building";
	else
		return {};
	auto found = byModel.find(model);
	return found == byModel.end() ? std::string() : found->second;
}

std::filesystem::path SavePath() {
	wchar_t buffer[32768]{};
	const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buffer, 32768);
	return n > 0 && n < 32768 ? std::filesystem::path(buffer) / L"LiquidTime" / L"slime-lab-v1.json"
	                          : std::filesystem::path{};
}

Counts Load() {
	Counts out;
	try {
		std::ifstream file(SavePath());
		if (!file)
			return out;
		nlohmann::json data;
		file >> data;
		if (data.contains("collection") && data["collection"].is_object())
			for (const auto& [id, count] : data["collection"].items())
				if (count.is_number_integer())
					out[id] = count.get<int>();
	} catch (...) {
	}
	return out;
}

std::vector<std::string> Add(const std::vector<std::string>& eaten) {
	std::vector<std::string> fresh;
	if (eaten.empty())
		return fresh;
	// 自動テストでは本物の記録を書き換えない
	if (wcsstr(GetCommandLineW(), L"--slime-life-smoke") || wcsstr(GetCommandLineW(), L"--ui-smoke"))
		return fresh;
	try {
		const auto path = SavePath();
		if (path.empty())
			return fresh;
		nlohmann::json data = nlohmann::json::object();
		{
			std::ifstream file(path);
			if (file)
				file >> data;
		}
		if (!data.contains("collection") || !data["collection"].is_object())
			data["collection"] = nlohmann::json::object();
		auto& counts = data["collection"];
		for (const auto& id : eaten) {
			const int before = counts.value(id, 0);
			if (before == 0 && std::find(fresh.begin(), fresh.end(), id) == fresh.end())
				fresh.push_back(id);
			counts[id] = before + 1;
		}
		std::filesystem::create_directories(path.parent_path());
		std::ofstream(path) << data.dump();
	} catch (...) {
		OutputDebugStringA("Collection: could not be saved.\n");
	}
	return fresh;
}

} // namespace Game::Collection
