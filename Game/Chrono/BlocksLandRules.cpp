// BlocksLandRules.cpp
// 積み木の街の配置 (家・道・お菓子の置き場) と、歩ける所の判定。
#include "BlocksLandRules.h"

namespace Game::Chrono {

float BlocksTerrainHeight(const BlocksTerrain& p, float x, float z) {
	if (x < p.x0 || x > p.x1 || z < p.z0 || z > p.z1)
		return -1e9f;
	float t = 0;
	switch (p.rise) {
	case BlocksRise::PlusX:
		t = (x - p.x0) / (p.x1 - p.x0);
		break;
	case BlocksRise::MinusX:
		t = (p.x1 - x) / (p.x1 - p.x0);
		break;
	case BlocksRise::PlusZ:
		t = (z - p.z0) / (p.z1 - p.z0);
		break;
	case BlocksRise::MinusZ:
		t = (p.z1 - z) / (p.z1 - p.z0);
		break;
	default:
		return p.h0;
	}
	t = std::clamp(t, 0.f, 1.f);
	if (p.steps > 0)
		t = std::min(1.f, (std::floor(t * float(p.steps)) + 1) / float(p.steps));
	return p.h0 + (p.h1 - p.h0) * t;
}

float LandBell(float d, float flat, float r) {
	if (d <= flat)
		return 1;
	if (d >= r)
		return 0;
	return .5f * (1 + std::cos(3.14159265f * (d - flat) / (r - flat)));
}

bool LandTunnelCovered(const LandDome& d, float z) {
	const float zc = std::floor(z - d.z) + .5f;
	return d.h * LandBell(std::abs(zc), d.r * LandDomeFlat, d.r) > d.tunnelTop + 1;
}

void LandRibbon::Bound() {
	for (const auto& p : at) {
		minX = std::min(minX, p.x - half - 1);
		maxX = std::max(maxX, p.x + half + 1);
		minZ = std::min(minZ, p.z - half - 1);
		maxZ = std::max(maxZ, p.z + half + 1);
	}
}

void LandSolids::Add(float bottom, float top) {
	if (n < 32)
		s[n++] = {bottom, top};
}

float BlocksLand::Base(float x, float z, LandSolid* roof) const {
	float h = 0;
	if (roof)
		*roof = {1e9f, -1e9f};
	for (const auto& b : bowls)
		h -= b.depth * LandBell(std::hypot(x - b.x, z - b.z), b.r * LandBowlFlat, b.r);
	for (const auto& b : bumps)
		h += b.h * LandBell(std::hypot(x - b.x, z - b.z), 0, b.r);
	for (const auto& d : domes) {
		const float dh = LandDomeHeight(d, x, z);
		if (dh <= 0)
			continue;
		if (d.tunnelHalf > 0 && std::abs(x - d.x) < d.tunnelHalf) {
			if (roof && LandTunnelCovered(d, z))
				*roof = {d.tunnelTop, dh};
			continue;
		}
		h = std::max(h, dh);
	}
	return h;
}

void BlocksLand::Solids(float x, float z, LandSolids& q) const {
	if (std::abs(x) > ChallengeBlocksHalf || std::abs(z) > ChallengeBlocksHalf) {
		q.Add(-1e9f, ChallengeBlocksFence);
		return;
	}
	LandSolid roof;
	q.Add(-1e9f, Base(x, z, &roof));
	if (roof.top > roof.bottom)
		q.Add(roof.bottom, roof.top);
	for (const auto& b : boxes) {
		const float h = BlocksTerrainHeight(b, x, z);
		if (h > -1e8f)
			q.Add(-1e9f, h);
	}
	for (const auto& t : towers)
		if (std::hypot(x - t.x, z - t.z) <= t.r)
			q.Add(-1e9f, t.h);
	for (const auto& rb : ribbons) {
		if (x < rb.minX || x > rb.maxX || z < rb.minZ || z > rb.maxZ)
			continue;
		const size_t n = rb.at.size();
		for (size_t i = 0; i + 1 < n; ++i) {
			const Vec& a = rb.at[i];
			const Vec& b = rb.at[i + 1];
			const float ex = b.x - a.x, ez = b.z - a.z, len2 = ex * ex + ez * ez;
			if (len2 < 1e-8f)
				continue;
			float t = ((x - a.x) * ex + (z - a.z) * ez) / len2;
			// 帯の両端より外は帯ではない (つなぎ目は前後どちらかの区切りに入る)
			if ((i == 0 && t < 0) || (i + 2 == n && t > 1))
				continue;
			if (t < -.5f || t > 1.5f)
				continue;
			t = std::clamp(t, 0.f, 1.f);
			const float cx = a.x + ex * t, cz = a.z + ez * t;
			const float lx = rb.left[i].x + (rb.left[i + 1].x - rb.left[i].x) * t,
			            lz = rb.left[i].z + (rb.left[i + 1].z - rb.left[i].z) * t;
			const float side = (x - cx) * lx + (z - cz) * lz;
			const float along = std::hypot(x - cx - lx * side, z - cz - lz * side);
			if (std::abs(side) > rb.half || along > .6f)
				continue;
			const float y = a.y + (b.y - a.y) * t;
			const bool rail = std::abs(side) > rb.half - LandRailWidth && (side > 0 ? rb.railLeft : rb.railRight);
			q.Add(y - LandThick, rail ? y + LandRailHeight : y);
		}
		for (int k : rb.pillars) {
			const Vec& p = rb.at[size_t(k)];
			if (std::hypot(x - p.x, z - p.z) <= LandPillarRadius)
				q.Add(-1e9f, p.y - LandThick);
		}
	}
}

float BlocksLand::Support(float x, float z, float y) const {
	LandSolids q;
	Solids(x, z, q);
	float best = -1e9f;
	for (int i = 0; i < q.n; ++i)
		if (q.s[i].bottom <= y)
			best = std::max(best, q.s[i].top);
	return best;
}

float BlocksLand::Stand(float x, float z, float feet, float step) const {
	LandSolids q;
	Solids(x, z, q);
	float best = -1e9f;
	for (int i = 0; i < q.n; ++i)
		if (q.s[i].top <= feet + step)
			best = std::max(best, q.s[i].top);
	return best > -1e8f ? best : Support(x, z, feet + step);
}

bool BlocksLand::Blocked(float x, float z, float feet, float step, float height) const {
	LandSolids q;
	Solids(x, z, q);
	for (int i = 0; i < q.n; ++i)
		if (q.s[i].top > feet + step && q.s[i].bottom < feet + height)
			return true;
	return false;
}

} // namespace Game::Chrono

namespace Game::Chrono::LandBuild {

LandRibbon Spiral(const LandTower& t, float end, float laps, float half) {
	LandRibbon r;
	r.kind = 1;
	r.half = half;
	r.railLeft = false; // 左 (内側) は塔の壁
	const float inner = t.r - .05f, mid = inner + half;
	const int n = std::max(8, int(laps * 72));
	for (int i = 0; i <= n; ++i) {
		const float s = laps * float(i) / float(n), a = end - 6.2831853f * (laps - s);
		r.at.push_back({t.x + std::cos(a) * mid, t.h * s / laps, t.z + std::sin(a) * mid});
		r.left.push_back({-std::cos(a), 0, -std::sin(a)});
	}
	r.Bound();
	return r;
}

LandRibbon Curve(Vec from, Vec dir0, Vec to, Vec dir1, float arch, float half, int kind, int pillarEvery, bool rails) {
	LandRibbon r;
	r.kind = kind;
	r.half = half;
	r.railLeft = r.railRight = rails;
	const float L = std::hypot(to.x - from.x, to.z - from.z);
	const float p0x = from.x, p0z = from.z, p1x = from.x + dir0.x * L / 3, p1z = from.z + dir0.z * L / 3,
	            p2x = to.x - dir1.x * L / 3, p2z = to.z - dir1.z * L / 3, p3x = to.x, p3z = to.z;
	const int n = std::max(16, int(L * 1.2f));
	for (int i = 0; i <= n; ++i) {
		const float t = float(i) / float(n), m = 1 - t;
		const float x = m * m * m * p0x + 3 * m * m * t * p1x + 3 * m * t * t * p2x + t * t * t * p3x;
		const float z = m * m * m * p0z + 3 * m * m * t * p1z + 3 * m * t * t * p2z + t * t * t * p3z;
		float dx = 3 * m * m * (p1x - p0x) + 6 * m * t * (p2x - p1x) + 3 * t * t * (p3x - p2x);
		float dz = 3 * m * m * (p1z - p0z) + 6 * m * t * (p2z - p1z) + 3 * t * t * (p3z - p2z);
		// 両端は向きをぴったり合わせる (前後の物の断面と同じにする)
		if (i == 0) {
			dx = dir0.x;
			dz = dir0.z;
		} else if (i == n) {
			dx = dir1.x;
			dz = dir1.z;
		}
		const float dl = std::max(1e-6f, std::hypot(dx, dz));
		dx /= dl;
		dz /= dl;
		const float smooth = t * t * (3 - 2 * t), bump = std::sin(3.14159265f * t);
		const float y = from.y + (to.y - from.y) * smooth + arch * bump * bump;
		r.at.push_back({x, y, z});
		r.left.push_back({-dz, 0, dx});
		if (pillarEvery > 0 && i > 0 && i < n && i % pillarEvery == 0 && y - LandThick > 3)
			r.pillars.push_back(i);
	}
	r.Bound();
	return r;
}

} // namespace Game::Chrono::LandBuild

namespace Game::Chrono {

const BlocksLand& CityLand() {
	static const BlocksLand land = [] {
		BlocksLand L;
		const float half = 2.6f;
		// 四角い塔 (北の大きな塔・真ん中の塔・東の低い塔・西の低い塔) と、西の塔へ上る坂
		L.boxes = {
		    {-13, 47, 3, 63, 20, 20, BlocksRise::Flat, 0},     {28, 8, 42, 22, 14, 14, BlocksRise::Flat, 0},
		    {69, -26, 81, -14, 10, 10, BlocksRise::Flat, 0},   {-86, -36, -74, -24, 8, 8, BlocksRise::Flat, 0},
		    {-74, -34, -62, -26, 0, 8, BlocksRise::MinusX, 0},
		};
		// 丸い塔 (らせんの坂で上る)
		L.towers = {{-50, 30, 9, 24}, {55, 60, 7, 16}};
		// 丸い丘 (手前の大きな丘はトンネルが通る)・すり鉢・こぶ
		L.domes = {{0, -30, 24, 12, 3, 5}, {-75, 70, 18, 8, 0, 0}, {80, 85, 12, 6, 0, 0}};
		L.bowls = {{-60, -75, 18, 6}};
		for (const auto& b :
		     {std::array<float, 2>{-30, -75},
		      {-20, -75},
		      {-10, -75},
		      {10, -75},
		      {-25, -63},
		      {-15, -63},
		      {15, -63},
		      {70, 30},
		      {80, 30},
		      {90, 30},
		      {75, 40},
		      {85, 40}})
			L.bumps.push_back({b[0], b[1], 4, 1.5f});
		// らせんの坂 (西の丸い塔は 2 周、東は 1 周半)
		LandRibbon sp0 = LandBuild::Spiral(L.towers[0], -.2f, 2, half);
		LandRibbon sp1 = LandBuild::Spiral(L.towers[1], 1.5707963f, 1.5f, half);
		// 橋: らせんの坂の終わりから北の大きな塔へ (坂の最後の断面から続ける)。大きな塔から真ん中の塔へ、真ん中の塔から東の塔へ、西の塔から手前の丘の上へ
		const Vec east{1, 0, 0}, west{-1, 0, 0}, north{0, 0, 1}, south{0, 0, -1};
		LandRibbon b0 =
		    LandBuild::Curve(sp0.at.back(), sp0.Tangent(sp0.at.size() - 1), {-13, 20, 55}, east, 2, half, 0, 0, true);
		LandRibbon b1 =
		    LandBuild::Curve(sp1.at.back(), sp1.Tangent(sp1.at.size() - 1), {3, 20, 55}, west, 2, half, 0, 0, true);
		LandRibbon b2 = LandBuild::Curve({-5, 20, 47}, south, {35, 14, 22}, south, 2, half, 0, 0, true);
		LandRibbon b3 = LandBuild::Curve({42, 14, 15}, east, {75, 10, -14}, south, 1.5f, half, 0, 14, true);
		LandRibbon b4 = LandBuild::Curve({-80, 8, -24}, north, {-5, 12, -30}, east, 2, half, 0, 14, true);
		// 高架の道: 手前の広場から S 字に曲がって東の塔の上へ (柱で支える。手すりは無い)
		LandRibbon road = LandBuild::Curve({20, .15f, -96}, east, {69, 10, -20}, east, 0, 3, 2, 6, false);
		L.ribbons = {sp0, sp1, b0, b1, b2, b3, b4, road};
		return L;
	}();
	return land;
}

BlocksLandKind& CurrentBlocksLand() {
	static BlocksLandKind kind = BlocksLandKind::City;
	return kind;
}

const char* BlocksLandName(BlocksLandKind kind) {
	static constexpr const char* names[] = {"積み木の街", "お菓子の城", "スノードームの村"};
	return names[std::min(int(kind), BlocksLandKindCount - 1)];
}

const char* BlocksLandId(BlocksLandKind kind) {
	static constexpr const char* ids[] = {"city", "candy", "snow"};
	return ids[std::min(int(kind), BlocksLandKindCount - 1)];
}

const BlocksLand& SnowLand() {
	static const BlocksLand land = [] {
		BlocksLand L;
		constexpr float T = SnowTreeH, H = SnowHallH, D = SnowLodgeH, K = SnowClockH;
		L.boxes = {
		    {-40, 66, -20, 84, H, H, BlocksRise::Flat, 0},   // 村役場 (平らな屋上)
		    {-34, 52, -26, 66, 0, H, BlocksRise::PlusZ, 14}, // 村役場へ上る南の階段
		    {44, 62, 52, 70, K, K, BlocksRise::Flat, 0},     // 時計台 (ツリーから橋で渡る)
		    {56, -72, 84, -56, D, D, BlocksRise::Flat, 0},   // スキー小屋の台
		    {62, -84, 70, -72, 0, D, BlocksRise::PlusZ, 12}, // 台へ上る南の階段
		};
		// クリスマスツリー (3 段)・氷の塔・雪だるま (体と頭。上がれない飾り)
		L.towers = {{0, 40, 11, T},  {0, 40, 7, 17},  {0, 40, 3.5f, 23},
		            {90, 10, 6, 16}, {35, -40, 5, 6}, {35, -40, 3, 10}};
		// そり山・トンネルの通る雪の丘 (スタートから北へまっすぐ抜ける)・北東の小さな丘
		L.domes = {{-85, 50, 22, 10, 0, 0}, {0, -40, 16, 7, 3, 5}, {85, 85, 12, 5, 0, 0}};
		L.bowls = {{-55, -50, 18, 3}};
		for (const auto& b :
		     {std::array<float, 2>{-30, -10},
		      {-18, 2},
		      {30, 10},
		      {60, 30},
		      {-60, 10},
		      {-95, -20},
		      {20, -80},
		      {-20, -84},
		      {100, -40},
		      {40, 95},
		      {-20, 100},
		      {75, -10}})
			L.bumps.push_back({b[0], b[1], 4, 1.5f});
		const Vec north{0, 0, 1}, east{1, 0, 0};
		// ツリーの下の段のらせんの坂 (1 周半。頂上は東)・氷の塔のらせんの坂 (2 周。頂上は西)
		LandRibbon tree = LandBuild::Spiral(L.towers[0], 0, 1.5f, 2.6f);
		LandRibbon ice = LandBuild::Spiral(L.towers[3], 3.14159265f, 2, 2.4f);
		// ツリーの坂の終わりから時計台へ渡る橋
		LandRibbon bridge =
		    LandBuild::Curve(tree.at.back(), tree.Tangent(tree.at.size() - 1), {44, K, 66}, east, 2, 2.6f, 0, 14, true);
		// そりの滑り台: そり山のてっぺんから東へ、地面まで (手すり付き。柱で支える)
		LandRibbon sled = LandBuild::Curve({-85, 10, 50}, east, {-45, .15f, 15}, {.6f, 0, -.8f}, 0, 2.8f, 2, 6, true);
		// 高架のリフトの道: スタートの東から、スキー小屋の台の南の面へ (手すりは無い)
		LandRibbon lift = LandBuild::Curve({28, .15f, -100}, east, {80, D, -72}, north, 0, 3, 2, 6, false);
		L.ribbons = {tree, ice, bridge, sled, lift};
		return L;
	}();
	return land;
}

const BlocksLand& CandyLand() {
	static const BlocksLand land = [] {
		BlocksLand L;
		constexpr float H = CandyWallH, G = CandyGateH, C = CandyCornerH;
		L.boxes = {
		    {-40, -10, -6, -6, H, H, BlocksRise::Flat, 0},    // 南の城壁 (門の西)
		    {6, -10, 40, -6, H, H, BlocksRise::Flat, 0},      // 南の城壁 (門の東)
		    {-40, 66, 40, 70, H, H, BlocksRise::Flat, 0},     // 北の城壁
		    {-40, -6, -36, 66, H, H, BlocksRise::Flat, 0},    // 西の城壁
		    {36, -6, 40, 66, H, H, BlocksRise::Flat, 0},      // 東の城壁
		    {-13, -12, -6, -4, G, G, BlocksRise::Flat, 0},    // 門の塔 (西)
		    {6, -12, 13, -4, G, G, BlocksRise::Flat, 0},      // 門の塔 (東)
		    {-21, -10, -13, -6, H, G, BlocksRise::PlusX, 0},  // 城壁の上から西の門の塔へ上る坂
		    {13, -10, 21, -6, H, G, BlocksRise::MinusX, 0},   // 城壁の上から東の門の塔へ上る坂
		    {-40, 50, -36, 61, H, C, BlocksRise::PlusZ, 11},  // 西の城壁の上から北西の塔へ
		    {36, 50, 40, 61, H, C, BlocksRise::PlusZ, 11},    // 東の城壁の上から北東の塔へ
		    {-40, -1, -36, 10, H, C, BlocksRise::MinusZ, 11}, // 西の城壁の上から南西の塔へ
		    {36, -1, 40, 10, H, C, BlocksRise::MinusZ, 11},
		    {-31, 66, -20, 70, H, C, BlocksRise::MinusX, 11}, // 北の城壁の上から北西の塔へ
		    {20, 66, 31, 70, H, C, BlocksRise::PlusX,
		     11}, // 北の城壁の上から北東の塔へ     // 東の城壁の上から南東の塔へ
		    {-36, 10, -31, 32, 0, H, BlocksRise::PlusZ, 0}, // 中庭の西の坂
		    {-36, 32, -31, 40, H, H, BlocksRise::Flat, 0},  // その上の踊り場 (城壁とつながる)
		    {31, 10, 36, 32, 0, H, BlocksRise::PlusZ, 20},  // 中庭の東の階段
		    {31, 32, 36, 40, H, H, BlocksRise::Flat, 0},    // その上の踊り場
		    {52, 58, 78, 78, 6, 6, BlocksRise::Flat, 0},    // ビスケットの台地 (北東)
		    {60, 46, 68, 58, 0, 6, BlocksRise::PlusZ, 12},  // 台地へ上る階段
		};
		L.towers = {{-38, -8, 7, C}, {38, -8, 7, C},   {-38, 68, 7, C},    {38, 68, 7, C},    {0, 36, 10, 14},
		            {0, 36, 6, 21},  {95, -12, 6, 18}, {-62, 10, 2.5f, 9}, {-62, 52, 2.5f, 9}};
		L.domes = {{-84, 30, 20, 9, 0, 0}, {84, 30, 18, 8, 3, 5}};
		L.bowls = {{70, -78, 16, 5}};
		for (const auto& b :
		     {std::array<float, 2>{-8, -62},
		      {4, -68},
		      {14, -58},
		      {26, -66},
		      {-48, -40},
		      {-58, -30},
		      {52, -34},
		      {96, -104},
		      {-96, -104},
		      {-100, 72},
		      {100, 96}})
			L.bumps.push_back({b[0], b[1], 4, 1.5f});
		const Vec north{0, 0, 1}, east{1, 0, 0};
		// ケーキの塔の下の段のらせんの坂 (2 周。頂上は南)・キャンディケーンの塔のらせんの坂 (2 周半)
		LandRibbon cake = LandBuild::Spiral(L.towers[4], -1.5707963f, 2, 2.6f);
		LandRibbon cane = LandBuild::Spiral(L.towers[6], 3.14159265f, 2.5f, 2.4f);
		// 門の上の橋 (門の塔どうしをつなぐ。少し持ち上げる)
		LandRibbon gate = LandBuild::Curve({-6, G, -8}, east, {6, G, -8}, east, 1, 2.2f, 0, 0, true);
		// 高架のキャンディの道: 南の広場から北へ、南の城壁の上 (門の西) に着く (柱で支える。手すりは無い)
		LandRibbon road = LandBuild::Curve({-28, .15f, -92}, north, {-26, H, -10}, north, 0, 3, 2, 6, false);
		L.ribbons = {cake, cane, gate, road};
		return L;
	}();
	return land;
}

BlocksPlacer::BlocksPlacer(std::vector<BlockSpot>& o, const BlocksLand& l, uint32_t s)
    : out(o), land(l), taken(size_t(G) * G, 0), seed(s) {
	for (const auto& sp : out)
		Mark(sp.x, sp.z);
}

bool BlocksPlacer::Flat(float x, float z) const {
	if (std::abs(x) > ChallengeBlocksHalf - 2 || std::abs(z) > ChallengeBlocksHalf - 2 ||
	    std::hypot(x, z - ChallengeBlocksStartZ) < BlocksStartClear)
		return false;
	for (float dx : {-.5f, .5f})
		for (float dz : {-.5f, .5f}) {
			LandSolids q;
			land.Solids(x + dx, z + dz, q);
			if (q.n != 1 || std::abs(q.s[0].top) > .05f)
				return false;
		}
	return true;
}

float BlocksPlacer::Rnd() {
	seed = seed * 1664525u + 1013904223u;
	return float(seed >> 8) / float(1u << 24);
}

void BlocksLandPlayground(std::vector<BlockSpot>& out) {
	BlocksPlacer placer(out, Land(), 20261129);
	auto column = [&](float x, float z, int levels, auto&& type, auto&& color) {
		return placer.Column(x, z, levels, type, color);
	};
	auto plain = [](BlockType t) { return [t](int) { return t; }; };
	auto paint = [](int c) { return [c](int) { return c; }; };
	auto rnd = [&] { return placer.Rnd(); };

	// 1. 生け垣の迷路 (南東): 9 x 9 の部屋 (1 部屋 4 unit。通り道は 3 unit) を、決まった乱数で掘った迷路。壁は緑の 2 段。
	//    南と北に入口、真ん中の部屋に金の 3 x 3
	{
		constexpr int C = 9, P = 4;
		const float x0 = 56, z0 = -84;
		// 部屋ごとに東・北の壁があるか (外の壁は別)
		std::array<std::array<bool, C>, C> east{}, north{}, seen{};
		for (auto& r : east)
			r.fill(true);
		for (auto& r : north)
			r.fill(true);
		std::vector<std::array<int, 2>> stack{{0, 0}};
		seen[0][0] = true;
		while (!stack.empty()) {
			const auto [cx, cz] = stack.back();
			std::array<std::array<int, 2>, 4> next{};
			int n = 0;
			for (const auto& d : {std::array<int, 2>{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
				const int nx = cx + d[0], nz = cz + d[1];
				if (nx >= 0 && nz >= 0 && nx < C && nz < C && !seen[size_t(nx)][size_t(nz)])
					next[size_t(n++)] = {nx, nz};
			}
			if (n == 0) {
				stack.pop_back();
				continue;
			}
			const auto [nx, nz] = next[size_t(std::min(n - 1, int(rnd() * float(n))))];
			if (nx != cx)
				east[size_t(std::min(cx, nx))][size_t(cz)] = false;
			else
				north[size_t(cx)][size_t(std::min(cz, nz))] = false;
			seen[size_t(nx)][size_t(nz)] = true;
			stack.push_back({nx, nz});
		}
		// 壁の点 (i, j は 1 unit ごと。0 と C*P が外の壁)
		auto wallAt = [&](int i, int j) {
			const bool vx = i % P == 0, vz = j % P == 0;
			if (vx && vz)
				return true;
			if (vz) {
				const int row = j / P, room = i / P;
				if (row == 0)
					return !(room == C / 2); // 南の入口
				if (row == C)
					return !(room == C / 2); // 北の入口
				return north[size_t(room)][size_t(row - 1)];
			}
			if (vx) {
				const int col = i / P, room = j / P;
				if (col == 0 || col == C)
					return true;
				return east[size_t(col - 1)][size_t(room)];
			}
			return false;
		};
		for (int i = 0; i <= C * P; ++i)
			for (int j = 0; j <= C * P; ++j)
				if (wallAt(i, j))
					column(x0 + float(i), z0 + float(j), 2, plain(BlockType::Normal), [&](int l) {
						return l == 1 && (i + j) % 7 == 0 ? 4 : 3;
					});
		const float mx = x0 + float(C / 2 * P) + 1, mz = z0 + float(C / 2 * P) + 1;
		for (int i = 0; i < 3; ++i)
			for (int j = 0; j < 3; ++j)
				column(mx + float(i), mz + float(j), 1, plain(BlockType::Gold), paint(-1));
	}
	// 2. 虹のジッグラト (南西): 一辺 15 の段々の山。段ごとに色が変わり、てっぺんは金
	{
		const float cx = -45, cz = -47;
		for (int i = -7; i <= 7; ++i)
			for (int j = -7; j <= 7; ++j) {
				const int levels = 8 - std::max(std::abs(i), std::abs(j));
				column(
				    cx + float(i), cz + float(j), levels,
				    [&](int l) { return l == 7 ? BlockType::Gold : BlockType::Normal; },
				    [](int l) { return std::array<int, 7>{0, 4, 1, 3, 2, 5, 0}[size_t(std::min(l, 6))]; });
			}
	}
	// 3. 積み木の林 (南西の奥): 3 unit おきに、高さ 1〜6 のばらばらの柱 (下を壊すと上が落ちる)。ときどき金のてっぺん
	for (float x = -110; x <= -66; x += 3)
		for (float z = -98; z <= -62; z += 3) {
			const int h = 1 + int(rnd() * 6), c = int(rnd() * 6);
			const bool gold = rnd() < .08f;
			column(
			    x + (rnd() < .5f ? 0.f : 1.f), z, h,
			    [&](int l) { return gold && l == h - 1 ? BlockType::Gold : BlockType::Normal; }, paint(c));
		}
	// 4. にこにこ顔 (北): 半径 9 の黄色の顔 (1 段)。目は青の 3 段、口は赤の 2 段
	{
		const float cx = 25, cz = 83;
		for (int i = -9; i <= 9; ++i)
			for (int j = -9; j <= 9; ++j) {
				if (i * i + j * j > 85)
					continue;
				const bool eye = (std::abs(i + 3) <= 1 || std::abs(i - 3) <= 1) && j >= 2 && j <= 4;
				const float r = std::hypot(float(i), float(j) + 1);
				const bool mouth = j <= -1 && r >= 4.5f && r <= 6.f && std::abs(i) <= 5;
				column(
				    cx + float(i), cz + float(j),
				    eye     ? 3
				    : mouth ? 2
				            : 1,
				    plain(BlockType::Normal),
				    paint(
				        eye     ? 2
				        : mouth ? 0
				                : 1));
			}
	}
	// 5. 「SLIME」の文字の壁 (北西): 5 x 7 の文字を立てて並べる (2 枚の厚み)。文字ごとに色を変える
	{
		static constexpr const char* glyphs[5][7] = {
		    {".####", "#....", "#....", ".###.", "....#", "....#", "####."},
		    {"#....", "#....", "#....", "#....", "#....", "#....", "#####"},
		    {"#####", "..#..", "..#..", "..#..", "..#..", "..#..", "#####"},
		    {"#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#"},
		    {"#####", "#....", "#....", "####.", "#....", "#....", "#####"}};
		const float x0 = -53, z0 = 80;
		for (int g = 0; g < 5; ++g)
			for (int col = 0; col < 5; ++col) {
				// 列の中の塗る段 (上が 0 行)。積み木は下から積むので、塗らない段は空けられない: 一番上の塗る段まで積み、塗らない段は白にする
				int top = -1;
				for (int row = 0; row < 7; ++row)
					if (glyphs[g][row][col] == '#')
						top = std::max(top, 6 - row);
				if (top < 0)
					continue;
				for (float dz : {0.f, 1.f})
					column(x0 + float(g * 6 + col), z0 + dz, top + 1, plain(BlockType::Normal), [&](int l) {
						return glyphs[g][6 - l][col] == '#' ? std::array<int, 5>{0, 1, 2, 3, 4}[size_t(g)] : 5;
					});
			}
	}
	// 6. 宝の倉庫 (北西の角): 硬い壁 3 段 (南に普通の積み木の扉) で囲み、中は 2 段の積み木と金の真ん中
	{
		const float cx = -104, cz = 103;
		for (int i = -5; i <= 5; ++i)
			for (int j = -5; j <= 5; ++j) {
				const bool rim = std::abs(i) == 5 || std::abs(j) == 5;
				const bool door = j == -5 && std::abs(i) <= 1;
				if (rim)
					column(
					    cx + float(i), cz + float(j), 3, plain(door ? BlockType::Normal : BlockType::Hard), paint(0));
				else
					column(
					    cx + float(i), cz + float(j), 2,
					    [&](int l) {
						    return l == 1 && std::abs(i) <= 1 && std::abs(j) <= 1 ? BlockType::Gold : BlockType::Normal;
					    },
					    paint(-1));
			}
	}
	// 7. うずまき (東): 2 周半のうずまきに 2 段の積み木 (外へ行くほど色が変わる)。真ん中に金
	{
		const float cx = 84, cz = 8;
		column(cx, cz, 2, [](int l) { return l == 1 ? BlockType::Gold : BlockType::Normal; }, paint(1));
		for (float a = .6f; a < 6.2831853f * 2.5f; a += .05f) {
			const float r = 1.5f + 10.5f * a / (6.2831853f * 2.5f);
			column(
			    std::round(cx + std::cos(a) * r), std::round(cz + std::sin(a) * r), 2, plain(BlockType::Normal),
			    paint(int(a / 2.2f) % 6));
		}
	}
	// 8. 虹の道 (北の奥): 横に長い 1 段のじゅうたんを、虹の 6 色の帯にする
	for (int i = 0; i < 52; ++i)
		for (int j = 0; j < 13; ++j)
			column(
			    44 + float(i), 100 + float(j), 1, plain(BlockType::Normal),
			    paint(std::array<int, 6>{0, 1, 3, 2, 4, 5}[size_t(j / 2 % 6)]));
	// 9. 市松もようのじゅうたん: 1 段と 2 段がかわりばんこ。ときどき金
	auto checker = [&](float x0, float z0, int nx, int nz, int c0, int c1) {
		for (int i = 0; i < nx; ++i)
			for (int j = 0; j < nz; ++j) {
				const bool odd = (i + j) % 2 == 1;
				const bool gold = (i * 7 + j * 13) % 47 == 0;
				column(
				    x0 + float(i), z0 + float(j), odd ? 2 : 1,
				    [&](int l) { return gold && l == (odd ? 1 : 0) ? BlockType::Gold : BlockType::Normal; },
				    paint(odd ? c1 : c0));
			}
	};
	checker(97, 76, 16, 37, 2, 5);    // 北東
	checker(-112, 46, 16, 43, 4, 5);  // 北西
	checker(-48, -14, 25, 13, 3, 1);  // 西
	checker(-31, -112, 17, 13, 0, 5); // スタートの左
	checker(14, -112, 17, 13, 2, 1);  // スタートの右

	// ---- 10〜14: 空いていた所を埋める (周りを壊し終わってから次の積み木まで歩くだけの時間を減らす) ----
	// 置く物の四角 (x0,z0 から w x d) が全部平らな床で空いているか (欠けた形を置かないように、全部置けるときだけ置く)
	auto fits = [&](float x0, float z0, int w, int d) {
		for (int i = 0; i < w; ++i)
			for (int j = 0; j < d; ++j)
				if (!placer.Flat(x0 + float(i), z0 + float(j)) || !placer.Free(x0 + float(i), z0 + float(j)))
					return false;
		return true;
	};
	// 10. 積み木の住宅街 (真ん中の帯): 4 x 4 の家 (壁 2 段・屋根は外 3 段で真ん中 4 段)。家ごとに壁と屋根の色を変え、ときどき金の煙突
	for (float z = -8; z <= 46; z += 7)
		for (float x = -60; x <= 58; x += 7) {
			const float hx = x + (int(z) / 7 % 2 ? 3.f : 0.f);
			if (!fits(hx, z, 4, 4))
				continue;
			const int wallC = int(rnd() * 6), roofC = std::array<int, 3>{0, 2, 3}[size_t(rnd() * 2.99f)];
			const bool chimney = rnd() < .2f;
			for (int i = 0; i < 4; ++i)
				for (int j = 0; j < 4; ++j) {
					const bool inner = i >= 1 && i <= 2 && j >= 1 && j <= 2;
					const bool gold = chimney && i == 1 && j == 1;
					column(
					    hx + float(i), z + float(j), inner ? 4 : 3,
					    [&](int l) { return gold && l == 3 ? BlockType::Gold : BlockType::Normal; },
					    [&](int l) { return l < 2 ? wallC : roofC; });
				}
		}
	// 11. 積み木の森 (北の真ん中・西の丘のまわり): 3 x 3 の三角の木 (すみ 1 段・辺 2 段・真ん中 4 段の緑。てっぺんはときどき金)
	for (float z = 36; z <= 94; z += 5)
		for (float x = -98; x <= 20; x += 5) {
			const float tx = x + (int(z) / 5 % 2 ? 2.f : 0.f);
			if (!fits(tx, z, 3, 3))
				continue;
			const bool gold = rnd() < .06f;
			for (int i = 0; i < 3; ++i)
				for (int j = 0; j < 3; ++j) {
					const int edge = (i == 1) + (j == 1);
					const int h = edge == 2 ? 4 : edge == 1 ? 2 : 1;
					column(
					    tx + float(i), z + float(j), h,
					    [&](int l) { return gold && edge == 2 && l == 3 ? BlockType::Gold : BlockType::Normal; },
					    [&](int l) { return edge == 2 && l == 0 ? 4 : 3; });
				}
		}
	// 12. おもちゃの駐車場 (東): 3 x 5 の車 (前後のバンパー 2 段・まん中は白い窓の 3 段) を列に並べる
	for (float z = 12; z <= 96; z += 7)
		for (float x = 44; x <= 98; x += 4) {
			if (!fits(x, z, 3, 5))
				continue;
			const int body = std::array<int, 4>{0, 1, 2, 4}[size_t(rnd() * 3.99f)];
			for (int i = 0; i < 3; ++i)
				for (int j = 0; j < 5; ++j) {
					const bool cabin = j >= 1 && j <= 3;
					column(x + float(i), z + float(j), cabin ? 3 : 2, plain(BlockType::Normal), [&](int l) {
						return l == 2 ? 5 : body;
					});
				}
		}
	// 13. お花畑 (南の真ん中・手前の丘のまわり): 十字の花 (花びら 1 段・真ん中 2 段の黄色)。4 unit おきに互い違い
	for (float z = -84; z <= -8; z += 4)
		for (float x = -62; x <= 66; x += 4) {
			const float fx = x + (int(z) / 4 % 2 ? 2.f : 0.f);
			if (!fits(fx - 1, z - 1, 3, 3))
				continue;
			const int petal = std::array<int, 3>{0, 4, 2}[size_t(rnd() * 2.99f)];
			const bool gold = rnd() < .04f;
			column(
			    fx, z, 2, [&](int l) { return gold && l == 1 ? BlockType::Gold : BlockType::Normal; },
			    [&](int l) { return l == 0 ? 3 : 1; });
			for (const auto& d : {std::array<float, 2>{1, 0}, {-1, 0}, {0, 1}, {0, -1}})
				column(fx + d[0], z + d[1], 1, plain(BlockType::Normal), paint(petal));
		}
	// 14. 積み木の汽車 (西): 機関車 (3 x 5。前は 2 段・運転席は 4 段) と、3 x 4 の貨車 (2〜3 段) を 1 つ空けてつなぐ
	for (const float z0 : {-56.f, -14.f, 40.f}) {
		float x = -110;
		int car = 0;
		while (x < -60) {
			const int len = car == 0 ? 5 : 4;
			if (fits(x, z0, len, 3)) {
				const int c = car == 0 ? 0 : std::array<int, 4>{1, 2, 3, 4}[size_t(car % 4)];
				for (int i = 0; i < len; ++i)
					for (int j = 0; j < 3; ++j) {
						const int h = car == 0 ? (i == 0 ? 4 : i >= 3 ? 2 : 3) : (j == 1 ? 3 : 2);
						column(
						    x + float(i), z0 + float(j), h,
						    [&](int l) {
							    return car == 0 && i == 0 && j == 1 && l == 3 ? BlockType::Gold : BlockType::Normal;
						    },
						    [&](int l) { return car == 0 && l == h - 1 ? 5 : c; });
					}
				++car;
			}
			x += float(len) + 1;
		}
	}
}

void BlocksCandyLayout(std::vector<BlockSpot>& out) {
	BlocksPlacer P(out, Land(), 20261205);
	auto plain = [](BlockType t) { return [t](int) { return t; }; };
	auto paint = [](int c) { return [c](int) { return c; }; };
	constexpr int Berry = 0, Lemon = 1, Soda = 2, Mint = 3, Choco = 4, Cream = 5;
	// 1. 門
	for (float x = -5; x <= 5; x += 1)
		for (float z = -9; z <= -7; z += 1)
			P.Column(x, z, 5, plain(BlockType::Normal), [](int l) { return l % 2 ? Cream : Choco; });
	// 2. 中庭の板チョコ (中の道: x が -3〜3・z が 25〜29 は空ける)
	for (float x = -34; x <= 34; x += 1)
		for (float z = -4; z <= 64; z += 1) {
			if (std::abs(x) <= 3 || (z >= 25 && z <= 29))
				continue;
			const int ix = int(x + 100), iz = int(z + 100);
			if (ix % 5 == 4 || iz % 3 == 2)
				continue;
			const int bar = (ix / 5 + iz / 3) % 4;
			const bool gold = (ix / 5 * 7 + iz / 3 * 13) % 37 == 0 && ix % 5 == 1 && iz % 3 == 0;
			P.Column(
			    x, z, bar == 0 ? 2 : 1,
			    [&](int l) { return gold && l == (bar == 0 ? 1 : 0) ? BlockType::Gold : BlockType::Normal; },
			    paint(
			        bar == 3   ? Cream
			        : bar == 2 ? Berry
			                   : Choco));
		}
	// 3. 城壁の上の凸凹 (四すみの塔の近く・門の塔へ上る階段・四すみの塔へ上る階段の上は、通れるように除く)
	auto merlon = [&](float x, float z, int k) {
		if (std::hypot(std::abs(x) - 38, z - (z < 30 ? -8.f : 68.f)) < 8.5f)
			return;
		if (z < -5 && std::abs(x) < 22)
			return;
		if (std::abs(x) > 35 && ((z >= -2 && z <= 11) || (z >= 49 && z <= 62)))
			return;
		if (z > 60 && std::abs(x) > 19 && std::abs(x) < 32)
			return;
		if (k % 2 == 0)
			P.Column(x, z, 2, plain(BlockType::Normal), paint(k % 4 == 0 ? Berry : Cream), true);
		else
			P.Column(x, z, 1, plain(BlockType::Normal), paint(Cream), true);
	};
	for (int k = 0; k <= 80; ++k) {
		const float t = -40.5f + float(k) + 1;
		if (std::abs(t) > 6.5f)
			merlon(t, -8, k);
		merlon(t, 68, k);
	}
	for (int k = 0; k <= 72; ++k) {
		const float z = -6 + float(k);
		merlon(-38, z, k);
		merlon(38, z, k);
	}
	// 4. 四すみの塔の上: 輪 (2 段) と金のてっぺん
	for (const auto& t : {std::array<float, 2>{-38, -8}, {38, -8}, {-38, 68}, {38, 68}}) {
		for (int i = 0; i < 18; ++i) {
			const float a = 6.2831853f * float(i) / 18;
			P.Column(
			    std::round(t[0] + std::cos(a) * 5), std::round(t[1] + std::sin(a) * 5), 2, plain(BlockType::Normal),
			    paint(i % 2 ? Soda : Mint), true);
		}
		P.Column(t[0], t[1], 3, [](int l) { return l == 2 ? BlockType::Gold : BlockType::Hard; }, paint(-1), true);
	}
	// 5. ケーキの塔: 下の段の上 (半径 6.5〜8.4 の輪) にクリームといちごの 2 段と金のいちご。上の段の上に小さなケーキとろうそく
	{
		const float cx = 0, cz = 36;
		for (float x = -8; x <= 8; x += 1)
			for (float z = -8; z <= 8; z += 1) {
				const float r = std::hypot(x, z);
				if (r > 8.4f)
					continue;
				if (r > 6.5f) {
					const bool berry = int(std::atan2(z, x) * 4 + 16) % 3 == 0;
					P.Column(
					    cx + x, cz + z, berry ? 3 : 2,
					    [&](int l) { return berry && l == 2 ? BlockType::Gold : BlockType::Normal; },
					    [&](int l) { return l == 0 ? Cream : Berry; }, true);
				} else if (r < 5.5f) {
					const bool candle = r < 1.f;
					P.Column(
					    cx + x, cz + z,
					    candle  ? 5
					    : r < 3 ? 3
					            : 2,
					    [&](int l) { return candle && l == 4 ? BlockType::Gold : BlockType::Normal; },
					    [&](int l) { return candle && l >= 2 ? Lemon
						                    : l == 0         ? Cream
						                    : l == 1         ? Mint
						                                     : Berry; }, true);
				}
			}
	}
	// 5b. 門の塔の上: 3 段のしましまのケーキ。ビスケットの台地の上: マカロンの市松もよう (2 段)。
	//     キャンディケーンの塔とペロペロキャンディの塔の上: 輪と金のてっぺん
	for (const float x0 : {-12.f, 7.f})
		for (int i = 0; i < 5; ++i)
			for (int j = 0; j < 6; ++j)
				P.Column(
				    x0 + float(i), -11 + float(j), 3, plain(BlockType::Normal),
				    [&](int l) { return l == 1        ? Choco
					                    : (i + j) % 2 ? Berry
					                                  : Cream; }, true);
	for (float x = 54; x <= 76; x += 1)
		for (float z = 60; z <= 76; z += 1)
			P.Column(
			    x, z, (int(x) + int(z)) % 2 ? 2 : 1, plain(BlockType::Normal),
			    paint(std::array<int, 4>{Berry, Mint, Lemon, Soda}[size_t((int(x) / 3 + int(z) / 3) % 4)]), true);
	for (const auto& t : {std::array<float, 3>{95, -12, 4.5f}, {-62, 10, 1.5f}, {-62, 52, 1.5f}}) {
		const int n = t[2] > 3 ? 14 : 6;
		for (int i = 0; i < n; ++i) {
			const float a = 6.2831853f * float(i) / float(n);
			P.Column(
			    std::round(t[0] + std::cos(a) * t[2]), std::round(t[1] + std::sin(a) * t[2]), 2,
			    plain(BlockType::Normal), paint(i % 2 ? Berry : Cream), true);
		}
		P.Column(t[0], t[1], 3, [](int l) { return l == 2 ? BlockType::Gold : BlockType::Normal; }, paint(Lemon), true);
	}
	// 6. 南の広場: ドーナツ・カップケーキ・キャンディケーンの柵
	auto donut = [&](float cx, float cz, int c) {
		for (int i = 0; i < 20; ++i) {
			const float a = 6.2831853f * float(i) / 20;
			P.Column(
			    std::round(cx + std::cos(a) * 3.5f), std::round(cz + std::sin(a) * 3.5f), 2, plain(BlockType::Normal),
			    [&](int l) { return l == 1 ? c : Lemon; });
		}
	};
	auto cupcake = [&](float cx, float cz) {
		for (int i = -2; i <= 2; ++i)
			for (int j = -2; j <= 2; ++j) {
				const int m = std::max(std::abs(i), std::abs(j));
				P.Column(
				    cx + float(i), cz + float(j),
				    m == 2   ? 2
				    : m == 1 ? 3
				             : 5,
				    [&](int l) { return m == 0 && l == 4 ? BlockType::Gold : BlockType::Normal; },
				    [&](int l) { return l < 2 ? Lemon : Berry; });
			}
	};
	for (const auto& d :
	     {std::array<float, 3>{-50, -90, Berry},
	      {-20, -40, Choco},
	      {20, -38, Mint},
	      {50, -50, Soda},
	      {-70, -20, Berry},
	      {45, -20, Choco}})
		donut(d[0], d[1], int(d[2]));
	for (const auto& c : {std::array<float, 2>{-40, -70}, {-12, -84}, {16, -84}, {36, -74}, {-30, -48}, {30, -46}})
		cupcake(c[0], c[1]);
	for (float x = -60; x <= 60; x += 1) {
		if (std::abs(x) < 8)
			continue;
		P.Column(x, -24, 3, plain(BlockType::Normal), [&](int l) { return (int(x) + l + 200) % 2 ? Berry : Cream; });
	}
	// 7. 南西: 板チョコの畑 (4 x 6 の板を 1 つずつ空けて並べる。2 段)
	for (float x = -110; x <= -56; x += 1)
		for (float z = -110; z <= -46; z += 1) {
			const int ix = int(x + 200), iz = int(z + 200);
			if (ix % 5 == 4 || iz % 7 == 6)
				continue;
			const bool gold = ix % 5 == 1 && iz % 7 == 2 && (ix / 5 + iz / 7) % 6 == 0;
			P.Column(
			    x, z, 2, [&](int l) { return gold && l == 1 ? BlockType::Gold : BlockType::Normal; },
			    [&](int l) { return l == 1 && (ix / 5 + iz / 7) % 3 == 0 ? Cream : Choco; });
		}
	// 8. 東: カラースプレーの原っぱ (高さ 1〜3 のばらばらの柱。半分くらいの升に)
	for (float x = 46; x <= 110; x += 1)
		for (float z = -54; z <= 4; z += 1) {
			if (P.Rnd() > .5f)
				continue;
			const int h = 1 + int(P.Rnd() * 3), c = int(P.Rnd() * 6);
			const bool gold = P.Rnd() < .02f;
			P.Column(
			    x, z, h, [&](int l) { return gold && l == h - 1 ? BlockType::Gold : BlockType::Normal; }, paint(c));
		}
	// 9. 北の外: 虹のグミの道 (1 段。2 列ずつ色を変えたしましま)
	for (float x = -60; x <= 60; x += 1)
		for (float z = 76; z <= 100; z += 1)
			P.Column(
			    x, z, 1, plain(BlockType::Normal),
			    paint(std::array<int, 6>{Berry, Lemon, Mint, Soda, Cream, Choco}[size_t(int(z - 76) / 2 % 6)]));
	// 10. 西の外: 城壁の外側に沿ったチョコチップクッキーの列 (2 x 2 の 2 段)
	for (float z = -4; z <= 64; z += 6)
		for (float x = -54; x <= -46; x += 4)
			for (int i = 0; i < 2; ++i)
				for (int j = 0; j < 2; ++j)
					P.Column(x + float(i), z + float(j), 2, plain(BlockType::Normal), [&](int l) {
						return l == 1 && (i + j) % 2 ? Choco : Lemon;
					});
	// 12. スタートの両わき: ジェリービーンズの市松もよう (1 段と 2 段がかわりばんこ)
	for (const float x0 : {-42.f, 14.f})
		for (int i = 0; i < 29; ++i)
			for (int j = 0; j < 15; ++j) {
				const bool odd = (i + j) % 2 == 1;
				P.Column(
				    x0 + float(i), -112 + float(j), odd ? 2 : 1, plain(BlockType::Normal),
				    paint(std::array<int, 4>{Berry, Lemon, Mint, Soda}[size_t((i / 2 + j / 2) % 4)]));
			}
	// 13. 南の広場のまん中: グミの林 (2 unit おきに、高さ 1〜4 のばらばらの柱。ドーナツとカップケーキのすき間)
	for (float x = -22; x <= 46; x += 2)
		for (float z = -66; z <= -28; z += 2) {
			const int h = 1 + int(P.Rnd() * 4), c = int(P.Rnd() * 4);
			const bool gold = P.Rnd() < .04f;
			P.Column(
			    x + (P.Rnd() < .5f ? 0.f : 1.f), z, h,
			    [&](int l) { return gold && l == h - 1 ? BlockType::Gold : BlockType::Normal; },
			    paint(std::array<int, 4>{Berry, Lemon, Mint, Soda}[size_t(c)]));
		}
	// 11. 丘の上: クリームのピラミッド
	for (const auto& h : {std::array<float, 2>{-82, 30}, {82, 30}})
		for (int l = 0; l < 4; ++l) {
			const int m = 7 - 2 * l;
			for (int i = 0; i < m; ++i)
				for (int j = 0; j < m; ++j) {
					BlockSpot sp{
					    h[0] + float(i) - float(m - 1) * .5f, h[1] + float(j) - float(m - 1) * .5f, l,
					    m == 1 ? BlockType::Gold : BlockType::Normal};
					sp.y = 100;
					sp.color = l % 2 ? Berry : Cream;
					out.push_back(sp);
				}
		}
}

void BlocksSnowLayout(std::vector<BlockSpot>& out) {
	BlocksPlacer P(out, Land(), 20261207);
	auto plain = [](BlockType t) { return [t](int) { return t; }; };
	auto paint = [](int c) { return [c](int) { return c; }; };
	auto rnd = [&] { return P.Rnd(); };
	constexpr int Red = 0, Gold = 1, Ice = 2, Pine = 3, Wood = 4, Snow = 5;
	constexpr float Pi2 = 6.2831853f;
	// 四角 (x0,z0 から w x d) が全部平らな床で空いているか (欠けた形を置かないように)
	auto fits = [&](float x0, float z0, int w, int d) {
		for (int i = 0; i < w; ++i)
			for (int j = 0; j < d; ++j)
				if (!P.Flat(x0 + float(i), z0 + float(j)) || !P.Free(x0 + float(i), z0 + float(j)))
					return false;
		return true;
	};
	// 塔や屋上の上に置く (床かは調べない)
	auto onTop = [&](float x, float z, int levels, auto&& type, auto&& color) {
		return P.Column(std::round(x), std::round(z), levels, type, color, true);
	};

	// ---- 形の部品 ----
	// プレゼント (n x n。リボンは真ん中の列と行。ときどきてっぺんの真ん中が金)
	auto present = [&](float x0, float z0, int n, int h, bool top) {
		const int body = std::array<int, 4>{Red, Ice, Pine, Gold}[size_t(rnd() * 3.99f)];
		const int ribbon = body == Gold ? Red : rnd() < .5f ? Snow : Gold;
		const bool gold = rnd() < .25f;
		for (int i = 0; i < n; ++i)
			for (int j = 0; j < n; ++j) {
				const bool band = i == n / 2 || j == n / 2, mid = i == n / 2 && j == n / 2;
				auto type = [&](int l) { return gold && mid && l == h - 1 ? BlockType::Gold : BlockType::Normal; };
				auto color = [&](int) { return band ? ribbon : body; };
				if (top)
					onTop(x0 + float(i), z0 + float(j), h, type, color);
				else
					P.Column(x0 + float(i), z0 + float(j), h, type, color);
			}
	};
	// 雪だるま (5 x 5。すみは無し・外は 3 段・中は 5 段・真ん中は 7 段で、上 2 段は茶の帽子)
	auto snowman = [&](float x0, float z0) {
		if (!fits(x0, z0, 5, 5))
			return;
		for (int i = 0; i < 5; ++i)
			for (int j = 0; j < 5; ++j) {
				const int m = std::max(std::abs(i - 2), std::abs(j - 2));
				if (std::abs(i - 2) == 2 && std::abs(j - 2) == 2)
					continue;
				const int h = m == 2 ? 3 : m == 1 ? 5 : 7;
				P.Column(x0 + float(i), z0 + float(j), h, plain(BlockType::Normal), [&](int l) {
					return m == 0 && l >= 5 ? Wood : m == 1 && l == 3 && i == 2 && j == 1 ? Red : Snow;
				});
			}
	};
	// もみの木 (3 x 3。すみ 2 段・辺 4 段・真ん中 6 段。一番上の段は雪。ときどき金のてっぺん)
	auto pine = [&](float x0, float z0) {
		if (!fits(x0, z0, 3, 3))
			return;
		const bool gold = rnd() < .06f;
		for (int i = 0; i < 3; ++i)
			for (int j = 0; j < 3; ++j) {
				const int edge = (i == 1) + (j == 1), h = edge == 2 ? 6 : edge == 1 ? 4 : 2;
				P.Column(
				    x0 + float(i), z0 + float(j), h,
				    [&](int l) { return gold && edge == 2 && l == h - 1 ? BlockType::Gold : BlockType::Normal; },
				    [&](int l) { return l == h - 1            ? Snow
					                    : edge == 2 && l == 0 ? Wood
					                                          : Pine; });
			}
	};
	// かまくら (7 x 7 の丸い壁 3 段。南に入口。中に金の積み木 1 つと、白い雪の台)
	auto kamakura = [&](float x0, float z0) {
		if (!fits(x0, z0, 7, 7))
			return;
		for (int i = 0; i < 7; ++i)
			for (int j = 0; j < 7; ++j) {
				const float r = std::hypot(float(i - 3), float(j - 3));
				if (r > 3.4f)
					continue;
				if (r > 2.3f) {
					if (j == 0 && std::abs(i - 3) <= 0)
						continue; // 入口
					P.Column(x0 + float(i), z0 + float(j), r > 2.9f ? 3 : 4, plain(BlockType::Normal), paint(Snow));
				} else if (i == 3 && j == 3)
					P.Column(
					    x0 + 3, z0 + 3, 2, [](int l) { return l == 1 ? BlockType::Gold : BlockType::Normal; },
					    paint(Snow));
			}
	};
	// 雪の積もった家 (5 x 4。茶の壁 3 段・白い屋根。屋根の真ん中の列は 5 段、まわりは 4 段)。煙突はときどき金
	auto house = [&](float x0, float z0) {
		if (!fits(x0, z0, 5, 4))
			return;
		const int wall = rnd() < .7f ? Wood : Red;
		const bool chimney = rnd() < .3f;
		for (int i = 0; i < 5; ++i)
			for (int j = 0; j < 4; ++j) {
				const bool ridge = j == 1 || j == 2;
				const int h = ridge ? (chimney && i == 3 ? 6 : 5) : 4;
				P.Column(
				    x0 + float(i), z0 + float(j), h,
				    [&](int l) { return chimney && i == 3 && ridge && l == 5 ? BlockType::Gold : BlockType::Normal; },
				    [&](int l) { return l < 3 ? (i == 2 && j == 0 && l == 0 ? Gold : wall) : Snow; });
			}
	};

	// 1. クリスマスツリー: 下の段の上 (半径 8〜10) にオーナメントとプレゼント (坂の終わり・橋の口は空ける)。中の段の上に赤と黄の輪。てっぺんに金の星
	for (int k = 0; k < 28; ++k) {
		const float a = Pi2 * float(k) / 28;
		if (std::abs(std::remainder(a, Pi2)) < .45f)
			continue;
		const bool ball = k % 2 == 0;
		onTop(
		    std::cos(a) * 9.4f, 40 + std::sin(a) * 9.4f, ball ? 2 : 1, plain(BlockType::Normal),
		    paint(ball ? (k % 4 == 0 ? Red : Gold) : Snow));
	}
	for (int k = 0; k < 18; ++k) {
		const float a = Pi2 * float(k) / 18;
		onTop(std::cos(a) * 5.4f, 40 + std::sin(a) * 5.4f, 2, plain(BlockType::Normal), paint(k % 2 ? Red : Gold));
	}
	for (const auto& d : {std::array<float, 2>{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}})
		onTop(
		    d[0], 40 + d[1], d[0] == 0 && d[1] == 0 ? 3 : 1,
		    [&](int l) { return d[0] == 0 && d[1] == 0 && l == 2 ? BlockType::Gold : BlockType::Normal; }, paint(Gold));
	// 2. ツリーのまわりのプレゼントの山 (半径 16 と 21 の輪。大きさと高さがばらばら)
	for (int ringN = 0; ringN < 2; ++ringN) {
		const float r = ringN == 0 ? 16.f : 21.5f;
		const int count = ringN == 0 ? 14 : 18;
		for (int k = 0; k < count; ++k) {
			const float a = Pi2 * (float(k) + (ringN ? .5f : 0)) / float(count);
			const int n = rnd() < .5f ? 3 : 2, h = 1 + int(rnd() * 3);
			const float x0 = std::round(std::cos(a) * r) - float(n / 2),
			            z0 = std::round(40 + std::sin(a) * r) - float(n / 2);
			if (fits(x0, z0, n, n))
				present(x0, z0, n, h, false);
		}
	}
	// 3. 大通り: スタートから北へ、トンネルを抜けてツリーまで。両側にキャンディケーンの柱 (3 段の赤と白)
	for (float z = -88; z <= 20; z += 2)
		for (const float x : {-6.f, 6.f})
			P.Column(x, z, 3, plain(BlockType::Normal), [&](int l) { return (int(z) / 2 + l) % 2 ? Red : Snow; });
	// 3b. スタートの前のプレゼント置き場 (大通りの外側。3 x 3 と 2 x 2 を 4 unit おきに)
	for (const float sx : {-1.f, 1.f})
		for (float z = -92; z <= -64; z += 4)
			for (float d = 9; d <= 25; d += 4) {
				const int n = (int(z) / 4 + int(d)) % 2 ? 3 : 2;
				const float x0 = sx < 0 ? -d - float(n) + 1 : d;
				if (rnd() < .8f && fits(x0, z, n, n))
					present(x0, z, n, 1 + int(rnd() * 3), false);
			}
	// 4. 雪だるま
	for (const auto& s :
	     {std::array<float, 2>{-30, -30},
	      {20, -20},
	      {-75, -10},
	      {55, 40},
	      {-55, 30},
	      {25, 75},
	      {-10, 90},
	      {95, -60},
	      {-100, -60},
	      {65, -30},
	      {-30, -95},
	      {100, 60},
	      {-60, 100},
	      {10, 105}})
		snowman(s[0], s[1]);
	// 5. もみの林 (北西・北・東・西・北東・南西・西の真ん中・南東。6 unit おきに少しずらして)
	for (const auto& area :
	     {std::array<float, 4>{-112, 74, -50, 112},
	      {-6, 80, 36, 112},
	      {60, 20, 112, 75},
	      {-112, -40, -78, 20},
	      {100, -100, 112, -20},
	      {44, 78, 112, 112},
	      {-112, -72, -76, -44},
	      {-70, -24, -36, 0},
	      {40, -62, 62, -46}})
		for (float z = area[1]; z <= area[3] - 3; z += 6)
			for (float x = area[0]; x <= area[2] - 3; x += 6)
				pine(x + std::round(rnd() * 2), z + std::round(rnd() * 2));
	// 6. かまくら (東の雪原)
	for (const auto& k : {std::array<float, 2>{40, 0}, {55, 12}, {40, 24}, {70, -45}, {20, -55}, {-90, -95}, {-45, 5}})
		kamakura(k[0], k[1]);
	// 7. 雪の積もった家 (村の通り: 南西・南東・ツリーの西・北の外れ。10 unit おきに少しずらし、3 割は空き地にする)
	for (const auto& area :
	     {std::array<float, 4>{-112, -112, -45, -74},
	      {16, -112, 112, -90},
	      {-50, 10, -16, 64},
	      {-14, 62, 40, 80},
	      {24, -30, 60, -6}})
		for (float z = area[1]; z <= area[3] - 4; z += 10)
			for (float x = area[0]; x <= area[2] - 5; x += 10)
				if (rnd() < .7f)
					house(x + std::round(rnd() * 3), z + std::round(rnd() * 2));
	// 8. 凍った湖: 底に氷の像 (硬い積み木の 5 x 5。外は 2 段、中は 3 段、真ん中は 4 段で金のてっぺん)。まわりに柵 (北と東に入口)
	for (int i = -2; i <= 2; ++i)
		for (int j = -2; j <= 2; ++j) {
			const int m = std::max(std::abs(i), std::abs(j)), h = m == 2 ? 2 : m == 1 ? 3 : 4;
			onTop(
			    -55 + float(i), -50 + float(j), h,
			    [&](int l) { return m == 0 && l == h - 1 ? BlockType::Gold : BlockType::Hard; }, paint(Ice));
		}
	for (int k = 0; k < 64; ++k) {
		const float a = Pi2 * float(k) / 64;
		if (std::abs(std::remainder(a - 1.5707963f, Pi2)) < .2f || std::abs(std::remainder(a, Pi2)) < .2f)
			continue;
		P.Column(
		    std::round(-55 + std::cos(a) * 19.5f), std::round(-50 + std::sin(a) * 19.5f), 2, plain(BlockType::Normal),
		    [](int l) { return l == 1 ? Snow : Wood; });
	}
	// 9. 雪合戦の砦 (スタートの両わき): 南向きの壁 (3 段。一つおきに 4 段の凸) と、うしろに雪玉の山 (ピラミッド)
	for (const float sx : {-1.f, 1.f}) {
		const float x0 = sx < 0 ? -44.f : 16.f;
		for (int i = 0; i < 29; ++i)
			for (const float z : {-97.f, -96.f})
				P.Column(x0 + float(i), z, i % 2 ? 3 : 4, plain(BlockType::Normal), paint(Snow));
		for (int k = 0; k < 4; ++k) {
			const float cx = x0 + 3 + float(k) * 7, cz = -104;
			for (int l = 0; l < 3; ++l) {
				const int m = 5 - 2 * l;
				for (int i = 0; i < m; ++i)
					for (int j = 0; j < m; ++j) {
						BlockSpot sp{
						    cx + float(i) - float(m - 1) * .5f, cz + float(j) - float(m - 1) * .5f, l,
						    m == 1 && k % 2 == 0 ? BlockType::Gold : BlockType::Normal};
						sp.color = l == 1 ? Ice : Snow;
						if (l == 0 && (!P.Flat(sp.x, sp.z) || !P.Free(sp.x, sp.z)))
							continue;
						if (l == 0)
							P.Mark(sp.x, sp.z);
						out.push_back(sp);
					}
			}
		}
	}
	// 10. 氷の柱の原っぱ (湖とトンネルの丘の間・ツリーの東): 4 unit おきに、高さ 1〜4 の氷の柱 (半分くらい)
	for (const auto& area : {std::array<float, 4>{-34, -86, -14, -20}, {14, 14, 40, 56}})
		for (float z = area[1]; z <= area[3]; z += 4)
			for (float x = area[0]; x <= area[2]; x += 4) {
				if (rnd() < .45f)
					continue;
				const int h = 1 + int(rnd() * 4);
				const bool gold = rnd() < .05f;
				P.Column(
				    x + std::round(rnd()), z, h,
				    [&](int l) { return gold && l == h - 1 ? BlockType::Gold : BlockType::Normal; },
				    [&](int l) { return l == h - 1 ? Snow : Ice; });
			}
	// 11. サンタのそりの列 (北の外れ): 赤いそり (3 x 5。前は 3 段、うしろは 2 段で金の袋) と、前に茶色のトナカイ 2 頭 (1 x 3 の 3 段)
	for (float x = -50; x <= -14; x += 9) {
		const float z0 = 96;
		if (!fits(x, z0, 3, 10))
			continue;
		for (int i = 0; i < 3; ++i)
			for (int j = 0; j < 5; ++j)
				P.Column(
				    x + float(i), z0 + float(j), j == 4 ? 3 : 2,
				    [&](int l) { return i == 1 && j == 1 && l == 1 ? BlockType::Gold : BlockType::Normal; },
				    [&](int l) { return j == 4 && l == 2 ? Gold : Red; });
		for (const float dx : {0.f, 2.f})
			for (int j = 6; j < 9; ++j)
				P.Column(x + dx, z0 + float(j), 3, plain(BlockType::Normal), [&](int l) {
					return j == 8 && l == 2 ? Red : Wood;
				});
	}
	// 12. 屋上と丘の上の飾り
	// 村役場の屋上: プレゼントの山 (4 x 4 にならべる)
	for (int i = 0; i < 4; ++i)
		for (int j = 0; j < 4; ++j)
			present(-38 + float(i) * 5, 68 + float(j) * 4, 3, 1 + (i + j) % 3, true);
	// 時計台の上 (縁から 1 つ内側): 2 段の白い台に、赤い時計の針の十字と金の真ん中
	for (int i = 0; i < 7; ++i)
		for (int j = 0; j < 7; ++j) {
			const bool hand = (i == 3 && j >= 1) || (j == 3 && i >= 3);
			onTop(
			    45 + float(i), 63 + float(j), i == 3 && j == 3 ? 3 : 2,
			    [&](int l) { return l == 2 ? BlockType::Gold : BlockType::Normal; },
			    [&](int l) { return l == 1 && hand ? Red : Snow; });
		}
	// スキー小屋の台: 丸太の山 (茶の 2 段の列) と、立てかけたスキー (1 x 5 の赤と青の 1 段)
	for (float x = 58; x <= 82; x += 3)
		for (float z = -70; z <= -66; z += 1)
			onTop(x, z, x < 70 ? 2 : 1, plain(BlockType::Normal), paint(Wood));
	for (float x = 58; x <= 82; x += 2)
		for (float z = -62; z <= -58; z += 1)
			onTop(x, z, int(x) % 4 == 0 ? 2 : 1, plain(BlockType::Normal), paint(int(x) % 4 == 0 ? Red : Ice));
	// 氷の塔の上: 氷の冠 (半径 4 の輪 2 段) と金の真ん中
	for (int k = 0; k < 16; ++k) {
		const float a = Pi2 * float(k) / 16;
		onTop(
		    90 + std::cos(a) * 4, 10 + std::sin(a) * 4, k % 2 ? 2 : 3, plain(BlockType::Normal),
		    paint(k % 2 ? Ice : Snow));
	}
	onTop(90, 10, 3, [](int l) { return l == 2 ? BlockType::Gold : BlockType::Hard; }, paint(Ice));
	// 丘のてっぺん: そり山に雪だるま (3 x 3)・トンネルの丘と北東の丘に雪玉のピラミッド
	// (北東の丘はてっぺんの平らな所がせまいので、3 x 3 から)
	for (const auto& h : {std::array<float, 3>{-85, 50, 0}, {0, -40, 5}, {85, 85, 3}})
		for (int l = 0, levels = h[2] > 0 ? (int(h[2]) + 1) / 2 : 4; l < levels; ++l) {
			const int m = h[2] > 0 ? int(h[2]) - 2 * l : (l < 2 ? 3 : 1);
			for (int i = 0; i < m; ++i)
				for (int j = 0; j < m; ++j) {
					BlockSpot sp{
					    h[0] + float(i) - float(m - 1) * .5f, h[1] + float(j) - float(m - 1) * .5f, l,
					    l == levels - 1 ? BlockType::Gold : BlockType::Normal};
					sp.y = 100;
					sp.color = h[2] > 0 ? (l % 2 ? Ice : Snow) : l == 3 ? Wood : Snow;
					out.push_back(sp);
				}
		}
}

std::vector<BlockSpot> BlocksLandLayout() {
	std::vector<BlockSpot> out;
	// (お菓子の城・スノードームの村は別の並べ方)
	if (CurrentBlocksLand() == BlocksLandKind::Candy) {
		BlocksCandyLayout(out);
		return out;
	}
	if (CurrentBlocksLand() == BlocksLandKind::Snow) {
		BlocksSnowLayout(out);
		return out;
	}
	auto add = [&](float x, float z, int level, BlockType type, float y = 1) {
		BlockSpot s{x, z, level, type};
		s.y = y;
		out.push_back(s);
	};
	// nx x nz の levels 段 (x,z は左下の積み木の真ん中)。kind: 0 普通・1 硬い芯と金色のてっぺん・2 てっぺんが金色
	auto grid = [&](float x, float z, int nx, int nz, int levels, int kind, float y = 1) {
		for (int i = 0; i < nx; ++i)
			for (int j = 0; j < nz; ++j)
				for (int l = 0; l < levels; ++l) {
					const bool edge = i == 0 || j == 0 || i == nx - 1 || j == nz - 1;
					BlockType t = BlockType::Normal;
					if (kind == 1 && !edge)
						t = l == levels - 1 && (i + j) % 2 == 0 ? BlockType::Gold : BlockType::Hard;
					if (kind == 2 && l == levels - 1 && (i + j) % 3 == 0)
						t = BlockType::Gold;
					add(x + float(i), z + float(j), l, t, y);
				}
	};
	// ピラミッド (n は下の段の 1 辺。てっぺんは金色)
	auto pyramid = [&](float cx, float cz, int n, float y = 1) {
		for (int l = 0; n - 2 * l > 0; ++l) {
			const int m = n - 2 * l;
			for (int i = 0; i < m; ++i)
				for (int j = 0; j < m; ++j)
					add(cx + float(i) - float(m - 1) * .5f, cz + float(j) - float(m - 1) * .5f, l,
					    m <= 1 ? BlockType::Gold : BlockType::Normal, y);
		}
	};
	// 壁 (x の向きに n 個・levels 段。真ん中の 4 個は硬い)
	auto wall = [&](float x, float z, int n, int levels, bool hardMiddle) {
		for (int i = 0; i < n; ++i)
			for (int l = 0; l < levels; ++l)
				add(x + float(i), z, l,
				    hardMiddle && std::abs(float(i) - float(n - 1) * .5f) < 2 ? BlockType::Hard : BlockType::Normal);
	};
	// 輪 (半径 r に count 個・levels 段) と真ん中の金色
	auto ring = [&](float cx, float cz, float r, int count, int levels, int goldLevels, float y) {
		for (int i = 0; i < count; ++i) {
			const float a = 6.2831853f * float(i) / float(count);
			for (int l = 0; l < levels; ++l)
				add(cx + std::cos(a) * r, cz + std::sin(a) * r, l, BlockType::Normal, y);
		}
		for (int l = 0; l < goldLevels; ++l)
			add(cx, cz, l, l == goldLevels - 1 ? BlockType::Gold : BlockType::Hard, y);
	};
	// 手前の広場: ピラミッド 3 つと、真ん中が開いた低い壁
	pyramid(-30, -98, 5);
	pyramid(-52, -104, 5);
	pyramid(45, -106, 5);
	wall(-14, -86, 11, 3, false);
	wall(4, -86, 11, 3, false);
	// こぶの間の小さな塔
	grid(-35.5f, -69.5f, 2, 2, 3, 2);
	grid(-5.5f, -69.5f, 2, 2, 3, 2);
	grid(-.5f, -80.5f, 2, 2, 3, 2);
	// 手前の丘: トンネルの中に金色の列、丘のてっぺんに輪
	for (int k = 0; k < 5; ++k)
		add(0, -36 + float(k) * 3, 0, BlockType::Gold);
	ring(0, -30, 4, 12, 2, 2, 100);
	// すり鉢の底: 硬い芯の 4x4
	grid(-61.5f, -76.5f, 4, 4, 3, 1, 1);
	// 北の大きな塔の上: 硬い城 (8x8 の 2 段。芯は硬く、金色)
	grid(-8.5f, 51.5f, 8, 8, 2, 1, 100);
	// 真ん中の塔・東の塔・西の塔の上
	grid(30, 9, 4, 4, 3, 2, 100);
	pyramid(77, -22, 5, 100);
	grid(-85, -35, 4, 4, 2, 2, 100);
	// 丸い塔の上: 輪と金色
	ring(-50, 30, 5, 16, 2, 2, 100);
	ring(55, 60, 3.5f, 10, 1, 2, 100);
	// 橋の下の壁 (北の塔から真ん中の塔への橋・東の丸い塔からの橋・真ん中の塔から東の塔への橋)
	wall(5, 30, 21, 3, true);
	wall(5, 38, 21, 3, false);
	wall(12, 64, 19, 2, false);
	wall(50, 0, 16, 2, true);
	// 西の丸い塔のふもと・西の広場・真ん中の広場
	grid(-32, 22, 3, 8, 3, 0);
	grid(-34, 2, 6, 4, 3, 2);
	grid(12, 0, 6, 4, 2, 2);
	// 東のこぶの間の細い塔
	for (const auto& p : {std::array<float, 2>{75, 30}, {85, 30}, {80, 40}})
		grid(p[0], p[1], 1, 1, 4, 2);
	// 丘のてっぺんのピラミッド
	pyramid(-75, 70, 5, 100);
	pyramid(80, 85, 3, 100);
	// 北の長い壁 3 枚 (真ん中は硬く、奥の壁は金色が混じる)
	for (int w = 0; w < 3; ++w)
		for (int i = 0; i < 81; ++i)
			for (int l = 0; l < 3; ++l) {
				BlockType t = BlockType::Normal;
				if (w == 1 && std::abs(i - 40) < 6)
					t = l == 1 && i == 40 ? BlockType::Gold : BlockType::Hard;
				if (w == 2 && l == 2 && i % 10 == 5)
					t = BlockType::Gold;
				add(-40 + float(i), 95 + float(w) * 5, l, t);
			}
	// 西の柱の林 (1x1 の 5 段。下を壊すと上が落ちる)
	for (int i = 0; i < 4; ++i)
		for (int j = 0; j < 11; ++j)
			for (int l = 0; l < 5; ++l)
				add(-100 + float(i) * 4, float(j) * 4, l,
				    l == 4 && (i + j) % 4 == 0 ? BlockType::Gold : BlockType::Normal);
	// 南東と南西の広場
	grid(85, -92, 6, 6, 2, 1);
	grid(-106, -110, 8, 8, 2, 2);
	pyramid(98, -108, 5);
	// 東の縁の塔の列 (2x2 の 4 段)
	for (int k = 0; k < 11; ++k)
		grid(100, -60 + float(k) * 12, 2, 2, 4, 2);
	BlocksLandPlayground(out);
	return out;
}

} // namespace Game::Chrono
