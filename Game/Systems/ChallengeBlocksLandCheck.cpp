// ChallengeBlocksLandCheck.cpp
// 積み木の街の配置・歩ける所・移動と弾の試しを書き出す確認 (--blocks-land-check)。
#include "ChronoSystemInternal.h"
#include "CityBuilder.h"
#include "../Data/GameData.h"
#include <fstream>
#include <unordered_set>

namespace Game {

// 確認用 (--blocks-land-check): 積み木が平らな所に置けているか・ほかの物に埋まっていないか・場所ごとに歩いて行けるか
void ChronoSystem::WriteBlocksLandCheck() const {
	const auto& land = Land();
	const auto spots = BlocksLandLayout();
	std::filesystem::create_directories("tests/out");
	std::ofstream out("tests/out/blocks-land.txt");
	int counts[3] = {};
	int uneven = 0, buried = 0;
	for (const auto& sp : spots) {
		++counts[int(sp.type)];
		if (sp.level != 0)
			continue;
		const float base = land.Support(sp.x, sp.z, sp.y);
		float lo = base, hi = base;
		for (float dx : {-.45f, .45f})
			for (float dz : {-.45f, .45f}) {
				const float h = land.Support(sp.x + dx, sp.z + dz, sp.y);
				lo = std::min(lo, h);
				hi = std::max(hi, h);
			}
		if (hi - lo > .05f) {
			++uneven;
			out << "uneven x=" << sp.x << " z=" << sp.z << " base=" << base << " spread=" << hi - lo << '\n';
		}
		if (land.Blocked(sp.x, sp.z, base, .05f, 1)) {
			++buried;
			out << "buried x=" << sp.x << " z=" << sp.z << " base=" << base << '\n';
		}
	}
	// 歩いて行ける所: 0.25 unit の升 (1 フレームに進む長さに近い)と足元の高さ (0.25 刻み) で広げる。体の半径は 1 unit とする (積み木は壊せるので数えない)
	const float step = .25f, H = ChallengeBlocksHalf - .6f;
	auto key = [](int ix, int iz, int iy) {
		return (uint64_t(uint32_t(ix + 4096)) << 40) | (uint64_t(uint32_t(iz + 4096)) << 20) |
		       uint64_t(uint32_t(iy + 4096));
	};
	// (体の縁の 8 か所と真ん中。ゲームの体の止め方と同じ)
	auto blocked = [&](float x, float z, float feet) {
		if (land.Blocked(x, z, feet, ChallengeBlocksStep, BlocksBodyHeight))
			return true;
		for (int k = 0; k < 8; ++k) {
			const float a = .78539816f * float(k);
			if (land.Blocked(
			        x + std::cos(a) * BlocksBodyEdge, z + std::sin(a) * BlocksBodyEdge, feet,
			        ChallengeBlocksStep + BlocksBodyEdge * BlocksEdgeRise, BlocksBodyHeight))
				return true;
		}
		return false;
	};
	std::unordered_set<uint64_t> seen;
	std::vector<std::array<float, 3>> queue;
	std::vector<std::array<float, 3>> reached;
	{
		const float x = 0, z = ChallengeBlocksStartZ, f = land.Stand(x, z, 0, ChallengeBlocksStep);
		queue.push_back({x, z, f});
		seen.insert(key(0, int(std::round(z / step)), int(std::round(f * 4))));
	}
	for (size_t qi = 0; qi < queue.size() && queue.size() < 4000000; ++qi) {
		const auto cur = queue[qi];
		reached.push_back(cur);
		const float dirs[4][2] = {{step, 0}, {-step, 0}, {0, step}, {0, -step}};
		for (const auto& d : dirs) {
			const float nx = cur[0] + d[0], nz = cur[1] + d[1];
			if (std::abs(nx) > H || std::abs(nz) > H || blocked(nx, nz, cur[2]))
				continue;
			const float nf = land.Stand(nx, nz, cur[2], ChallengeBlocksStep);
			const uint64_t k = key(int(std::round(nx / step)), int(std::round(nz / step)), int(std::round(nf * 4)));
			if (seen.insert(k).second)
				queue.push_back({nx, nz, nf});
		}
	}
	// 行きたい所 (名前・x,z・足元の高さ)
	struct Goal {
		std::string name;
		float x, z, y;
	};
	std::vector<Goal> goals;
	for (size_t i = 0; i < land.boxes.size(); ++i) {
		const auto& b = land.boxes[i];
		if (b.rise == BlocksRise::Flat)
			goals.push_back({"box" + std::to_string(i) + "_top", (b.x0 + b.x1) * .5f, (b.z0 + b.z1) * .5f, b.h0});
	}
	for (size_t i = 0; i < land.towers.size(); ++i) {
		const auto& t = land.towers[i];
		goals.push_back({"round" + std::to_string(i) + "_top", t.x, t.z, t.h});
	}
	for (size_t i = 0; i < land.domes.size(); ++i) {
		const auto& d = land.domes[i];
		goals.push_back({"hill" + std::to_string(i) + "_top", d.x + d.r * .2f, d.z, d.h});
		if (d.tunnelHalf > 0)
			goals.push_back({"hill" + std::to_string(i) + "_tunnel", d.x, d.z, 0});
	}
	for (const auto& w : land.bowls)
		goals.push_back({"bowl_bottom", w.x, w.z, -w.depth});
	for (size_t i = 0; i < land.ribbons.size(); ++i) {
		const auto& rb = land.ribbons[i];
		const auto& m = rb.at[rb.at.size() / 2];
		goals.push_back({"ribbon" + std::to_string(i) + "_middle", m.x, m.z, m.y});
	}
	int missing = 0;
	for (const auto& g : goals) {
		bool ok = false;
		for (const auto& p : reached)
			if (std::abs(p[0] - g.x) < 1.6f && std::abs(p[1] - g.z) < 1.6f && std::abs(p[2] - g.y) < .4f) {
				ok = true;
				break;
			}
		if (!ok)
			++missing;
		out << "goal " << g.name << " x=" << g.x << " z=" << g.z << " y=" << g.y << (ok ? " ok" : " UNREACHED") << '\n';
	}
	// 体の動きの試し (ゲームと同じ止め方・乗り方): 高さのがたつき (1 フレームの高さの変わり方が、前のフレームとどれだけ違うか。unit)・
	// 止まったフレームの数・壁に入っている体の縁の数の最大
	const float u = battle_.unit, R = u, speed = BattleMoveSpeed(u, R), dt = 1.f / 60;
	const V c = battle_.arenaAt;
	auto edgeIn = [&](V at) {
		int count = 0;
		const float feet = (at.y - ChallengeBodyGround - c.y) / u;
		for (int k = 0; k < 8; ++k) {
			const float a = .78539816f * float(k);
			if (land.Blocked(
			        (at.x - c.x) / u + std::cos(a) * BlocksBodyEdge, (at.z - c.z) / u + std::sin(a) * BlocksBodyEdge,
			        feet, ChallengeBlocksStep + BlocksBodyEdge * BlocksEdgeRise, BlocksBodyHeight))
				++count;
		}
		return count;
	};
	auto world = [&](float x, float y, float z) { return V{c.x + x * u, c.y + y * u, c.z + z * u}; };
	auto simulate = [&](const char* name, V start, auto&& wish, int frames) {
		V at = start, first;
		at.y += ChallengeBodyGround;
		at.y = BlocksFootprint(at, at.y, R, first) + ChallengeBodyGround;
		float fall = 0, prevDy = 0, jerk = 0, floatMax = 0, sinkMax = 0;
		int stalls = 0, worstIn = 0;
		for (int f = 0; f < frames; ++f) {
			V w = wish(at);
			w.y = 0;
			w = Length(w) > 1e-5f ? Unit(w) : V{0, 0, 1};
			V next = at + w * (speed * dt);
			next.y = at.y;
			BlockBlocksStageBody(next, at, R);
			V slope;
			next.y = BlocksSettle(next, at, R, dt, fall, slope);
			const float dy = next.y - at.y;
			if (f > 2 && fall <= 0)
				jerk = std::max(jerk, std::abs(dy - prevDy) / u);
			prevDy = dy;
			if (std::hypot(next.x - at.x, next.z - at.z) < speed * dt * .2f)
				++stalls;
			at = next;
			worstIn = std::max(worstIn, edgeIn(at));
			// 体の見た目の床 (傾いた面) と本当の地面の差: 体のまわり (体の半径の 0.5・1.0・1.5 倍、8 方向) で、
			// 面が地面より上 (浮く) と下 (埋まる) の一番大きい所 (unit)。段の際 (段より高い・低い所) は数えない
			if (fall <= 0) {
				const float feet = (at.y - ChallengeBodyGround - c.y) / u;
				for (float rr : {.5f, 1.f, 1.5f})
					for (int k = 0; k < 8; ++k) {
						const float a = .78539816f * float(k), ox = std::cos(a) * rr * R / u,
						            oz = std::sin(a) * rr * R / u;
						const float ground = land.Stand((at.x - c.x) / u + ox, (at.z - c.z) / u + oz, feet, 2.f);
						const float plane = feet + slope.x * ox + slope.z * oz, gap = plane - ground;
						if (std::abs(gap) < 2)
							(gap > 0 ? floatMax : sinkMax) = std::max(gap > 0 ? floatMax : sinkMax, std::abs(gap));
					}
			}
		}
		out << "move " << name << " jerk=" << jerk << " stalls=" << stalls << "/" << frames
		    << " edge_in_max=" << worstIn << " float_max=" << floatMax << " sink_max=" << sinkMax << " end=("
		    << (at.x - c.x) / u << "," << (at.y - c.y) / u << "," << (at.z - c.z) / u << ")" << '\n';
		return at;
	};
	// らせんの坂を上る (一番近い坂の区切りの向きへ進む)
	{
		const auto& sp = land.ribbons[0];
		auto along = [&](V at) {
			size_t best = 0;
			float bd = 1e9f;
			for (size_t i = 0; i < sp.at.size(); ++i) {
				const V w = world(sp.at[i].x, sp.at[i].y, sp.at[i].z);
				const float dd = std::hypot(w.x - at.x, w.z - at.z) + std::abs(w.y - (at.y - ChallengeBodyGround)) * 2;
				if (dd < bd) {
					bd = dd;
					best = i;
				}
			}
			return sp.Tangent(best);
		};
		const auto& p = sp.at[4];
		simulate("spiral_up", world(p.x, p.y + .5f, p.z), along, 900);
	}
	// 四角い塔の壁へ斜めに押し付けて歩く (壁に沿って滑る)
	simulate("slide_box_wall", world(-17, .5f, 49), [](V) { return V{1, 0, .35f}; }, 240);
	// らせんの坂を、内側の塔の壁へ押し付けながら上る (曲がった壁に沿う)
	{
		const auto& sp = land.ribbons[1];
		auto hug = [&](V at) {
			size_t best = 0;
			float bd = 1e9f;
			for (size_t i = 0; i < sp.at.size(); ++i) {
				const V w = world(sp.at[i].x, sp.at[i].y, sp.at[i].z);
				const float dd = std::hypot(w.x - at.x, w.z - at.z) + std::abs(w.y - (at.y - ChallengeBodyGround)) * 2;
				if (dd < bd) {
					bd = dd;
					best = i;
				}
			}
			return sp.Tangent(best) + sp.left[best] * .5f;
		};
		const auto& p = sp.at[6];
		simulate("spiral_hug_wall", world(p.x, p.y + .5f, p.z), hug, 600);
	}
	// 丘を越える (トンネルの横)・すり鉢を横切る
	simulate("hill_climb", world(10, .5f, -62), [](V) { return V{0, 0, 1}; }, 420);
	// 丘のふもと (傾きが変わる所) を回る
	{
		const auto& d = land.domes[1];
		auto around = [&](V at) {
			const float x = (at.x - c.x) / u - d.x, z = (at.z - c.z) / u - d.z, l = std::max(.01f, std::hypot(x, z));
			const float pull = (l - d.r * .8f) * .3f;
			return V{-z / l - x / l * pull, 0, x / l - z / l * pull};
		};
		simulate("hill_toe_around", world(d.x + d.r * .8f, 1, d.z), around, 600);
	}
	simulate("bowl_cross", world(-60, .5f, -97), [](V) { return V{0, 0, 1}; }, 380);
	// 橋の上から外へ出て下へ落ちる・らせんの坂の外の縁のすぐ外へ落ちる (落ちたあと壁に入っていないか)
	{
		const auto& br = land.ribbons[2];
		const auto& m = br.at[br.at.size() / 2];
		const V side = br.left[br.at.size() / 2];
		simulate("fall_off_bridge", world(m.x, m.y + .1f, m.z), [&](V) { return side; }, 240);
		const auto& t = land.towers[0];
		const float a = 1.f, rr = t.r + 5.2f + .3f;
		simulate(
		    "drop_beside_spiral", world(t.x + std::cos(a) * rr, 30, t.z + std::sin(a) * rr),
		    [&](V) { return V{-std::cos(a), 0, -std::sin(a)}; }, 240);
	}
	// 上から落ちて、はまらないか: 全部の帯 (らせんの坂・橋・道) の上 (幅の端 (手すりの際) から真ん中まで) と、坂・階段の上 (端の際も) へ
	// 上から落とし、着いてから 8 方向へ 0.5 秒ずつ進んでみる。どの向きへも体の半径の 1/4 も進めなければ「はまった」として数える
	{
		int drops = 0, stuck = 0;
		std::string where;
		auto drop = [&](V start, const std::string& label, float rad) {
			V at = start;
			at.y += ChallengeBodyGround;
			float fall = 0;
			V slope;
			for (int f = 0; f < 90; ++f) {
				V next = at;
				BlockBlocksStageBody(next, at, rad);
				next.y = BlocksSettle(next, at, rad, dt, fall, slope);
				at = next;
			}
			++drops;
			for (int d = 0; d < 8; ++d) {
				const float a = .78539816f * float(d);
				V pos = at;
				float fl = fall;
				for (int f = 0; f < 30; ++f) {
					V next = pos + V{std::cos(a), 0, std::sin(a)} * (speed * dt);
					next.y = pos.y;
					BlockBlocksStageBody(next, pos, rad);
					next.y = BlocksSettle(next, pos, rad, dt, fl, slope);
					pos = next;
				}
				if (std::hypot(pos.x - at.x, pos.z - at.z) > rad * .25f)
					return;
			}
			++stuck;
			if (where.size() < 400)
				where += " " + label;
		};
		// (体の大きさは、始めの大きさと、育った大きさ (1.6 倍・2.4 倍) で試す)
		for (const float scale : {1.f, 1.6f, 2.4f}) {
			const float rad = R * scale;
			const std::string tag = "x" + std::to_string(int(scale * 10)) + ":";
			for (size_t ri = 0; ri < land.ribbons.size(); ++ri) {
				const auto& rb = land.ribbons[ri];
				for (size_t k = 2; k + 2 < rb.at.size(); k += 5)
					for (float side : {-.95f, -.6f, 0.f, .6f, .95f}) {
						const Vec& p = rb.at[k];
						const Vec& l = rb.left[k];
						drop(
						    world(p.x + l.x * side * rb.half, p.y + 8, p.z + l.z * side * rb.half),
						    tag + "ribbon" + std::to_string(ri) + "@" + std::to_string(k) + "/" +
						        std::to_string(int(side * 100)),
						    rad);
					}
			}
			for (size_t bi = 0; bi < land.boxes.size(); ++bi) {
				const auto& b = land.boxes[bi];
				if (b.rise == BlocksRise::Flat)
					continue;
				for (float tx : {0.f, .1f, .5f, .9f, 1.f})
					for (float tz : {0.f, .1f, .5f, .9f, 1.f}) {
						const float x = b.x0 + (b.x1 - b.x0) * tx, z = b.z0 + (b.z1 - b.z0) * tz;
						drop(world(x, std::max(b.h0, b.h1) + 8, z), tag + "ramp" + std::to_string(bi), rad);
					}
			}
		}
		out << "drops count=" << drops << " stuck=" << stuck << where << '\n';
	}
	// 弾の試し: 速い弾が橋を上から下へ 1 フレームで抜ける・塔の壁へ横から・らせんの坂の横の面へ横から
	{
		auto shot = [&](const char* name, V from, V to) {
			V hit, n;
			bool wall = false;
			const bool ok = BlocksSweep(from, to, u * ChallengeBlocksStep, hit, n, wall);
			out << "shot " << name << " hit=" << ok << " wall=" << wall << " at=(" << (hit.x - c.x) / u << ","
			    << (hit.y - c.y) / u << "," << (hit.z - c.z) / u << ") normal=(" << n.x << "," << n.y << "," << n.z
			    << ")" << '\n';
		};
		const auto& br = land.ribbons[2];
		const auto& m = br.at[br.at.size() / 2];
		shot("through_bridge", world(m.x, m.y + 1.5f, m.z), world(m.x, m.y - 2.5f, m.z));
		shot("into_tower_wall", world(24, 2, 15), world(30, 2, 15));
		const auto& t = land.towers[0];
		// (らせんの坂の 1 周目の 1/4 の所。上の面の高さは 3 なので、高さ 2.5 は坂の横の面)
		const float a = -.2f + 1.5707963f;
		shot(
		    "into_spiral_side", world(t.x + std::cos(a) * 18, 2.5f, t.z + std::sin(a) * 18),
		    world(t.x + std::cos(a) * 11, 2.5f, t.z + std::sin(a) * 11));
		shot("along_ground", world(0, .5f, -100), world(0, .5f, -95));
		// (丘の坂へ上から・すり鉢の坂へ横から: 面の向きが坂に沿って傾くか)
		shot("onto_hill_slope", world(12, 10, -30), world(12, 7, -30));
		shot("into_bowl_side", world(-60, -3, -68), world(-60, -3, -61));
	}
	out << "summary blocks=" << spots.size() << " normal=" << counts[0] << " hard=" << counts[1]
	    << " gold=" << counts[2] << " uneven=" << uneven << " buried=" << buried << " reached=" << reached.size()
	    << " goals=" << goals.size() - size_t(missing) << "/" << goals.size() << '\n';
}

} // namespace Game
