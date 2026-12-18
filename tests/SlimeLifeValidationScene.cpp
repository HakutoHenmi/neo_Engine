// SlimeLifeValidationScene.cpp
// 部屋と坂の町でカメラ・移動・祭りの場面を動かして確かめる。
#include "SlimeLifeValidationScene.h"

void SlimeLifeValidationScene::UpdateRoomCamera() {
	using namespace Game;
	using namespace Game::Chrono;
	auto player = FindObjectByName("Player");
	auto& input = GetComponents().get<ControlFrame>(player);
	input = {};
	auto* chrono = GetChronoSystem();
	auto& life = const_cast<SlimeLife&>(chrono->LifeState());
	auto& body = life.bodies[0];
	// 名前・体の位置・向き (カメラはこの向きの後ろに付く)・見下ろす角度
	struct Shot {
		const char* name;
		Vec at;
		float yaw, pitch;
	};
	static const Shot shots[] = {
	    {"bed-corner", {-286, 0, -286}, .785f, .3f},  // ベッドの下の部屋の角。カメラは角の方へ下がる
	    {"bed-leg", {-55, 0, -175}, .785f, .3f},      // ベッドの脚の手前。カメラは脚の方へ下がる
	    {"under-bed", {-150, 0, -215}, 3.1416f, .3f}, // ベッドの下から外を見る
	    {"wall-back", {0, 0, -292}, 0, .3f},          // 壁を背にする
	    {"room-corner", {288, 0, -288}, -.785f, .3f}, // 部屋の角
	    {"desk-leg", {165, 0, -221}, -.785f, .3f},    // 机の脚の手前
	    {"bookshelf", {250, 0, -60}, -1.5708f, .3f},  // 本棚を背にする
	    {"partition", {150, 0, 70}, 0, .3f},          // 和室から、間の壁を背にする
	    {"rug-props", {60, 0, -100}, .5f, .2f},       // 小物の多い所
	    {"bowling-lane", {0, 0, -8}, 3.1416f, .25f},  // ボウリングのレーンの向こう側 (カメラはレーンの上)
	    {"kotatsu-up", {-205, 0, 176}, 1.5708f, .3f}, // こたつ布団の坂を登る向き
	    {"kotatsu-side", {-205, 0, 176}, 0, .3f}};    // こたつ布団の坂を横切る向き
	constexpr int count = int(std::size(shots));
	if (frames_ < 40) {
		++frames_;
		Game::GameScene::Update();
		return;
	}
	const auto& shot = shots[size_t(cameraShot_)];
	input.yaw = shot.yaw;
	input.pitch = shot.pitch;
	if (cameraClock_ == 0) {
		Vec at = shot.at;
		at.y = RoomGround(at + Vec{0, 1, 0}) + 1.25f;
		body.at = at;
		body.forward = body.liquidForward = {std::sin(shot.yaw), 0, std::cos(shot.yaw)};
		GetComponents().get<Player>(player).velocity = {};
		auto& t = GetComponents().get<TransformComponent>(player);
		t.translate = {at.x, at.y, at.z};
	}
	float before = life.age;
	Game::GameScene::Update();
	++frames_;
	cameraClock_ += std::max(life.age - before, 1.f / 120);
	if (cameraClock_ >= 1.6f) {
		const auto eye = GetCamera().Position();
		const float gap = std::sqrt(
		    (eye.x - body.at.x) * (eye.x - body.at.x) + (eye.y - body.at.y) * (eye.y - body.at.y) +
		    (eye.z - body.at.z) * (eye.z - body.at.z));
		int faded = 0;
		for (auto e : GetComponents().view<CameraOccluder>())
			if (GetComponents().get<CameraOccluder>(e).opacity < .5f)
				++faded;
		char line[256];
		snprintf(
		    line, sizeof(line), "%s camera=(%.1f,%.1f,%.1f) body=(%.1f,%.1f,%.1f) gap=%.1f faded=%d", shot.name, eye.x,
		    eye.y, eye.z, body.at.x, body.at.y, body.at.z, gap, faded);
		cameraNotes_ += line;
		// 坂の上: 体の底が地面からどれだけ離れているか (坂の上側と下側の半分ごと、低い方から 5% の粒子)。
		// 0 に近いほど坂に沿っている (負は地面に埋まり、正は浮いている)。こたつ布団の坂は +x の向きに上る
		if (std::string(shot.name).rfind("kotatsu", 0) == 0) {
			const auto& snapshot = GetRenderer()->GetFluidBodySnapshot();
			std::vector<float> up, down;
			for (const auto& offset : snapshot.offsets) {
				const Vec p{snapshot.core.x + offset.x, snapshot.core.y + offset.y, snapshot.core.z + offset.z};
				if (std::abs(p.x - body.at.x) > 20 || std::abs(p.z - body.at.z) > 20)
					continue;
				(p.x > body.at.x ? up : down).push_back(p.y - RoomGround(p + Vec{0, 30, 0}));
			}
			auto bottom = [](std::vector<float>& v) {
				if (v.empty())
					return 0.f;
				std::sort(v.begin(), v.end());
				return v[v.size() / 20];
			};
			char slope[96];
			snprintf(slope, sizeof(slope), " bottom_uphill=%.2f bottom_downhill=%.2f", bottom(up), bottom(down));
			cameraNotes_ += slope;
		}
		cameraNotes_ += "\n";
		std::wstring path = L"tests/out/room-camera-";
		for (const char* c = shot.name; *c; ++c)
			path += wchar_t(*c);
		path += L".png";
		Capture(path.c_str());
		cameraClock_ = 0;
		if (++cameraShot_ >= count) {
			std::ofstream("tests/out/room-camera.txt") << cameraNotes_;
			PostQuitMessage(0);
		}
	}
	if (frames_ > 4000) {
		std::ofstream("tests/out/room-camera.txt") << "timeout\n" << cameraNotes_;
		PostQuitMessage(2);
	}
}

void SlimeLifeValidationScene::UpdateSlopeTour() {
	using namespace Game;
	using namespace Game::Chrono;
	auto player = FindObjectByName("Player");
	auto& input = GetComponents().get<ControlFrame>(player);
	input = {};
	auto* chrono = GetChronoSystem();
	auto& life = const_cast<SlimeLife&>(chrono->LifeState());
	auto& body = life.bodies[0];
	// 名前・位置 (メートル)・向き・見下ろす角度・体の大きさ (cm)
	struct Shot {
		const char* name;
		float x, z, yaw, pitch, cm;
	};
	static const Shot shots[] = {
	    // 石段のまわり (段差の角の斜めの三角形・地面の下が見える穴がないか。大きくする撮影より前に撮る: 大きい体から縮めた直後は液体が広がったまま)
	    {"shrine-stairs-low", -54, 67, -.67f, .2f, 113},
	    {"shrine-stairs-mid", -62, 78, -.67f, .3f, 113},
	    {"shrine-stairs-top", -71, 91, 2.47f, .55f, 113},
	    {"tera-stairs", 21, 18, 0, .25f, 113},
	    {"roji-stairs", -39, -48, 0, .25f, 113},
	    {"roji2-stairs", 40, -57, 0, .25f, 113},
	    {"start", -8, -96.7f, 0, .3f, 100},
	    {"dandanzaka-low", -14, -75, -.67f, .25f, 150},
	    {"shotengai", -40, -57, 1.5708f, .3f, 200},
	    {"sento", 12, -61, 3.1416f, .3f, 300},
	    {"lots-east", 30, -2, -1.5708f, .35f, 300},
	    {"dandanzaka-bend", -55, -38, -.41f, .3f, 300},
	    {"park", 62, 6, 0, .35f, 300},
	    {"temple-gate", 22, 30, 0, .3f, 400},
	    {"temple", 24, 47, 3.1416f, .4f, 600},
	    {"dandanzaka-top", -30, 50, -.9f, .3f, 400},
	    {"shrine", -73, 96, -.63f, .35f, 800},
	    {"tsuzura", 114, -18, -1.5708f, .45f, 400},
	    {"plateau", 85, 85, 0, .45f, 1500},
	    {"overview", 0, -115, 0, .7f, 9000},
	    // 視点を一番下げる (床の近くまで下がるか・坂の途中で地面に埋まらないか)・町の端の塀
	    {"low-valley", -8, -96.7f, 0, -.7f, 100},
	    {"low-slope", -30, -55, -.9f, -.7f, 300},
	    {"border-west", -112, -10, -1.5708f, .6f, 500},
	    {"border-corner", -105, 108, -2.356f, .65f, 1200}};
	constexpr int count = int(std::size(shots));
	const float m = SlopeData().unit;
	if (frames_ < 40) {
		++frames_;
		Game::GameScene::Update();
		return;
	}
	if (frames_ == 40) {
		char line[160];
		snprintf(
		    line, sizeof(line), "props=%zu lots=%zu roads=%zu stairs=%zu\n", life.props.size(), SlopeData().lots.size(),
		    SlopeData().roads.size(), SlopeData().stairs.size());
		slopeNotes_ += line;
		// 地面に触れる部分ごとの丸: 鳥居の柱の間 (中心) を体が通れるか。鳥居に一番近い物の丸を書く
		size_t withFeet = 0;
		for (const auto& prop : life.props)
			withFeet += prop.feet.empty() ? 0 : 1;
		const Vec torii{-73 * m, 0, 93.5f * m};
		const LifeCollectible* gate = nullptr;
		float best = 1e9f;
		for (const auto& prop : life.props) {
			const float d = std::hypot(prop.at.x - torii.x, prop.at.z - torii.z);
			if (d < best && !prop.feet.empty()) {
				best = d;
				gate = &prop;
			}
		}
		snprintf(line, sizeof(line), "feet props=%zu\n", withFeet);
		slopeNotes_ += line;
		// 正面のある物の向き: 正面の 0.9m 先が 0.5m より高い段 (擁壁) になっている物の数 (後ろ向きに置き直したあとも残る物)
		{
			int fronted = 0, walled = 0;
			std::string examples;
			for (auto e : GetComponents().view<TransformComponent, NameComponent>()) {
				const auto& name = GetComponents().get<NameComponent>(e).name;
				bool hasFront = false;
				for (const auto& id : SlopeData().fronts)
					hasFront |= name == "Chrono Lowpoly " + id;
				if (!hasFront)
					continue;
				++fronted;
				const auto& t = GetComponents().get<TransformComponent>(e);
				const Vec at{t.translate.x, 0, t.translate.z};
				const Vec probe = at + Vec{std::sin(t.rotate.y), 0, std::cos(t.rotate.y)} * (.9f * m);
				if (SlopeGround(probe) - SlopeGround(at) > .5f * m) {
					++walled;
					if (examples.size() < 200)
						examples += " " + name.substr(15) + "(" + std::to_string(int(at.x / m)) + "," +
						            std::to_string(int(at.z / m)) + ")";
				}
			}
			slopeNotes_ +=
			    "fronts=" + std::to_string(fronted) + " facing_wall=" + std::to_string(walled) + examples + "\n";
		}
		// 物の大きさの分布 (覆うのに要る半径 m ごとの数と成長の量の合計)。育つ段階ごとに食べごろの物が足りているか
		{
			const float edges[] = {.15f, .3f, .5f, .8f, 1.2f, 2, 3, 5, 1e9f};
			int binCount[9] = {};
			float reward[9] = {};
			for (const auto& prop : life.props) {
				if (prop.reward <= 0)
					continue;
				const float r = prop.radius / m;
				int b = 0;
				while (r > edges[b])
					++b;
				++binCount[b];
				reward[b] += prop.reward;
			}
			std::string text = "sizes";
			for (int b = 0; b < 9; ++b) {
				char cell[64];
				snprintf(cell, sizeof(cell), " <%.2gm:%d/%.0f", edges[b], binCount[b], reward[b]);
				text += cell;
			}
			slopeNotes_ += text + "\n";
		}
		// 物の一覧 (育ち方の見積もり scripts/terrain/simulate_growth.py に使う)
		{
			std::ofstream csv("tests/out/slope-props.csv");
			csv << "x,y,z,radius,reward\n";
			for (const auto& prop : life.props)
				if (prop.reward > 0)
					csv << prop.at.x / m << "," << prop.at.y / m << "," << prop.at.z / m << "," << prop.radius / m
					    << "," << prop.reward << "\n";
		}
		{
			const auto [routes, dancing] = chrono->DevourMoverCounts();
			slopeNotes_ += "movers routes=" + std::to_string(routes) + " dancing=" + std::to_string(dancing) + "\n";
		}
		if (gate) {
			float clear = 1e9f;
			for (const auto& f : gate->feet) {
				clear = std::min(clear, std::hypot(gate->at.x + f.x - torii.x, gate->at.z + f.z - torii.z) - f.y);
				snprintf(line, sizeof(line), "torii foot (%.1f,%.1f) r=%.2f\n", f.x / m, f.z / m, f.y / m);
				slopeNotes_ += line;
			}
			snprintf(line, sizeof(line), "torii center clear=%.2fm whole-foot=%.2fm\n", clear / m, gate->foot / m);
			slopeNotes_ += line;
		}
	}
	const auto& shot = shots[size_t(slopeShot_)];
	input.yaw = shot.yaw;
	input.pitch = shot.pitch;
	if (slopeClock_ == 0) {
		Vec at{shot.x * m, 0, shot.z * m};
		at.y = SlopeGround(at) + 1.25f;
		body.at = at;
		const DevourStage* slope = &DevourStages().back();
		for (const auto& s : DevourStages())
			if (s.map == "slope")
				slope = &s;
		body.mass = DevourGoalMass(*slope, shot.cm);
		body.forward = body.liquidForward = {std::sin(shot.yaw), 0, std::cos(shot.yaw)};
		GetComponents().get<Player>(player).velocity = {};
		auto& t = GetComponents().get<TransformComponent>(player);
		t.translate = {at.x, at.y, at.z};
	}
	float before = life.age;
	Game::GameScene::Update();
	++frames_;
	slopeClock_ += std::max(life.age - before, 1.f / 120);
	if (slopeClock_ >= 2.f) {
		const auto eye = GetCamera().Position();
		char line[256];
		snprintf(
		    line, sizeof(line), "%s body=(%.1f,%.1f,%.1f) ground=%.1f camera=(%.1f,%.1f,%.1f) camera_ground=%.1f\n",
		    shot.name, body.at.x, body.at.y, body.at.z, SlopeGround(body.at), eye.x, eye.y, eye.z,
		    SlopeGround({eye.x, 0, eye.z}));
		slopeNotes_ += line;
		std::wstring path = L"tests/out/slope-tour-";
		for (const char* c = shot.name; *c; ++c)
			path += wchar_t(*c);
		path += L".png";
		Capture(path.c_str());
		slopeClock_ = 0;
		if (++slopeShot_ >= count) {
			std::ofstream("tests/out/slope-tour.txt") << slopeNotes_;
			PostQuitMessage(0);
		}
	}
	if (frames_ > 6000) {
		std::ofstream("tests/out/slope-tour.txt") << "timeout\n" << slopeNotes_;
		PostQuitMessage(2);
	}
}

void SlimeLifeValidationScene::UpdateSlopeRide() {
	using namespace Game;
	using namespace Game::Chrono;
	auto player = FindObjectByName("Player");
	auto& input = GetComponents().get<ControlFrame>(player);
	input = {};
	auto* chrono = GetChronoSystem();
	auto& life = const_cast<SlimeLife&>(chrono->LifeState());
	auto& body = life.bodies[0];
	const float m = SlopeData().unit;
	if (frames_ < 40) {
		++frames_;
		Game::GameScene::Update();
		return;
	}
	const auto views = chrono->TownGimmicks();
	auto place = [&](Vec at) {
		at.y = SlopeGround(at) + 1.25f;
		body.at = at;
		body.action = LifeAction::Idle;
		GetComponents().get<Player>(player).velocity = {};
		auto& t = GetComponents().get<TransformComponent>(player);
		t.translate = {at.x, at.y, at.z};
		chrono->RequestFluidReseed();
	};
	auto finish = [&](int code) {
		std::ofstream("tests/out/slope-ride.txt") << rideNotes_;
		PostQuitMessage(code);
	};
	static std::set<std::wstring> taken;
	auto shot = [&](float at, const wchar_t* name) {
		if (rideClock_ >= at && taken.insert(name).second) {
			std::wstring path = std::wstring(L"tests/out/slope-ride-") + name + L".png";
			Capture(path.c_str());
		}
	};
	if (frames_ == 40) {
		int wires = 0, gliders = 0;
		for (const auto& v : views) {
			wires += v.kind == int(GimmickKind::Wire);
			gliders += v.kind == int(GimmickKind::Glide);
		}
		rideNotes_ += "poles=" + std::to_string(wires) + " edges=" + std::to_string(chrono->TownWireEdges(false)) +
		              " gliders=" + std::to_string(gliders) + "\n";
	}
	// 体の高さ (地面から) と、始めの位置からの水平の距離を記録する
	auto track = [&]() {
		const bool riding = chrono->GimmickRidingNow();
		rideSeen_ |= riding;
		if (riding) {
			rideLift_ = std::max(rideLift_, (body.at.y - SlopeGround(body.at)) / m);
			rideAir_ += 1.f / 60;
		}
		Vec d = body.at - rideStart_;
		d.y = 0;
		rideDist_ = std::max(rideDist_, Length(d) / m);
	};
	auto reset = [&]() {
		rideClock_ = 0;
		rideLift_ = rideDist_ = rideAir_ = 0;
		rideSeen_ = false;
		rideFresh_ = true;
		++rideStep_;
	};
	float before = life.age;
	if (rideStep_ == 0) {
		// 電線: 電線が一番多い電柱の下から登り、一番近い隣の電柱の方へスティックを倒して走る。3.5 秒で飛び降りる
		static Vec toward{0, 0, 1};
		if (rideFresh_) {
			rideFresh_ = false;
			const TownGimmickView* pick = nullptr;
			for (const auto& v : views)
				if (v.kind == int(GimmickKind::Wire) && !v.done && (!pick || v.edges > pick->edges))
					pick = &v;
			if (!pick) {
				rideNotes_ += "wire none\n";
				finish(2);
				return;
			}
			float best = 1e9f;
			for (const auto& v : views)
				if (v.kind == int(GimmickKind::Wire) && &v != pick) {
					Vec d = v.at - pick->at;
					d.y = 0;
					if (Length(d) > 1 && Length(d) < best) {
						best = Length(d);
						toward = Unit(d);
					}
				}
			place(pick->at + Vec{.8f * m, 0, 0});
			rideStart_ = body.at;
		}
		// (1.5 秒までは柱の上で止まって、体が見えるかを撮る)
		input.yaw = std::atan2(toward.x, toward.z);
		input.pitch = .35f;
		input.attack = rideClock_ < .05f || (rideClock_ > 4.5f && rideClock_ < 4.55f);
		input.move = {0, 0, rideClock_ > 1.5f && rideClock_ < 4.5f ? 1.f : 0.f};
		shot(.12f, L"wire-start");
		shot(.3f, L"wire-climb");
		shot(4.8f, L"wire-fall");
		shot(1.2f, L"wire-top");
		if (rideClock_ > 1.2f && taken.insert(L"debug-top").second) {
			const auto eye = GetCamera().Position();
			char why[260];
			snprintf(
			    why, sizeof(why),
			    "wire_top body=(%.1f,%.1f,%.1f) eye=(%.1f,%.1f,%.1f) ground=%.1f shape=%d riding=%d mass=%.0f",
			    body.at.x / m, body.at.y / m, body.at.z / m, eye.x / m, eye.y / m, eye.z / m, SlopeGround(body.at) / m,
			    chrono->GimmickRideShape(), int(chrono->GimmickRidingNow()), body.mass);
			rideNotes_ += why;
			rideNotes_ += "\n";
		}
		shot(2.2f, L"wire-run");
		shot(2.7f, L"wire-mid");
		shot(3.5f, L"wire-far");
		Game::GameScene::Update();
		++frames_;
		rideClock_ += std::max(life.age - before, 1.f / 120);
		track();
		if (rideClock_ > 8) {
			const bool landed = !chrono->GimmickRidingNow();
			char line[200];
			snprintf(
			    line, sizeof(line), "wire rode=%d lift=%.1fm dist=%.1fm landed=%d\n", int(rideSeen_), rideLift_,
			    rideDist_, int(landed));
			rideNotes_ += line;
			reset();
		}
		return;
	}
	if (rideStep_ == 1) {
		// こいのぼりの前に、スタートのおやつを飲んでおく (こいのぼりの形の中に物が収まるかを見る)
		if (rideFresh_) {
			rideFresh_ = false;
			place(Vec{-8 * m, 0, -96.7f * m});
			body.forward = {0, 0, 1};
		}
		input.yaw = 0;
		input.pitch = .3f;
		input.move = {0, 0, 1};
		input.absorb = std::fmod(rideClock_, .45f) < .12f;
		Game::GameScene::Update();
		++frames_;
		rideClock_ += std::max(life.age - before, 1.f / 120);
		if (rideClock_ > 4) {
			rideNotes_ += "ate=" + std::to_string(life.absorbed) + "\n";
			reset();
		}
		return;
	}
	if (rideStep_ == 2) {
		// こいのぼり: 西の丘のこいのぼりから町の真ん中へ向いて飛ぶ。2.5 秒から右へ曲がり、4.5 秒から押し下げ、5.5 秒から引き上げる
		if (rideFresh_) {
			rideFresh_ = false;
			const TownGimmickView* pick = nullptr;
			float best = 1e9f;
			const Vec hill{-118 * m, 0, 40 * m};
			for (const auto& v : views)
				if (v.kind == int(GimmickKind::Glide)) {
					Vec d = v.at - hill;
					d.y = 0;
					if (Length(d) < best) {
						best = Length(d);
						pick = &v;
					}
				}
			if (!pick) {
				rideNotes_ += "glide none\n";
				finish(2);
				return;
			}
			Vec spot = pick->at + Vec{1.6f * m, 0, 0};
			float level = 1e9f;
			for (int k = 0; k < 8; ++k) {
				const float a = 6.2831853f * float(k) / 8;
				const Vec at = pick->at + Vec{std::cos(a), 0, std::sin(a)} * (1.6f * m);
				const float gap = std::abs(SlopeGround(at) - pick->at.y);
				if (gap < level) {
					level = gap;
					spot = at;
				}
			}
			place(spot);
			rideStart_ = body.at;
			body.forward = {1, 0, 0};
		}
		const bool riding = chrono->GimmickRidingNow();
		// (カメラは体の向きについていく: ゲームではこいのぼりがカメラを回す)
		input.yaw = rideClock_ < .1f ? 1.5708f : std::atan2(body.forward.x, body.forward.z);
		input.pitch = .3f;
		input.attack = rideClock_ < .05f;
		input.move = {
		    rideClock_ > 2.5f && rideClock_ < 4.5f ? 1.f : 0.f, 0,
		    rideClock_ > 4.5f && rideClock_ < 5.5f   ? 1.f
		    : rideClock_ > 5.5f && rideClock_ < 6.5f ? -1.f
		                                             : 0.f};
		if (rideClock_ > .5f && rideClock_ - .5f < 1.f / 30 && !rideSeen_) {
			char why[220];
			snprintf(
			    why, sizeof(why), "glide_debug body=(%.0f,%.0f,%.0f) ground=%.1f action=%d riding=%d\n", body.at.x / m,
			    body.at.y / m, body.at.z / m, SlopeGround(body.at) / m, int(body.action), int(riding));
			rideNotes_ += why;
			for (const auto& v : views)
				if (v.kind == int(GimmickKind::Glide)) {
					snprintf(
					    why, sizeof(why), "  glider at=(%.0f,%.1f,%.0f) done=%d\n", v.at.x / m, v.at.y / m, v.at.z / m,
					    int(v.done));
					rideNotes_ += why;
				}
		}
		shot(1.2f, L"glide-launch");
		shot(3.5f, L"glide-turn");
		shot(6.f, L"glide-climb");
		Game::GameScene::Update();
		++frames_;
		rideClock_ += std::max(life.age - before, 1.f / 120);
		track();
		if ((rideSeen_ && !riding && rideClock_ > 1) || rideClock_ > 40) {
			char line[200];
			snprintf(
			    line, sizeof(line), "glide rode=%d lift=%.1fm dist=%.1fm air=%.1fs time=%.1fs\n", int(rideSeen_),
			    rideLift_, rideDist_, rideAir_, rideClock_);
			rideNotes_ += line;
			Capture(L"tests/out/slope-ride-glide-land.png");
			reset();
		}
		return;
	}
	if (rideStep_ == 3) {
		// 電柱を飲む: 8m の体では覆えず、飲まれた (物が消えた) 電柱のギミックは止まり、その電線が消える
		if (rideFresh_) {
			rideFresh_ = false;
			const TownGimmickView* pick = nullptr;
			for (const auto& v : views)
				if (v.kind == int(GimmickKind::Wire) && !v.done && v.edges > 0) {
					pick = &v;
					break;
				}
			if (!pick) {
				rideNotes_ += "eat none\n";
				finish(2);
				return;
			}
			int index = -1;
			for (size_t i = 0; i < life.props.size(); ++i)
				if (life.props[i].visual == pick->anchor)
					index = int(i);
			if (index < 0) {
				rideNotes_ += "eat noprop\n";
				finish(2);
				return;
			}
			const DevourStage* slope = &DevourStages().back();
			for (const auto& s : DevourStages())
				if (s.map == "slope")
					slope = &s;
			const bool cannot = !DevourCanCover(DevourGoalMass(*slope, 800), life.props[size_t(index)].radius),
			           can = DevourCanCover(DevourGoalMass(*slope, 1300), life.props[size_t(index)].radius);
			const int edgesBefore = chrono->TownWireEdges(true);
			life.props[size_t(index)].active = false;
			rideStart_ = pick->at;
			rideNotes_ += "pole 8m_cannot=" + std::to_string(cannot) + " 13m_can=" + std::to_string(can) +
			              " edges_before=" + std::to_string(edgesBefore);
		}
		Game::GameScene::Update();
		++frames_;
		rideClock_ += std::max(life.age - before, 1.f / 120);
		if (rideClock_ > .3f) {
			bool done = false;
			int edges = -1;
			for (const auto& v : chrono->TownGimmicks())
				if (v.kind == int(GimmickKind::Wire) && Length(v.at - rideStart_) < .01f) {
					done = v.done;
					edges = v.edges;
				}
			rideNotes_ += " after=" + std::to_string(chrono->TownWireEdges(true)) + " done=" + std::to_string(done) +
			              " pole_edges=" + std::to_string(edges) + "\n";
			finish(0);
		}
		return;
	}
}

void SlimeLifeValidationScene::UpdateSlopeFestival() {
	using namespace Game;
	using namespace Game::Chrono;
	auto player = FindObjectByName("Player");
	auto& input = GetComponents().get<ControlFrame>(player);
	input = {};
	auto* chrono = GetChronoSystem();
	auto& life = const_cast<SlimeLife&>(chrono->LifeState());
	auto& body = life.bodies[0];
	const float m = SlopeData().unit;
	if (frames_ < 40) {
		++frames_;
		Game::GameScene::Update();
		return;
	}
	const auto views = chrono->TownGimmicks();
	const auto& stage = chrono->DevourStageInfo();
	auto place = [&](Vec at) {
		at.y = SlopeGround(at) + 1.25f;
		body.at = at;
		body.action = LifeAction::Idle;
		GetComponents().get<Player>(player).velocity = {};
		auto& t = GetComponents().get<TransformComponent>(player);
		t.translate = {at.x, at.y, at.z};
		chrono->RequestFluidReseed();
	};
	auto finish = [&](int code) {
		std::ofstream("tests/out/slope-festival.txt") << festNotes_;
		PostQuitMessage(code);
	};
	static std::set<std::wstring> taken;
	auto shot = [&](float at, const wchar_t* name) {
		if (festClock_ >= at && taken.insert(name).second) {
			std::wstring path = std::wstring(L"tests/out/slope-festival-") + name + L".png";
			Capture(path.c_str());
		}
	};
	auto pick = [&](GimmickKind kind, Vec around) -> const TownGimmickView* {
		const TownGimmickView* best = nullptr;
		float d = 1e9f;
		for (const auto& v : views)
			if (v.kind == int(kind)) {
				Vec e = v.at - around;
				e.y = 0;
				if (Length(e) < d) {
					d = Length(e);
					best = &v;
				}
			}
		return best;
	};
	auto begin = [&](GimmickKind kind, Vec around, float cm, float yaw) {
		const auto* g = pick(kind, around);
		if (!g) {
			festNotes_ += "none\n";
			finish(2);
			return false;
		}
		body.mass = body.health = body.maxHealth = DevourGoalMass(stage, cm);
		++life.revision;
		place(g->at);
		festLast_ = body.at;
		festDist_ = 0;
		festAte_ = int(life.absorbed);
		festHelpers_ = 0;
		festSeen_ = false;
		char line[160];
		snprintf(line, sizeof(line), "ring at=(%.1f,%.1f,%.1f)m ", g->at.x / m, g->at.y / m, g->at.z / m);
		festNotes_ += line;
		(void)yaw;
		return true;
	};
	float before = life.age;
	if (festStep_ == 0) {
		// おみこし: お寺の前の輪で担ぎ、2 秒から 10 秒まで前へ歩く
		if (festFresh_) {
			festFresh_ = false;
			if (!begin(GimmickKind::Mikoshi, Vec{18.5f * m, 0, 37.5f * m}, 300, 3.1416f))
				return;
		}
		input.yaw = 3.1416f;
		input.pitch = .35f;
		input.attack = festClock_ < .05f;
		input.move = {0, 0, festClock_ > 2 && festClock_ < 10 ? 1.f : 0.f};
		// 押した直後の操作の札の反応 (吹き出し・下の札が光る)
		shot(.12f, L"mikoshi-press");
		shot(.4f, L"mikoshi-press-late");
		shot(1.2f, L"mikoshi-form");
		shot(3.f, L"mikoshi-walk");
		shot(6.f, L"mikoshi-helpers");
		shot(9.f, L"mikoshi-late");
		Game::GameScene::Update();
		++frames_;
		festClock_ += std::max(life.age - before, 1.f / 120);
		festSeen_ |= chrono->GimmickRidingNow();
		festHelpers_ = std::max(festHelpers_, chrono->MikoshiHelperCount());
		{
			Vec d = body.at - festLast_;
			d.y = 0;
			festDist_ += Length(d) / m;
			festLast_ = body.at;
		}
		if (festClock_ > 18) {
			char line[220];
			snprintf(
			    line, sizeof(line), "mikoshi rode=%d ended=%d helpers_max=%zu helpers_left=%zu ate=%d walked=%.1fm\n",
			    int(festSeen_), int(!chrono->GimmickRidingNow()), festHelpers_, chrono->MikoshiHelperCount(),
			    int(life.absorbed) - festAte_, festDist_);
			festNotes_ += line;
			festClock_ = 0;
			festFresh_ = true;
			++festStep_;
		}
		return;
	}
	if (festStep_ == 1) {
		// こま: 商店街の輪で回し、まっすぐ放す (曲げない)
		if (festFresh_) {
			festFresh_ = false;
			if (!begin(GimmickKind::Koma, Vec{-4 * m, 0, -66 * m}, 200, 0))
				return;
		}
		input.yaw = -1.5708f;
		input.pitch = .35f;
		input.attack = festClock_ < .05f;
		shot(1.f, L"koma-form");
		shot(2.5f, L"koma-run");
		shot(5.f, L"koma-bounce");
		shot(8.f, L"koma-late");
		Game::GameScene::Update();
		++frames_;
		festClock_ += std::max(life.age - before, 1.f / 120);
		festSeen_ |= chrono->GimmickRidingNow();
		if (chrono->GimmickRidingNow())
			festHelpers_ = size_t(std::max(int(festHelpers_), chrono->GimmickRideBounces()));
		{
			Vec d = body.at - festLast_;
			d.y = 0;
			festDist_ += Length(d) / m;
			festLast_ = body.at;
		}
		if (festClock_ > 14) {
			char line[220];
			snprintf(
			    line, sizeof(line), "koma rode=%d ended=%d bounces=%zu ate=%d moved=%.1fm\n", int(festSeen_),
			    int(!chrono->GimmickRidingNow()), festHelpers_, int(life.absorbed) - festAte_, festDist_);
			festNotes_ += line;
			festClock_ = 0;
			festFresh_ = true;
			++festStep_;
		}
		return;
	}
	// 消火栓の放水は一旦はずした (slope_town.json の rides.hydrant が空) ので、置かれていなければここで終える
	if (festStep_ == 2 && !pick(GimmickKind::Hose, Vec{-17 * m, 0, 40 * m})) {
		festNotes_ += "hose skipped (no hydrant)\n";
		finish(0);
		return;
	}
	if (festStep_ == 2) {
		// 消火栓: 上の段の下り坂の消火栓で、5 秒まで坂の下りへ撃ち (押し流す)、そのあと振り返って反対へ撃つ (引き寄せる)
		if (festFresh_) {
			festFresh_ = false;
			festWashMax_ = festMistMax_ = 0;
			festRainbowMax_ = 0;
			if (!begin(GimmickKind::Hose, Vec{-17 * m, 0, 40 * m}, 250, 0))
				return;
		}
		// (肩越しの照準: 5 秒までは坂の下りを狙い、そのあと振り返って上りを狙う)
		const float down = std::atan2(.38f, -.92f);
		input.yaw = festClock_ < 5 ? down : down + 3.1416f;
		input.pitch = festClock_ < 5 ? .1f : .3f;
		input.attack = festClock_ < .05f;
		if (festClock_ > 2.5f && taken.insert(L"hose-debug").second) {
			const Vec im = chrono->HoseImpact(), nz = chrono->HoseNozzle();
			char why[200];
			snprintf(
			    why, sizeof(why), "hose_debug nozzle=(%.0f,%.0f,%.0f) impact=(%.0f,%.0f,%.0f) lob=%d", nz.x, nz.y, nz.z,
			    im.x, im.y, im.z, int(chrono->HoseLob()));
			festNotes_ += why;
			festNotes_ += " ";
		}
		if (festClock_ > 4.f && taken.insert(L"hose-water").second) {
			festNotes_ += "water_cells=" + std::to_string(chrono->HoseWaterCells()) + "\n";
		}
		shot(1.2f, L"hose-form");
		shot(2.5f, L"hose-wash");
		shot(4.5f, L"hose-rainbow");
		shot(4.f, L"hose-top");
		shot(7.5f, L"hose-pull");
		shot(10.5f, L"hose-late");
		Game::GameScene::Update();
		++frames_;
		festClock_ += std::max(life.age - before, 1.f / 120);
		festSeen_ |= chrono->GimmickRidingNow();
		festWashMax_ = std::max(festWashMax_, chrono->HoseWashCount());
		festMistMax_ = std::max(festMistMax_, chrono->HoseMistCount());
		festRainbowMax_ = std::max(festRainbowMax_, chrono->HoseRainbow());
		if (festClock_ > 15) {
			char line[260];
			snprintf(
			    line, sizeof(line), "hose rode=%d ended=%d washing_max=%zu mist_max=%zu rainbow=%.2f ate=%d\n",
			    int(festSeen_), int(!chrono->GimmickRidingNow()), festWashMax_, festMistMax_, festRainbowMax_,
			    int(life.absorbed) - festAte_);
			festNotes_ += line;
			finish(0);
		}
		return;
	}
}
