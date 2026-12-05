// CityBuilder.cpp
// 街の建物・道・壁の頂点を、材質ごとのメッシュに積む。
#include "CityBuilder.h"
#include <map>
#include <unordered_map>

namespace Game::CityParts {

Engine::Vector4 FlatCityColor(int material) {
	static const Engine::Vector4 table[CityMaterialCount] = {
	    {.3f, .31f, .35f, 1},  // CityRoad
	    {.74f, .73f, .68f, 1}, // CitySidewalk
	    {.46f, .45f, .46f, 1}, // CityAlleyFloor
	    {.95f, .95f, .9f, 1},  // CityPaint
	    {1, .8f, .24f, 1},     // CityPaintYellow
	    {.68f, .68f, .66f, 1}, // CityConcrete
	    {.7f, .7f, .7f, 1},    // CityCladding
	    {.7f, .7f, .7f, 1},    // CityFacadeTiles
	    {.34f, .34f, .38f, 1}, // CityDarkTiles
	    {.7f, .7f, .7f, 1},    // CitySlab
	    {.7f, .7f, .7f, 1},    // CityGreyTiles
	    {.7f, .72f, .76f, 1},  // CityShutter
	    {.78f, .42f, .24f, 1}, // CityRustShutter
	    {.3f, .52f, .72f, 1},  // CityGlass
	    {.6f, .62f, .66f, 1},  // CityMetal
	    {.9f, .88f, .82f, 1},  // CityWhiteBrick
	    {.6f, .38f, .22f, 1},  // CityWood
	    {.7f, .7f, .7f, 1},    // CityStoneSkin
	    {.7f, .7f, .7f, 1},    // CityScorch
	    {.82f, .46f, .34f, 1}, // CityBrick
	    {.96f, .9f, .74f, 1},  // CityPlaster
	    {.58f, .78f, .82f, 1}, // CitySiding
	    {.82f, .28f, .22f, 1}, // CityRoofClay
	    {.32f, .4f, .58f, 1},  // CityRoofGrey
	    {.28f, .56f, .42f, 1}, // CityRoofSlate
	    {.74f, .73f, .68f, 1}, // CityPaving
	    {.82f, .6f, .44f, 1},  // CityPavingBrick
	    {.7f, .7f, .7f, 1},    // CityOffice1
	    {.7f, .7f, .7f, 1},    // CityOffice2
	    {.7f, .7f, .7f, 1},    // CityOffice3
	    {.7f, .7f, .7f, 1},    // CityOffice4
	    {.7f, .7f, .7f, 1},    // CityTower1
	    {.7f, .7f, .7f, 1},    // CityTower2
	    {.7f, .7f, .7f, 1},    // CityTower3
	    {.7f, .7f, .7f, 1},    // CityTower4
	    {.7f, .7f, .7f, 1},    // CityTower5
	};
	return material >= 0 && material < CityMaterialCount ? table[material] : Engine::Vector4{.7f, .7f, .7f, 1};
}

void CityBuilder::Polygon(int material, std::initializer_list<Chrono::Vec> points, Chrono::Vec normal) {
	// 材質の形と、追加する頂点の最初の番号
	using Chrono::Vec;
	auto& g = geometry[size_t(material)];
	uint32_t base = uint32_t(g.vertices.size());
	Vec n = Chrono::Unit(normal);
	Vec u = std::abs(n.y) > .99f ? Vec{1, 0, 0} : Chrono::Unit(Chrono::SwarmCross({0, 1, 0}, n));
	Vec v = Chrono::SwarmCross(n, u);
	float size = tile[size_t(material)];
	// 各頂点の位置・UV (面の上のワールド座標を繰り返しの大きさで割る)・法線
	for (Vec p : points) {
		Engine::VertexData vertex{};
		vertex.position = {p.x, p.y, p.z, 1};
		vertex.texcoord = {Chrono::Dot(p, u) / size, -Chrono::Dot(p, v) / size};
		vertex.normal = {n.x, n.y, n.z};
		g.vertices.push_back(vertex);
	}
	const auto* p = points.begin();
	// 地形で確かめた通り、表の面は cross(p1-p0,p2-p0) が法線の向きになる
	bool forward = Chrono::Dot(Chrono::SwarmCross(p[1] - p[0], p[2] - p[0]), n) > 0;
	// 扇形に三角形を作る (表の向きに合わせて頂点の順を決める)
	for (uint32_t i = 1; i + 1 < uint32_t(points.size()); ++i) {
		if (forward)
			g.indices.insert(g.indices.end(), {base, base + i, base + i + 1});
		else
			g.indices.insert(g.indices.end(), {base, base + i + 1, base + i});
	}
}

void CityBuilder::Box(int material, Chrono::Vec lo, Chrono::Vec hi, bool bottom) {
	using Chrono::Vec;
	// 6 面を順に追加する (底は指定したときだけ)
	Polygon(material, {{hi.x, lo.y, lo.z}, {hi.x, lo.y, hi.z}, {hi.x, hi.y, hi.z}, {hi.x, hi.y, lo.z}}, {1, 0, 0});
	Polygon(material, {{lo.x, lo.y, hi.z}, {lo.x, lo.y, lo.z}, {lo.x, hi.y, lo.z}, {lo.x, hi.y, hi.z}}, {-1, 0, 0});
	Polygon(material, {{hi.x, lo.y, hi.z}, {lo.x, lo.y, hi.z}, {lo.x, hi.y, hi.z}, {hi.x, hi.y, hi.z}}, {0, 0, 1});
	Polygon(material, {{lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {lo.x, hi.y, lo.z}}, {0, 0, -1});
	Polygon(material, {{lo.x, hi.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}}, {0, 1, 0});
	if (bottom)
		Polygon(material, {{lo.x, lo.y, lo.z}, {lo.x, lo.y, hi.z}, {hi.x, lo.y, hi.z}, {hi.x, lo.y, lo.z}}, {0, -1, 0});
}

void CityBuilder::Walls(int material, Chrono::Vec lo, Chrono::Vec hi) {
	using Chrono::Vec;
	Polygon(material, {{hi.x, lo.y, lo.z}, {hi.x, lo.y, hi.z}, {hi.x, hi.y, hi.z}, {hi.x, hi.y, lo.z}}, {1, 0, 0});
	Polygon(material, {{lo.x, lo.y, hi.z}, {lo.x, lo.y, lo.z}, {lo.x, hi.y, lo.z}, {lo.x, hi.y, hi.z}}, {-1, 0, 0});
	Polygon(material, {{hi.x, lo.y, hi.z}, {lo.x, lo.y, hi.z}, {lo.x, hi.y, hi.z}, {hi.x, hi.y, hi.z}}, {0, 0, 1});
	Polygon(material, {{lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {lo.x, hi.y, lo.z}}, {0, 0, -1});
}

void CityBuilder::Strip(int material, Chrono::Vec a, Chrono::Vec b, float width, float y) {
	// 道の向きに垂直な幅の分だけ広げた四角形
	using Chrono::Vec;
	Vec d = Chrono::Unit(b - a), n{-d.z, 0, d.x};
	n = n * (width * .5f);
	a.y = b.y = y;
	Polygon(material, {a - n, b - n, b + n, a + n}, {0, 1, 0});
}

std::vector<CityGeometry> SplitCityGeometry(const CityGeometry& g, float cell) {
	// 三角形の重心がある区画ごとに、使う頂点だけを集め直す
	std::map<std::pair<int, int>, size_t> slot;
	std::vector<CityGeometry> out;
	std::vector<std::unordered_map<uint32_t, uint32_t>> remap;
	for (size_t t = 0; t + 2 < g.indices.size(); t += 3) {
		float cx = 0, cz = 0;
		for (size_t k = 0; k < 3; ++k) {
			cx += g.vertices[g.indices[t + k]].position.x;
			cz += g.vertices[g.indices[t + k]].position.z;
		}
		const std::pair<int, int> key{int(std::floor(cx / 3 / cell)), int(std::floor(cz / 3 / cell))};
		auto [it, added] = slot.try_emplace(key, out.size());
		if (added) {
			out.emplace_back();
			remap.emplace_back();
		}
		auto& chunk = out[it->second];
		auto& map = remap[it->second];
		for (size_t k = 0; k < 3; ++k) {
			const uint32_t index = g.indices[t + k];
			auto [found, fresh] = map.try_emplace(index, uint32_t(chunk.vertices.size()));
			if (fresh)
				chunk.vertices.push_back(g.vertices[index]);
			chunk.indices.push_back(found->second);
		}
	}
	return out;
}

float CityNoise(int seed) {
	float n = std::sin(float(seed) * 12.9898f + 78.233f) * 43758.5453f;
	return n - std::floor(n);
}

} // namespace Game::CityParts
