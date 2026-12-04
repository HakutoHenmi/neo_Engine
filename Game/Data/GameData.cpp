// GameData.cpp
// Resources/Data の JSON の読み込みと、文章の取り出し。
#include "GameData.h"

namespace Game::Data {

const nlohmann::json& Load(const std::string& name) {
	static std::map<std::string, nlohmann::json> cache;
	static std::mutex mutex;
	std::lock_guard<std::mutex> lock(mutex);
	auto it = cache.find(name);
	if (it != cache.end())
		return it->second;
	const std::string path = std::string(Folder) + name;
	std::ifstream file(path);
	if (!file)
		throw std::runtime_error("Game data file not found: " + path);
	nlohmann::json data;
	try {
		file >> data;
	} catch (const std::exception& e) {
		throw std::runtime_error("Game data file is broken: " + path + " (" + e.what() + ")");
	}
	return cache.emplace(name, std::move(data)).first->second;
}

const std::string& Text(const std::string& name, const std::string& key) {
	static std::map<std::string, std::string> cache;
	static std::mutex mutex;
	std::lock_guard<std::mutex> lock(mutex);
	const std::string id = name + ":" + key;
	auto it = cache.find(id);
	if (it != cache.end())
		return it->second;
	const nlohmann::json* node = &Load(name);
	size_t start = 0;
	while (true) {
		const size_t dot = key.find('.', start);
		const std::string part = key.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
		auto child = node->find(part);
		if (child == node->end())
			throw std::runtime_error("Game data is missing text '" + key + "' in " + name);
		node = &*child;
		if (dot == std::string::npos)
			break;
		start = dot + 1;
	}
	if (!node->is_string())
		throw std::runtime_error("Game data text '" + key + "' in " + name + " is not a string");
	return cache.emplace(id, node->get<std::string>()).first->second;
}

const nlohmann::json& Require(const nlohmann::json& object, const char* key, const std::string& where) {
	auto it = object.find(key);
	if (it == object.end())
		throw std::runtime_error("Game data is missing '" + std::string(key) + "' in " + where);
	return *it;
}

std::vector<std::string> ReadStrings(const nlohmann::json& values) {
	std::vector<std::string> out;
	for (const auto& value : values)
		out.push_back(value.get<std::string>());
	return out;
}

} // namespace Game::Data
