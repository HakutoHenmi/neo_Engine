// ChallengeRules.cpp
// チャレンジの種類ごとの積み木の並べ方・結果の山の形・点数の計算。
#include "ChallengeRules.h"

namespace Game::Chrono {

const char* ChallengeKindId(ChallengeKind kind) {
	static constexpr const char* ids[] = {"blocks", "tower"};
	return ids[std::min(int(kind), ChallengeKindCount - 1)];
}

const std::vector<ChallengeInfo>& Challenges() {
	static const std::vector<ChallengeInfo> list = [] {
		const char* file = "challenges.json";
		const auto& json = Data::Load(file);
		std::vector<ChallengeInfo> out(static_cast<size_t>(ChallengeKindCount));
		std::vector<bool> seen(static_cast<size_t>(ChallengeKindCount), false);
		for (const auto& c : Data::Require(json, "challenges", file)) {
			ChallengeInfo info;
			info.id = c.at("id").get<std::string>();
			int index = -1;
			for (int i = 0; i < ChallengeKindCount; ++i)
				if (info.id == ChallengeKindId(ChallengeKind(i)))
					index = i;
			if (index < 0)
				throw std::runtime_error(std::string(file) + ": unknown challenge " + info.id);
			info.kind = ChallengeKind(index);
			info.name = c.at("name").get<std::string>();
			info.tagline = c.value("tagline", std::string());
			info.goal = c.at("goal").get<std::string>();
			info.recommend = c.value("recommend", std::vector<std::string>{});
			out[size_t(index)] = std::move(info);
			seen[size_t(index)] = true;
		}
		for (int i = 0; i < ChallengeKindCount; ++i)
			if (!seen[size_t(i)])
				throw std::runtime_error(
				    std::string(file) + ": missing challenge " + ChallengeKindId(ChallengeKind(i)));
		return out;
	}();
	return list;
}

int ChallengeIndexOf(const std::string& id) {
	for (int i = 0; i < ChallengeKindCount; ++i)
		if (id == ChallengeKindId(ChallengeKind(i)))
			return i;
	return -1;
}

int ChallengePileBase(int count) {
	int base = 0;
	while (ChallengePileFull(base + 1) <= count)
		++base;
	return base;
}

std::vector<PileSlot> ChallengePileLayout(int count) {
	std::vector<PileSlot> out;
	if (count <= 0)
		return out;
	out.reserve(size_t(count));
	auto scramble = [](uint32_t v) {
		v ^= v >> 16;
		v *= 0x7feb352du;
		v ^= v >> 15;
		v *= 0x846ca68bu;
		return v ^ (v >> 16);
	};
	// 1 つの段 (一辺 side・高さ row。ring なら外周だけ) を、決まった順にばらばらに並べて足す
	auto layer = [&](int side, int row, bool ring, int limit) {
		std::vector<std::pair<uint32_t, PileSlot>> cells;
		for (int i = 0; i < side; ++i)
			for (int j = 0; j < side; ++j) {
				if (ring && i > 0 && j > 0 && i < side - 1 && j < side - 1)
					continue;
				const PileSlot cell{float(i) - float(side - 1) * .5f, float(j) - float(side - 1) * .5f, row};
				cells.push_back({scramble(uint32_t(i * 73 + j * 9151 + row * 524287 + side * 31)), cell});
			}
		std::sort(cells.begin(), cells.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
		for (const auto& c : cells)
			if (int(out.size()) < limit)
				out.push_back(c.second);
	};
	const int base = ChallengePileBase(count);
	const int full = ChallengePileFull(base);
	// ふもとの輪 (余った分)。山の外側に一辺を 2 ずつ広げた輪を、地面に置く
	for (int side = base + 2; int(out.size()) < count - full; side += 2)
		layer(side, 0, true, count - full);
	// 山: 下の段から
	for (int row = 0; base - row / ChallengePileRowsPerStep > 0 && int(out.size()) < count; ++row)
		layer(base - row / ChallengePileRowsPerStep, row, false, count);
	return out;
}

int ChallengePileRows(const std::vector<PileSlot>& slots) {
	int rows = 0;
	for (const auto& s : slots)
		rows = std::max(rows, s.row + 1);
	return rows;
}

int ChallengePileRankIndex(int count) {
	int rank = 0;
	for (int line : ChallengePileRankCount)
		if (count >= line)
			++rank;
	return rank;
}

const char* ChallengePileRank(int count) {
	static constexpr const char* names[] = {"C", "B", "A", "S"};
	return names[ChallengePileRankIndex(count)];
}

float ChallengePileTargetMeters(int count) {
	const float c = std::max(ChallengePileGiantFrom, float(count));
	constexpr int n = int(std::size(ChallengePileTargetCount));
	int k = 0;
	while (k + 2 < n && c > ChallengePileTargetCount[k + 1])
		++k;
	const float t = (std::log(c) - std::log(ChallengePileTargetCount[k])) /
	                (std::log(ChallengePileTargetCount[k + 1]) - std::log(ChallengePileTargetCount[k]));
	return std::min(
	    ChallengePileTargetMax, std::exp(
	                                std::log(ChallengePileTargetM[k]) +
	                                t * (std::log(ChallengePileTargetM[k + 1]) - std::log(ChallengePileTargetM[k]))));
}

const PilePlan& ChallengePilePlan(int count) {
	static int lastCount = -1;
	static PilePlan plan;
	if (count == lastCount)
		return plan;
	lastCount = count;
	plan = {};
	plan.core = count;
	if (count <= int(ChallengePileGiantFrom))
		return plan;
	// 始めの山: いつも ChallengePileGiantFrom 個 (1 個 1 m)。殻の並び (大きさ) は、こわした数によらず同じ
	// (だから、こわした数が多いほど、積める殻が多く、山は必ず同じか高くなる)
	plan.core = int(ChallengePileGiantFrom);
	const auto core = ChallengePileLayout(plan.core);
	float half = 0;
	for (const auto& sl : core)
		half = std::max({half, std::abs(sl.x), std::abs(sl.z)});
	constexpr int R = ChallengePileRowsPerStep;
	// 前の殻 (広さ width・高さ height) を包む、積み木の大きさ size の殻
	auto shell = [&](float width, float height, float size) {
		PileShell s;
		s.size = size;
		s.side = int(std::ceil(width / size - 1e-3f)) + 2;
		s.rows = std::max(R * s.side - (R - 1), int(std::ceil(height / size - 1e-3f)) + 1);
		for (int r = 0; r < s.rows; ++r)
			s.blocks += ChallengePileShellRowBlocks(ChallengePileShellSide(s, r));
		s.full = s.blocks;
		return s;
	};
	// 殻を 1 つずつ: 大きくなる倍率は、殻を積み終えたときの高さが、それまでに使った積み木の数で決まる高さ (ChallengePileTargetMeters) に
	// 届く一番小さい倍率 (ChallengePileGrowMax まで)。積み木が足りなくなったら、残りで次の殻の下の段から積む (積みかけの殻)
	float width = 2 * half + 1, height = float(ChallengePileRows(core)), size = 1;
	int used = plan.core;
	// (殻に使うのは、地球がまるく見えるまで。その先は月へ伸びる塔)
	const int shellCount = std::min(count, ChallengePileSpireFrom);
	while (used < shellCount && plan.shells.size() < 200) {
		float lo = 1.01f, hi = ChallengePileGrowMax;
		for (int i = 0; i < 40; ++i) {
			const float mid = (lo + hi) * .5f;
			const PileShell t = shell(width, height, size * mid);
			(t.Height() < ChallengePileTargetMeters(used + t.blocks) * 100 / ChallengePileBlockCm ? lo : hi) = mid;
		}
		PileShell s = shell(width, height, size * hi);
		if (s.blocks > shellCount - used) {
			// (塔を立てるときは、積みかけの殻は作らず、残りを全部塔にする。塔が積みかけの殻の上に浮かないように)
			if (count > ChallengePileSpireFrom)
				break;
			s.blocks = std::min(s.full, count - used);
			plan.shells.push_back(s);
			break;
		}
		used += s.blocks;
		size = s.size;
		width = s.Width();
		height = s.Height();
		plan.shells.push_back(s);
	}
	// 月へ伸びる塔: 残りの積み木 (月にとどく数まで) を 2 x 2 の段にする。一番下の段の 2 個ぶんの幅は、てっぺんの積み木 1 個の幅。
	// 段ごとの倍率は、塔のてっぺんが、こわした数で決まる高さ (地球がまるく見える高さから月まで、数に合わせて対数で伸びる) になるように選ぶ
	if (count > ChallengePileSpireFrom && used < std::min(count, ChallengePileMoonCount)) {
		auto& sp = plan.spire;
		sp.blocks = std::min(count, ChallengePileMoonCount) - used;
		sp.base = height;
		sp.size = size * .5f;
		sp.moon = count >= ChallengePileMoonCount;
		const float from = height * ChallengePileBlockCm / 100,
		            f = std::clamp(float(sp.blocks) / float(ChallengePileMoonCount - used), 0.f, 1.f),
		            goal = std::exp(std::log(from) + f * (std::log(ChallengePileMoonM) - std::log(from))) * 100 /
		                   ChallengePileBlockCm;
		float lo = 1, hi = 2;
		for (int i = 0; i < 50; ++i) {
			const float mid = (lo + hi) * .5f;
			sp.grow = mid;
			(sp.Bottom(sp.Layers()) < goal ? lo : hi) = mid;
		}
		sp.grow = hi;
	}
	return plan;
}

std::vector<PileSlot> ChallengePileShellLayout(const PileShell& s, uint32_t seed) {
	std::vector<PileSlot> out;
	out.reserve(size_t(s.blocks));
	auto scramble = [](uint32_t v) {
		v ^= v >> 16;
		v *= 0x7feb352du;
		v ^= v >> 15;
		v *= 0x846ca68bu;
		return v ^ (v >> 16);
	};
	for (int row = 0; row < s.rows; ++row) {
		const int side = ChallengePileShellSide(s, row);
		std::vector<std::pair<uint32_t, PileSlot>> cells;
		for (int i = 0; i < side; ++i)
			for (int j = 0; j < side; ++j) {
				if (side > 2 && i > 0 && j > 0 && i < side - 1 && j < side - 1)
					continue;
				cells.push_back(
				    {scramble(uint32_t(i * 97 + j * 7919 + row * 104729) ^ seed),
				     {float(i) - float(side - 1) * .5f, float(j) - float(side - 1) * .5f, row}});
			}
		std::sort(cells.begin(), cells.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
		for (const auto& c : cells)
			out.push_back(c.second);
	}
	return out;
}

float ChallengePileShellTop(const PileShell& s, int landed) {
	int row = 0, total = 0;
	while (row < s.rows && total < landed)
		total += ChallengePileShellRowBlocks(ChallengePileShellSide(s, row++));
	return float(row) * s.size;
}

const char* ChallengeBlockPatternName(int pattern) {
	static constexpr const char* names[] = {"長い壁", "円形", "高い塔", "硬い密集地", "積み木の街"};
	return names[std::clamp(pattern, 0, ChallengeBlockPatterns - 1)];
}

std::vector<BlockSpot> ChallengeBlockLayout(int pattern) {
	std::vector<BlockSpot> out;
	const float s = ChallengeBlockSize;
	auto add = [&](float x, float z, int level, BlockType type) { out.push_back({x, z, level, type}); };
	switch (std::clamp(pattern, 0, ChallengeBlockPatterns - 1)) {
	case 0: {
		// 長い壁: 前に 3 枚。真ん中の壁の中央は硬く、その奥に金色を埋める。奥の壁の両端の上にも金色
		for (int wall = 0; wall < 3; ++wall) {
			const float z = 8 + 8 * float(wall);
			for (int i = 0; i < 20; ++i)
				for (int level = 0; level < 3; ++level) {
					const float x = (float(i) - 9.5f) * s;
					BlockType type = BlockType::Normal;
					if (wall == 1 && std::abs(x) < 3.5f)
						type = BlockType::Hard;
					if (wall == 1 && level == 1 && std::abs(x) < .6f)
						type = BlockType::Gold;
					if (wall == 2 && level == 2 && (i == 2 || i == 17))
						type = BlockType::Gold;
					add(x, z, level, type);
				}
		}
		break;
	}
	case 1: {
		// 円形: 外の輪 (普通・2 段) と内の輪 (硬い・3 段)。真ん中に金色の柱
		const float cx = 0, cz = 18;
		for (int i = 0; i < 48; ++i) {
			const float a = 6.2831853f * float(i) / 48;
			for (int level = 0; level < 2; ++level)
				add(cx + std::cos(a) * 10, cz + std::sin(a) * 10, level, BlockType::Normal);
		}
		for (int i = 0; i < 24; ++i) {
			const float a = 6.2831853f * (float(i) + .5f) / 24;
			for (int level = 0; level < 3; ++level)
				add(cx + std::cos(a) * 4.5f, cz + std::sin(a) * 4.5f, level, BlockType::Hard);
		}
		for (int level = 0; level < 3; ++level)
			add(cx, cz, level, BlockType::Gold);
		break;
	}
	case 2: {
		// 高い塔: 3x3 の塔を 6 本。芯は硬く、2 本のてっぺんの真ん中が金色
		const float towers[][2] = {{-12, 10}, {0, 13}, {12, 10}, {-8, 24}, {8, 24}, {0, 32}};
		for (int t = 0; t < 6; ++t)
			for (int i = -1; i <= 1; ++i)
				for (int j = -1; j <= 1; ++j)
					for (int level = 0; level < 5; ++level) {
						BlockType type = (i == 0 && j == 0) ? BlockType::Hard : BlockType::Normal;
						if (i == 0 && j == 0 && level == 4 && (t == 1 || t == 5))
							type = BlockType::Gold;
						add(towers[t][0] + float(i) * s, towers[t][1] + float(j) * s, level, type);
					}
		break;
	}
	default: {
		// 硬い密集地: 6x6 の硬い固まり (2 段) を普通の積み木の囲い (8x8 の縁・2 段) が守る。固まりの真ん中の下の段に金色が 4 つ
		const float cz = 18;
		for (int i = 0; i < 8; ++i)
			for (int j = 0; j < 8; ++j) {
				const bool edge = i == 0 || j == 0 || i == 7 || j == 7;
				for (int level = 0; level < 2; ++level) {
					BlockType type = edge ? BlockType::Normal : BlockType::Hard;
					if (!edge && level == 0 && (i == 3 || i == 4) && (j == 3 || j == 4))
						type = BlockType::Gold;
					add((float(i) - 3.5f) * s, cz + (float(j) - 3.5f) * s, level, type);
				}
			}
		// 左右に低い壁も置く (小さくても稼げる場所)
		for (int side = -1; side <= 1; side += 2)
			for (int i = 0; i < 10; ++i)
				add(float(side) * 14, 8 + float(i) * 2, 0, BlockType::Normal);
		break;
	}
	}
	return out;
}

} // namespace Game::Chrono
