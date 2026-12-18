// SlopeTownRules.cpp
// 坂の町の区画・道・地面の高さと、カメラが坂や建物にめり込まないようにする。
#include "SlopeTownRules.h"

namespace Game::Chrono {

auto SlopeTownData::Wander(const std::string& id) const -> const SlopeWander* {
	for (const auto& w : wanders)
		if (w.id == id)
			return &w;
	return nullptr;
}

auto SlopeTownData::Motion(const std::string& id) const -> const SlopeMotion* {
	for (const auto& motion : motions)
		if (motion.id == id)
			return &motion;
	return nullptr;
}

auto SlopeTownData::Set(const std::string& name) const -> const SlopeSet& {
	for (const auto& set : sets)
		if (set.name == name)
			return set;
	throw std::runtime_error("slope_town.json: unknown set " + name);
}

auto SlopeTownData::Color(const std::string& name) const -> Vec {
	for (const auto& [key, value] : colors)
		if (key == name)
			return value;
	throw std::runtime_error("slope_town.json: unknown color " + name);
}

auto SlopeTownData::Road(const std::string& id) const -> const SlopeRoad* {
	for (const auto& r : roads)
		if (r.id == id)
			return &r;
	return nullptr;
}

int SlopeKindIndex(const std::string& name) {
	static const char* names[SlopeKindCount] = {"ground", "lot", "road", "stairs", "water", "rail", "field", "plaza"};
	for (int i = 0; i < SlopeKindCount; ++i)
		if (name == names[i])
			return i;
	throw std::runtime_error("slope_town.json: unknown kind " + name);
}

const SlopeTownData& SlopeData() {
	static const SlopeTownData data = [] {
		const char* file = "slope_town.json";
		const auto& json = Data::Load(file);
		SlopeTownData out;
		const float u = out.unit = json.at("unit").get<float>();
		out.cell = u;
		auto half = Data::ReadArray<float, 2>(json.at("half"), file);
		out.halfX = half[0] * u;
		out.halfZ = half[1] * u;
		out.outside = json.at("outside").get<float>() * u;
		{
			const auto& b = Data::Require(json, "border", file);
			out.border = {b.at("height").get<float>() * u,  b.at("thick").get<float>() * u,
			              b.at("step").get<float>() * u,    b.at("post").get<float>() * u,
			              b.at("color").get<std::string>(), b.at("cap").get<std::string>()};
			if (out.border.step <= 0 || out.border.post <= 0)
				throw std::runtime_error(std::string(file) + ": border step and post must be positive");
		}
		for (const auto& c : Data::Require(json, "colors", file).items()) {
			auto a = Data::ReadArray<float, 3>(c.value(), file);
			out.colors.push_back({c.key(), {a[0], a[1], a[2]}});
		}
		{
			const auto& k = Data::Require(json, "kindColors", file);
			for (int i = 0; i < SlopeKindCount; ++i)
				out.kindColor[size_t(i)] = k.at(i).get<std::string>();
			out.roadWall = json.at("wallColors").at("road").get<std::string>();
			out.wall = json.at("wallColors").at("other").get<std::string>();
		}
		for (const auto& a : Data::Require(json, "areas", file))
			out.areas.push_back(
			    {a.at("id").get<std::string>(), a.at("name").get<std::string>(), a.at("below").get<float>() * u});
		if (out.areas.empty())
			throw std::runtime_error(std::string(file) + ": no areas");
		auto point = [&](const nlohmann::json& v) {
			auto a = Data::ReadArray<float, 2>(v, file);
			return Vec{a[0] * u, 0, a[1] * u};
		};
		auto ids = [&](const nlohmann::json& v) {
			return v.contains("ids") ? v.at("ids").get<std::vector<std::string>>()
			                         : std::vector<std::string>{v.at("id").get<std::string>()};
		};
		constexpr float degree = 3.14159265f / 180;
		// 1 つずつ置く物は {id, at [x, z], yaw (度), fill, mult, fit (m), landmark}
		for (const auto& p : json.at("props")) {
			SlopeProp prop;
			prop.id = p.at("id").get<std::string>();
			prop.at = point(p.at("at"));
			prop.yaw = p.value("yaw", 0.f) * degree;
			prop.fill = p.value("fill", 0.f);
			prop.mult = p.value("mult", 1.f);
			prop.fit = p.value("fit", 0.f) * u;
			prop.landmark = p.value("landmark", false);
			out.props.push_back(prop);
		}
		for (const auto& r : json.at("rows")) {
			SlopeRow row;
			row.ids = ids(r);
			row.from = point(r.at("from"));
			row.to = point(r.at("to"));
			row.step = r.at("step").get<float>() * u;
			row.yaw = r.value("yaw", 0.f) * degree;
			row.fill = r.value("fill", 0.f);
			row.mult = r.value("mult", 1.f);
			row.skip = r.value("skip", 0.f);
			row.jitter = r.value("jitter", 0.f) * u;
			if (row.step <= 0)
				throw std::runtime_error(std::string(file) + ": row step must be positive");
			out.rows.push_back(row);
		}
		for (const auto& s : json.at("scatter")) {
			SlopeScatter scatter;
			if (s.contains("sets"))
				scatter.sets = s.at("sets").get<std::vector<std::string>>();
			else
				scatter.ids = ids(s);
			auto a = Data::ReadArray<float, 4>(s.at("rect"), file);
			scatter.rect = {a[0] * u, a[1] * u, a[2] * u, a[3] * u};
			scatter.count = s.at("count").get<int>();
			scatter.fill = s.value("fill", 1.f);
			auto m = s.contains("mult") ? Data::ReadArray<float, 2>(s.at("mult"), file) : std::array<float, 2>{1, 1};
			scatter.multLow = m[0];
			scatter.multHigh = m[1];
			for (const auto& k : s.at("kinds"))
				scatter.kinds |= 1u << SlopeKindIndex(k.get<std::string>());
			out.scatters.push_back(scatter);
		}
		for (const auto& s : json.at("roadside")) {
			SlopeRoadside side;
			side.ids = ids(s);
			side.roads = s.value("roads", std::vector<std::string>{});
			side.step = s.at("step").get<float>() * u;
			side.offset = s.value("offset", 0.f) * u;
			side.fill = s.value("fill", 0.f);
			if (side.step <= 0)
				throw std::runtime_error(std::string(file) + ": roadside step must be positive");
			out.roadside.push_back(side);
		}
		for (const auto& s : json.at("trails")) {
			SlopeTrail trail;
			trail.road = s.at("road").get<std::string>();
			trail.ids = ids(s);
			trail.from = s.at("from").get<float>() * u;
			trail.to = s.at("to").get<float>() * u;
			trail.step = s.at("step").get<float>() * u;
			trail.fill = s.value("fill", 1.f);
			if (trail.step <= 0)
				throw std::runtime_error(std::string(file) + ": trail step must be positive");
			out.trails.push_back(trail);
		}
		for (const auto& m : json.at("movers")) {
			SlopeMover mover;
			mover.id = m.at("id").get<std::string>();
			mover.road = m.value("road", std::string());
			if (m.contains("path"))
				for (const auto& p : m.at("path"))
					mover.path.push_back(point(p));
			mover.speed = m.at("speed").get<float>() * u;
			mover.fill = m.value("fill", 0.f);
			if (mover.road.empty() && mover.path.size() < 2)
				throw std::runtime_error(std::string(file) + ": mover needs a road or 2 points");
			out.movers.push_back(mover);
		}
		{
			const auto& h = Data::Require(json, "houses", file);
			for (const auto& r : h.at("byRoad").items())
				out.houses.byRoad.push_back({r.key(), r.value().get<std::vector<std::string>>()});
			out.houses.fallback = h.at("default").get<std::vector<std::string>>();
			out.houses.fences = h.at("fences").get<std::vector<std::string>>();
			out.houses.fit = h.at("fit").get<float>();
			out.houses.fill = h.at("fill").get<float>();
			out.houses.fenceFill = h.at("fenceFill").get<float>();
			out.houses.sink = h.value("sink", 0.f) * u;
			if (out.houses.fallback.empty())
				throw std::runtime_error(std::string(file) + ": houses need a default model");
		}
		// 組: 名前 → [[id, x, z, yaw (度), mult]] (x, z はメートル)
		for (const auto& set : Data::Require(json, "sets", file).items()) {
			SlopeSet one;
			one.name = set.key();
			for (const auto& item : set.value()) {
				SlopeSetItem it;
				it.id = item.at(0).get<std::string>();
				it.at = {item.at(1).get<float>() * u, 0, item.at(2).get<float>() * u};
				it.yaw = item.size() > 3 ? item.at(3).get<float>() * degree : 0.f;
				it.mult = item.size() > 4 ? item.at(4).get<float>() : 1.f;
				one.items.push_back(it);
			}
			if (one.items.empty())
				throw std::runtime_error(std::string(file) + ": empty set " + one.name);
			out.sets.push_back(one);
		}
		{
			const auto& l = Data::Require(json, "lotSets", file);
			for (const auto& r : l.at("byHouse").items())
				out.lotSets.byHouse.push_back({r.key(), r.value().get<std::vector<std::string>>()});
			for (const auto& r : l.at("byRoad").items())
				out.lotSets.byRoad.push_back({r.key(), r.value().get<std::vector<std::string>>()});
			out.lotSets.fallback = l.at("default").get<std::vector<std::string>>();
			out.lotSets.count = l.at("count").get<int>();
			out.lotSets.fill = l.value("fill", 1.f);
		}
		for (const auto& s : json.at("roadSets")) {
			SlopeRoadSets side;
			side.sets = s.at("sets").get<std::vector<std::string>>();
			side.kinds = s.value("kinds", std::vector<std::string>{});
			side.step = s.at("step").get<float>() * u;
			side.start = s.value("start", 0.f) * u;
			side.offset = s.value("offset", 0.f) * u;
			side.fill = s.value("fill", 1.f);
			side.onRoad = s.value("onRoad", false);
			if (side.step <= 0)
				throw std::runtime_error(std::string(file) + ": roadSets step must be positive");
			out.roadSets.push_back(side);
		}
		for (const auto& s : json.at("spots")) {
			SlopeSpot spot;
			spot.set = s.at("set").get<std::string>();
			spot.at = point(s.at("at"));
			spot.yaw = s.value("yaw", 0.f) * degree;
			spot.fill = s.value("fill", 1.f);
			out.spots.push_back(spot);
		}
		for (const auto& m : Data::Require(json, "motion", file).items()) {
			auto a = Data::ReadArray<float, 3>(m.value(), file);
			out.motions.push_back({m.key(), a[0], a[1] * degree, a[2] * u});
		}
		for (const auto& w : json.at("walkers")) {
			SlopeWalker walker;
			walker.id = w.at("id").get<std::string>();
			walker.kinds = w.value("kinds", std::vector<std::string>{});
			walker.count = w.at("count").get<int>();
			walker.speed = w.at("speed").get<float>() * u;
			walker.length = w.at("length").get<float>() * u;
			walker.inset = w.value("inset", 0.f) * u;
			walker.fill = w.value("fill", 1.f);
			if (walker.length <= 0)
				throw std::runtime_error(std::string(file) + ": walker length must be positive");
			out.walkers.push_back(walker);
		}
		out.fronts = json.at("fronts").get<std::vector<std::string>>();
		// こいのぼりがぶつからない背の高い物 (木・電柱など。枝の広がりで止めると、すぐに落ちてしまう)
		out.glideThrough = json.value("glideThrough", std::vector<std::string>{});
		// おみこしとこまの輪 ({"mikoshi": [[x, z], ...], "koma": [...]}、m)
		if (json.contains("rides")) {
			const auto& rides = json.at("rides");
			for (const auto& p : rides.value("mikoshi", nlohmann::json::array()))
				out.mikoshi.push_back(point(p));
			for (const auto& p : rides.value("koma", nlohmann::json::array()))
				out.koma.push_back(point(p));
			for (const auto& p : rides.value("hydrant", nlohmann::json::array()))
				out.hydrants.push_back(point(p));
		}
		// 武器づくりへの門 ({"size": 倍率, "spots": [{"at": [x, z], "alongX": bool}, ...]}、m)
		if (json.contains("exitGates")) {
			const auto& gates = json.at("exitGates");
			out.gateSize = gates.at("size").get<float>();
			if (out.gateSize <= 0)
				throw std::runtime_error(std::string(file) + ": exitGates size must be positive");
			for (const auto& s : gates.at("spots"))
				out.gates.push_back({point(s.at("at")), s.value("alongX", false)});
		}
		// 回って歩く物は {id: [輪の半径 (m), 速さ (m/秒), 回る割合, 正面が +z なら 1]}
		for (const auto& w : Data::Require(json, "wander", file).items()) {
			auto a = Data::ReadArray<float, 4>(w.value(), file);
			out.wanders.push_back({w.key(), a[0] * u, a[1] * u, a[2], a[3] > .5f});
		}
		// 組の名前がそろっているか (読み込むときに確かめる)
		{
			auto check = [&](const std::string& name) { (void)out.Set(name); };
			for (const auto& [k, v] : out.lotSets.byHouse)
				for (const auto& n : v)
					check(n);
			for (const auto& [k, v] : out.lotSets.byRoad)
				for (const auto& n : v)
					check(n);
			for (const auto& n : out.lotSets.fallback)
				check(n);
			for (const auto& r : out.roadSets)
				for (const auto& n : r.sets)
					check(n);
			for (const auto& sp : out.spots)
				check(sp.set);
			for (const auto& sc : out.scatters)
				for (const auto& n : sc.sets)
					check(n);
		}
		// ---- 地形 ----
		const char* terrainFile = "slope_town_terrain.json";
		const auto& t = Data::Load(terrainFile);
		out.halfCells = t.at("half").get<int>();
		out.n = out.halfCells * 2 + 1;
		const size_t cells = size_t(out.n) * size_t(out.n);
		{
			const auto& h = t.at("heights");
			const std::string kinds = t.at("kinds").get<std::string>();
			if (h.size() != cells || kinds.size() != cells)
				throw std::runtime_error(std::string(terrainFile) + ": heights and kinds must cover every cell");
			out.height.resize(cells);
			out.kind.resize(cells);
			for (size_t i = 0; i < cells; ++i) {
				out.height[i] = h[i].get<float>() * .01f * u;
				const int k = kinds[i] - '0';
				if (k < 0 || k >= SlopeKindCount)
					throw std::runtime_error(std::string(terrainFile) + ": unknown kind");
				out.kind[i] = uint8_t(k);
			}
		}
		for (const auto& r : t.at("roads")) {
			SlopeRoad road;
			road.id = r.at("id").get<std::string>();
			road.name = r.at("name").get<std::string>();
			road.kind = r.at("kind").get<std::string>();
			road.width = r.at("width").get<float>() * u;
			for (const auto& p : r.at("path"))
				road.path.push_back({p.at(0).get<float>() * u, p.at(2).get<float>() * u, p.at(1).get<float>() * u});
			if (road.path.size() < 2)
				throw std::runtime_error(std::string(terrainFile) + ": road needs 2 points");
			out.roads.push_back(road);
		}
		for (const auto& s : t.at("stairs")) {
			SlopeStairs st;
			st.id = s.at("id").get<std::string>();
			st.name = s.at("name").get<std::string>();
			auto a = Data::ReadArray<float, 2>(s.at("from"), terrainFile),
			     b = Data::ReadArray<float, 2>(s.at("to"), terrainFile);
			st.from = {a[0] * u, s.at("h0").get<float>() * u, a[1] * u};
			st.to = {b[0] * u, s.at("h1").get<float>() * u, b[1] * u};
			st.width = s.at("width").get<float>() * u;
			st.steps = std::max(1, s.at("steps").get<int>());
			out.stairs.push_back(st);
		}
		// 石段の箱の広さ: 段ごとに、その段の範囲にかかる石段のマス (この石段の近くのもの) の角を軸へ写し、左右の一番外まで広げる。
		for (auto& st : out.stairs) {
			const float ax = st.to.x - st.from.x, az = st.to.z - st.from.z, length = std::sqrt(ax * ax + az * az);
			if (length < 1e-3f)
				continue;
			const float ux = ax / length, uz = az / length, run = length / float(st.steps),
			            reach = st.width * .5f + (SlopeStairsOverlap + SlopeStairsCover) * u + out.cell;
			st.side.assign(size_t(st.steps), {st.width * .5f, st.width * .5f});
			for (int j = 0; j < out.n; ++j)
				for (int i = 0; i < out.n; ++i) {
					if (out.K(i, j) != SlopeKind::Stairs)
						continue;
					const float cx = float(i - out.halfCells) * out.cell, cz = float(j - out.halfCells) * out.cell;
					const float ca = (cx - st.from.x) * ux + (cz - st.from.z) * uz,
					            cb = -(cx - st.from.x) * uz + (cz - st.from.z) * ux;
					if (ca < -out.cell || ca > length + out.cell || std::abs(cb) > reach)
						continue;
					float a0 = 1e9f, a1 = -1e9f, b0 = 1e9f, b1 = -1e9f;
					for (int k = 0; k < 4; ++k) {
						const float x = cx + ((k & 1) ? .5f : -.5f) * out.cell,
						            z = cz + ((k & 2) ? .5f : -.5f) * out.cell,
						            a = (x - st.from.x) * ux + (z - st.from.z) * uz,
						            b = -(x - st.from.x) * uz + (z - st.from.z) * ux;
						a0 = std::min(a0, a);
						a1 = std::max(a1, a);
						b0 = std::min(b0, b);
						b1 = std::max(b1, b);
					}
					st.back = std::max(st.back, -a0);
					st.ahead = std::max(st.ahead, a1 - length);
					const int k0 = std::clamp(int(std::floor(a0 / run)), 0, st.steps - 1),
					          k1 = std::clamp(int(std::floor(a1 / run)), 0, st.steps - 1);
					for (int k = k0; k <= k1; ++k) {
						auto& e = st.side[size_t(k)];
						e[0] = std::max(e[0], -b0);
						e[1] = std::max(e[1], b1);
					}
				}
			st.back = std::min(st.back, SlopeStairsCover * u);
			st.ahead = std::min(st.ahead, SlopeStairsCover * u);
		}
		for (const auto& l : t.at("lots"))
			out.lots.push_back(
			    {{l.at("x").get<float>() * u, l.at("h").get<float>() * u, l.at("z").get<float>() * u},
			     l.at("yaw").get<float>(),
			     l.at("w").get<float>() * u,
			     l.at("d").get<float>() * u,
			     l.at("road").get<std::string>()});
		for (const auto& p : t.at("plazas"))
			out.plazas.push_back(
			    {p.at("name").get<std::string>(),
			     {p.at("x").get<float>() * u, p.at("h").get<float>() * u, p.at("z").get<float>() * u},
			     p.at("r").get<float>() * u});
		for (const auto& m : out.movers)
			if (!m.road.empty() && !out.Road(m.road))
				throw std::runtime_error(std::string(file) + ": mover on unknown road " + m.road);
		for (const auto& tr : out.trails)
			if (!out.Road(tr.road))
				throw std::runtime_error(std::string(file) + ": trail on unknown road " + tr.road);
		// 角の高さ: 格子の点ごとに、点を囲む 4 マス (石段のマスを除く) を「高さの近いまとまり」に分ける (高さの順に並べて、隣との差が
		// SlopeSmoothStep 未満ならつなぐ)。まとまりの平均を、そのまとまりのマスの角の高さにする。坂はなめらかにつながり、段差は縦の面になる。
		// 石段のマスは段の上の面より少し下の平らな面 (上に石段の箱が重なる。石段の横の地面との間にも縦の面を作り、下が見えないようにする)
		out.corner.resize(cells);
		const float close = SlopeSmoothStep * u, drop = SlopeStairsDrop * u;
		// 石段のマスの高さは、石段の箱と同じ決まり (一番上の段は境内と同じ高さで下げない。下げると境内との境に、斜めのぎざぎざの段が見えていた)
		for (int j = 0; j < out.n; ++j)
			for (int i = 0; i < out.n; ++i) {
				if (out.K(i, j) != SlopeKind::Stairs)
					continue;
				const float x = float(i - out.halfCells) * out.cell, z = float(j - out.halfCells) * out.cell;
				float h = out.H(i, j) - drop;
				for (const auto& s : out.stairs) {
					const float ax = s.to.x - s.from.x, az = s.to.z - s.from.z, length = std::sqrt(ax * ax + az * az);
					if (length < 1e-3f)
						continue;
					const float a = ((x - s.from.x) * ax + (z - s.from.z) * az) / length,
					            b = (-(x - s.from.x) * az + (z - s.from.z) * ax) / length;
					if (a < -out.cell || a > length + out.cell ||
					    std::abs(b) > s.width * .5f + SlopeStairsOverlap * u + out.cell)
						continue;
					const float k = std::clamp(std::floor(a / length * float(s.steps)), 0.f, float(s.steps) - 1),
					            top = s.from.y + (s.to.y - s.from.y) * (k + 1) / float(s.steps);
					h = k >= float(s.steps) - 1 ? top : top - drop;
					break;
				}
				out.corner[size_t(j) * size_t(out.n) + size_t(i)].fill(h);
			}
		for (int vj = 0; vj <= out.n; ++vj)
			for (int vi = 0; vi <= out.n; ++vi) {
				// 点を囲む 4 マスと、そのマスでのこの点の角の番号 (-x-z, +x-z, +x+z, -x+z の順)
				const int ci[4] = {vi - 1, vi, vi, vi - 1}, cj[4] = {vj - 1, vj - 1, vj, vj}, ck[4] = {2, 3, 0, 1};
				// マスの角の高さを決めるときの、周りのマス 1 つ (番号・種類・高さ)
				struct Item {
					size_t cell;
					int k;
					float h;
				};
				Item items[4];
				int count = 0;
				for (int m = 0; m < 4; ++m) {
					const int i = ci[m], j = cj[m];
					if (i < 0 || j < 0 || i >= out.n || j >= out.n || out.K(i, j) == SlopeKind::Stairs)
						continue;
					items[count++] = {size_t(j) * size_t(out.n) + size_t(i), ck[m], out.H(i, j)};
				}
				std::sort(items, items + count, [](const Item& a, const Item& b) { return a.h < b.h; });
				for (int a = 0; a < count;) {
					int b = a + 1;
					float total = items[a].h;
					while (b < count && items[b].h - items[b - 1].h < close) {
						total += items[b].h;
						++b;
					}
					const float average = total / float(b - a);
					for (int m = a; m < b; ++m)
						out.corner[items[m].cell][size_t(items[m].k)] = average;
					a = b;
				}
			}
		return out;
	}();
	return data;
}

int SlopeCellX(float x) {
	const auto& d = SlopeData();
	return std::clamp(int(std::floor(x / d.cell + .5f)) + d.halfCells, 0, d.n - 1);
}

int SlopeCellZ(float z) {
	const auto& d = SlopeData();
	return std::clamp(int(std::floor(z / d.cell + .5f)) + d.halfCells, 0, d.n - 1);
}

float SlopeStairsHeight(const SlopeStairs& s, Vec p, float margin) {
	Vec axis{s.to.x - s.from.x, 0, s.to.z - s.from.z};
	const float length = Length(axis);
	if (length < 1e-3f)
		return -1e9f;
	axis = axis * (1 / length);
	const float a = (p.x - s.from.x) * axis.x + (p.z - s.from.z) * axis.z,
	            b = -(p.x - s.from.x) * axis.z + (p.z - s.from.z) * axis.x;
	if (a < -s.back - margin || a > length + s.ahead + margin)
		return -1e9f;
	const float k = std::clamp(std::floor(a / length * float(s.steps)), 0.f, float(s.steps) - 1);
	// 段の箱の左右の広がり (読み込むときに決めた広さ。無ければ石段の幅)
	const float left = s.side.empty() ? s.width * .5f : s.side[size_t(k)][0],
	            right = s.side.empty() ? s.width * .5f : s.side[size_t(k)][1];
	if (b < -left - margin || b > right + margin)
		return -1e9f;
	return s.from.y + (s.to.y - s.from.y) * (k + 1) / float(s.steps);
}

float SlopeGround(Vec p) {
	const auto& d = SlopeData();
	for (const auto& s : d.stairs) {
		const float h = SlopeStairsHeight(s, p);
		if (h > -1e8f)
			return h;
	}
	const float fx = p.x / d.cell + float(d.halfCells), fz = p.z / d.cell + float(d.halfCells);
	const int i = SlopeCellX(p.x), j = SlopeCellZ(p.z);
	const float u = std::clamp(fx - float(i) + .5f, 0.f, 1.f), v = std::clamp(fz - float(j) + .5f, 0.f, 1.f);
	const auto& c = d.Corner(i, j);
	return (c[0] * (1 - u) + c[1] * u) * (1 - v) + (c[3] * (1 - u) + c[2] * u) * v;
}

bool SlopeNearWall(Vec p, float margin) {
	const float h = SlopeGround(p), step = .35f * SlopeData().unit;
	const float dx[] = {1, -1, 0, 0, .7f, -.7f, .7f, -.7f}, dz[] = {0, 0, 1, -1, .7f, .7f, -.7f, -.7f};
	for (int i = 0; i < 8; ++i)
		if (std::abs(SlopeGround(p + Vec{dx[i] * margin, 0, dz[i] * margin}) - h) > step)
			return true;
	return false;
}

float SlopeWalkGround(Vec p) {
	if (SlopeStairsRamp)
		for (const auto& s : SlopeData().stairs) {
			if (SlopeStairsHeight(s, p) < -1e8f)
				continue;
			Vec axis{s.to.x - s.from.x, 0, s.to.z - s.from.z};
			const float length = Length(axis);
			const float a = ((p.x - s.from.x) * axis.x + (p.z - s.from.z) * axis.z) / std::max(length, 1e-3f);
			return s.from.y + (s.to.y - s.from.y) * std::clamp(a / std::max(length, 1e-3f), 0.f, 1.f);
		}
	return SlopeGround(p);
}

bool SlopeOnStairs(Vec p, float margin) {
	for (const auto& s : SlopeData().stairs)
		if (SlopeStairsHeight(s, p, margin) > -1e8f)
			return true;
	return false;
}

int SlopeAreaAt(Vec p) {
	const auto& areas = SlopeData().areas;
	const float h = SlopeGround(p);
	for (size_t i = 0; i < areas.size(); ++i)
		if (h < areas[i].below)
			return int(i);
	return int(areas.size()) - 1;
}

float SlopeCameraFloor(Vec p) {
	float h = SlopeWalkGround(p);
	const float dx[] = {1, -1, 0, 0}, dz[] = {0, 0, 1, -1};
	for (int i = 0; i < 4; ++i)
		h = std::max(h, SlopeWalkGround(p + Vec{dx[i] * SlopeCameraReach, 0, dz[i] * SlopeCameraReach}));
	return h + SlopeCameraLift;
}

float SlopeCameraOver(Vec focus, Vec eye, float skip) {
	float y = eye.y;
	const float length = std::max(Length(eye - focus), 1e-3f);
	for (int k = 1; k <= SlopeCameraSamples; ++k) {
		const float t = float(k) / float(SlopeCameraSamples);
		if (t * length < skip)
			continue;
		const Vec p = focus + (eye - focus) * t;
		const float need = SlopeWalkGround(p) + SlopeCameraLift;
		const float line = focus.y + (y - focus.y) * t;
		if (line < need)
			y = focus.y + (need - focus.y) / t;
	}
	return y;
}

Vec SlopeCameraResolve(Vec focus, Vec eye, float skip) {
	const float distance = std::max(Length(eye - focus), 1e-3f);
	Vec lifted = eye;
	lifted.y = std::max(eye.y, SlopeCameraFloor(eye));
	lifted.y = SlopeCameraOver(focus, lifted, skip);
	if (lifted.y - eye.y <= SlopeCameraMaxLift * distance)
		return lifted;
	Vec capped = eye;
	capped.y = eye.y + SlopeCameraMaxLift * distance;
	float keep = 1;
	const float nearest = std::min(1.f, skip * .5f / distance);
	for (int k = 1; k <= SlopeCameraSamples * 2; ++k) {
		const float t = float(k) / float(SlopeCameraSamples * 2);
		const Vec p = focus + (capped - focus) * t;
		if (p.y < SlopeGround(p) + SlopeCameraLift) {
			keep = t - 1.f / float(SlopeCameraSamples * 2);
			break;
		}
	}
	keep = std::max(keep, nearest);
	// (変数名に near は使わない: Windows のヘッダーが空のマクロにしている)
	Vec closer = focus + (capped - focus) * keep;
	closer.y = std::max(closer.y, SlopeCameraFloor(closer));
	return closer;
}

bool SlopeInside(Vec p, float margin) {
	const auto& d = SlopeData();
	return std::abs(p.x) + margin <= d.halfX && std::abs(p.z) + margin <= d.halfZ;
}

float SlopeRoadLength(const SlopeRoad& road) {
	float L = 0;
	for (size_t i = 1; i < road.path.size(); ++i)
		L += Length(Vec{road.path[i].x - road.path[i - 1].x, 0, road.path[i].z - road.path[i - 1].z});
	return L;
}

Vec SlopeRoadPoint(const SlopeRoad& road, float s, Vec* dir) {
	for (size_t i = 1; i < road.path.size(); ++i) {
		const Vec a = road.path[i - 1], b = road.path[i];
		const Vec flat{b.x - a.x, 0, b.z - a.z};
		const float L = Length(flat);
		if (s <= L || i + 1 == road.path.size()) {
			if (dir)
				*dir = L > 1e-4f ? flat * (1 / L) : Vec{0, 0, 1};
			const float t = L > 1e-4f ? std::clamp(s / L, 0.f, 1.f) : 0.f;
			return a + (b - a) * t;
		}
		s -= L;
	}
	if (dir)
		*dir = {0, 0, 1};
	return road.path.empty() ? Vec{} : road.path.back();
}

} // namespace Game::Chrono
