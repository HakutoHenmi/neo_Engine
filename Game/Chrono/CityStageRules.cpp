// CityStageRules.cpp
// 街の区画・路地の開け閉め・敵の出し方と、盾や弾の動き。
#include "CityStageRules.h"

namespace Game::Chrono {

const CityStageData& CityData() {
	static const CityStageData data = [] {
		const char* file = "city_stage.json";
		const auto& json = Data::Load(file);
		CityStageData out;
		auto vec = [&](const nlohmann::json& v, const char* where) {
			auto a = Data::ReadArray<float, 3>(v, std::string(file) + " " + where);
			return Vec{a[0], a[1], a[2]};
		};
		auto rect = [&](const nlohmann::json& v, const char* where) {
			auto a = Data::ReadArray<float, 4>(v, std::string(file) + " " + where);
			return CityRect{a[0], a[1], a[2], a[3]};
		};
		const char* areaIds[] = {"Alley", "Avenue", "Fire", "Crossing"};
		const char* kindIds[] = {"Rat", "Guard", "Archer", "Shield", "Knight", "Cannon", "Soldier", "Guardian"};
		const char* wallIds[] = {"Wood", "Block", "Fence"};
		auto areaOf = [&](const std::string& id) {
			for (int i = 0; i < CityAreaCount; ++i)
				if (id == areaIds[i])
					return CityArea(i);
			throw std::runtime_error(std::string(file) + ": unknown area " + id);
		};
		auto kindOf = [&](const std::string& id) {
			for (int i = 0; i < CityEnemyKindCount; ++i)
				if (id == kindIds[i])
					return CityEnemy(i);
			throw std::runtime_error(std::string(file) + ": unknown enemy " + id);
		};
		auto wallOf = [&](const std::string& id) {
			for (int i = 0; i < 3; ++i)
				if (id == wallIds[i])
					return CityWallKind(i);
			throw std::runtime_error(std::string(file) + ": unknown wall " + id);
		};
		// 床の配置・路地の壁・門
		const auto& layout = Data::Require(json, "layout", file);
		for (const auto& w : layout.at("walk"))
			out.walk.push_back(rect(w, "layout.walk"));
		if (out.walk.empty())
			throw std::runtime_error(std::string(file) + ": layout.walk is empty");
		for (const auto& w : layout.at("walls"))
			out.walls.push_back(
			    {wallOf(w.at("kind").get<std::string>()), w.at("name").get<std::string>(),
			     rect(w.at("rect"), "layout.walls.rect"), w.at("health").get<float>()});
		if (out.walls.empty() || out.walls.size() > 32)
			throw std::runtime_error(std::string(file) + ": layout.walls must have 1 to 32 walls");
		out.barricade = rect(layout.at("barricade"), "layout.barricade");
		out.ironGate = rect(layout.at("ironGate"), "layout.ironGate");
		out.barricadeCenter = vec(layout.at("barricadeCenter"), "layout.barricadeCenter");
		out.gateCenter = vec(layout.at("gateCenter"), "layout.gateCenter");
		out.crossing = vec(layout.at("crossing"), "layout.crossing");
		out.start = vec(layout.at("start"), "layout.start");
		out.tireItem = vec(layout.at("tireItem"), "layout.tireItem");
		out.signalItem = vec(layout.at("signalItem"), "layout.signalItem");
		out.roadHalf = layout.at("roadHalf").get<float>();
		out.areaEnds =
		    Data::ReadArray<float, CityAreaCount - 1>(layout.at("areaEnds"), std::string(file) + " layout.areaEnds");
		const auto& areas = Data::Require(json, "areas", file);
		for (int i = 0; i < CityAreaCount; ++i)
			out.areaNames[size_t(i)] = areas.at(areaIds[i]).get<std::string>();
		const auto& gates = Data::Require(json, "gates", file);
		out.barricadeHealth = gates.at("barricadeHealth").get<float>();
		out.gateHealth = gates.at("gateHealth").get<float>();
		out.gateAbsorbMass = gates.at("gateAbsorbMass").get<float>();
		out.gateReward = gates.at("gateReward").get<float>();
		// 火事場の炎
		const auto& fires = Data::Require(json, "fires", file);
		out.fireDamage = fires.at("damage").get<float>();
		out.fireHealth = fires.at("health").get<float>();
		for (const auto& f : fires.at("spots")) {
			auto a = Data::ReadArray<float, 3>(f, std::string(file) + " fires.spots");
			out.fires.push_back({{a[0], 0, a[1]}, a[2]});
		}
		const auto& shots = Data::Require(json, "shotDamage", file);
		out.arrowDamage = shots.at("arrow").get<float>();
		out.shellDamage = shots.at("shell").get<float>();
		// 敵の種類ごとの能力 (列挙型の順)
		const auto& enemies = Data::Require(json, "enemies", file);
		if (enemies.size() != size_t(CityEnemyKindCount))
			throw std::runtime_error(std::string(file) + ": enemies must have 8 entries");
		for (size_t i = 0; i < enemies.size(); ++i) {
			const auto& e = enemies[i];
			if (kindOf(e.at("id").get<std::string>()) != CityEnemy(i))
				throw std::runtime_error(
				    std::string(file) +
				    ": enemies must follow Rat, Guard, Archer, Shield, Knight, Cannon, Soldier, Guardian");
			out.stats[i] = {
			    e.at("scale").get<float>(), e.at("health").get<float>(), e.at("required").get<float>(),
			    e.at("reward").get<float>(), e.at("armor").get<float>()};
			out.damage[i] = e.at("damage").get<float>();
			out.alertRange[i] = e.at("alertRange").get<float>();
			out.standoff[i] = e.at("standoff").get<float>();
			out.names[i] = e.at("name").get<std::string>();
		}
		// 段階ごとの題名・目標・出現 (patrol が無ければその場にとどまる。敵のいない段階もある)
		const auto& steps = Data::Require(json, "steps", file);
		if (steps.size() != size_t(CityStepCount))
			throw std::runtime_error(std::string(file) + ": steps must have 8 entries");
		for (size_t i = 0; i < steps.size(); ++i) {
			const auto& step = steps[i];
			out.titles[i] = step.at("title").get<std::string>();
			out.goals[i] = step.at("goal").get<std::string>();
			out.steps[i] = {areaOf(step.at("area").get<std::string>()), out.titles[i].c_str(), out.goals[i].c_str()};
			for (const auto& spawn : step.at("spawns")) {
				Vec at = vec(spawn.at("at"), "steps.spawns.at");
				out.spawns[i].push_back(
				    {kindOf(spawn.at("kind").get<std::string>()), at,
				     spawn.contains("patrol") ? vec(spawn.at("patrol"), "steps.spawns.patrol") : at});
			}
		}
		return out;
	}();
	return data;
}

CityArea CityAreaAt(Vec p) {
	const auto& ends = CityData().areaEnds;
	int area = 0;
	while (area < CityAreaCount - 1 && p.z >= ends[size_t(area)])
		++area;
	return CityArea(area);
}

bool CityGates::AlleyOpen() const {
	for (size_t i = 0; i < CityWalls().size(); ++i)
		if (!WallOpen(i))
			return false;
	return true;
}

auto CityGates::AllOpen() -> CityGates {
	CityGates g;
	g.barricadeOpen = g.gateOpen = true;
	g.wallsOpen = 0xffffffffu;
	return g;
}

bool CityWalkable(Vec p, float margin, CityGates gates) {
	auto onFloor = [&](Vec q) {
		if (!gates.barricadeOpen && CityBarricade().Contains(q))
			return false;
		if (!gates.gateOpen && CityIronGate().Contains(q))
			return false;
		const auto& walls = CityWalls();
		for (size_t i = 0; i < walls.size(); ++i)
			if (!gates.WallOpen(i) && walls[i].rect.Contains(q))
				return false;
		for (const auto& rect : CityWalk())
			if (rect.Contains(q))
				return true;
		return false;
	};
	if (!onFloor(p))
		return false;
	for (int i = 0; i < 8; ++i) {
		float a = float(i) * .7853982f;
		if (!onFloor(p + Vec{std::cos(a) * margin, 0, std::sin(a) * margin}))
			return false;
	}
	return true;
}

bool CityShieldBlocks(const SwarmEnemy& enemy, Vec from, bool sword) {
	if (CityKind(enemy) != CityEnemy::Shield || sword || enemy.stagger > 0)
		return false;
	Vec d = from - enemy.at;
	d.y = 0;
	return Length(d) > .01f && Dot(Unit(d), enemy.heading) > .2f;
}

std::vector<CitySpawn> CityStepSpawns(int step) {
	if (step < 0 || step >= CityStepCount)
		return {};
	return CityData().spawns[size_t(step)];
}

int CityEnemyTotal() {
	int n = 0;
	for (int s = 0; s < CityStepCount; ++s)
		n += int(CityStepSpawns(s).size());
	return n;
}

SwarmEnemy CitySpawnEnemy(const CitySpawn& spawn, uint32_t id, int step) {
	SwarmEnemy enemy;
	enemy.id = id;
	enemy.step = int8_t(step);
	enemy.kind = uint8_t(spawn.kind);
	enemy.flying = enemy.bomber = false;
	auto stats = CityStats(spawn.kind);
	enemy.scale = stats.scale;
	enemy.health = enemy.maxHealth = stats.health;
	enemy.armor = stats.armor;
	enemy.at = enemy.home = spawn.at;
	enemy.patrol = spawn.patrol;
	// すべての敵はプレイヤーが来る向き (南, -z) を向く
	enemy.heading = {0, 0, -1};
	enemy.attackDelay = 1.5f + float(id % 4) * .6f;
	enemy.shotClock = 1.2f + float(id % 5) * .45f;
	enemy.alerted = spawn.kind == CityEnemy::Soldier || spawn.kind == CityEnemy::Guardian || step == 6;
	return enemy;
}

Vec CityShellVelocity(Vec from, Vec target, float flight, float gravity) {
	Vec d = target - from;
	return {d.x / flight, d.y / flight + .5f * gravity * flight, d.z / flight};
}

} // namespace Game::Chrono
