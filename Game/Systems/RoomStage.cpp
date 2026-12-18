// RoomStage.cpp
// 吸収モードの部屋のステージ (ChronoSystem の一部)。大きくなるほど行ける場所が広がる。
// ベッドの下から始まり、8cm まで育つと出口の収納ケース (ベッドの下から見て前の右端。ほかは跳び越えられない本の壁) を段差ジャンプで越えて子ども部屋へ出られる。奥の和室へは入口から入れる。
// 物は実寸 (1cm = 1.2 単位) のローポリのモデルで、関連する物はセットにして置く。
// モデルは scripts/lowpoly/build_lowpoly.py で作り、高い場所の高さは Game/Chrono/RoomRules.h に置く
#include "RoomStageShared.h"

namespace Game {

using namespace CityParts;
namespace {
// ベッドの枠の下の面の高さ (bed.obj の枠)
constexpr float kBedFrameBottom = 29;
// 和室の入口
constexpr float kDoors[][2] = {{20, 80}, {220, 280}};
// ベッドの下を囲む本の壁: 前の列 (出口の収納ケースの左) と右の列。飲めず、跳び越えもできない。
// 3 つ目は左の端の通路を仕切る本の列 (Chrono::RoomTutorialPartition*)。奥だけが開いていて、通路をまっすぐ奥まで進み、
// 突き当たりで向きを変えないと先へ行けない
constexpr CityRect kBookWalls[] = {
    {-300, -192, Chrono::RoomExitX0, -180},
    {-72, -300, -60, -192},
    {Chrono::RoomTutorialPartitionX0, Chrono::RoomTutorialPartitionZ0, Chrono::RoomTutorialPartitionX0 + 12, -192}};
// 飲めない家具の足元: おもちゃ箱・椅子・本棚・間の壁・ベッドの下の本の壁
const std::vector<CityRect>& RoomLots() {
	static const std::vector<CityRect> lots{
	    {-268, -44, -196, 4},
	    {211, -219, 259, -171},
	    {264, -110, 300, -10},
	    {-300, kWallZ, kDoors[0][0], kWallZ + kWallDepth},
	    {kDoors[0][1], kWallZ, kDoors[1][0], kWallZ + kWallDepth},
	    {kDoors[1][1], kWallZ, 300, kWallZ + kWallDepth},
	    kBookWalls[0],
	    kBookWalls[1],
	    kBookWalls[2]};
	return lots;
}
} // namespace
// 記録に使う区画の番号: 部屋は 0 ベッドの下・1 床・2 和室・3 高い場所、坂の町は高さで分けた区画の番号
int ChronoSystem::DevourAreaAt(V p) const {
	if (CurrentDevourStage().map == "slope")
		return Chrono::SlopeAreaAt(p);
	if (Chrono::RoomGround(p) > 1)
		return 3;
	return p.x < kBedX && p.z < kBedZ ? 0 : p.z > kWallZ + kWallDepth * .5f ? 2 : 1;
}
// ローポリのモデルを読み、大きさの範囲を求める (同じモデルは使い回す)
const LowModel& ChronoSystem::LowModelOf(const std::string& id) {
	auto found = lowModels_.find(id);
	if (found != lowModels_.end())
		return found->second;
	auto* render = Engine::Renderer::GetInstance();
	LowModel m;
	m.mesh = render->LoadObjMesh("Resources/Models/Lowpoly/" + id + ".obj");
	auto* source = render->GetModel(m.mesh);
	if (!source)
		throw std::runtime_error("missing lowpoly model: " + id);
	m.lo = {1e9f, 1e9f, 1e9f};
	m.hi = {-1e9f, -1e9f, -1e9f};
	const auto& data = source->GetData();
	for (const auto& v : data.vertices) {
		m.lo = {std::min(m.lo.x, v.position.x), std::min(m.lo.y, v.position.y), std::min(m.lo.z, v.position.z)};
		m.hi = {std::max(m.hi.x, v.position.x), std::max(m.hi.y, v.position.y), std::max(m.hi.z, v.position.z)};
	}
	// つながった部分 (脚・板など) ごとの範囲: 面でつながった頂点をまとめる。面ごとに分かれた同じ位置の頂点は同じ点とする
	{
		const size_t n = data.vertices.size();
		std::vector<uint32_t> parent(n);
		for (size_t i = 0; i < n; ++i)
			parent[i] = uint32_t(i);
		auto find = [&](uint32_t a) {
			while (parent[a] != a)
				a = parent[a] = parent[parent[a]];
			return a;
		};
		auto unite = [&](uint32_t a, uint32_t b) { parent[find(a)] = find(b); };
		std::map<std::tuple<int, int, int>, uint32_t> same;
		for (size_t i = 0; i < n; ++i) {
			const auto& p = data.vertices[i].position;
			auto key =
			    std::make_tuple(int(std::lround(p.x * 100)), int(std::lround(p.y * 100)), int(std::lround(p.z * 100)));
			auto [match, added] = same.emplace(key, uint32_t(i));
			if (!added)
				unite(uint32_t(i), match->second);
		}
		if (data.indices.empty()) {
			for (size_t i = 0; i + 2 < n; i += 3) {
				unite(uint32_t(i), uint32_t(i + 1));
				unite(uint32_t(i), uint32_t(i + 2));
			}
		} else
			for (size_t k = 0; k + 2 < data.indices.size(); k += 3) {
				unite(data.indices[k], data.indices[k + 1]);
				unite(data.indices[k], data.indices[k + 2]);
			}
		std::map<uint32_t, std::array<V, 2>> boxes;
		for (size_t i = 0; i < n; ++i) {
			const auto& p = data.vertices[i].position;
			const V at{p.x, p.y, p.z};
			auto [box, added] = boxes.emplace(find(uint32_t(i)), std::array<V, 2>{at, at});
			if (!added) {
				auto& b = box->second;
				b[0] = {std::min(b[0].x, at.x), std::min(b[0].y, at.y), std::min(b[0].z, at.z)};
				b[1] = {std::max(b[1].x, at.x), std::max(b[1].y, at.y), std::max(b[1].z, at.z)};
			}
		}
		for (const auto& [root, box] : boxes)
			m.pieces.push_back(box);
	}
	// 地面に触れる部分: 一番下から少し (高さの 12%、10〜60cm) までの頂点を、その高さの中の辺でつながった塊に分ける。
	// 鳥居の 2 本の柱は上の笠木でつながっていても、下の方では別の塊になる。木は幹だけ、電柱は柱だけが残る
	{
		const size_t n = data.vertices.size();
		const float top = m.lo.y + std::clamp((m.hi.y - m.lo.y) * .12f, 10.f, 60.f);
		std::vector<uint32_t> parent(n);
		for (size_t i = 0; i < n; ++i)
			parent[i] = uint32_t(i);
		auto low = [&](uint32_t a) { return data.vertices[a].position.y <= top; };
		auto find = [&](uint32_t a) {
			while (parent[a] != a)
				a = parent[a] = parent[parent[a]];
			return a;
		};
		auto unite = [&](uint32_t a, uint32_t b) {
			if (low(a) && low(b))
				parent[find(a)] = find(b);
		};
		std::map<std::tuple<int, int, int>, uint32_t> same;
		for (size_t i = 0; i < n; ++i) {
			const auto& p = data.vertices[i].position;
			auto key =
			    std::make_tuple(int(std::lround(p.x * 100)), int(std::lround(p.y * 100)), int(std::lround(p.z * 100)));
			auto [match, added] = same.emplace(key, uint32_t(i));
			if (!added)
				unite(uint32_t(i), match->second);
		}
		auto face = [&](uint32_t a, uint32_t b, uint32_t c) {
			unite(a, b);
			unite(b, c);
			unite(a, c);
		};
		if (data.indices.empty()) {
			for (size_t i = 0; i + 2 < n; i += 3)
				face(uint32_t(i), uint32_t(i + 1), uint32_t(i + 2));
		} else
			for (size_t k = 0; k + 2 < data.indices.size(); k += 3)
				face(data.indices[k], data.indices[k + 1], data.indices[k + 2]);
		std::map<uint32_t, std::array<V, 2>> boxes;
		for (size_t i = 0; i < n; ++i) {
			if (!low(uint32_t(i)))
				continue;
			const auto& p = data.vertices[i].position;
			const V at{p.x, p.y, p.z};
			auto [box, added] = boxes.emplace(find(uint32_t(i)), std::array<V, 2>{at, at});
			if (!added) {
				auto& b = box->second;
				b[0] = {std::min(b[0].x, at.x), std::min(b[0].y, at.y), std::min(b[0].z, at.z)};
				b[1] = {std::max(b[1].x, at.x), std::max(b[1].y, at.y), std::max(b[1].z, at.z)};
			}
		}
		for (const auto& [root, box] : boxes)
			m.feet.push_back(box);
		// 上から見て重なる塊 (柱の外側と内側の面など) は 1 つにまとめる
		for (bool merged = true; merged;) {
			merged = false;
			for (size_t i = 0; i < m.feet.size() && !merged; ++i)
				for (size_t j = i + 1; j < m.feet.size(); ++j) {
					auto& a = m.feet[i];
					const auto& b = m.feet[j];
					if (a[0].x > b[1].x + 2 || b[0].x > a[1].x + 2 || a[0].z > b[1].z + 2 || b[0].z > a[1].z + 2)
						continue;
					a[0] = {std::min(a[0].x, b[0].x), std::min(a[0].y, b[0].y), std::min(a[0].z, b[0].z)};
					a[1] = {std::max(a[1].x, b[1].x), std::max(a[1].y, b[1].y), std::max(a[1].z, b[1].z)};
					m.feet.erase(m.feet.begin() + ptrdiff_t(j));
					merged = true;
					break;
				}
		}
	}
	return lowModels_.emplace(id, m).first->second;
}
// 置いた物の細い部分 (上から見た広さがモデル全体の 4 分の 1 より狭い部分: 脚・頭の板・背の板など) を、カメラを遮る判定に加える。
// ベッドや机は上に乗れるように判定の箱を天板だけにしているので、脚の間にカメラが入ると脚が消えず、体が見えなくなっていた
void ChronoSystem::AddThinOccluderParts(
    entt::registry& r, entt::entity e, const std::string& id, V at, float scale, float yaw) {
	auto* occluder = r.try_get<CameraOccluder>(e);
	if (!occluder)
		return;
	const auto& m = LowModelOf(id);
	const float whole = std::max((m.hi.x - m.lo.x) * (m.hi.z - m.lo.z), 1e-4f), cs = std::cos(yaw), sn = std::sin(yaw);
	for (const auto& piece : m.pieces) {
		const V size = (piece[1] - piece[0]) * scale;
		if (size.x * size.z / (scale * scale) >= whole * .25f || size.y < 1)
			continue;
		// モデルの座標から部屋の座標へ (足元を床に合わせ、向きに合わせて回す)
		const V mid = (piece[0] + piece[1]) * (.5f * scale);
		occluder->parts.push_back(
		    {at + V{mid.x * cs + mid.z * sn, mid.y - m.lo.y * scale, -mid.x * sn + mid.z * cs},
		     V{std::abs(cs) * size.x + std::abs(sn) * size.z, size.y, std::abs(sn) * size.x + std::abs(cs) * size.z}});
	}
}
// 上から見た長い辺が width になる拡大率
float ChronoSystem::LowScaleFor(const std::string& id, float width) {
	const auto& m = LowModelOf(id);
	return width / std::max({m.hi.x - m.lo.x, m.hi.z - m.lo.z, .001f});
}
// モデルを置く準備: 色の画像と平らな材質 (ステージを作るたびに読み直す)
void ChronoSystem::BeginLowProps(float occludeHeight) {
	auto* render = Engine::Renderer::GetInstance();
	lowModels_.clear();
	lowOcclude_ = occludeHeight;
	devourMovers_.clear();
	gimmicks_.clear();
	gimmickSigns_.clear();
	devourSpills_.clear();
	wireNodes_.clear();
	wireEdges_.clear();
	townSolids_.clear();
	lowPalette_ = render->LoadTexture2D("Resources/Textures/Lowpoly/palette.png");
	lowFeet_ = false;
	render->LoadTexture2D("Resources/Textures/UI/Comic/atlas.png");
	lowMaps_ = {render->LoadTexture2D("Resources/Textures/PBR/NeutralNormal.png", false), white_, white_};
}
// モデルを 1 つ置く。at はモデルの原点の足元、scale は 1cm の大きさ、fill が 0 なら飲めない家具、tilt は倒す角度
entt::entity ChronoSystem::LowProp(
    entt::registry& r, const std::string& id, V at, float scale, float yaw, float fill, Engine::Vector4 tint,
    float tilt) {
	const auto& m = LowModelOf(id);
	V size = (m.hi - m.lo) * scale, mid = (m.lo + m.hi) * .5f;
	float width = std::max(size.x, size.z), height = size.y, cs = std::cos(yaw), sn = std::sin(yaw);
	auto e = r.create();
	r.emplace<NameComponent>(e, "Chrono Lowpoly " + id);
	auto& t = r.emplace<TransformComponent>(e);
	t.scale = Write(V{scale, scale, scale});
	t.rotate = Write(V{tilt, yaw, 0});
	t.translate = Write(V{at.x, at.y - m.lo.y * scale, at.z});
	auto& mr = r.emplace<MeshRendererComponent>(e);
	mr.modelHandle = m.mesh;
	mr.textureHandle = lowPalette_;
	mr.extraTextureHandles = lowMaps_;
	mr.shaderName = "LowpolySurface";
	mr.useCubemap = false;
	mr.color = {tint.x, tint.y, tint.z, tint.w};
	// 上から見た見た目の中心 (モデルの原点からずれている物がある)
	V offset{(mid.x * cs + mid.z * sn) * scale, 0, (-mid.x * sn + mid.z * cs) * scale},
	    center = at + offset + V{0, height * .5f, 0};
	// カメラとの間に入った物は全体を薄くする (小さな物はそのまま)
	// (判定の範囲は向きに合わせて、物の形に近づける)
	if (height > lowOcclude_)
		r.emplace<CameraOccluder>(
		    e, center,
		    V{std::abs(cs) * size.x + std::abs(sn) * size.z, height, std::abs(sn) * size.x + std::abs(cs) * size.z},
		    1.f);
	if (fill <= 0)
		return e;
	CityPropVisual visual{
	    m.mesh, lowPalette_,     lowMaps_, {scale, scale, scale}, {tilt, yaw, 0}, center - Read(t.translate),
	    height, "LowpolySurface"};
	visual.color = tint;
	// 皮で包む形: 小さな箱に大きな丸みを付けて、物の形に近い丸い皮にする
	V half = size * .5f;
	float round = .8f * std::min({half.x, half.y, half.z});
	visual.half = half - V{round, round, round};
	visual.round = round;
	cityVisuals_[uint32_t(e)] = visual;
	cityProps_.push_back(
	    {e, at + offset + V{0, std::min(1.2f, height * .5f), 0}, 1, 0, LifeMorphItem::None,
	     .5f * std::max(width, height), fill});
	// 飲めないときに体を止める足元 (細長い物も丸で扱う)
	cityProps_.back().foot = .5f * std::sqrt(size.x * size.z);
	cityProps_.back().height = height;
	// 坂の町: 地面に触れる部分ごとの丸で止める。木の枝・電柱の腕木・鳥居の笠木の下は通れ、塀のような細長い物は長さに沿って止める
	if (lowFeet_)
		for (const auto& foot : m.feet) {
			const float sx = (foot[1].x - foot[0].x) * scale, sz = (foot[1].z - foot[0].z) * scale,
			            along = std::max(sx, sz), across = std::min(sx, sz);
			const int count = std::clamp(int(std::lround(along / std::max(across, .5f))), 1, 6);
			const float radius = std::max(.5f * std::max(along / count, across), .3f);
			for (int k = 0; k < count; ++k) {
				const float along01 = (k + .5f) / count - .5f;
				V c = (foot[0] + foot[1]) * .5f;
				if (sx >= sz)
					c.x += along01 * (foot[1].x - foot[0].x);
				else
					c.z += along01 * (foot[1].z - foot[0].z);
				const V d{(c.x * cs + c.z * sn) * scale, 0, (-c.x * sn + c.z * cs) * scale};
				cityProps_.back().feet.push_back({d.x - offset.x, radius, d.z - offset.z});
			}
		}
	return e;
}
// 部屋のギミック: どれも同じ看板と床の輪を目印にし、輪の中で変形キーを押すと動く
void ChronoSystem::BuildRoomGimmicks(entt::registry& r) {
	using namespace Chrono;
	using Chrono::GimmickKind;
	auto* render = Engine::Renderer::GetInstance();
	int seed = 907;
	auto real = [&](const std::string& id, V at, float yaw, float fill, float mult = 1, Engine::Vector4 tint = kPlain,
	                float tilt = 0) { return LowProp(r, id, at, kUnit * mult, yaw, fill, tint, tilt); };
	auto sized = [&](const char* id, V at, float cm, float yaw, float fill, Engine::Vector4 tint = kPlain) {
		return LowProp(r, id, at, LowScaleFor(id, cm * kUnit), yaw, fill, tint, 0);
	};
	auto spin = [&] { return StageNoise(++seed) * 6.283f; };
	// 成功したときにばらまく物 (最初は隠す)
	struct Reward {
		const char* id;
		float low, high;
		Engine::Vector4 tint;
	};
	auto rewards = [&](DevourGimmick& g, V at, std::initializer_list<Reward> kinds, int count) {
		std::vector<Reward> list(kinds);
		for (int i = 0; i < count; ++i) {
			const auto& k = list[size_t(i) % list.size()];
			g.rewards.push_back(
			    uint32_t(sized(k.id, at, k.low + (k.high - k.low) * StageNoise(++seed), spin(), 1, k.tint)));
		}
	};
	// 液体の跡 (床・家具の壁・上の面を通る平らな帯)
	auto streak = [&](const char* name, const std::vector<std::array<V, 2>>& list, Engine::Vector4 color) {
		CityBuilder b;
		for (const auto& box : list)
			b.Box(
			    CityMetal, V{std::min(box[0].x, box[1].x), std::min(box[0].y, box[1].y), std::min(box[0].z, box[1].z)},
			    V{std::max(box[0].x, box[1].x), std::max(box[0].y, box[1].y), std::max(box[0].z, box[1].z)});
		auto& geometry = b.geometry[CityMetal];
		auto e = r.create();
		r.emplace<NameComponent>(e, name);
		r.emplace<TransformComponent>(e).scale = {1, 1, 1};
		auto& mr = r.emplace<MeshRendererComponent>(e);
		mr.modelHandle = render->CreateDynamicMesh(geometry.vertices, geometry.indices);
		mr.textureHandle = white_;
		mr.extraTextureHandles = lowMaps_;
		mr.shaderName = "LowpolySurface";
		mr.useCubemap = false;
		mr.color = {color.x, color.y, color.z, 1};
	};
	const Engine::Vector4 marbles[] = {kPink, kSky, kGreen, kYellow};

	// ---- 絵の具: ベッドの足元の床に置いた大きなパレット。4 色のたまりのどれかに飛び込むと、体がその色になる ----
	{
		const V palette{-12, 0, -262};
		real("paint_palette", palette, 0, 0);
		const int g = AddGimmick(r, GimmickKind::Paint, "絵の具に飛び込む", palette, 44, 5, .5f, {-50, 0, -228});
		auto& paint = gimmicks_[size_t(g)];
		const float spots[][2] = {{-18, -8}, {-4, -13}, {12, -10}, {22, 3}};
		const Engine::Vector4 colors[] = {kRed, kYellow, kGreen, kBlue};
		for (int i = 0; i < 4; ++i) {
			paint.spots.push_back(palette + V{spots[i][0] * kUnit, 0, spots[i][1] * kUnit});
			paint.colors.push_back(colors[i]);
		}
		// 絵の具のチューブがパレットのまわりに転がっている
		for (int i = 0; i < 10; ++i) {
			float a = spin(), d = 52 + 18 * StageNoise(++seed);
			V at = palette + V{std::cos(a) * d, 0, std::sin(a) * d * .7f};
			if (std::abs(at.z) > 290 || RoomTop(at) > .1f)
				continue;
			real("paint_tube", at, spin(), .8f, 1.2f, colors[i % 4]);
		}
	}

	// ---- ドミノ: じゅうたんと机の間をくねって並ぶ。最後のバケツが倒れて、中のおもちゃがあふれる ----
	{
		std::vector<V> path;
		for (int i = 0; i <= 24; ++i) {
			float u = float(i) / 24;
			path.push_back({40 + 135 * u, 0, -210 + 18 * std::sin(u * 6.283f)});
		}
		const int g = AddGimmick(
		    r, GimmickKind::Domino, "ドミノを倒す", path.front() + V{-14, 0, 0}, 16, 8, 1.5708f, {22, 0, -232});
		auto& domino = gimmicks_[size_t(g)];
		domino.path = path;
		domino.scale = 1.2f;
		const Engine::Vector4 colors[] = {kRed, kYellow, kBlue, kGreen, kPink, kSky};
		const float length = GimmickPathLength(path), step = 9;
		int k = 0;
		for (float s = 0; s <= length; s += step, ++k) {
			V dir;
			V at = GimmickPathPoint(path, s, &dir);
			const float yaw = std::atan2(dir.x, dir.z);
			domino.parts.push_back(uint32_t(real("domino", at, yaw, .7f, 1.2f, colors[k % 6])));
			domino.partBase.push_back(at);
			domino.partRotate.push_back({0, yaw, 0});
		}
		V dir;
		V end = GimmickPathPoint(path, length, &dir);
		dir = Unit(V{dir.x, 0, dir.z});
		domino.face = dir;
		const float yaw = std::atan2(dir.x, dir.z);
		V bucket = end + dir * 13;
		domino.extra = uint32_t(real("toy_bucket", bucket, yaw, 0));
		domino.extraBase = bucket;
		domino.extraRotate = {0, yaw, 0};
		rewards(
		    domino, bucket + V{0, 4, 0},
		    {{"tsumiki", 3, 4.5f, kRed},
		     {"marble", 1.6f, 2.4f, kSky},
		     {"toy_ball", 6, 8, kPlain},
		     {"minicar", 6, 7, kBlue},
		     {"tsumiki", 3, 4.5f, kYellow},
		     {"marble", 1.6f, 2.4f, kPink},
		     {"candy", 2.4f, 3, kPlain}},
		    28);
	}

	// ---- ボウリング: 和室の壁沿いに敷いたレーン。玉になって転がり、全部倒すとストライクで小物が降る ----
	// レーンのモデルはピンの位置の印が板より 1.9 下へ出ていて、足元を一番下の点に合わせると板ごと床から浮く
	// (ガターの縁がカメラの高さに来て体が隠れる)。板の上の面が床とほぼ同じ高さになるよう沈めて置く
	{
		const V lane{-175, 0, 17};
		real("bowling_lane", lane + V{0, -2.5f, 0}, 0, 0);
		const int g = AddGimmick(r, GimmickKind::Bowling, "ボウリング", lane + V{18, 0, 0}, 16, 10, .4f, {-186, 0, -8});
		auto& bowl = gimmicks_[size_t(g)];
		bowl.face = {1, 0, 0};
		bowl.path = {lane + V{18, 0, 0}, lane + V{278 * kUnit, 0, 0}};
		for (int row = 0; row < 4; ++row)
			for (int k = 0; k <= row; ++k) {
				V at = lane + V{(246 + 8 * float(row)) * kUnit, 0, (float(k) - float(row) * .5f) * 6.4f * kUnit};
				bowl.parts.push_back(uint32_t(real("bowling_pin", at, spin(), .8f)));
				bowl.partBase.push_back(at);
				bowl.partRotate.push_back({0, 0, 0});
			}
		rewards(
		    bowl, lane + V{262 * kUnit, 2, 0},
		    {{"candy", 2.4f, 3.2f, kPlain},
		     {"coin", 2.2f, 2.8f, kPlain},
		     {"marble", 1.6f, 2.4f, kYellow},
		     {"tsumiki", 3, 4, kGreen},
		     {"marble", 1.6f, 2.4f, kPink}},
		    26);
	}

	// ---- 液体: こぼれた蜂蜜 (机)・のり (本棚)・ジュース (おもちゃ箱) の跡をつたって、床と家具の上を行き来する ----
	{
		// こぼれた液体の跡 1 本 (名前・出した物・床から壁と上の面までの通り道・必要な大きさ・色)
		struct Spill {
			const char* name;
			const char* item;
			V bottom, wall, top;
			float minCm;
			Engine::Vector4 color;
			V sign;
			V item_at;
			float itemYaw;
			float itemLift;
		};
		const Spill spills[] = {// 机の左の縁からベッド側へ流す。上下の輪も同じ流れの両端に置く。
		                        {"蜂蜜をつたって机へ",
		                         "honey_jar",
		                         {148, 0, -264},
		                         {168.6f, 0, -264},
		                         {186, RoomDeskTop, -264},
		                         8,
		                         {1, .62f, .1f, 1},
		                         {140, 0, -240},
		                         {198, RoomDeskTop + 6.2f, -266},
		                         -1.5708f,
		                         6.2f},
		                        {"のりをつたって本棚へ",
		                         "glue_bottle",
		                         {236, 0, -40},
		                         {262.6f, 0, -40},
		                         {274, RoomShelfTop, -40},
		                         10,
		                         {.92f, .95f, 1, 1},
		                         {232, 0, -12},
		                         {296, RoomShelfTop + 3.8f, -40},
		                         -1.5708f,
		                         3.8f},
		                        {"ジュースをつたっておもちゃ箱へ",
		                         "juice_cup",
		                         {-232, 0, 28},
		                         {-232, 0, 5.4f},
		                         {-232, RoomToyboxTop, -14},
		                         8,
		                         {1, .48f, .14f, 1},
		                         {-258, 0, 26},
		                         {-232, RoomToyboxTop + 4.8f, -26},
		                         0,
		                         4.8f}};
		for (const auto& s : spills) {
			const V up{s.wall.x, s.top.y, s.wall.z};
			// 下から上へ、上から下へ。どちらの端の輪でも押せる (上の端には看板を立てない)
			const int a = AddGimmick(
			    r, GimmickKind::Liquid, s.name, s.bottom, 13, s.minCm,
			    std::atan2(s.wall.x - s.bottom.x, s.wall.z - s.bottom.z), s.sign);
			gimmicks_[size_t(a)].path = {s.bottom, s.wall, up, s.top};
			std::string down = s.name;
			down = down.substr(0, down.find("つたって")) + "をつたって床へ";
			const int b = AddGimmick(r, GimmickKind::Liquid, down, s.top, 12, s.minCm, 0, {0, -1, 0});
			gimmicks_[size_t(b)].path = {s.top, up, s.wall, s.bottom};
			gimmicks_[size_t(a)].link = b;
			gimmicks_[size_t(b)].link = a;
			// 倒れた入れ物と、こぼれたたまり・壁をつたう跡
			real(s.item, s.item_at, s.itemYaw, 0, 1, kPlain, 1.5708f);
			// 入れ物の口から流れ続ける液体の粒子 (粘りは種類で変わる)
			{
				V mouth = s.item_at;
				mouth.y = s.top.y;
				V toward = up - mouth;
				toward.y = 0;
				mouth = mouth + Unit(toward) * std::min(5.f, Length(toward) * .4f);
				const auto kind = std::string(s.item) == "honey_jar"     ? Chrono::SpillKind::Honey
				                  : std::string(s.item) == "glue_bottle" ? Chrono::SpillKind::Glue
				                                                         : Chrono::SpillKind::Juice;
				AddDevourSpill(kind, s.color, mouth, up, s.wall, s.bottom);
			}
			LowProp(r, "spill", s.bottom + V{0, .05f, 0}, 1.5f, spin(), 0, s.color, 0);
			LowProp(r, "spill", s.top + V{0, .05f, 0}, 1.1f, spin(), 0, s.color, 0);
			V side = Unit(V{s.bottom.z - s.wall.z, 0, s.wall.x - s.bottom.x});
			V out = Unit(V{s.bottom.x - s.wall.x, 0, s.bottom.z - s.wall.z});
			V w0 = s.wall - side * 3, w1 = s.wall + side * 3;
			streak(
			    "Chrono Room spill",
			    {{V{std::min(w0.x, w1.x) - std::abs(out.x) * .5f, 0, std::min(w0.z, w1.z) - std::abs(out.z) * .5f},
			      V{std::max(w0.x, w1.x) + std::abs(out.x) * .5f, s.top.y + .4f,
			        std::max(w0.z, w1.z) + std::abs(out.z) * .5f}},
			     {Lerp(s.bottom, s.wall, .3f) - side * 4 + V{0, .02f, 0}, s.wall + side * 4 + V{0, .3f, 0}}},
			    s.color);
			// 上の面の小物 (登ったご褒美)
			for (int i = 0; i < 10; ++i) {
				V at = s.top + V{(StageNoise(++seed) - .5f) * 24, 0, (StageNoise(++seed) - .5f) * 24};
				at.y = RoomTop(at);
				if (at.y < s.top.y - 1)
					continue;
				const char* ids[] = {"marble", "coin", "candy", "marble"};
				sized(ids[i % 4], at, i % 4 == 1 ? 2.6f : 2.2f, spin(), 1, i % 4 == 0 ? marbles[i / 4 % 4] : kPlain);
			}
		}
		// 本棚の上: 読み終えた漫画と、置き場に困ったおもちゃ。おもちゃ箱の上: 入りきらなかったおもちゃ
		for (int i = 0; i < 4; ++i)
			real(
			    "manga", {282 + (StageNoise(++seed) - .5f) * 10, RoomShelfTop + float(i) * 2 * kUnit, -92},
			    .1f * float(i), .6f);
		real("nuigurumi", {280, RoomShelfTop, -70}, -1.5708f, .8f, .7f);
		real("toy_ball", {282, RoomShelfTop, -22}, 0, .7f, .7f);
		real("minicar", {-250, RoomToyboxTop, -34}, .6f, .7f, 1, kBlue);
		real("toy_ball", {-212, RoomToyboxTop, -30}, 0, .7f, .6f);
	}

	// ---- だるま落とし: 和室の入口の先。水鉄砲になって、上下に動く狙いに合わせて胴を撃ち抜く ----
	{
		const V shooter{40, 0, 82}, stand{118, 0, 82};
		const float m = 1.6f, discH = 4 * kUnit * m, standTop = 2 * kUnit * m;
		const int g = AddGimmick(r, GimmickKind::Shoot, "だるま落とし", shooter, 16, 8, 0, {52, 0, 58});
		auto& daruma = gimmicks_[size_t(g)];
		daruma.face = {1, 0, 0};
		daruma.scale = m;
		daruma.spots = {stand};
		real("daruma_stand", stand, 0, 0, m);
		const Engine::Vector4 colors[] = {kRed, kBlue, kYellow, kGreen, kPink};
		for (int i = 0; i < GimmickDarumaDiscs; ++i) {
			V at = stand + V{0, standTop + float(i) * discH, 0};
			daruma.parts.push_back(uint32_t(real("daruma_disc", at, 0, .8f, m, colors[i])));
			daruma.partBase.push_back(at);
			daruma.partRotate.push_back({0, 0, 0});
		}
		V head = stand + V{0, standTop + float(GimmickDarumaDiscs) * discH, 0};
		const float face = std::atan2(shooter.x - stand.x, shooter.z - stand.z);
		daruma.parts.push_back(uint32_t(real("daruma", head, face, .9f, m)));
		daruma.partBase.push_back(head);
		daruma.partRotate.push_back({0, face, 0});
		rewards(
		    daruma, stand + V{0, 4, 0},
		    {{"candy", 2.4f, 3.2f, kPlain},
		     {"coin", 2.2f, 2.8f, kPlain},
		     {"marble", 1.6f, 2.4f, kRed},
		     {"mikan", 5, 5.5f, kPlain},
		     {"marble", 1.6f, 2.4f, kSky},
		     {"koma_fu", 3, 3.4f, kPlain}},
		    26);
	}

	// ---- 紙飛行機: 机の上から飛び立って、和室の入口を抜けて座布団の上へ降りる ----
	{
		const V launch{232, RoomDeskTop, -240};
		const int g =
		    AddGimmick(r, GimmickKind::Plane, "紙飛行機で飛ぶ", launch, 14, 10, .3f, {184, RoomDeskTop, -284});
		auto& plane = gimmicks_[size_t(g)];
		plane.path = {launch,        {234, 98, -216}, {238, 104, -186}, {242, 94, -110}, {248, 76, -30},
		              {250, 62, 46}, {251, 40, 100},  {252, 14, 140},   {254, 0, 156}};
		plane.spots = {{250, 62, 46}};
		for (int i = 0; i < 3; ++i)
			real("kami_hikoki", {200 + float(i) * 14, RoomDeskTop, -282 + float(i % 2) * 8}, spin(), .6f, 1.1f);
		for (int i = 0; i < 4; ++i)
			real(
			    "kami_hikoki", {236 + (StageNoise(++seed) - .5f) * 50, 0, 120 + StageNoise(++seed) * 40}, spin(), .6f,
			    1.1f);
	}
}
// 散らかした物を置かない場所: ギミックの輪と、ドミノ・レーン・液体の道の上、だるま落としの台のまわり
bool ChronoSystem::GimmickClear(V at, float margin) const {
	auto flat = [](V a) {
		a.y = 0;
		return a;
	};
	// 看板の土台の上には物を散らかさない
	for (const auto& sign : gimmickSigns_)
		if (Length(flat(at - sign)) < 14 + margin)
			return true;
	// 武器づくりへの門のまわり (くぐる所と台の上に物を置かない)
	for (const auto& gate : exitGates_)
		if (Length(flat(at - gate.at)) < gate.Open() * .5f + gate.Block() + 8 * gate.size + margin)
			return true;
	// 輪の中と、種類ごとの範囲 (道・台・着地点など。DevourGimmickKinds.cpp の各ギミックの KeepsClear)
	for (const auto& g : gimmicks_) {
		V d = flat(at - g.at);
		if (Length(d) < g.radius + margin)
			return true;
		if (GimmickBehaviorFor(g.kind).KeepsClear(g, at, margin))
			return true;
	}
	return false;
}
// 部屋の床 (見た目はモデルと同じ平らな色の板を上に敷く)
void ChronoSystem::BuildRoomGround(CityBuilder& city) {
	const float h = Chrono::DevourStages()[size_t(devourStage_)].half;
	city.Polygon(CityWood, {{-h, -1, -h}, {h, -1, -h}, {h, -1, h}, {-h, -1, h}}, {0, 1, 0});
}
// 武器づくりへの門: 色とりどりの積み木で柱と横木と上の段を組み、口を白い積み木でふさぐ。柱と口は通れない敷地にする
// (坂の町は敷地で体を止めないので、柱と口は飾り。門は平らな所に置き、柱は足元の一番低い地面から横木の下まで積む)
void ChronoSystem::BuildExitGates(entt::registry& r, const std::vector<Chrono::RoomExitGateSpot>& spots, float size) {
	using namespace Chrono;
	exitGates_.clear();
	exitGatesOpen_ = false;
	exitGatesAge_ = exitPour_ = 0;
	exitFade_ = -1;
	exitAsk_ = -1;
	exitCut_ = -1;
	gateEatenFrom_ = 0;
	exitArrowQuiet_ = 0;
	exitAskForced_ = -1;
	exitDeclined_ = false;
	exitGateIn_ = -1;
	const Engine::Vector4 colors[] = {kRed, kYellow, kGreen, kBlue};
	const float B = RoomExitGateBlock * size, W = RoomExitGateOpen * size, H = RoomExitGateHeight * size,
	            scale = LowScaleFor("tsumiki", B);
	const bool slope = CurrentDevourStage().map == "slope";
	// 地面の高さ (部屋は床の 0。坂の町は積み木の 1 辺の四角の中で一番低い所)
	auto ground = [&](V p, float half) {
		if (!slope)
			return 0.f;
		float low = 1e9f;
		for (int i = -1; i <= 1; ++i)
			for (int k = -1; k <= 1; ++k)
				low = std::min(low, SlopeGround(p + V{half * float(i), 0, half * float(k)}));
		return low;
	};
	int color = 0;
	for (const auto& spot : spots) {
		ExitGate g;
		g.size = size;
		g.at = spot.at;
		g.across = spot.alongX ? V{0, 0, 1} : V{1, 0, 0};
		g.through = spot.alongX ? V{1, 0, 0} : V{0, 0, 1};
		// (くぐる所の四角 (口の幅 × 奥行き) の中で一番高い地面に立てる。外の一段低い地面を拾うと、門と光の膜が埋まる)
		g.at.y = slope ? SlopeGround(g.at) : 0;
		for (int i = -4; slope && i <= 4; ++i)
			for (int k = -2; k <= 2; ++k)
				g.at.y = std::max(
				    g.at.y,
				    SlopeGround(g.at + g.across * (W * .5f * float(i) / 4) + g.through * (g.Mat() * float(k) / 2)));
		auto block = [&](float u, float y, Engine::Vector4 tint) {
			return LowProp(r, "tsumiki", g.at + g.across * u + V{0, y, 0}, scale, 0, 0, tint);
		};
		// 柱 (H / B 段ずつ。足元が口より低ければ、その分だけ下へ足す)・柱から柱までの横木 (7 個)・上の段 (3 個)
		const int rows = int(std::round(H / B));
		for (int side = -1; side <= 1; side += 2) {
			const float u = float(side) * (W + B) * .5f,
			            below = std::max(0.f, g.at.y - ground(g.at + g.across * u, B * .5f));
			for (int i = -int(std::ceil(below / B - .01f)); i < rows; ++i)
				block(u, B * float(i), colors[size_t(color++) % 4]);
		}
		for (int i = 0; i < 7; ++i)
			block(-(W + B) * .5f + (W + B) * float(i) / 6, H, colors[size_t(color++) % 4]);
		for (int i = -1; i <= 1; ++i)
			block(B * float(i), H + B, colors[size_t(color++) % 4]);
		// 口をふさぐ白い積み木 (横 6 × 縦 rows。口の幅にちょうど並べる)
		const float plug = W / 6, plugScale = LowScaleFor("tsumiki", plug * .97f);
		for (int y = 0; y < rows; ++y)
			for (int i = 0; i < 6; ++i) {
				const V at = g.at + g.across * (plug * (float(i) - 2.5f)) + V{0, H * float(y) / float(rows), 0};
				g.plugs.push_back(LowProp(r, "tsumiki", at, plugScale, 0, 0, kPlain));
				g.from.push_back(at);
				g.velocity.push_back({});
			}
		// 敷地: 2 本の柱と、ふさいでいる口
		auto rect = [&](V center, float acrossHalf, float throughHalf) {
			const V half = g.across * acrossHalf + g.through * throughHalf;
			return CityRect{
			    center.x - std::abs(half.x), center.z - std::abs(half.z), center.x + std::abs(half.x),
			    center.z + std::abs(half.z)};
		};
		for (int side = -1; side <= 1; side += 2)
			stageLots_.push_back({rect(g.at + g.across * (float(side) * (W + B) * .5f), B * .5f, B * .5f), g.at.y + H});
		stageLots_.push_back({rect(g.at, W * .5f, 3 * size), g.at.y + H});
		g.plugLot = stageLots_.size() - 1;
		exitGates_.push_back(std::move(g));
	}
}
// 部屋の家具・小物・変形アイテム
void ChronoSystem::BuildRoomStage(entt::registry& r, const StageTools& tools) {
	using namespace Chrono;
	auto* render = Engine::Renderer::GetInstance();
	const auto& stage = DevourStages()[size_t(devourStage_)];
	BeginLowProps(6);
	// 家具は飲み込めない壁 (敷地だけを作り、吸収の対象の番号は持たない)
	stageLots_.clear();
	gimmickSigns_.clear();
	for (const auto& foot : RoomLots())
		stageLots_.push_back({foot});
	devourBuildingParts_.clear();
	// 平らな色の箱の集まり (床の板や壁)
	auto boxes = [&](const char* name, const std::vector<std::array<V, 2>>& list, Engine::Vector4 color) {
		CityBuilder b;
		for (const auto& box : list)
			b.Box(CityMetal, box[0], box[1]);
		auto& g = b.geometry[CityMetal];
		auto e = r.create();
		r.emplace<NameComponent>(e, name);
		r.emplace<TransformComponent>(e).scale = {1, 1, 1};
		auto& mr = r.emplace<MeshRendererComponent>(e);
		mr.modelHandle = render->CreateDynamicMesh(g.vertices, g.indices);
		mr.textureHandle = white_;
		mr.extraTextureHandles = lowMaps_;
		mr.shaderName = "LowpolySurface";
		mr.useCubemap = false;
		mr.color = {color.x, color.y, color.z, color.w};
		return e;
	};
	const float h = stage.half, top = 300, t = 4, z1 = kWallZ + kWallDepth;
	// 壁と壁の飾りは、カメラとの間に入ると壁ごと薄くする
	auto wall = [&](const char* name, const std::vector<std::array<V, 2>>& list, Engine::Vector4 color, V lo, V hi) {
		r.emplace<CameraOccluder>(boxes(name, list, color), (lo + hi) * .5f, hi - lo, 1.f);
	};
	auto plain = [&](const std::vector<std::array<V, 2>>& list, Engine::Vector4 color) {
		wall("Chrono Room wall", list, color, list[0][0], list[0][1]);
	};
	// 床: 子ども部屋はフローリングとじゅうたん、和室は畳
	boxes("Chrono Room floor", {{V{-h, -.6f, -h}, V{h, -.3f, kWallZ}}}, {.62f, .42f, .26f, 1});
	// 部屋の外の床 (廊下の板): カメラが壁の外へ出て壁を透かしたときに、足元が空にならないようにする。部屋の床より低く敷く
	{
		const float o = h + Chrono::RoomOutsideFloor;
		boxes("Chrono Room outside floor", {{V{-o, -1.4f, -o}, V{o, -1.f, o}}}, {.5f, .36f, .24f, 1});
	}
	{
		std::vector<std::array<V, 2>> planks;
		for (int i = 0; i < 10; ++i) {
			float x = -h + 2 * h * float(i) / 10;
			planks.push_back({V{x + .6f, -.3f, -h}, V{x + h / 5 - .6f, -.2f, kWallZ}});
		}
		boxes("Chrono Room flooring", planks, {.74f, .53f, .33f, 1});
	}
	boxes("Chrono Room rug", {{V{-50, -.2f, -170}, V{170, -.14f, -40}}}, {.32f, .62f, .72f, 1});
	boxes("Chrono Room rug edge", {{V{-42, -.14f, -162}, V{162, -.07f, -48}}}, {.96f, .88f, .66f, 1});
	boxes("Chrono Room rug middle", {{V{-34, -.07f, -154}, V{154, 0, -56}}}, {.32f, .62f, .72f, 1});
	boxes("Chrono Room tatami edge", {{V{-h, -.6f, kWallZ}, V{h, -.2f, h}}}, {.42f, .5f, .3f, 1});
	{
		std::vector<std::array<V, 2>> mats;
		for (int i = 0; i < 6; ++i)
			for (int k = 0; k < 2; ++k) {
				float x = -h + 2 * h * float(i) / 6, z = z1 + (h - z1) * float(k) / 2;
				mats.push_back({V{x + 1.2f, -.2f, z + 1.2f}, V{x + h / 3 - 1.2f, 0, z + (h - z1) / 2 - 1.2f}});
			}
		boxes("Chrono Room tatami", mats, {.86f, .9f, .46f, 1});
	}
	// 壁: 1 面ずつ別のエンティティにして、カメラとの間に入ると消す
	const Engine::Vector4 child{1.15f, 1.25f, 1.32f, 1}, washi{1.45f, 1.34f, 1.08f, 1};
	plain({{V{-h - t, 0, -h - t}, V{h + t, top, -h}}}, child);
	plain({{V{-h - t, 0, h}, V{h + t, top, h + t}}}, washi);
	plain({{V{h, 0, -h}, V{h + t, top, kWallZ}}}, child);
	plain({{V{-h - t, 0, -h}, V{-h, top, kWallZ}}}, child);
	plain({{V{h, 0, kWallZ}, V{h + t, top, h}}}, washi);
	plain({{V{-h - t, 0, kWallZ}, V{-h, top, h}}}, washi);
	// 間の壁と入口の上の鴨居
	{
		const float d0 = kDoors[0][0], d1 = kDoors[0][1], d2 = kDoors[1][0], d3 = kDoors[1][1], lintel = 120;
		plain({{V{-h, 0, kWallZ}, V{d0, top, z1}}}, washi);
		plain({{V{d1, 0, kWallZ}, V{d2, top, z1}}}, washi);
		plain({{V{d3, 0, kWallZ}, V{h, top, z1}}}, washi);
		plain({{V{d0, lintel, kWallZ}, V{d1, top, z1}}}, washi);
		plain({{V{d2, lintel, kWallZ}, V{d3, top, z1}}}, washi);
	}
	// 実寸で置く物 (mult は実寸に対する倍率)
	auto real = [&](const std::string& id, V at, float yaw, float fill, float mult = 1, Engine::Vector4 tint = kPlain,
	                float tilt = 0) { return LowProp(r, id, at, kUnit * mult, yaw, fill, tint, tilt); };
	// 家具
	// (ベッドと机は上の板の範囲で判定して、上に乗っている間は薄くしない)
	// 脚と頭の板は別に判定する (AddThinOccluderParts)
	{
		const V at{-180, 0, -240};
		const auto e = real("bed", at, 0, 0);
		auto& o = r.get<CameraOccluder>(e);
		o.center = {-180, 44, -240};
		o.size = {240, 28, 120};
		AddThinOccluderParts(r, e, "bed", at, kUnit, 0);
	}
	{
		const V at{235, 0, -264};
		const auto e = real("desk", at, 0, 0);
		auto& o = r.get<CameraOccluder>(e);
		o.center = {235, 84, -264};
		o.size = {130, 6, 72};
		AddThinOccluderParts(r, e, "desk", at, kUnit, 0);
	}
	// 椅子・本棚・おもちゃ箱・本の階段・積んだ本 (room_stage.json の furniture)
	for (const auto& p : RoomData().Group("furniture"))
		real(p.id, p.at, p.yaw, p.fill, p.mult, RoomTint(p.tint), p.tilt);
	// ベッドの下の出口: ベッドの下から見て前の列の右端に収納ケースを 1 つだけ置く (飲めない。8cm まで育つと段差ジャンプで越えられる)
	{
		const V at{(Chrono::RoomExitX0 - 60) * .5f, 0, -186};
		r.emplace_or_replace<CameraOccluder>(
		    real("storage_case", at, 0, 0, 1, {1, .95f, .86f, 1}), at + V{0, RoomCaseHeight * .5f, 0},
		    V{-60 - Chrono::RoomExitX0, RoomCaseHeight, 12}, 1.f);
	}
	// 出口のほかは、飲めない本を立てたり横に積んだりして並べた壁 (kBookWalls)。跳び越えられないので、出口が 1 つに決まる
	{
		const Engine::Vector4 covers[] = {kRed, kBlue, kGreen, kYellow, kSky, kPink, kPlain};
		int bookSeed = 7000;
		const auto& m = LowModelOf("manga");
		const float thick = (m.hi.y - m.lo.y) * kUnit, length = (m.hi.z - m.lo.z) * kUnit,
		            width = (m.hi.x - m.lo.x) * kUnit;
		auto book = [&](V at, float yaw, float mult, int color, bool standing, V center, V size) {
			auto e = LowProp(r, "manga", at, kUnit * mult, yaw, 0, covers[size_t(color) % 7], standing ? 1.5708f : 0.f);
			r.emplace_or_replace<CameraOccluder>(e, center, size, 1.f);
		};
		for (const auto& f : kBookWalls) {
			const bool alongX = f.x1 - f.x0 > f.z1 - f.z0;
			const float run = alongX ? f.x1 - f.x0 : f.z1 - f.z0,
			            mid = alongX ? (f.z0 + f.z1) * .5f : (f.x0 + f.x1) * .5f, start = alongX ? f.x0 : f.z0,
			            yaw = alongX ? 1.5708f : 0.f;
			// 列の向きの位置 u と高さ y を部屋の座標へ。size は列の向き・高さ・奥行きの大きさ
			auto place = [&](float u, float y) { return alongX ? V{start + u, y, mid} : V{mid, y, start + u}; };
			auto box = [&](float along, float tall, float deep) {
				return alongX ? V{along, tall, deep} : V{deep, tall, along};
			};
			float u = 0;
			for (int group = 0; u < run - 1; ++group) {
				if (group % 3 == 2 && u + length <= run) {
					// 横に積んだ本: 長い辺を列に沿わせて 6〜8 冊
					const int count = 6 + int(StageNoise(++bookSeed) * 3);
					for (int i = 0; i < count; ++i)
						book(
						    place(u + length * .5f, float(i) * thick), yaw + (StageNoise(++bookSeed) - .5f) * .12f, 1,
						    group + i, false, place(u + length * .5f, (float(i) + .5f) * thick),
						    box(length, thick, width));
					u += length + .6f;
				} else {
					// 立てた本: 背を外へ向けて 5〜9 冊。高さを少しずつ変える
					const int count = 5 + int(StageNoise(++bookSeed) * 5);
					for (int i = 0; i < count; ++i) {
						const float mult = .9f + .25f * StageNoise(++bookSeed), step = thick * mult;
						if (u + step > run)
							break;
						book(
						    place(u, length * .5f * mult), yaw, mult, group * 3 + i, true,
						    place(u + step * .5f, length * .5f * mult), box(step, length * mult, width * mult));
						u += step;
					}
					u += .4f;
				}
			}
		}
	}
	// ベッドの下の曲がり角をふさぐ半透明の壁 (チュートリアルで通路の物をすべて飲むと開く)。網目に透かして向こうを見せる。
	// チュートリアルをしないときは最初のフレームで開く (TickDevourTutorial)
	{
		const auto& g = Chrono::RoomTutorialGate;
		roomGate_ =
		    boxes("tutorial_gate", {{V{g.x0, 0, g.z0}, V{g.x1, kBedFrameBottom - 1, g.z1}}}, {.55f, .85f, 1, 1});
		r.emplace<ColorComponent>(roomGate_).color = {1, 1, 1, -.5f};
		stageLots_.push_back({g, kBedFrameBottom});
		roomGateLot_ = stageLots_.size() - 1;
		roomGateOpen_ = false;
		roomGateFade_ = 1;
	}
	// 武器づくりへの門 (積み木のアーチ)
	BuildExitGates(r, {std::begin(RoomExitGates), std::end(RoomExitGates)}, 1);
	// 本棚とおもちゃ箱は上に乗れる (こぼれた液体をつたって登る)
	stageLots_[0].top = Chrono::RoomToyboxTop;
	stageLots_[2].top = Chrono::RoomShelfTop;
	// ベッドの下の本の壁は、ベッドの枠の下までの高さ。その上 (本の階段のいちばん上の段からベッドへ乗り移る所) では止めない。
	// 高さを決めないと上限が無い壁になり、階段の上からベッドへ進めなかった
	stageLots_[6].top = stageLots_[7].top = stageLots_[8].top = kBedFrameBottom;
	BuildRoomGimmicks(r);
	BuildRoomSets(r);
	// 天井・窓・照明: 部屋の中から照らす
	{
		const Engine::Vector4 lampWhite{2.6f, 2.5f, 2.2f, 1}, lampWarm{2.8f, 2.2f, 1.4f, 1};
		auto noShadow = [&](entt::entity e) { r.get<MeshRendererComponent>(e).shaderName = "LowpolyNoShadow"; };
		boxes("Chrono Room ceiling", {{V{-h - t, top, -h - t}, V{h + t, top + 4, kWallZ}}}, {1.25f, 1.25f, 1.2f, 1});
		boxes("Chrono Room ceiling", {{V{-h - t, top, kWallZ}, V{h + t, top + 4, h + t}}}, {1.4f, 1.26f, 1, 1});
		noShadow(LowProp(r, "ceiling_lamp", {40, top - 9 * kUnit, -130}, kUnit, 0, 0, lampWhite));
		noShadow(LowProp(r, "washitsu_lamp", {-120, top - 70 * kUnit, 176}, kUnit, 0, 0, lampWarm));
		// 窓とカーテン (子ども部屋) と障子 (和室): 外の光で明るい
		const Engine::Vector4 glass{3.2f, 3.3f, 3.4f, 1}, paper{3, 2.7f, 2.2f, 1}, frame{.72f, .5f, .3f, 1};
		wall(
		    "Chrono Room window", {{V{-h + .1f, 70, -150}, V{-h + 1, 220, -10}}}, glass, V{-h - t, 0, -h},
		    V{-h, top, kWallZ});
		wall(
		    "Chrono Room window frame",
		    {{V{-h + 1, 66, -154}, V{-h + 2, 70, -6}},
		     {V{-h + 1, 220, -154}, V{-h + 2, 224, -6}},
		     {V{-h + 1, 70, -154}, V{-h + 2, 220, -150}},
		     {V{-h + 1, 70, -10}, V{-h + 2, 220, -6}},
		     {V{-h + 1, 70, -82}, V{-h + 2, 220, -78}}},
		    frame, V{-h - t, 0, -h}, V{-h, top, kWallZ});
		wall(
		    "Chrono Room curtain", {{V{-h + 2, 40, -176}, V{-h + 5, 232, -140}}}, {.42f, .62f, .9f, 1},
		    V{-h - t, 0, -h}, V{-h, top, kWallZ});
		wall(
		    "Chrono Room curtain", {{V{-h + 2, 40, -20}, V{-h + 5, 232, 16}}}, {.42f, .62f, .9f, 1}, V{-h - t, 0, -h},
		    V{-h, top, kWallZ});
		wall("Chrono Room shoji", {{V{-110, 10, h - 1}, V{120, 190, h - .1f}}}, paper, V{-h, 0, h}, V{h, top, h + t});
		{
			std::vector<std::array<V, 2>> bars;
			for (int i = 0; i <= 8; ++i) {
				float x = -110 + 230 * float(i) / 8;
				bars.push_back({V{x - 1, 10, h - 2}, V{x + 1, 190, h - 1}});
			}
			for (int i = 0; i <= 5; ++i) {
				float y = 10 + 180 * float(i) / 5;
				bars.push_back({V{-110, y - 1, h - 2}, V{120, y + 1, h - 1}});
			}
			wall("Chrono Room shoji frame", bars, {.44f, .28f, .16f, 1}, V{-h, 0, h}, V{h, top, h + t});
		}
		auto lamp = [&](V at, DirectX::XMFLOAT3 color, float intensity, float range) {
			auto e = r.create();
			r.emplace<NameComponent>(e, "Chrono Room light");
			r.emplace<TransformComponent>(e).translate = Write(at);
			auto& p = r.emplace<PointLightComponent>(e);
			p.color = color;
			p.intensity = intensity;
			p.range = range;
		};
		// 明かりの位置・色・強さは room_stage.json の lights
		const auto& data = RoomData();
		for (const auto& l : data.lights)
			lamp(l.at, {l.color[0], l.color[1], l.color[2]}, l.intensity, l.range);
		// 太陽の代わりに、真上からの光で物の足元に影を落とす。部屋全体は明るめにする
		render->SetAmbientColor({data.ambient[0], data.ambient[1], data.ambient[2]});
		for (auto e : r.view<NameComponent, TransformComponent, DirectionalLightComponent>())
			if (r.get<NameComponent>(e).name == "Sun") {
				r.get<TransformComponent>(e).rotate = {
				    DirectX::XMConvertToRadians(data.sun.pitch), DirectX::XMConvertToRadians(data.sun.yaw), 0};
				auto& sun = r.get<DirectionalLightComponent>(e);
				sun.intensity = data.sun.intensity;
				sun.color = {data.sun.color[0], data.sun.color[1], data.sun.color[2]};
			}
	}
	BuildStageItem(r, tools);
}
} // namespace Game
