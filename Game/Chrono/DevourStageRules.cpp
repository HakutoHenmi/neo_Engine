// DevourStageRules.cpp
// ステージの一覧・目標の大きさ・ランク・大きさの表示の文字。
#include "DevourStageRules.h"

namespace Game::Chrono {

float StageNoise(int seed) {
	float n = std::sin(float(seed) * 12.9898f + 78.233f) * 43758.5453f;
	return n - std::floor(n);
}

RoomStart& ChosenRoomStart() {
	static RoomStart start = RoomStart::Full;
	return start;
}

const std::vector<DevourStage>& DevourStages() {
	static const std::vector<DevourStage> stages = [] {
		const char* file = "devour_stages.json";
		const auto& json = Data::Load(file);
		std::vector<DevourStage> out;
		auto vec = [&](const nlohmann::json& v) {
			auto a = Data::ReadArray<float, 3>(v, file);
			return Vec{a[0], a[1], a[2]};
		};
		for (const auto& s : Data::Require(json, "stages", file)) {
			DevourStage stage;
			stage.id = s.at("id").get<std::string>();
			stage.name = s.at("name").get<std::string>();
			stage.map = s.at("map").get<std::string>();
			stage.music = s.value("music", stage.music);
			stage.time = s.at("time").get<float>();
			stage.start = s.at("start").get<float>();
			stage.itemTime = s.at("itemTime").get<float>();
			stage.half = s.value("half", 0.f);
			stage.smallFood = s.value("smallFood", 0.f);
			stage.growth = s.value("growth", 1.f);
			stage.goals = s.at("goals").get<std::vector<float>>();
			stage.gates = s.value("gates", std::vector<float>{});
			stage.recommend = s.value("recommend", std::vector<std::string>{});
			stage.itemAt = vec(s.at("itemAt"));
			stage.spawn = vec(s.at("spawn"));
			if (s.contains("battleColor"))
				stage.battleColor = vec(s.at("battleColor"));
			if (s.contains("craftMax"))
				stage.craftMax = Data::ReadArray<int, 3>(s.at("craftMax"), file);
			// 吸収モードで使える変形アイテムの名前の表。知らない名前は None のままで、下の確認で止める
			struct ItemName {
				const char* name;
				LifeMorphItem item;
			};
			// ("none" は変形アイテムを置かないステージ。坂の町は、代わりにおみこしとこまの輪を町に置く)
			static constexpr ItemName items[] = {
			    {"tire", LifeMorphItem::Tire},
			    {"vacuum", LifeMorphItem::Vacuum},
			    {"spring", LifeMorphItem::Spring},
			    {"none", LifeMorphItem::None}};
			bool known = false;
			const std::string item = s.at("item").get<std::string>();
			stage.item = LifeMorphItem::None;
			for (const auto& entry : items)
				if (item == entry.name) {
					stage.item = entry.item;
					known = true;
				}
			if (stage.map != "room" && stage.map != "slope")
				throw std::runtime_error(std::string(file) + ": unknown map " + stage.map);
			if (stage.goals.empty() || !known)
				throw std::runtime_error(std::string(file) + ": stage needs goals and a known item");
			for (size_t i = 1; i < stage.goals.size(); ++i)
				if (stage.goals[i] <= stage.goals[i - 1])
					throw std::runtime_error(std::string(file) + ": goals must grow");
			out.push_back(std::move(stage));
		}
		if (out.empty())
			throw std::runtime_error(std::string(file) + ": no stages");
		return out;
	}();
	return stages;
}

float DevourGoalMass(const DevourStage& stage, float cm) {
	float scale = cm / stage.start;
	return LifeStartMass * scale * scale;
}

int DevourRankAt(const DevourStage& stage, float mass) {
	float cm = DevourSizeCm(stage, mass);
	int rank = 0;
	for (float goal : stage.goals)
		if (cm + 1e-3f >= goal)
			++rank;
	return rank;
}

std::string DevourRankName(const DevourStage& stage, int rank) {
	if (rank <= 0)
		return "D";
	int fromTop = int(stage.goals.size()) - rank;
	return fromTop == 0 ? "S" : fromTop == 1 ? "A" : fromTop == 2 ? "B" : "C";
}

std::string DevourSizeText(float cm) {
	char text[32];
	if (cm < 100)
		snprintf(text, sizeof(text), "%.1f cm", cm);
	else
		snprintf(text, sizeof(text), "%.2f m", cm / 100);
	return text;
}

LifeAction DevourItemForm(LifeMorphItem item) {
	static constexpr LifeAction forms[] = {LifeAction::Vacuum, LifeAction::Tire,   LifeAction::Vacuum,
	                                       LifeAction::Vacuum, LifeAction::Vacuum, LifeAction::Spring};
	const size_t index = size_t(item);
	return index < std::size(forms) ? forms[index] : LifeAction::Vacuum;
}

} // namespace Game::Chrono
