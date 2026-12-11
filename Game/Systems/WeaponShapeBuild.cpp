// WeaponShapeBuild.cpp
// 武器の形を作る (材料の形を箱に分け、組み合わせて 1 つの形にする)。
#include "WeaponCraftShared.h"

namespace Game {

namespace {

// ---- 物のモデルを細かい箱に分ける ----
// 箱の並び: 一番下の角 lo・箱の大きさ cell・数 nx ny nz・埋まっているか。範囲 (lo..hi) はモデルの座標
struct ItemVoxels {
	Vec lo{}, hi{};
	float cell = 1;
	int nx = 0, ny = 0, nz = 0;
	std::vector<uint8_t> fill;
	bool At(int x, int y, int z) const {
		return x >= 0 && y >= 0 && z >= 0 && x < nx && y < ny && z < nz && fill[size_t((z * ny + y) * nx + x)] != 0;
	}
	bool Inside(Vec p) const {
		return At(
		    int(std::floor((p.x - lo.x) / cell)), int(std::floor((p.y - lo.y) / cell)),
		    int(std::floor((p.z - lo.z) / cell)));
	}
};
// 三角形の並び (頂点の位置) から、つながった部分ごとに中を埋める。
// 部分ごとに x の向きの線を通して、面を横切る数の偶奇で中かどうかを決める (重なった部分どうしが打ち消し合わないように)。
// 閉じていない部分 (板 1 枚など) は、その部分の範囲の箱を埋める。最後に 1 箱ぶん太らせる (薄い所が切れないように)
ItemVoxels VoxelizeTriangles(const std::vector<Vec>& points, const std::vector<uint32_t>& indices) {
	ItemVoxels v;
	v.lo = {1e9f, 1e9f, 1e9f};
	v.hi = {-1e9f, -1e9f, -1e9f};
	for (const auto& p : points) {
		v.lo = {std::min(v.lo.x, p.x), std::min(v.lo.y, p.y), std::min(v.lo.z, p.z)};
		v.hi = {std::max(v.hi.x, p.x), std::max(v.hi.y, p.y), std::max(v.hi.z, p.z)};
	}
	const Vec size = v.hi - v.lo;
	const float longest = std::max({size.x, size.y, size.z, 1e-3f});
	v.cell = longest / float(CraftItemCells);
	v.lo = v.lo - Vec{v.cell, v.cell, v.cell};
	v.nx = int(std::ceil(size.x / v.cell)) + 3;
	v.ny = int(std::ceil(size.y / v.cell)) + 3;
	v.nz = int(std::ceil(size.z / v.cell)) + 3;
	v.fill.assign(size_t(v.nx * v.ny * v.nz), 0);
	// つながった部分: 同じ位置の頂点と、三角形の頂点どうしをまとめる
	const size_t n = points.size();
	std::vector<uint32_t> parent(n);
	for (size_t i = 0; i < n; ++i)
		parent[i] = uint32_t(i);
	auto find = [&](uint32_t a) {
		while (parent[a] != a)
			a = parent[a] = parent[parent[a]];
		return a;
	};
	auto unite = [&](uint32_t a, uint32_t b) { parent[find(a)] = find(b); };
	{
		std::map<std::tuple<int, int, int>, uint32_t> same;
		const float q = 1000 / longest;
		for (size_t i = 0; i < n; ++i) {
			auto key = std::make_tuple(
			    int(std::lround(points[i].x * q)), int(std::lround(points[i].y * q)),
			    int(std::lround(points[i].z * q)));
			auto [match, added] = same.emplace(key, uint32_t(i));
			if (!added)
				unite(uint32_t(i), match->second);
		}
	}
	for (size_t k = 0; k + 2 < indices.size(); k += 3) {
		unite(indices[k], indices[k + 1]);
		unite(indices[k], indices[k + 2]);
	}
	std::map<uint32_t, int> partOf;
	for (size_t k = 0; k + 2 < indices.size(); k += 3)
		partOf.emplace(find(indices[k]), int(partOf.size()));
	const int parts = int(partOf.size());
	std::vector<std::array<Vec, 2>> partBox(size_t(parts), {Vec{1e9f, 1e9f, 1e9f}, Vec{-1e9f, -1e9f, -1e9f}});
	std::vector<int> triPart;
	for (size_t k = 0; k + 2 < indices.size(); k += 3) {
		const int part = partOf[find(indices[k])];
		triPart.push_back(part);
		auto& box = partBox[size_t(part)];
		for (int c = 0; c < 3; ++c) {
			const Vec p = points[indices[k + size_t(c)]];
			box[0] = {std::min(box[0].x, p.x), std::min(box[0].y, p.y), std::min(box[0].z, p.z)};
			box[1] = {std::max(box[1].x, p.x), std::max(box[1].y, p.y), std::max(box[1].z, p.z)};
		}
	}
	std::vector<int> partFill(size_t(parts), 0);
	std::vector<uint8_t> owner(v.fill.size(), 0);
	std::vector<std::vector<float>> rowHits(static_cast<size_t>(parts));
	for (int z = 0; z < v.nz; ++z)
		for (int y = 0; y < v.ny; ++y) {
			// (線は箱の真ん中から少しずらす。面の境目をちょうど通ると数え間違えるため)
			const float py = v.lo.y + (float(y) + .5f) * v.cell + v.cell * .0137f,
			            pz = v.lo.z + (float(z) + .5f) * v.cell + v.cell * .0071f;
			for (auto& h : rowHits)
				h.clear();
			for (size_t k = 0; k + 2 < indices.size(); k += 3) {
				const Vec a = points[indices[k]], b = points[indices[k + 1]], c = points[indices[k + 2]];
				// yz の面に映した三角形に点が入るか (重心の座標)
				const float d = (b.y - a.y) * (c.z - a.z) - (c.y - a.y) * (b.z - a.z);
				if (std::abs(d) < 1e-9f)
					continue;
				const float u = ((py - a.y) * (c.z - a.z) - (c.y - a.y) * (pz - a.z)) / d,
				            w = ((b.y - a.y) * (pz - a.z) - (py - a.y) * (b.z - a.z)) / d;
				if (u < 0 || w < 0 || u + w > 1)
					continue;
				rowHits[size_t(triPart[k / 3])].push_back(a.x + (b.x - a.x) * u + (c.x - a.x) * w);
			}
			for (int part = 0; part < parts; ++part) {
				auto& h = rowHits[size_t(part)];
				if (h.size() < 2)
					continue;
				std::sort(h.begin(), h.end());
				for (size_t i = 0; i + 1 < h.size(); i += 2) {
					const int x0 = int(std::floor((h[i] - v.lo.x) / v.cell + .5f)),
					          x1 = int(std::floor((h[i + 1] - v.lo.x) / v.cell - .5f));
					for (int x = std::max(0, x0); x <= std::min(v.nx - 1, x1); ++x) {
						const size_t at = size_t((z * v.ny + y) * v.nx + x);
						if (!v.fill[at]) {
							v.fill[at] = 1;
							++partFill[size_t(part)];
						}
					}
				}
			}
		}
	// 閉じていない (ほとんど埋まらなかった) 部分は、範囲の箱を埋める
	for (int part = 0; part < parts; ++part) {
		const auto& box = partBox[size_t(part)];
		const int x0 = int((box[0].x - v.lo.x) / v.cell), x1 = int((box[1].x - v.lo.x) / v.cell),
		          y0 = int((box[0].y - v.lo.y) / v.cell), y1 = int((box[1].y - v.lo.y) / v.cell),
		          z0 = int((box[0].z - v.lo.z) / v.cell), z1 = int((box[1].z - v.lo.z) / v.cell);
		const int cells = (x1 - x0 + 1) * (y1 - y0 + 1) * (z1 - z0 + 1);
		if (partFill[size_t(part)] >= std::max(1, cells / 30))
			continue;
		for (int z = z0; z <= z1; ++z)
			for (int y = y0; y <= y1; ++y)
				for (int x = x0; x <= x1; ++x)
					if (x >= 0 && y >= 0 && z >= 0 && x < v.nx && y < v.ny && z < v.nz)
						v.fill[size_t((z * v.ny + y) * v.nx + x)] = 1;
	}
	// 1 箱ぶん太らせる
	std::vector<uint8_t> grown = v.fill;
	for (int z = 0; z < v.nz; ++z)
		for (int y = 0; y < v.ny; ++y)
			for (int x = 0; x < v.nx; ++x)
				if (!v.fill[size_t((z * v.ny + y) * v.nx + x)])
					if (v.At(x - 1, y, z) || v.At(x + 1, y, z) || v.At(x, y - 1, z) || v.At(x, y + 1, z) ||
					    v.At(x, y, z - 1) || v.At(x, y, z + 1))
						grown[size_t((z * v.ny + y) * v.nx + x)] = 1;
	v.fill = std::move(grown);
	return v;
}
// 範囲 (埋まった所) の下の角と上の角
struct ItemShape {
	ItemVoxels voxels;
	Vec lo{}, hi{};
};
ItemShape SphereShape() {
	// モデルの無い物は丸い玉
	std::vector<Vec> pts;
	std::vector<uint32_t> idx;
	const int rings = 8, segs = 12;
	for (int r = 0; r <= rings; ++r)
		for (int s = 0; s < segs; ++s) {
			const float a = 3.1415927f * float(r) / rings, b = 6.2831853f * float(s) / segs;
			pts.push_back(Vec{std::sin(a) * std::cos(b), std::cos(a), std::sin(a) * std::sin(b)});
		}
	for (int r = 0; r < rings; ++r)
		for (int s = 0; s < segs; ++s) {
			const uint32_t a = uint32_t(r * segs + s), b = uint32_t(r * segs + (s + 1) % segs), c = a + uint32_t(segs),
			               d = b + uint32_t(segs);
			idx.insert(idx.end(), {a, c, b, b, c, d});
		}
	ItemShape out;
	out.voxels = VoxelizeTriangles(pts, idx);
	out.lo = {-1, -1, -1};
	out.hi = {1, 1, 1};
	return out;
}
} // namespace

// 物 (図鑑の id) の形: ローポリのモデルを箱に分けたもの (一度作ったら使い回す)
static const ItemShape& CraftItemShape(const std::string& id) {
	static std::map<std::string, ItemShape> cache;
	auto found = cache.find(id);
	if (found != cache.end())
		return found->second;
	const std::string path = "Resources/Models/Lowpoly/" + id + ".obj";
	ItemShape shape;
	bool made = false;
	if (std::filesystem::exists(path)) {
		auto* render = Engine::Renderer::GetInstance();
		const uint32_t mesh = render->LoadObjMesh(path);
		if (auto* model = render->GetModel(mesh)) {
			const auto& data = model->GetData();
			std::vector<Vec> points;
			points.reserve(data.vertices.size());
			for (const auto& v : data.vertices)
				points.push_back(Vec{v.position.x, v.position.y, v.position.z});
			std::vector<uint32_t> indices(data.indices.begin(), data.indices.end());
			if (indices.empty())
				for (uint32_t i = 0; i < uint32_t(points.size()); ++i)
					indices.push_back(i);
			if (!points.empty()) {
				shape.voxels = VoxelizeTriangles(points, indices);
				made = true;
			}
		}
	}
	if (!made)
		shape = SphereShape();
	// 埋まった範囲
	const auto& v = shape.voxels;
	Vec lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
	for (int z = 0; z < v.nz; ++z)
		for (int y = 0; y < v.ny; ++y)
			for (int x = 0; x < v.nx; ++x)
				if (v.At(x, y, z)) {
					const Vec a = v.lo + Vec{float(x), float(y), float(z)} * v.cell;
					lo = {std::min(lo.x, a.x), std::min(lo.y, a.y), std::min(lo.z, a.z)};
					hi = {std::max(hi.x, a.x + v.cell), std::max(hi.y, a.y + v.cell), std::max(hi.z, a.z + v.cell)};
				}
	if (lo.x > hi.x) {
		lo = v.lo;
		hi = v.lo + Vec{1, 1, 1};
	}
	shape.lo = lo;
	shape.hi = hi;
	return cache.emplace(id, std::move(shape)).first->second;
}

// (比べる用: F1 までの作り方。物のモデルの箱をそのまま本体・前・左右に重ねる。--craft-shape-legacy のときだけ使う)
static WeaponShapeGrid BuildVoxelUnionShape(const std::array<std::string, CraftParts>& ids, int filled) {
	// 武器の形の中に物を置く場所 (形・中心・大きさ・横向きか)
	struct Place {
		const ItemShape* shape = nullptr;
		Vec center{};
		float scale = 1;
		bool side = false;
	};
	std::vector<Place> places;
	auto longest = [](const ItemShape& s) {
		const Vec d = s.hi - s.lo;
		return std::max({d.x, d.y, d.z, 1e-3f});
	};
	const ItemShape& base = CraftItemShape(ids[0]);
	const float baseScale = CraftBaseSize / longest(base);
	const Vec bd = (base.hi - base.lo) * baseScale;
	places.push_back({&base, Vec{0, bd.y * .5f, 0}, baseScale, false});
	if (filled >= 2) {
		const ItemShape& s = CraftItemShape(ids[1]);
		const float k = CraftFrontScale * CraftBaseSize / longest(s);
		const Vec d = (s.hi - s.lo) * k;
		places.push_back(
		    {&s, Vec{0, std::max(d.y * .5f, bd.y * CraftFrontHeight), bd.z * .5f + d.z * .5f * (1 - 2 * CraftOverlap)},
		     k, false});
	}
	if (filled >= 3) {
		const ItemShape& s = CraftItemShape(ids[2]);
		const float k = CraftSideScale * CraftBaseSize / longest(s);
		const Vec d = (s.hi - s.lo) * k;
		places.push_back(
		    {&s, Vec{bd.x * .5f + d.x * .5f * (1 - 2 * CraftOverlap), std::max(d.y * .5f, bd.y * CraftSideHeight), 0},
		     k, true});
	}
	Vec lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
	for (const auto& p : places) {
		const Vec half = (p.shape->hi - p.shape->lo) * (p.scale * .5f);
		for (float mirror : {1.f, -1.f}) {
			if (mirror < 0 && !p.side)
				continue;
			const Vec c{p.center.x * mirror, p.center.y, p.center.z};
			lo = {std::min(lo.x, c.x - half.x), std::min(lo.y, c.y - half.y), std::min(lo.z, c.z - half.z)};
			hi = {std::max(hi.x, c.x + half.x), std::max(hi.y, c.y + half.y), std::max(hi.z, c.z + half.z)};
		}
	}
	lo.y = std::min(lo.y, 0.f);
	const Vec size = hi - lo;
	WeaponShapeGrid g;
	g.cell = std::max({size.x, size.y, size.z}) / float(CraftShapeCells);
	g.lo = lo;
	g.nx = int(std::ceil(size.x / g.cell)) + 1;
	g.ny = int(std::ceil(size.y / g.cell)) + 1;
	g.nz = int(std::ceil(size.z / g.cell)) + 1;
	g.fill.assign(size_t(g.nx * g.ny * g.nz), 0);
	g.part.assign(g.fill.size(), 0);
	int count = 0;
	for (int z = 0; z < g.nz; ++z)
		for (int y = 0; y < g.ny; ++y)
			for (int x = 0; x < g.nx; ++x) {
				const Vec p = g.lo + Vec{float(x) + .5f, float(y) + .5f, float(z) + .5f} * g.cell;
				int owner = 0;
				for (size_t pi = 0; pi < places.size() && !owner; ++pi) {
					const auto& pl = places[pi];
					const Vec mid = (pl.shape->lo + pl.shape->hi) * .5f;
					for (float mirror : {1.f, -1.f}) {
						if (mirror < 0 && !pl.side)
							continue;
						const Vec q{p.x * mirror, p.y, p.z};
						if (pl.shape->voxels.Inside(mid + (q - pl.center) * (1 / pl.scale))) {
							owner = int(pi) + 1;
							break;
						}
					}
				}
				if (owner) {
					const size_t i = size_t((z * g.ny + y) * g.nx + x);
					g.fill[i] = 1;
					g.part[i] = uint8_t(owner);
					++count;
				}
			}
	const float volume = std::max(1e-4f, float(count) * g.cell * g.cell * g.cell);
	const float k =
	    std::min(std::cbrt(CraftShapeVolume / volume), CraftShapeLongest / std::max({size.x, size.y, size.z, 1e-3f}));
	g.lo = g.lo * k;
	g.cell *= k;
	const Vec glo = lo * k, ghi = hi * k;
	g.bounds = {std::max(std::abs(glo.x), std::abs(ghi.x)), ghi.y, std::max(std::abs(glo.z), std::abs(ghi.z))};
	g.core = {
	    Vec{0, bd.y * .5f * k, 0}, std::clamp(std::min({bd.x * .5f, bd.y * .5f, bd.z * .5f}) * k * .6f, .35f, 1.6f)};
	return g;
}

// なめらかな部品の並びを箱に分ける (床より下は作らない)。count に埋まった箱の数
WeaponShapeGrid RasterizeParts(const std::vector<SdfPart>& parts, const std::string& key, int& count) {
	Vec lo{1e9f, 0, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
	for (const auto& s : parts) {
		const Vec e = SdfExtent(s) + Vec{CraftBlend, CraftBlend, CraftBlend};
		for (float m : {1.f, -1.f}) {
			if (m < 0 && !s.mirror)
				continue;
			lo = {
			    std::min(lo.x, s.center.x * m - e.x), std::min(lo.y, s.center.y - e.y),
			    std::min(lo.z, s.center.z - e.z)};
			hi = {
			    std::max(hi.x, s.center.x * m + e.x), std::max(hi.y, s.center.y + e.y),
			    std::max(hi.z, s.center.z + e.z)};
		}
	}
	lo.y = std::max(lo.y, 0.f);
	const Vec size = hi - lo;
	WeaponShapeGrid g;
	g.key = key;
	g.cell = std::max({size.x, size.y, size.z}) / float(CraftShapeCells);
	g.lo = lo;
	g.nx = int(std::ceil(size.x / g.cell)) + 1;
	g.ny = int(std::ceil(size.y / g.cell)) + 1;
	g.nz = int(std::ceil(size.z / g.cell)) + 1;
	g.fill.assign(size_t(g.nx * g.ny * g.nz), 0);
	g.part.assign(g.fill.size(), 0);
	g.piece.assign(g.fill.size(), 0);
	count = 0;
	for (int z = 0; z < g.nz; ++z)
		for (int y = 0; y < g.ny; ++y)
			for (int x = 0; x < g.nx; ++x) {
				const Vec p = g.lo + Vec{float(x) + .5f, float(y) + .5f, float(z) + .5f} * g.cell;
				int owner = 0, index = 0;
				if (SdfShapeDistance(parts, p, CraftBlend, &owner, &index) < 0) {
					const size_t i = size_t((z * g.ny + y) * g.nx + x);
					g.fill[i] = 1;
					g.part[i] = uint8_t(owner);
					g.piece[i] = uint8_t(std::min(index + 1, 255));
					++count;
				}
			}
	return g;
}

// 物の形を基本形 1 つに置きかえたもの (一度作ったら使い回す)。一番長い向きの半分が 1
static const SdfPart& CraftItemPart(const std::string& id) {
	static std::map<std::string, SdfPart> cache;
	auto found = cache.find(id);
	if (found != cache.end())
		return found->second;
	const auto& v = CraftItemShape(id).voxels;
	std::vector<Vec> points;
	for (int z = 0; z < v.nz; ++z)
		for (int y = 0; y < v.ny; ++y)
			for (int x = 0; x < v.nx; ++x)
				if (v.At(x, y, z))
					points.push_back(v.lo + Vec{float(x) + .5f, float(y) + .5f, float(z) + .5f} * v.cell);
	return cache.emplace(id, SdfFitPoints(points)).first->second;
}

// ガラクタ合体はスライムの型 (DesignSlimeForm) で作る。姿の型紙 (特別な形) はまだ使わない。
// 比べる用: --craft-shape-motif なら前の作り方 (姿の型紙に当てはめ、無ければ土台に物を並べる)。--craft-shape-f3・h3・f2・legacy も前の作り方
static bool CraftSlimeShapes() {
	static const bool slime = [] {
		const wchar_t* line = GetCommandLineW();
		for (const wchar_t* flag :
		     {L"--craft-shape-motif", L"--craft-shape-f3", L"--craft-shape-h3", L"--craft-shape-f2",
		      L"--craft-shape-legacy"})
			if (wcsstr(line, flag))
				return false;
		return true;
	}();
	return slime;
}

// 武器の形を作る (同じ材料の並びなら前に作った形を使う)。形の番号を返す
// 3 つの物をそれぞれなめらかな基本形 1 つに置きかえ、本体・前・左右 (鏡で 2 つ) に置いて、なめらかにつなぐ。
// 体積をそろえたあとで細すぎる部品は太らせ、置き直してもう一度作る (太さの下限 CraftMinThick)
// 3 つの物を姿の型紙に当てはめる (形を作るときと、作る画面の名前・枠の名前で同じ物を使う)。
// 同じ点のときは物の id から作った決まった数で選ぶので、同じ組み合わせはいつも同じ姿になる
MotifChoice ChronoSystem::WeaponMotif(const BattleWeapon& w) {
	if (w.filled < 1 || CraftSlimeShapes() || wcsstr(GetCommandLineW(), L"--craft-shape-f3"))
		return {};
	std::array<MotifItem, 3> items;
	uint32_t seed = 0;
	for (int i = 0; i < w.filled; ++i) {
		const ItemProfile* profile = ItemProfileOf(w.ids[size_t(i)]);
		if (!profile)
			return {};
		items[size_t(i)] = PrepareMotifItem(Motifs(), *profile, FuseTraitsOf(w.actions[size_t(i)], w.big[size_t(i)]));
		for (char ch : w.ids[size_t(i)])
			seed = seed * 31 + uint8_t(ch);
	}
	return ChooseMotif(
	    Motifs(), {&items[0], w.filled > 1 ? &items[1] : nullptr, w.filled > 2 ? &items[2] : nullptr},
	    MotifHash(seed, 7));
}

// 姿の名前: 型紙の name_format の {枠の名前} を、その枠に入った物の名前にする (空いた枠は本体の物の名前)。型紙なしは空
std::string ChronoSystem::WeaponMotifName(const BattleWeapon& w, const MotifChoice& c) {
	if (c.motif < 0 || w.filled < 1)
		return {};
	const auto& m = Motifs()[size_t(c.motif)];
	std::string name = m.nameFormat;
	for (size_t s = 0; s < m.slots.size(); ++s) {
		const std::string key = "{" + m.slots[s].name + "}";
		const size_t at = name.find(key);
		if (at == std::string::npos)
			continue;
		std::string fill = NameOf(w.ids[0]);
		for (int i = 0; i < w.filled; ++i)
			if (c.slotOf[size_t(i)] == int(s))
				fill = NameOf(w.ids[size_t(i)]);
		name.replace(at, key.size(), fill);
	}
	return name;
}

int ChronoSystem::BuildWeaponShape(const BattleWeapon& w) {
	if (w.filled <= 0)
		return 0;
	std::string key = "sdf|";
	for (int i = 0; i < w.filled; ++i)
		key += w.ids[size_t(i)] + "|";
	// (比べる用: --craft-shape-legacy なら F1 までの作り方、--craft-shape-f2 なら F2 の作り方 (物の形をそのまま本体・前・左右に))
	static const bool legacy = wcsstr(GetCommandLineW(), L"--craft-shape-legacy") != nullptr,
	                  f2 = wcsstr(GetCommandLineW(), L"--craft-shape-f2") != nullptr,
	                  f3 = wcsstr(GetCommandLineW(), L"--craft-shape-f3") != nullptr,
	                  h3 = wcsstr(GetCommandLineW(), L"--craft-shape-h3") != nullptr, slime = CraftSlimeShapes();
	if (legacy)
		key = "voxel|" + key.substr(4);
	else if (!f2)
		key = (slime ? "slime|" : f3 ? "grammar|" : h3 ? "motif|" : "socket|") + key.substr(4);
	auto& grids = WeaponShapeGrids();
	for (size_t i = 0; i < grids.size(); ++i)
		if (grids[i].key == key)
			return WeaponShapeFirst + int(i);
	if (legacy) {
		WeaponShapeGrid g = BuildVoxelUnionShape(w.ids, w.filled);
		g.key = key;
		grids.push_back(std::move(g));
		return WeaponShapeFirst + int(grids.size()) - 1;
	}
	// (F3) 性質から型と部品を組み立てる。体積をそろえた倍率で太さの下限を決め直し、落ち着くまで作り直す
	if (!f2) {
		ShapeDesignInput in;
		in.lv = FuseLevelsOf(w.actions, w.filled, w.big);
		in.body = CraftItemPart(w.ids[0]);
		// (調整用: --shape-part-scale= と --shape-overlap= で部品の大きさと重なりを試せる)
		{
			static const float partScale = [] {
				const wchar_t* at = wcsstr(GetCommandLineW(), L"--shape-part-scale=");
				return at ? float(_wtof(at + 19)) : ShapePartScale;
			}();
			static const float overlap = [] {
				const wchar_t* at = wcsstr(GetCommandLineW(), L"--shape-overlap=");
				return at ? float(_wtof(at + 16)) : ShapeOverlap;
			}();
			in.partScale = partScale;
			in.overlap = overlap;
		}
		for (int i = w.filled; i-- > 0;)
			for (FuseTrait t : FuseTraitsOf(w.actions[size_t(i)], w.big[size_t(i)]))
				if (t != FuseTrait::Count)
					in.owner[size_t(t)] = i + 1;
		// (H3) 3 つの物を姿の型紙に当てはめる。当てはまる型紙が無ければ (と --craft-shape-f3 のとき)、性質から型と部品を組み立てる (F3)
		const Motif* motif = nullptr;
		MotifChoice choice;
		std::array<const ItemProfile*, 3> profiles{};
		// (作る画面で 1 つ目・2 つ目まで入れたときも、同じ型紙の作り方で形を作る。そろっていない物は nullptr)
		if (!f3 && !slime && w.filled >= 1) {
			bool ok = true;
			for (int i = 0; i < w.filled && ok; ++i) {
				profiles[size_t(i)] = ItemProfileOf(w.ids[size_t(i)]);
				ok = profiles[size_t(i)] != nullptr;
			}
			if (ok) {
				choice = WeaponMotif(w);
				if (choice.motif >= 0)
					motif = &Motifs()[size_t(choice.motif)];
			}
		}
		float minHalf = 0, k = 1;
		std::vector<SdfPart> parts;
		WeaponShapeGrid g;
		std::array<const ItemProfile*, 3> use = profiles;
		// (J2) 土台に物を並べる作り方 (--craft-shape-h3 なら H3 の、物を枠に置く作り方)。配慮の物は置かない
		std::array<const ItemProfile*, 3> socketItems = profiles;
		for (int i = 0; i < 3; ++i)
			if (socketItems[size_t(i)] &&
			    std::find(socketItems[size_t(i)]->tags.begin(), socketItems[size_t(i)]->tags.end(), "配慮") !=
			        socketItems[size_t(i)]->tags.end())
				socketItems[size_t(i)] = nullptr;
		if (socketItems[0] == nullptr)
			socketItems[0] = profiles[0];
		std::vector<MotifModel> models;
		// (ガラクタ合体のスライムの型。確かめ用: --slime-form=N で型を決める)
		Vec slimeEye{};
		std::vector<SlimeSocket> slimeSockets;
		// (組み立てキットの部品があれば、そのキットの型。そろえた部品だけ付く)
		SlimeForm slimeForm = ChooseSlimeForm(in.lv);
		int kitMask = 7;
		const int kit = CraftKitOf(w.ids.data(), w.filled, kitMask);
		if (kit >= 0)
			slimeForm = CraftKits[size_t(kit)].form;
		else
			kitMask = 7;
		if (const wchar_t* at = wcsstr(GetCommandLineW(), L"--slime-form=")) {
			slimeForm = SlimeForm(std::clamp(_wtoi(at + 13), 0, int(SlimeForm::Count) - 1));
			if (kit < 0 || CraftKits[size_t(kit)].form != slimeForm)
				kitMask = 7;
		}
		// (ドラゴンと、本体の部品がある乗り物は大きな型: 量を多めに)
		const float volumeScale = !slime                           ? 1.f
		                          : slimeForm == SlimeForm::Dragon ? CraftDragonVolume
		                          : (slimeForm == SlimeForm::Plane && (kitMask & 4)) ||
		                                  (slimeForm == SlimeForm::FireTruck && (kitMask & 2)) ||
		                                  slimeForm >= SlimeForm::Rocket
		                              ? CraftKitVolume
		                              : 1.f;
		auto build = [&] {
			minHalf = 0;
			k = 1;
			for (int pass = 0; pass < 4; ++pass) {
				parts = !motif ? (slime ? DesignSlimeForm(slimeForm, minHalf, &slimeEye, kitMask, &slimeSockets)
				                        : DesignWeaponShape(in, minHalf))

				        : h3 ? BuildMotifParts(*motif, choice, use, minHalf)
				             : BuildSocketParts(*motif, socketItems, minHalf, &models);
				int count = 0;
				g = RasterizeParts(parts, key, count);
				const float longest = float(std::max({g.nx, g.ny, g.nz})) * g.cell;
				const float volume = std::max(1e-4f, float(count) * g.cell * g.cell * g.cell);
				const float target = CraftShapeVolume * volumeScale;
				k = std::min(
				    std::cbrt(target / volume),
				    (slime ? CraftSlimeLongest : CraftShapeLongest) / std::max(longest, 1e-3f));

				const float want = CraftMinThick * .5f / k;
				if (std::abs(want - minHalf) < .01f * want)
					break;
				minHalf = want;
			}
		};
		build();
		// (確認用: --craft-shape-dump なら倍率と太さの下限 (設計の長さ) を tests/out/craft-shape.txt に足す)
		if (wcsstr(GetCommandLineW(), L"--craft-shape-dump")) {
			std::ofstream dbg("tests/out/craft-shape.txt", std::ios::app);
			dbg << key << " form=" << int(slimeForm) << " kit=" << kitMask << " k=" << k << " minHalf=" << minHalf
			    << std::endl;
		}
		// (H3) 形の決まりの確かめ: 物の形そのものには細い所 (急須の注ぎ口・竹とんぼの軸) があるので、作ったあとで測り、
		// 細い柱が突き出していたら、後ろの物から順に、その枠をスライムだけの形にして作り直す。それでも残れば型紙を使わない (F3 の作り方)
		if (motif) {
			auto pillar = [&] {
				WeaponShapeVoxels v{g.nx, g.ny, g.nz, g.cell * k, &g.fill, nullptr};
				return MeasureWeaponShape(v).Has(WeaponShapeIssue::Pillar);
			};
			int drops = 0;
			// (J2 の土台は決まった形なので、柱は tests の全部の土台の確かめで防ぐ。並べる物はモデルで、面に沿って寝かせる)
			for (int i = 3; h3 && i-- > 0 && pillar();) {
				if (!use[size_t(i)] || choice.slotOf[size_t(i)] < 0)
					continue;
				use[size_t(i)] = nullptr;
				++drops;
				build();
			}
			if (pillar()) {
				motif = nullptr;
				build();
			} else {
				g.motif = motif->name;
				g.motifDrops = drops;
			}
			// (確認用: --motif-debug で部品の並びを tests/out/motifs/parts.txt に足す)
			if (wcsstr(GetCommandLineW(), L"--motif-debug")) {
				std::ofstream dbg("tests/out/motifs/parts.txt", std::ios::app);
				dbg << key << " motif=" << (motif ? motif->name : std::string("-")) << " k=" << k
				    << " minHalf=" << minHalf << " slots=" << choice.slotOf[0] << "," << choice.slotOf[1] << ","
				    << choice.slotOf[2] << '\n';
				for (const auto& s : parts)
					dbg << "  kind=" << int(s.kind) << " part=" << s.part << " field=" << s.field
					    << " scale=" << s.scale << " c=" << s.center.x << "," << s.center.y << "," << s.center.z
					    << " half=" << s.half.x << "," << s.half.y << "," << s.half.z << " stretch=" << s.stretch.x
					    << "," << s.stretch.y << "," << s.stretch.z << " mirror=" << s.mirror << '\n';
			}
		}
		g.lo = g.lo * k;
		g.cell *= k;
		// (J2) 並べる本物のモデル (形の座標に直す)
		g.models.clear();
		if (motif && !h3)
			for (const auto& m : models)
				g.models.push_back(
				    {uint8_t(m.item), m.pos * k, m.axes, m.scale * k, m.mirrored, m.emblem, m.spin, m.pivot * k,
				     m.radius * k});
		const Vec glo = g.lo, ghi = g.lo + Vec{float(g.nx), float(g.ny), float(g.nz)} * g.cell;
		// (F5) 部品ごとの動きと支点 (形の座標に直す)
		g.pieces.clear();
		for (const auto& s : parts)
			g.pieces.push_back({uint8_t(s.motion), s.pivot * k});
		g.bounds = {std::max(std::abs(glo.x), std::abs(ghi.x)), ghi.y, std::max(std::abs(glo.z), std::abs(ghi.z))};
		const auto& b = parts[0];
		const Vec e = SdfExtent(b);
		g.core = {Vec{0, b.center.y * k, 0}, std::clamp(std::min({e.x, e.y, e.z}) * k * .9f, .35f, 1.6f)};
		// 目の所: 本体 (最初の部品) の真ん中より、本体の高さの 3 割上
		g.eye = (slime ? slimeEye : Vec{0, b.center.y + e.y * .3f, b.center.z}) * k;
		g.hasEye = true;
		g.mouth = slime && slimeForm == SlimeForm::Monster;
		g.density = volumeScale >= CraftKitVolume ? 1 / volumeScale : 1.f;

		// (F4) 材料の物を浮かべる所: 本体の物は体の真ん中。ほかの物は、その物が持ってきた性質の部品 (左右に 2 つある部品は右) の真ん中。
		// 部品を持たない物 (性質の無い物) は、体の中の上の前・下の後ろに小さく
		const float bodyFit = std::min({e.x, e.y, e.z});
		g.anchors = w.filled;
		for (int i = 0; i < w.filled; ++i) {
			const int owner = i + 1;
			const SdfPart* own = nullptr;
			// (型紙のときは、その物がなった部品 (どの枠でも)。枠に入らなかった物は体の中に小さく)
			if (motif) {
				for (const auto& s : parts)
					if (s.part == owner) {
						own = &s;
						break;
					}
				const Vec off = i == 1 ? Vec{0, e.y * .4f, e.z * .35f} : Vec{0, -e.y * .35f, -e.z * .35f};
				const Vec oe = own ? SdfExtent(*own) : Vec{};
				g.anchor[size_t(i)] = own ? own->center * k : (b.center + (i == 0 ? Vec{} : off)) * k;
				g.anchorFit[size_t(i)] = own ? std::min({oe.x, oe.y, oe.z}) * k * .8f : bodyFit * k * .4f;
				continue;
			}
			if (i > 0)
				for (size_t p = 1; p < parts.size(); ++p)
					if (parts[p].part == owner) {
						own = &parts[p];
						break;
					}
			if (i == 0) {
				g.anchor[0] = b.center * k;
				g.anchorFit[0] = bodyFit * k * .7f;
			} else if (own) {
				const Vec oe = SdfExtent(*own);
				g.anchor[size_t(i)] = own->center * k;
				g.anchorFit[size_t(i)] = std::min({oe.x, oe.y, oe.z}) * k * .85f;
			} else {
				const Vec off = i == 1 ? Vec{0, e.y * .4f, e.z * .35f} : Vec{0, -e.y * .35f, -e.z * .35f};
				g.anchor[size_t(i)] = (b.center + off) * k;
				g.anchorFit[size_t(i)] = bodyFit * k * .4f;
			}
		}
		// (スライムの型) 吸収した物を形の一部にする: 型の「物を置く所」に物のモデルを置き、その部品といっしょに動かす。
		// 組み立てキットの部品の物は、その部品の所 (タイヤの所・翼の所など。左右の所は鏡にも)。ほかの物は、どの物でもの所に順に。
		// 置いた物は体の中に浮かべない。置く所の無い物は今までどおり浮かぶ
		if (slime && !motif) {
			g.models.clear();
			const int kitIndex = kit >= 0 && CraftKits[size_t(kit)].form == slimeForm ? kit : -1;
			std::vector<const SlimeSocket*> generic;
			for (const auto& s : slimeSockets)
				if (s.kitPart < 0)
					generic.push_back(&s);
			size_t next = 0;
			std::array<bool, 3> kitUsed{};
			for (int i = 0; i < w.filled; ++i) {
				const ItemProfile* prof = ItemProfileOf(w.ids[size_t(i)]);
				if (!prof)
					continue;
				int kitPart = -1;
				if (kitIndex >= 0)
					for (int j = 0; j < 3; ++j)
						if (w.ids[size_t(i)] == CraftKits[size_t(kitIndex)].parts[size_t(j)] && !kitUsed[size_t(j)])
							kitPart = j;
				std::vector<const SlimeSocket*> spots;
				if (kitPart >= 0) {
					kitUsed[size_t(kitPart)] = true;
					for (const auto& s : slimeSockets)
						if (s.kitPart == kitPart)
							spots.push_back(&s);
				}
				if (spots.empty() && next < generic.size())
					spots.push_back(generic[next++]);
				for (const SlimeSocket* s : spots) {
					WeaponShapeGrid::Model m;
					m.item = uint8_t(i);
					m.pos = s->pos * k;
					m.scale = s->size * k;
					m.piece = s->piece;
					if (s->fixed) {
						m.axes = s->axes;
						m.raw = true;
						m.at = s->at;
					} else {
						m.axes = MotifShapeDetail::ItemAxes(
						    prof->size, prof->shape == ItemShapeClass::Long, prof->Has(ItemUpright), s->normal,
						    s->along, s->along);
						// (かさばる物 (積み木) は小さめ、細い物 (鉛筆) は大きめに: 体を隠さず、どの物も同じくらい見えるように)
						const Vec h = prof->size;
						const float bulk = std::cbrt(std::max(1e-4f, h.x * h.y * h.z));
						m.scale *= .75f / std::sqrt(std::max(.55f, bulk));
					}
					if (s->roll) {
						m.spin = true;
						m.pivot = m.pos;
						m.radius = s->size * k;
					}
					g.models.push_back(m);
					// (左の鏡: 前後の軸のまわりに半回転して置く (鏡にすると裏返しの面になるので、回して左へ向ける))
					if (s->mirror) {
						WeaponShapeGrid::Model l = m;
						l.pos.x = -l.pos.x;
						l.pivot.x = -l.pivot.x;
						for (auto& a : l.axes)
							a = {-a.x, -a.y, a.z};
						g.models.push_back(l);
					}
				}
				if (!spots.empty())
					g.anchorFit[size_t(i)] = 0;
			}
		}
		grids.push_back(std::move(g));
		return WeaponShapeFirst + int(grids.size()) - 1;
	}
	// 部品の大きさ (一番長い向きの半分): 本体 0.5・前 0.5 x CraftFrontScale・左右 0.5 x CraftSideScale
	std::vector<SdfPart> parts;
	for (int i = 0; i < w.filled; ++i) {
		SdfPart s = CraftItemPart(w.ids[size_t(i)]);
		const float size = .5f * CraftBaseSize * (i == 0 ? 1.f : i == 1 ? CraftFrontScale : CraftSideScale);
		s.half = s.half * size;
		s.round *= size;
		s.part = i + 1;
		s.mirror = i == 2;
		// 向き: 本体と左右の部品は立てる (一番長い向きを上、2 番目を左右、一番短い向きを前後)。ゲームのカメラは後ろの少し上から見るので、
		// 寝かせると平たい丸にしか見えない。前の部品は一番長い向きを前に向ける (鼻先・砲身)
		if (i != 1)
			s.axes = {Vec{1, 0, 0}, Vec{0, 0, 1}, Vec{0, 1, 0}};
		parts.push_back(s);
	}
	// 部品の、ワールドの向きごとの半分の大きさ (向きは軸の入れかえだけなので、そのまま足せる)
	auto extent = [](const SdfPart& s) {
		Vec e{};
		for (int k = 0; k < 3; ++k) {
			const Vec a = s.axes[size_t(k)];
			const float h = k == 0 ? s.half.x : k == 1 ? s.half.y : s.half.z;
			e = e + Vec{std::abs(a.x) * h, std::abs(a.y) * h, std::abs(a.z) * h};
		}
		return e;
	};
	// 置き方: 本体は真ん中で床に乗せる。前の部品は本体の前に少し重ね、本体の真ん中より上。左右の部品は本体の横に少し重ね、少し後ろ
	auto layout = [&] {
		const Vec b = extent(parts[0]);
		parts[0].center = {0, b.y, 0};
		if (parts.size() > 1) {
			auto& f = parts[1];
			const Vec e = extent(f);
			f.center = {0, std::max(e.y, b.y * (1 + CraftFrontLift)), b.z + e.z * (1 - 2 * CraftOverlap)};
		}
		if (parts.size() > 2) {
			auto& s = parts[2];
			const Vec e = extent(s);
			s.center = {
			    b.x + e.x * (1 - 2 * CraftOverlap), std::max(e.y, b.y * CraftSideHeight * 2), -b.z * CraftSideBack};
		}
	};
	layout();
	WeaponShapeGrid g;
	float k = 1;
	for (int pass = 0; pass < 4; ++pass) {
		// 範囲 (鏡の部品も入れる)
		Vec lo{1e9f, 0, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
		for (const auto& s : parts) {
			const float r = std::max({s.half.x, s.half.y, s.half.z}) + CraftBlend;
			for (float m : {1.f, -1.f}) {
				if (m < 0 && !s.mirror)
					continue;
				lo = {
				    std::min(lo.x, s.center.x * m - r), std::min(lo.y, s.center.y - r), std::min(lo.z, s.center.z - r)};
				hi = {
				    std::max(hi.x, s.center.x * m + r), std::max(hi.y, s.center.y + r), std::max(hi.z, s.center.z + r)};
			}
		}
		lo.y = std::max(lo.y, 0.f);
		const Vec size = hi - lo;
		g = WeaponShapeGrid{};
		g.key = key;
		g.cell = std::max({size.x, size.y, size.z}) / float(CraftShapeCells);
		g.lo = lo;
		g.nx = int(std::ceil(size.x / g.cell)) + 1;
		g.ny = int(std::ceil(size.y / g.cell)) + 1;
		g.nz = int(std::ceil(size.z / g.cell)) + 1;
		g.fill.assign(size_t(g.nx * g.ny * g.nz), 0);
		g.part.assign(g.fill.size(), 0);
		int count = 0;
		for (int z = 0; z < g.nz; ++z)
			for (int y = 0; y < g.ny; ++y)
				for (int x = 0; x < g.nx; ++x) {
					const Vec p = g.lo + Vec{float(x) + .5f, float(y) + .5f, float(z) + .5f} * g.cell;
					int owner = 0;
					if (SdfShapeDistance(parts, p, CraftBlend, &owner) < 0) {
						const size_t i = size_t((z * g.ny + y) * g.nx + x);
						g.fill[i] = 1;
						g.part[i] = uint8_t(owner);
						++count;
					}
				}
		// 体積をそろえる倍率 (長い形は長さ 9.5 まで)
		const float volume = std::max(1e-4f, float(count) * g.cell * g.cell * g.cell);
		k = std::min(
		    std::cbrt(CraftShapeVolume / volume), CraftShapeLongest / std::max({size.x, size.y, size.z, 1e-3f}));
		// 細すぎる部品を太らせて、もう一度 (太らせる所がなければ終わり)
		const float floor = CraftMinThick * .5f / k;
		bool grew = false;
		for (auto& s : parts) {
			if (s.half.x < floor) {
				s.half.x = floor;
				grew = true;
			}
			if (s.half.y < floor) {
				s.half.y = floor;
				grew = true;
			}
			if (s.half.z < floor) {
				s.half.z = floor;
				grew = true;
			}
			s.round = std::max(s.round, std::min(s.half.y, s.half.x) * .6f);
		}
		if (!grew)
			break;
		layout();
	}
	g.lo = g.lo * k;
	g.cell *= k;
	const Vec glo = g.lo, ghi = g.lo + Vec{float(g.nx), float(g.ny), float(g.nz)} * g.cell;
	g.bounds = {std::max(std::abs(glo.x), std::abs(ghi.x)), ghi.y, std::max(std::abs(glo.z), std::abs(ghi.z))};
	const auto& b = parts[0];
	g.core = {Vec{0, b.center.y * k, 0}, std::clamp(std::min({b.half.x, b.half.y, b.half.z}) * k * .9f, .35f, 1.6f)};
	grids.push_back(std::move(g));
	return WeaponShapeFirst + int(grids.size()) - 1;
}

} // namespace Game
