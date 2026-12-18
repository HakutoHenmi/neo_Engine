// DevourGimmick.cpp
// 吸収モードの部屋のギミック (ChronoSystem の一部)。どれも床の輪の中で変形キーを 1 回押すだけで動く。
//   だるま落とし: 体が水鉄砲になり、上下に動く狙いに合わせて撃つ (押すたびに 1 発)。胴を全部抜くと小物がばらまかれる
//   ドミノ: 体がドミノの 1 枚になって倒れ、並んだドミノが次々に倒れる。最後のバケツが倒れて小物があふれる
//   ボウリング: 体が玉になってレーンを転がる (スティックで左右)。全部倒すとストライクで小物が降る
//   絵の具: しずくになって絵の具へ飛び込み、体がその色になる。同じ色の物を飲むと多く増える
//   液体 (蜂蜜・のり・ジュース): 薄い膜になって、こぼれた液体の跡をつたって家具の上と床を行き来する
//   紙飛行機: 高い所から紙飛行機になって、部屋の向こうまで滑空する (スティックで左右)
// 形と規則は Game/Chrono/DevourGimmickRules.h、置き場所は RoomStage.cpp。
#include "DevourGimmickShared.h"

namespace Game {
// 看板 (旗) の土台の形: モデル (scripts/lowpoly の gimmick_sign を 1.2 倍) の台は半径 12・高さ 3.6、柱は半径 1.7
namespace {
constexpr float kSignBaseOuter = 12.5f, kSignBaseInner = 9.f, kSignBaseTop = 3.6f, kSignPole = 1.7f;
}
// 土台の上の高さ: 外の縁から内側へなめらかに上がる坂 (どの大きさでも段差として止まらず、そのまま乗り越えられる)
float ChronoSystem::GimmickSignGround(V at) const {
	float height = 0;
	for (const auto& sign : gimmickSigns_) {
		const float dx = at.x - sign.x, dz = at.z - sign.z, d = std::sqrt(dx * dx + dz * dz);
		if (d >= kSignBaseOuter)
			continue;
		const float u = std::clamp((kSignBaseOuter - d) / (kSignBaseOuter - kSignBaseInner), 0.f, 1.f);
		height = std::max(height, sign.y + kSignBaseTop * u * u * (3 - 2 * u));
	}
	return height;
}
// 柱: 体の中心を柱から丸く押し出す。角が無いので、ぶつからずに柱の横へ滑る (体はやわらかいので、柱が少し体にめり込んでよい)
ChronoSystem::V ChronoSystem::GimmickSignSlide(V at, float bodyRadius) const {
	for (const auto& sign : gimmickSigns_) {
		const float reach = kSignPole + bodyRadius * .35f;
		V d{at.x - sign.x, 0, at.z - sign.z};
		const float len = Length(d);
		if (len >= reach)
			continue;
		const V dir = len > 1e-3f ? d * (1 / len) : V{1, 0, 0};
		at.x = sign.x + dir.x * reach;
		at.z = sign.z + dir.z * reach;
	}
	return at;
}
// ギミックを 1 つ足す: 目印の看板 (signAt の y が負なら立てない) を置く。床に立つ看板は乗り越えられる (GimmickSignGround)。
// 作動範囲は床の輪ではなく、縁から垂直に立つ光の膜で示す (DrawGimmickCurtains)
int ChronoSystem::AddGimmick(
    entt::registry& r, GimmickKind kind, const std::string& name, V at, float radius, float minCm, float signYaw,
    V signAt) {
	if (gimmicks_.empty()) {
		// 膜の形: 半径 1・高さ 1 の円筒の側面 (uv.y が高さ)
		std::vector<Engine::VertexData> vertices;
		std::vector<uint32_t> indices;
		constexpr int segments = 48;
		for (int i = 0; i <= segments; ++i) {
			float a = 6.2831853f * float(i) / float(segments), c = std::cos(a), s = std::sin(a);
			for (int k = 0; k < 2; ++k)
				vertices.push_back({{c, float(k), s, 1}, {float(i) / float(segments), float(k)}, {c, 0, s}});
		}
		for (uint32_t i = 0; i < uint32_t(segments); ++i) {
			uint32_t a = i * 2;
			indices.insert(indices.end(), {a, a + 1, a + 3, a, a + 3, a + 2});
		}
		gimmickCurtain_ = Engine::Renderer::GetInstance()->CreateDynamicMesh(vertices, indices);
	}
	DevourGimmick g;
	g.kind = kind;
	g.name = name;
	g.at = at;
	g.radius = radius;
	g.minCm = minCm;
	if (signAt.y >= 0) {
		g.sign = uint32_t(LowProp(r, GimmickBehaviorFor(kind).SignModel(), signAt, 1.2f, signYaw, 0, {1, 1, 1, 1}, 0));
		if (signAt.y < 1)
			gimmickSigns_.push_back(signAt);
	}
	gimmicks_.push_back(std::move(g));
	return int(gimmicks_.size()) - 1;
}
// 動かす物を止めておく (飲めないが体は止まる) / 放す (普通に飲める)。止めている間は大きさを覚えておく
void ChronoSystem::HoldGimmickProp(DevourGimmick& g, size_t part, bool hold) {
	if (part >= g.partProps.size())
		return;
	int k = g.partProps[part];
	if (k < 0 || size_t(k) >= life_.props.size())
		return;
	auto& prop = life_.props[size_t(k)];
	if (hold) {
		if (prop.radius < 900) {
			g.partRadius[part] = prop.radius;
			prop.radius = 999;
		}
	} else if (prop.radius >= 900)
		prop.radius = g.partRadius[part];
}
// 作り直した後: 見た目と物の番号を結び、動かす物を止め、ばらまく物を隠す
void ChronoSystem::ResetDevourGimmicks(entt::registry& r) {
	mikoshiHelpers_.clear();
	mikoshiSend_ = 0;
	ResetHose();
	gimmickRide_ = {};
	gimmickNear_ = -1;
	gimmickJets_.clear();
	devourPaint_ = {0, 0, 0, 0};
	devourPaintFlash_ = 0;
	gimmickMatchCool_ = 0;
	std::map<uint32_t, int> byVisual;
	for (size_t i = 0; i < life_.props.size(); ++i)
		if (life_.props[i].visual != kNone)
			byVisual[life_.props[i].visual] = int(i);
	auto find = [&](uint32_t visual) {
		auto f = byVisual.find(visual);
		return f == byVisual.end() ? -1 : f->second;
	};
	for (auto& g : gimmicks_) {
		g.state = 0;
		g.hits = 0;
		g.pending = -1;
		g.clock = 0;
		g.wobble = 0;
		g.done = false;
		g.rest = 0;
		g.anchorProp = find(g.anchor);
		g.partProps.clear();
		g.partRadius.assign(g.parts.size(), 1);
		g.partAge.assign(g.parts.size(), -1);
		for (size_t i = 0; i < g.parts.size(); ++i) {
			g.partProps.push_back(find(g.parts[i]));
			HoldGimmickProp(g, i, true);
		}
		g.rewardProps.clear();
		for (auto visual : g.rewards) {
			int k = find(visual);
			g.rewardProps.push_back(k);
			if (k < 0)
				continue;
			life_.props[size_t(k)].active = false;
			auto e = entt::entity(visual);
			if (r.valid(e) && r.all_of<MeshRendererComponent>(e))
				r.get<MeshRendererComponent>(e).enabled = false;
		}
	}
	// 坂の町の電線を張り直す (飲まれて消した電線を戻す)
	for (auto& solid : townSolids_)
		solid.prop = find(solid.visual);
	for (auto& edge : wireEdges_) {
		edge.alive = true;
		auto e = entt::entity(edge.mesh);
		if (edge.mesh != kNone && r.valid(e) && r.all_of<MeshRendererComponent>(e))
			r.get<MeshRendererComponent>(e).enabled = true;
	}
	ClearGimmickAreas(r);
}
// 作動範囲の中にある他の物 (散らかした物・家具の上の物) を、範囲の外の同じ高さの床へ押し出す。
// ギミック自身の物 (動かす物・ばらまく物) はそのまま。押し出せる所が無ければ見えなくする
void ChronoSystem::ClearGimmickAreas(entt::registry& r) {
	std::set<int> own;
	for (const auto& g : gimmicks_) {
		for (int k : g.partProps)
			own.insert(k);
		for (int k : g.rewardProps)
			own.insert(k);
	}
	for (size_t k = 0; k < life_.props.size(); ++k) {
		auto& prop = life_.props[k];
		if (!prop.active || own.count(int(k)))
			continue;
		const int g = GimmickAreaAt(prop.at, prop.radius + 1);
		if (g < 0)
			continue;
		const auto& area = gimmicks_[size_t(g)];
		V away{prop.at.x - area.at.x, 0, prop.at.z - area.at.z};
		if (Length(away) < .01f)
			away = {1, 0, 0};
		away = Unit(away);
		const float level = prop.at.y - Chrono::RoomGround(prop.at + V{0, 1, 0});
		bool moved = false;
		for (int tries = 0; tries < 24 && !moved; ++tries) {
			const float a = float((tries + 1) / 2) * .35f * (tries % 2 ? 1.f : -1.f), c = std::cos(a), s = std::sin(a);
			const V dir{away.x * c - away.z * s, 0, away.x * s + away.z * c};
			const float reach = area.radius + prop.radius + 3 + float(tries / 8) * 6;
			V to = area.at + dir * reach;
			to.y = prop.at.y;
			const float ground = Chrono::RoomGround(to + V{0, 1, 0});
			if (std::abs(ground - Chrono::RoomGround(prop.at + V{0, 1, 0})) > 1 ||
			    !DevourWalkable(V{to.x, ground, to.z}, prop.radius * .5f) || GimmickAreaAt(to, prop.radius + 1) >= 0)
				continue;
			to.y = ground + level;
			const V delta = to - prop.at;
			prop.at = to;
			moved = true;
			auto e = entt::entity(prop.visual);
			if (r.valid(e))
				if (auto* t = r.try_get<TransformComponent>(e)) {
					t->translate.x += delta.x;
					t->translate.y += delta.y;
					t->translate.z += delta.z;
				}
		}
		if (!moved) {
			prop.active = false;
			auto e = entt::entity(prop.visual);
			if (r.valid(e) && r.all_of<MeshRendererComponent>(e))
				r.get<MeshRendererComponent>(e).enabled = false;
		}
	}
}
// その点 (半径 margin の物) が入っている作動範囲 (同じ高さの輪)。無ければ -1
int ChronoSystem::GimmickAreaAt(V at, float margin) const {
	for (size_t i = 0; i < gimmicks_.size(); ++i) {
		const auto& g = gimmicks_[i];
		if (!g.clearArea || std::abs(at.y - g.at.y) > 18)
			continue;
		if (Length(V{at.x - g.at.x, 0, at.z - g.at.z}) < g.radius + margin)
			return int(i);
	}
	return -1;
}
// ばらまく: 隠しておいた物が from から弧を描いて周りへ飛び、着地すると飲める
void ChronoSystem::BurstGimmick(entt::registry& r, GameContext& ctx, DevourGimmick& g, V from, float spread) {
	int count = 0;
	for (int k : g.rewardProps) {
		if (k < 0)
			continue;
		auto& prop = life_.props[size_t(k)];
		if (prop.active)
			continue;
		V to = from;
		for (int tries = 0; tries < 8; ++tries) {
			float a = GimmickSeed() * 6.283f, d = spread * (.25f + .75f * std::sqrt(GimmickSeed()));
			to = from + V{std::cos(a) * d, 0, std::sin(a) * d};
			if (DevourWalkable(to, prop.radius * .5f) && GimmickAreaAt(to, prop.radius + 1) < 0)
				break;
			to = from;
		}
		to.y = Chrono::RoomGround(V{to.x, from.y + 1, to.z}) + std::min(1.2f, prop.height * .5f);
		auto e = entt::entity(prop.visual);
		DevourFly fly;
		fly.index = size_t(k);
		fly.from = from;
		fly.to = to;
		fly.last = prop.at;
		fly.time = .6f + .4f * GimmickSeed();
		fly.height = 14 + spread * .35f * GimmickSeed();
		fly.spin = (GimmickSeed() < .5f ? -1.f : 1.f) * (5 + 6 * GimmickSeed());
		if (r.valid(e)) {
			if (r.all_of<MeshRendererComponent>(e))
				r.get<MeshRendererComponent>(e).enabled = true;
			if (auto* t = r.try_get<TransformComponent>(e))
				fly.rotate = Read(t->rotate);
		}
		prop.at = to;
		prop.active = true;
		prop.sealed = true;
		devourFlies_.push_back(fly);
		++count;
	}
	if (count) {
		devourPops_.push_back({from + V{0, 10, 0}, GimmickWord("gimmickBurst"), 0, .9f, kPopHit, GimmickSeed()});
		PlayDevourSound(devourSounds_.shatter, .6f, .9f);
		LifeImpact(ctx, ImpactDevourTier, from, {0, 1, 0}, .8f);
	}
}

// 輪の中で変形キーを押したか調べて、乗り始める。乗っている間の撃つ・やめるもここで受ける。押した入力を使ったら true
bool ChronoSystem::TickGimmickInput(entt::registry& r, Player& p, GameContext& ctx, bool pressed, bool cancel) {
	(void)r;
	(void)p;
	auto& body = life_.bodies[0];
	gimmickNear_ = -1;
	if (GimmickRiding()) {
		auto& ride = gimmickRide_;
		auto& g = gimmicks_[size_t(ride.index)];
		return GimmickBehaviorFor(g.kind).RideInput(*this, g, ride, pressed, cancel);
	}
	if (finished_ || body.action != LifeAction::Idle || devourHop_.active || devourStun_ > 0)
		return false;
	const float floorY = body.at.y - 1.25f;
	float best = 1e9f;
	for (size_t i = 0; i < gimmicks_.size(); ++i) {
		const auto& g = gimmicks_[i];
		if (g.done || g.rest > 0)
			continue;
		V d = body.at - g.at;
		d.y = 0;
		float distance = Length(d);
		if (distance < g.radius && std::abs(floorY - g.at.y) < 8 && distance < best) {
			best = distance;
			gimmickNear_ = int(i);
		}
	}
	if (gimmickNear_ < 0 || !pressed)
		return false;
	auto& g = gimmicks_[size_t(gimmickNear_)];
	const auto& stage = CurrentDevourStage();
	if (DevourSizeCm(stage, body.mass) + 1e-3f < g.minCm) {
		life_.message = g.name + "は " + DevourSizeText(g.minCm) + " から遊べる";
		life_.messageAge = 1.6f;
		PlayDevourSound(devourSounds_.bounce, .35f, 1.3f);
		return true;
	}
	// 乗り始める: 体の形と、最初の位置・向きは種類ごとに決める
	auto& ride = gimmickRide_;
	ride = {};
	ride.index = gimmickNear_;
	ride.anchor = body.at;
	ride.heading = g.face;
	GimmickBehaviorFor(g.kind).Begin(*this, g, ride, body, floorY);
	ride.from = body.at;
	++life_.revision;
	gimmickPressName_ = g.name;
	gimmickPressAge_ = 0;
	PlayDevourSound(devourSounds_.morph, .55f);
	LifeImpact(ctx, ImpactDevour, body.at, {0, 1, 0}, .5f);
	return true;
}
// 乗っている間の体の位置: 種類ごとの決まった動き。終わったら乗るのをやめる
ChronoSystem::V ChronoSystem::GimmickStep(entt::registry& r, Player& p, GameContext& ctx, float dt, V wish) {
	auto& body = life_.bodies[0];
	auto& ride = gimmickRide_;
	auto& g = gimmicks_[size_t(ride.index)];
	const float scale = LifeScale(body.mass);
	ride.previous = ride.pose;
	ride.age += dt;
	const float form = LifeSmooth(ride.age / Chrono::GimmickFormTime);
	GimmickRideStep step{r, ctx, g, ride, body, dt, scale, form, wish, V{ride.heading.z, 0, -ride.heading.x}, body.at};
	GimmickBehaviorFor(g.kind).Step(*this, step);
	body.forward = GimmickBehaviorFor(g.kind).Facing(ride);
	if (step.end) {
		EndGimmickRide(false);
		p.velocity = {};
		body.aspectVelocity += 4;
	}
	return step.next;
}
// 乗るのをやめて、液体の体へ戻る
void ChronoSystem::EndGimmickRide(bool) {
	gimmickRide_ = {};
	++life_.revision;
}
// 毎フレームの仕掛けの動き: だるま落としの輪・ドミノの連鎖・バケツ・水鉄砲の水・絵の具の光
void ChronoSystem::TickDevourGimmicks(entt::registry& r, GameContext& ctx, float dt) {
	devourPaintFlash_ = std::max(0.f, devourPaintFlash_ - dt * 1.5f);
	morphKeyFlash_ = std::max(0.f, morphKeyFlash_ - dt * 1.6f);
	absorbKeyFlash_ = std::max(0.f, absorbKeyFlash_ - dt * 1.6f);
	gimmickPressAge_ += dt;
	morphPressAge_ += dt;
	gimmickMatchCool_ = std::max(0.f, gimmickMatchCool_ - dt);
	// 設置型の掃除機の休み時間 (掃除機になっている間は減らさない: 変形が終わってから数える)
	if (vacuumStation_.active && life_.bodies[0].action != Chrono::LifeAction::Vacuum)
		vacuumStation_.rest = std::max(0.f, vacuumStation_.rest - dt);
	for (auto& jet : gimmickJets_)
		jet.age += dt;
	TickTownGimmicks(r);
	// おみこし・こまの輪の休み時間と、おみこしの子分
	for (auto& g : gimmicks_)
		g.rest = std::max(0.f, g.rest - dt);
	TickMikoshiHelpers(r, life_.bodies[0].at, dt);
	// 消火栓の放水で流れ落ちる物・霧・虹
	TickHose(r, dt);
	gimmickJets_.erase(
	    std::remove_if(
	        gimmickJets_.begin(), gimmickJets_.end(),
	        [](const GimmickJet& j) { return j.age > Chrono::GimmickShotTime + .18f; }),
	    gimmickJets_.end());
	for (size_t gi = 0; gi < gimmicks_.size(); ++gi)
		GimmickBehaviorFor(gimmicks_[gi].kind).TickWorld(*this, r, ctx, gi, dt);
}
// 乗っている間の構図 (だるま落としは体とだるまの全体が入るように広く引く)
bool ChronoSystem::GimmickCameraSubject(Chrono::LifeCameraSubject& subject) const {
	if (!GimmickRiding())
		return false;
	const auto& g = gimmicks_[size_t(gimmickRide_.index)];
	return GimmickBehaviorFor(g.kind).CameraSubject(*this, g, subject);
}
// 作動範囲の膜: 輪の縁から垂直に立ち、上へ消えていく光の膜。範囲に入ると濃く光り、小さすぎるときは赤くなる。
// 終わったギミックと、乗っている間のそのギミック (と液体の道の反対側の端) は出さない
void ChronoSystem::DrawGimmickCurtains(GameContext& ctx) {
	if (!gimmickCurtain_ || life_.bodies.empty())
		return;
	const bool tooSmall = gimmickNear_ >= 0 && DevourSizeCm(CurrentDevourStage(), life_.bodies[0].mass) + 1e-3f <
	                                               gimmicks_[size_t(gimmickNear_)].minCm;
	const int riding = gimmickRide_.index, linked = riding >= 0 ? gimmicks_[size_t(riding)].link : -1;
	for (size_t i = 0; i < gimmicks_.size(); ++i) {
		const auto& g = gimmicks_[i];
		if (g.done || int(i) == riding || int(i) == linked)
			continue;
		const bool inside = int(i) == gimmickNear_;
		if ((g.quiet && !inside) || g.rest > 0)
			continue;
		const float height = Chrono::GimmickCurtainHeight(g.radius);
		// 坂の町では縁の下の端を地面に合わせた膜 (大きさは作るときに入れてあるので、ここでは伸ばさない)
		const uint32_t shaped = GimmickCurtainMesh(i);
		Engine::Transform t;
		t.translate = EV(g.at + V{0, .05f, 0});
		t.scale = shaped ? Engine::Vector3{1, 1, 1} : Engine::Vector3{g.radius, height, g.radius};
		Engine::Vector4 color = inside && tooSmall ? Engine::Vector4{.95f, .2f, .12f, .85f}
		                        : inside           ? Engine::Vector4{1, .66f, .1f, .95f}
		                                           : Engine::Vector4{1, .52f, .05f, .8f};
		if (inside)
			color.w *= .85f + .15f * std::sin(life_.age * 7);
		ctx.renderer->DrawMeshInstanced(shaped ? shaped : gimmickCurtain_, white_, t, color, "GimmickCurtain");
	}
}
// 坂の町の膜: 縁に沿って地面の高さを測り、下の端をその高さに置いた膜を返す (坂でも縁が地面から浮かない)。
// 縁の地面がほぼ平らなら 0 (共通の膜をそのまま使う)。位置と半径が変わったときだけ測り直す
uint32_t ChronoSystem::GimmickCurtainMesh(size_t index) {
	auto& g = gimmicks_[index];
	if (!devour_ || CurrentDevourStage().map != "slope")
		return 0;
	if (g.curtainAt.x == g.at.x && g.curtainAt.y == g.at.y && g.curtainAt.z == g.at.z && g.curtainRadius == g.radius)
		return g.curtainSlot >= 0 ? gimmickCurtains_[size_t(g.curtainSlot)] : 0;
	g.curtainAt = g.at;
	g.curtainRadius = g.radius;
	g.curtainSlot = -1;
	std::vector<Engine::VertexData> vertices;
	if (!CurtainVertices(g.at, g.radius, vertices))
		return 0;
	constexpr int segments = CurtainSegments;
	if (gimmickCurtains_.size() <= index) {
		std::vector<uint32_t> indices;
		for (uint32_t i = 0; i < uint32_t(segments); ++i) {
			uint32_t a = i * 2;
			indices.insert(indices.end(), {a, a + 1, a + 3, a, a + 3, a + 2});
		}
		while (gimmickCurtains_.size() <= index)
			gimmickCurtains_.push_back(Engine::Renderer::GetInstance()->CreateDynamicMesh(vertices, indices));
	} else
		Engine::Renderer::GetInstance()->UpdateDynamicMesh(gimmickCurtains_[index], vertices);
	g.curtainSlot = int(index);
	return gimmickCurtains_[index];
}
// 縁に沿って地面の高さを測り、下の端をその高さに置いた膜の頂点 (中心からの位置) を作る。
// 縁の地面がほぼ平らなら false を返す (頂点は作る)
bool ChronoSystem::CurtainVertices(V at, float radius, std::vector<Engine::VertexData>& vertices) {
	constexpr int segments = CurtainSegments;
	constexpr float flat = .15f;
	const float height = Chrono::GimmickCurtainHeight(radius);
	float rise[segments + 1];
	float low = 1e9f, high = -1e9f;
	for (int i = 0; i <= segments; ++i) {
		const float a = 6.2831853f * float(i) / float(segments);
		rise[i] = InkGround(at + V{std::cos(a) * radius, 0, std::sin(a) * radius}) - at.y;
		low = std::min(low, rise[i]);
		high = std::max(high, rise[i]);
	}
	vertices.clear();
	for (int i = 0; i <= segments; ++i) {
		const float a = 6.2831853f * float(i) / float(segments), c = std::cos(a), s = std::sin(a);
		for (int k = 0; k < 2; ++k)
			vertices.push_back(
			    {{c * radius, rise[i] + float(k) * height, s * radius, 1},
			     {float(i) / float(segments), float(k)},
			     {c, 0, s}});
	}
	return high - low >= flat || std::abs(low) >= flat;
}
// 設置型の掃除機の膜: ほかのギミックと同じ光の膜を、台座の輪の縁に立てる。
// 使えるときは橙 (輪の中では濃く脈打つ)、休み中は灰色で薄く、休みが明けるにつれて橙へ戻る
void ChronoSystem::DrawVacuumCurtain(GameContext& ctx) {
	const auto& st = vacuumStation_;
	if (!devour_ || !st.active || life_.bodies.empty() || life_.bodies[0].action == LifeAction::Vacuum)
		return;
	const float radius = DevourVacuumStationRadius;
	const V base{st.at.x, InkGround(V{st.at.x, st.at.y + 2, st.at.z}), st.at.z};
	auto* render = Engine::Renderer::GetInstance();
	if (!vacuumCurtain_ || vacuumCurtainAt_.x != base.x || vacuumCurtainAt_.y != base.y ||
	    vacuumCurtainAt_.z != base.z) {
		std::vector<Engine::VertexData> vertices;
		CurtainVertices(base, radius, vertices);
		if (!vacuumCurtain_) {
			std::vector<uint32_t> indices;
			for (uint32_t i = 0; i < uint32_t(CurtainSegments); ++i) {
				const uint32_t a = i * 2;
				indices.insert(indices.end(), {a, a + 1, a + 3, a, a + 3, a + 2});
			}
			vacuumCurtain_ = render->CreateDynamicMesh(vertices, indices);
		} else
			render->UpdateDynamicMesh(vacuumCurtain_, vertices);
		vacuumCurtainAt_ = base;
	}
	Engine::Vector4 color;
	if (st.rest > 0) {
		const float ready = 1 - std::clamp(st.rest / Chrono::DevourVacuumStationRest, 0.f, 1.f), warm = ready * ready;
		color = {.55f + .45f * warm, .55f, .58f - .5f * warm, .45f};
	} else if (st.inside)
		color = {1, .66f, .1f, .95f * (.85f + .15f * std::sin(life_.age * 7))};
	else
		color = {1, .52f, .05f, .8f};
	Engine::Transform t;
	t.translate = EV(base + V{0, .05f, 0});
	t.scale = {1, 1, 1};
	ctx.renderer->DrawMeshInstanced(vacuumCurtain_, white_, t, color, "GimmickCurtain");
}
// 水鉄砲の水を、体と同じ液体の管として描く (撃った瞬間に伸びて、届くと細くなって消える)
void ChronoSystem::GimmickJets(std::vector<Engine::Renderer::FluidTendril>& arms) const {
	const float scale = life_.bodies.empty() ? 1 : LifeScale(life_.bodies[0].mass);
	for (const auto& jet : gimmickJets_) {
		float u = std::clamp(jet.age / Chrono::GimmickShotTime, 0.f, 1.f),
		      fade = jet.age > Chrono::GimmickShotTime ? 1 - (jet.age - Chrono::GimmickShotTime) / .18f : 1;
		V tip = Lerp(jet.from, jet.to, u);
		const float radius = .55f * scale * std::max(.2f, fade);
		const int segments = 6;
		V previous = jet.from;
		for (int k = 1; k <= segments; ++k) {
			float t = float(k) / float(segments);
			V at = Lerp(jet.from, tip, t);
			at.y += std::sin(t * 3.1415927f) * 1.5f * scale * u;
			arms.push_back({EV(previous), radius, EV(at), radius * (1 - .2f * t)});
			previous = at;
		}
	}
}
// 絵の具の色と同じ色の物は多く増える
float ChronoSystem::GimmickFoodBonus(const Chrono::LifeCollectible& prop) const {
	if (devourPaint_.w <= 0 || prop.visual == kNone)
		return 1;
	auto found = cityVisuals_.find(prop.visual);
	if (found == cityVisuals_.end())
		return 1;
	const auto& c = found->second.color;
	return Chrono::GimmickSameColor(c.x, c.y, c.z, devourPaint_.x, devourPaint_.y, devourPaint_.z)
	           ? Chrono::GimmickPaintBonus
	           : 1.f;
}
// 乗っている間の操作 (下の操作の札)
void ChronoSystem::GimmickRidePrompts(std::vector<UI::Scale::Prompt>& out) const {
	if (!GimmickRiding())
		return;
	GimmickBehaviorFor(gimmicks_[size_t(gimmickRide_.index)].kind).RidePrompts(out);
}
// 作動範囲の中で押せる操作: 「変形キー ギミックの名前」。小さすぎるときは薄くして、何 cm から使えるかを添える
bool ChronoSystem::GimmickNearPrompt(UI::Scale::Prompt& out) const {
	if (GimmickRiding())
		return false;
	// 設置型の掃除機: 台座の輪の中なら同じ吹き出しで出す。休み中は薄くして、あと何秒かを添える
	if (gimmickNear_ < 0) {
		const auto& st = vacuumStation_;
		if (!devour_ || !st.active || !st.inside || life_.bodies.empty() || life_.bodies[0].action != LifeAction::Idle)
			return false;
		const bool resting = st.rest > 0;
		out = {
		    UI::Scale::KeyMorph,
		    "掃除機",
		    "",
		    resting ? "休み あと " + std::to_string(int(std::ceil(st.rest))) + " 秒" : "",
		    resting,
		    morphKeyFlash_};
		return true;
	}
	const auto& g = gimmicks_[size_t(gimmickNear_)];
	const bool tooSmall = DevourSizeCm(CurrentDevourStage(), life_.bodies[0].mass) + 1e-3f < g.minCm;
	out = {UI::Scale::KeyMorph, g.name, "", tooSmall ? DevourSizeText(g.minCm) + " から" : "", tooSmall,
	       morphKeyFlash_};
	return true;
}
// 乗っている間の画面の印 (だるま落としの照準など)
void ChronoSystem::DrawGimmickMarks(UI::Canvas& ui, GameContext& ctx) {
	if (!GimmickRiding())
		return;
	const auto& g = gimmicks_[size_t(gimmickRide_.index)];
	GimmickBehaviorFor(g.kind).DrawMarks(*this, g, ui, ctx);
}
} // namespace Game
