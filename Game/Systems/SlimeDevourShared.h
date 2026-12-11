// SlimeDevourShared.h
// 飲み込み (SlimeDevour*.cpp) の乱数・溶ける速さ・量の文字と、描き文字 (コミック) の表。
#pragma once
#include "ChronoSystemInternal.h"
#include "../Chrono/DevourAnimation.h"
#include "../Data/GameData.h"
#include "../Data/Collection.h"
#include <random>

namespace Game {

// 飛沫の乱数 (毎回ちがう飛び方にする)
inline std::mt19937& DevourRandom() {
	static std::mt19937 random{std::random_device{}()};
	return random;
}
inline constexpr float kMealMelt = .04f;
// 皮で包む物の数と、そのうち新しい順に包む数、飲み込むときに伸ばす腕の数
inline constexpr size_t kMealSkinLimit = 64, kMealSkinFresh = 40, kBiteArmLimit = 16;
// ワールドの点を 1280x720 の画面の位置にする (後ろなら false)
inline bool DevourScreen(const GameContext& ctx, Vec point, float& x, float& y) {
	DirectX::XMFLOAT4 clip;
	DirectX::XMStoreFloat4(
	    &clip, DirectX::XMVector4Transform(
	               DirectX::XMVectorSet(point.x, point.y, point.z, 1), ctx.camera->View() * ctx.camera->Proj()));
	if (clip.w <= .1f)
		return false;
	x = (clip.x / clip.w * .5f + .5f) * 1280;
	y = (.5f - clip.y / clip.w * .5f) * 720;
	return true;
}
// 増えた量を整数の文字列にする
inline std::string DevourAmount(float value) {
	return std::to_string(int(std::round(value)));
}
// 漫画の描き文字: 1 枚の画像の中の位置 (scripts/lowpoly/make_comic.py が作る)。x, y は言葉の中の位置
struct ComicPart {
	float u = 0, v = 0, w = 0, h = 0, x = 0, y = 0;
};
// 描き文字の絵の表 (組・言葉ごとの部品・記号)
struct ComicTable {
	float size = 2048;
	std::map<std::string, std::vector<std::string>> sets;
	std::map<std::string, std::vector<ComicPart>> words;
	std::map<std::string, ComicPart> marks;
};
inline const ComicTable& Comic() {
	static const ComicTable table = [] {
		ComicTable out;
		const auto& json = Data::Load("comic_words.json");
		out.size = json.at("size").get<float>();
		auto part = [](const nlohmann::json& j) {
			ComicPart p;
			p.u = j.at("u").get<float>();
			p.v = j.at("v").get<float>();
			p.w = j.at("w").get<float>();
			p.h = j.at("h").get<float>();
			p.x = j.value("x", 0.f);
			p.y = j.value("y", 0.f);
			return p;
		};
		for (const auto& [name, list] : json.at("sets").items())
			out.sets[name] = list.get<std::vector<std::string>>();
		for (const auto& [word, glyphs] : json.at("words").items())
			for (const auto& g : glyphs)
				out.words[word].push_back(part(g));
		for (const auto& [name, rect] : json.at("lines").items())
			out.marks[name] = part(rect);
		return out;
	}();
	return table;
}
// その組の言葉を 1 つ選ぶ
inline const std::string& DevourWord(const char* set) {
	const auto& list = Comic().sets.at(set);
	return list[size_t(std::uniform_int_distribution<int>(0, int(list.size()) - 1)(DevourRandom()))];
}
inline float DevourSeed() {
	return std::uniform_real_distribution<float>(0, 1)(DevourRandom());
}

} // namespace Game
