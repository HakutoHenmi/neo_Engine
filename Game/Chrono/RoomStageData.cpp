// RoomStageData.cpp
// room_stage.json (部屋の配置と照明) を読み込み、足りない項目や知らない名前があればファイル名つきの例外で止める。
#include "RoomStageData.h"

namespace Game::Chrono {

namespace {
constexpr const char* kFile = "room_stage.json";

[[noreturn]] void Fail(const std::string& message) {
	throw std::runtime_error(std::string(kFile) + ": " + message);
}

Vec ReadVec(const nlohmann::json& v, const std::string& where) {
	const auto a = Data::ReadArray<float, 3>(v, where);
	return {a[0], a[1], a[2]};
}

RoomPropOn ReadOn(const std::string& name) {
	if (name == "floor")
		return RoomPropOn::Floor;
	if (name == "top")
		return RoomPropOn::Top;
	if (name == "desk")
		return RoomPropOn::Desk;
	Fail("unknown on \"" + name + "\" (floor / top / desk)");
}

void CheckTint(const std::string& name) {
	static const char* names[] = {"plain", "red", "yellow", "green", "blue", "pink", "sky"};
	for (const char* n : names)
		if (name == n)
			return;
	Fail("unknown tint \"" + name + "\"");
}
} // namespace

const std::vector<RoomProp>& RoomStageData::Group(const std::string& name) const {
	for (const auto& [key, props] : groups)
		if (key == name)
			return props;
	Fail("missing group \"" + name + "\"");
}

const RoomStageData& RoomData() {
	static const RoomStageData data = [] {
		const auto& json = Data::Load(kFile);
		RoomStageData out;
		for (const auto& g : Data::Require(json, "groups", kFile).items()) {
			const std::string where = std::string(kFile) + " groups." + g.key();
			std::vector<RoomProp> props;
			for (const auto& p : g.value()) {
				RoomProp prop;
				prop.id = Data::Require(p, "id", where).get<std::string>();
				prop.at = ReadVec(Data::Require(p, "at", where), where);
				prop.yaw = p.value("yaw", 0.f);
				prop.fill = p.value("fill", 0.f);
				prop.mult = p.value("mult", 1.f);
				prop.tilt = p.value("tilt", 0.f);
				prop.tint = p.value("tint", std::string("plain"));
				prop.on = ReadOn(p.value("on", std::string("floor")));
				CheckTint(prop.tint);
				if (prop.fill < 0 || prop.fill > 1)
					Fail(where + " " + prop.id + ": fill must be 0..1");
				if (prop.mult <= 0)
					Fail(where + " " + prop.id + ": mult must be positive");
				props.push_back(std::move(prop));
			}
			out.groups.emplace_back(g.key(), std::move(props));
		}
		for (const auto& p : Data::Require(json, "rolledMikan", kFile))
			out.rolledMikan.push_back(Data::ReadArray<float, 2>(p, std::string(kFile) + " rolledMikan"));
		for (const auto& p : Data::Require(json, "maneki", kFile))
			out.maneki.push_back(Data::ReadArray<float, 3>(p, std::string(kFile) + " maneki"));
		for (const auto& p : Data::Require(json, "daruma", kFile))
			out.daruma.push_back(Data::ReadArray<float, 3>(p, std::string(kFile) + " daruma"));

		const auto& lights = Data::Require(json, "lights", kFile);
		const std::string where = std::string(kFile) + " lights";
		for (const auto& l : Data::Require(lights, "points", where)) {
			RoomLight light;
			light.at = ReadVec(Data::Require(l, "at", where), where);
			light.color = Data::ReadArray<float, 3>(Data::Require(l, "color", where), where);
			light.intensity = Data::Require(l, "intensity", where).get<float>();
			light.range = Data::Require(l, "range", where).get<float>();
			if (light.range <= 0)
				Fail("light range must be positive");
			out.lights.push_back(light);
		}
		out.ambient = Data::ReadArray<float, 3>(Data::Require(lights, "ambient", where), where);
		const auto& sun = Data::Require(lights, "sun", where);
		out.sun.pitch = Data::Require(sun, "pitch", where).get<float>();
		out.sun.yaw = Data::Require(sun, "yaw", where).get<float>();
		out.sun.intensity = Data::Require(sun, "intensity", where).get<float>();
		out.sun.color = Data::ReadArray<float, 3>(Data::Require(sun, "color", where), where);
		return out;
	}();
	return data;
}

} // namespace Game::Chrono
