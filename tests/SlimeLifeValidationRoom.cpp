// SlimeLifeValidationRoom.cpp
// SlimeLifeValidationScene の部屋・坂の始まりの確認。
#include "SlimeLifeValidationScene.h"

void SlimeLifeValidationScene::UpdateRoomIntro() {
	using namespace Game;
	using namespace Game::Chrono;
	auto player = FindObjectByName("Player");
	auto& input = GetComponents().get<ControlFrame>(player);
	input = {};
	input.intro = true;
	input.pitch = .3f;
	auto* chrono = GetChronoSystem();
	auto& life = const_cast<SlimeLife&>(chrono->LifeState());
	auto& body = life.bodies[0];
	auto& clock = chrono->DevourClockState();
	if (frames_ < 40) {
		++frames_;
		Game::GameScene::Update();
		return;
	}
	// ベッドの下から出す (段差を越えた所へ置く)
	if (!introOut_) {
		introOut_ = true;
		body.at = {-84, 1.25f, -160};
		GetComponents().get<Player>(player).velocity = {};
		auto& t = GetComponents().get<TransformComponent>(player);
		t.translate = {body.at.x, body.at.y, body.at.z};
	}
	const float before = life.age, timeBefore = clock.left;
	Game::GameScene::Update();
	++frames_;
	introClock_ += std::max(life.age - before, 1.f / 120);
	auto note = [&](const char* name) {
		char line[200];
		snprintf(
		    line, sizeof(line), " %s(t=%.1f body=%.1f,%.1f,%.1f left=%.1f)", name, introClock_, body.at.x, body.at.y,
		    body.at.z, clock.left);
		introNotes_ += line;
	};
	// 目標の発表 (1 秒)・紹介の 3 つのカット (発表は 8 秒で自動で進む)・スタートの後
	struct Moment {
		float at;
		const char* name;
		const wchar_t* path;
	};
	static const Moment moments[] = {{1.5f, "briefing", L"tests/out/room-intro-briefing.png"},
	                                 {10.f, "tour-room", L"tests/out/room-intro-tour1.png"},
	                                 {12.8f, "tour-tatami", L"tests/out/room-intro-tour2.png"},
	                                 {15.5f, "tour-start", L"tests/out/room-intro-tour3.png"},
	                                 {18.f, "countdown", L"tests/out/room-intro-countdown.png"},
	                                 {20.3f, "started", L"tests/out/room-intro-start.png"},
	                                 {23.f, "playing", L"tests/out/room-intro-playing.png"}};
	if (introShot_ < int(std::size(moments)) && introClock_ >= moments[size_t(introShot_)].at) {
		note(moments[size_t(introShot_)].name);
		Capture(moments[size_t(introShot_)].path);
		++introShot_;
	}
	// 発表と紹介の間は時間が止まり、スタートの後は進む
	if (introShot_ == int(std::size(moments))) {
		const bool onCase = body.at.x > RoomExitX0 && body.at.x < -60 && body.at.z > -192 && body.at.z < -180 &&
		                    body.at.y > RoomCaseHeight;
		const bool running = clock.left < CurrentStageTime(chrono) - 1 && timeBefore > clock.left - 1;
		std::ofstream("tests/out/room-intro.txt")
		    << (onCase && running ? "PASS" : "FAIL") << " on_case=" << onCase << " running=" << running << introNotes_;
		PostQuitMessage(onCase && running ? 0 : 2);
		++introShot_;
	}
	if (frames_ > 6000) {
		std::ofstream("tests/out/room-intro.txt") << "FAIL timeout" << introNotes_;
		PostQuitMessage(2);
	}
}

void SlimeLifeValidationScene::UpdateSlopeIntro() {
	using namespace Game;
	using namespace Game::Chrono;
	auto player = FindObjectByName("Player");
	auto& input = GetComponents().get<ControlFrame>(player);
	input = {};
	input.intro = true;
	input.pitch = .3f;
	auto* chrono = GetChronoSystem();
	auto& life = const_cast<SlimeLife&>(chrono->LifeState());
	auto& body = life.bodies[0];
	auto& clock = chrono->DevourClockState();
	if (frames_ == 0)
		introNotes_.clear();
	const float before = life.age, timeBefore = clock.left;
	Game::GameScene::Update();
	++frames_;
	introClock_ += std::max(life.age - before, 1.f / 120);
	const float m = SlopeData().unit;
	const Vec spawn = DevourStages()[size_t(chrono->DevourStageIndex())].spawn;
	auto note = [&](const char* name) {
		char line[200];
		snprintf(
		    line, sizeof(line), " %s(t=%.1f body=%.1f,%.1f,%.1fm left=%.1f)", name, introClock_, body.at.x / m,
		    body.at.y / m, body.at.z / m, clock.left);
		introNotes_ += line;
	};
	// スクリーンショットを撮る時刻・名前・保存先
	struct Moment {
		float at;
		const char* name;
		const wchar_t* path;
	};
	static const Moment moments[] = {{1.5f, "briefing", L"tests/out/slope-intro-briefing.png"},
	                                 {9.6f, "tour-valley", L"tests/out/slope-intro-tour1.png"},
	                                 {12.5f, "tour-shrine", L"tests/out/slope-intro-tour2.png"},
	                                 {15.3f, "tour-start", L"tests/out/slope-intro-tour3.png"},
	                                 {17.5f, "countdown", L"tests/out/slope-intro-countdown.png"},
	                                 {20.3f, "started", L"tests/out/slope-intro-start.png"},
	                                 {23.f, "playing", L"tests/out/slope-intro-playing.png"}};
	// 発表と紹介の間 (カウントダウンの終わりまで) は時間が止まる
	if (introClock_ > .5f && introClock_ < 19.f && clock.left < timeBefore - 1e-4f)
		introHeldBroken_ = true;
	if (introShot_ < int(std::size(moments)) && introClock_ >= moments[size_t(introShot_)].at) {
		note(moments[size_t(introShot_)].name);
		Capture(moments[size_t(introShot_)].path);
		++introShot_;
	}
	if (introShot_ == int(std::size(moments))) {
		Vec d = body.at - spawn;
		d.y = 0;
		const bool atStart = Length(d) < 3 * m;
		const float total = CurrentStageTime(chrono);
		const bool running = clock.left < total - 1 && clock.left > total - 6;
		const bool ok = atStart && running && !introHeldBroken_;
		std::ofstream("tests/out/slope-intro.txt")
		    << (ok ? "PASS" : "FAIL") << " at_start=" << atStart << " running=" << running
		    << " held=" << !introHeldBroken_ << introNotes_;
		PostQuitMessage(ok ? 0 : 2);
		++introShot_;
	}
	if (frames_ > 8000) {
		std::ofstream("tests/out/slope-intro.txt") << "FAIL timeout" << introNotes_;
		PostQuitMessage(2);
	}
}

// 部屋の設置型の掃除機: 台座の光の膜を、体が輪の外にいるとき・中にいるとき (吹き出しの操作の案内も) に斜め上から撮る
// (--slime-life-room-vacuum → tests/out/room-vacuum-0.png・room-vacuum-1.png)
void SlimeLifeValidationScene::UpdateRoomVacuum() {
	using namespace Game;
	using namespace Game::Chrono;
	auto player = FindObjectByName("Player");
	GetComponents().get<ControlFrame>(player) = {};
	auto* chrono = GetChronoSystem();
	auto& life = const_cast<SlimeLife&>(chrono->LifeState());
	Vec at;
	if (frames_ > 60 && !chrono->VacuumStationAt(at)) {
		std::ofstream("tests/out/room-vacuum.txt") << "no vacuum station\n";
		PostQuitMessage(2);
		return;
	}
	if (frames_ >= 40 && chrono->VacuumStationAt(at)) {
		const int shot = frames_ < 140 ? 0 : 1;
		const Vec place = at + (shot == 0 ? Vec{0, 1.25f, -45} : Vec{11, 1.25f, -4});
		life.bodies[0].at = place;
		GetComponents().get<Player>(player).velocity = {};
		GetComponents().get<TransformComponent>(player).translate = {place.x, place.y, place.z};
		const Vec eye = at + Vec{20, 45, -85}, focus = at + Vec{0, 8, 0}, to = focus - eye;
		GetCamera().SetPosition(eye.x, eye.y, eye.z);
		GetCamera().SetRotation(std::atan2(-to.y, std::sqrt(to.x * to.x + to.z * to.z)), std::atan2(to.x, to.z), 0);
	}
	Game::GameScene::Update();
	++frames_;
	if (frames_ == 130 || frames_ == 230) {
		std::wstring path = L"tests/out/room-vacuum-" + std::to_wstring(frames_ == 130 ? 0 : 1) + L".png";
		Capture(path.c_str());
	}
	if (frames_ > 240) {
		std::ofstream("tests/out/room-vacuum.txt") << "ok\n";
		PostQuitMessage(0);
	}
}

void SlimeLifeValidationScene::UpdateSlopeRings() {
	using namespace Game;
	using namespace Game::Chrono;
	auto player = FindObjectByName("Player");
	auto& input = GetComponents().get<ControlFrame>(player);
	input = {};
	input.pitch = .3f;
	auto* chrono = GetChronoSystem();
	auto& life = const_cast<SlimeLife&>(chrono->LifeState());
	auto& body = life.bodies[0];
	const float m = SlopeData().unit;
	if (frames_ < 40) {
		++frames_;
		Game::GameScene::Update();
		return;
	}
	if (ringShot_ < 0) {
		// 落とす物の候補 (落ちる高さと位置)
		struct Pick {
			float drop;
			Vec at;
		};
		std::vector<Pick> picks;
		for (const auto& v : chrono->TownGimmicks()) {
			if (v.kind != int(GimmickKind::Mikoshi) && v.kind != int(GimmickKind::Koma))
				continue;
			float lo = 1e9f, hi = -1e9f;
			for (int i = 0; i < 24; ++i) {
				const float a = 6.2831853f * float(i) / 24;
				const float h = SlopeWalkGround(v.at + Vec{std::cos(a), 0, std::sin(a)} * (12 * m));
				lo = std::min(lo, h);
				hi = std::max(hi, h);
			}
			picks.push_back({hi - lo, v.at});
		}
		std::sort(picks.begin(), picks.end(), [](const Pick& a, const Pick& b) { return a.drop > b.drop; });
		for (size_t i = 0; i < picks.size() && i < 2; ++i) {
			ringAt_.push_back(picks[i].at);
			char line[120];
			snprintf(
			    line, sizeof(line), "ring at=(%.0f,%.0f)m drop=%.2fm\n", picks[i].at.x / m, picks[i].at.z / m,
			    picks[i].drop / m);
			ringNotes_ += line;
		}
		ringShot_ = 0;
		ringClock_ = 0;
		if (ringAt_.empty()) {
			std::ofstream("tests/out/slope-rings.txt") << "no rings\n";
			PostQuitMessage(2);
			return;
		}
	}
	const Vec at = ringAt_[size_t(ringShot_)];
	// 体は輪から離して置く (膜は出たまま)
	{
		Vec away = at + Vec{0, 0, -40 * m};
		away.y = SlopeGround(away) + 1.25f;
		body.at = away;
		GetComponents().get<Player>(player).velocity = {};
		GetComponents().get<TransformComponent>(player).translate = {away.x, away.y, away.z};
	}
	Game::GameScene::Update();
	++frames_;
	ringClock_ += 1.f / 60;
	// 坂の下り側の低い所から、輪の縁を横に見る
	Vec down{
	    -(SlopeGround(at + Vec{3, 0, 0}) - SlopeGround(at - Vec{3, 0, 0})), 0,
	    -(SlopeGround(at + Vec{0, 0, 3}) - SlopeGround(at - Vec{0, 0, 3}))};
	down = Length(down) > .01f ? Unit(down) : Vec{1, 0, 0};
	const Vec side{down.z, 0, -down.x};
	Vec eye = at + down * (30 * m) + side * (14 * m);
	eye.y = std::max(SlopeGround(eye), SlopeGround(at)) + 4 * m;
	const Vec focus{at.x, SlopeGround(at) + 1 * m, at.z};
	const Vec to = focus - eye;
	GetCamera().SetPosition(eye.x, eye.y, eye.z);
	GetCamera().SetRotation(std::atan2(-to.y, std::sqrt(to.x * to.x + to.z * to.z)), std::atan2(to.x, to.z), 0);
	if (ringClock_ > 1.f) {
		std::wstring path = L"tests/out/slope-ring-" + std::to_wstring(ringShot_) + L".png";
		Capture(path.c_str());
		ringClock_ = 0;
		if (++ringShot_ >= int(ringAt_.size())) {
			std::ofstream("tests/out/slope-rings.txt") << ringNotes_;
			PostQuitMessage(0);
		}
	}
}

// 坂の町の武器づくりへの門 (--slime-life-slope-gates): 門ごとに、足元の地面の高さの差と、門のまわりに残った物を
// tests/out/slope-gates.txt に書き、正面と斜め上から撮る (slope-gate-<門>-<向き>.png)
void SlimeLifeValidationScene::UpdateSlopeGates() {
	using namespace Game;
	using namespace Game::Chrono;
	auto player = FindObjectByName("Player");
	auto& input = GetComponents().get<ControlFrame>(player);
	input = {};
	input.pitch = .3f;
	auto* chrono = GetChronoSystem();
	auto& life = const_cast<SlimeLife&>(chrono->LifeState());
	auto& body = life.bodies[0];
	const float m = SlopeData().unit;
	const auto& gates = chrono->ExitGates();
	if (frames_ < 40) {
		++frames_;
		Game::GameScene::Update();
		return;
	}
	if (ringShot_ < 0) {
		bool pass = !gates.empty();
		for (size_t k = 0; k < gates.size(); ++k) {
			const auto& g = gates[k];
			// 口と柱の範囲 (くぐる所の奥行きまで) の地面の高さの差
			float lo = 1e9f, hi = -1e9f;
			for (float a = -1; a <= 1.01f; a += .1f)
				for (float b = -1; b <= 1.01f; b += .25f) {
					const float h =
					    SlopeGround(g.at + g.across * (a * (g.Open() * .5f + g.Block())) + g.through * (b * g.Mat()));
					lo = std::min(lo, h);
					hi = std::max(hi, h);
				}
			// 門のまわり (柱の外 2m・くぐる所の手前と奥 2m) に残った物 (門の積み木と地面は除く)
			std::string left;
			int count = 0;
			for (auto e : GetComponents().view<MeshRendererComponent, TransformComponent, NameComponent>()) {
				const auto& name = GetComponents().get<NameComponent>(e).name;
				if (!GetComponents().get<MeshRendererComponent>(e).enabled ||
				    name.find("tsumiki") != std::string::npos || name.find("Slope ground") != std::string::npos ||
				    name.find("Lowpoly") == std::string::npos)
					continue;
				const auto& t = GetComponents().get<TransformComponent>(e).translate;
				const Vec d = Vec{t.x, t.y, t.z} - g.at;
				if (std::abs(Dot(d, g.across)) < g.Open() * .5f + g.Block() + 2 * m &&
				    std::abs(Dot(d, g.through)) < g.Mat() + 2 * m && std::abs(d.y) < 15 * m) {
					left += " " + name.substr(15);
					++count;
				}
			}
			const auto kind = SlopeKindAt(g.at);
			// (門の足元は、その範囲の地面と同じ高さか: 低いと門と光の膜が埋まり、高いと浮く)
			const float sunk = hi - g.at.y;
			const bool ok = hi - lo < .7f * m && std::abs(sunk) < .1f * m && count == 0 && kind != SlopeKind::Road &&
			                kind != SlopeKind::Lot && kind != SlopeKind::Stairs;
			pass &= ok;
			char line[512];
			snprintf(
			    line, sizeof(line),
			    "%s gate%zu at=(%.1f,%.1f)m ground=%.2fm level=%.2fm sunk=%.2fm kind=%d around=%d%s\n",
			    ok ? "OK" : "NG", k, g.at.x / m, g.at.z / m, g.at.y / m, (hi - lo) / m, sunk / m, int(kind), count,
			    left.c_str());
			ringNotes_ += line;
		}
		ringNotes_ = std::string(pass ? "PASS\n" : "FAIL\n") + ringNotes_;
		ringShot_ = 0;
		ringClock_ = 0;
		if (gates.empty()) {
			std::ofstream("tests/out/slope-gates.txt") << ringNotes_;
			PostQuitMessage(2);
			return;
		}
	}
	// 1 つの門を 4 つの見方で撮る (正面・裏・斜め上から遠く・8m の体で門の中に立つ)。
	// --devour-battle-auto を付けると門が開き、範囲の光も写る (4 枚目で、体が中にいると判定されるかも書く)
	constexpr int views = 4;
	const auto& g = gates[size_t(ringShot_ / views)];
	const int view = ringShot_ % views;
	{
		Vec away = view == 3 ? g.at : g.at + g.through * (60 * m);
		if (view == 3)
			body.mass = DevourGoalMass(DevourStages()[1], 800);
		away.y = SlopeGround(away) + 1.25f;
		body.at = away;
		GetComponents().get<Player>(player).velocity = {};
		GetComponents().get<TransformComponent>(player).translate = {away.x, away.y, away.z};
	}
	Game::GameScene::Update();
	++frames_;
	ringClock_ += 1.f / 60;
	const float s = view == 1 ? 1.f : -1.f, reach = view == 2 ? 40.f : 22.f;
	Vec eye = g.at + g.through * (s * reach * m) + g.across * ((view == 2 ? 18.f : 4.f) * m);
	eye.y = std::max(SlopeGround(eye), g.at.y) + (view == 2 ? 22.f : 6.f) * m;
	const Vec focus{g.at.x, g.at.y + g.Height() * .4f, g.at.z};
	const Vec to = focus - eye;
	GetCamera().SetPosition(eye.x, eye.y, eye.z);
	GetCamera().SetRotation(std::atan2(-to.y, std::sqrt(to.x * to.x + to.z * to.z)), std::atan2(to.x, to.z), 0);
	if (ringClock_ > 1.f) {
		std::wstring path =
		    L"tests/out/slope-gate-" + std::to_wstring(ringShot_ / views) + L"-" + std::to_wstring(view) + L".png";
		Capture(path.c_str());
		ringClock_ = 0;
		if (view == 3 && chrono->ExitGatesOpen())
			ringNotes_ += "gate" + std::to_string(ringShot_ / views) +
			              (chrono->ExitGateIn() == ringShot_ / views ? " in=OK\n" : " in=NG\n");
		if (++ringShot_ >= int(gates.size()) * views) {
			std::ofstream("tests/out/slope-gates.txt") << ringNotes_;
			PostQuitMessage(ringNotes_.rfind("PASS", 0) == 0 ? 0 : 2);
		}
	}
}

void SlimeLifeValidationScene::UpdateRoom() {
	using namespace Game;
	using namespace Game::Chrono;
	auto player = FindObjectByName("Player");
	auto& input = GetComponents().get<ControlFrame>(player);
	input = {};
	input.pitch = .3f;
	auto* chrono = GetChronoSystem();
	auto& life = const_cast<SlimeLife&>(chrono->LifeState());
	auto& body = life.bodies[0];
	auto& clock = chrono->DevourClockState();
	const auto& stage = DevourStages()[0];
	auto place = [&](Vec at) {
		body.at = at;
		body.at.y = 1.25f;
		GetComponents().get<Player>(player).velocity = {};
		auto& t = GetComponents().get<TransformComponent>(player);
		t.translate = {body.at.x, body.at.y, body.at.z};
	};
	auto step = [&](bool ok, const char* note) {
		roomValid_ &= ok;
		roomNotes_ += std::string(" ") + note + "=" + std::to_string(ok);
		++roomPhase_;
		roomClock_ = 0;
	};
	if (frames_ > 40 && roomPhase_ == 0) {
		bool closed = chrono->MoveWithinCity({-200, 1, -158}, {-200, 1, -150}, 1).z < -152 &&
		              chrono->MoveWithinCity({-70, 1, 144}, {-70, 1, 160}, 1).z < 150;
		{
			char why[160];
			snprintf(
			    why, sizeof(why), " start_detail(closed=%d stage=%d left=%.1f action=%d)", int(closed),
			    chrono->DevourStageIndex(), clock.left, int(body.action));
			roomNotes_ += why;
		}
		step(
		    closed && chrono->DevourStageIndex() == 0 && clock.left > stage.time - 10 && clock.left <= stage.time &&
		        body.action == LifeAction::Idle,
		    "start");
		Capture(L"tests/out/slime-life-room-start.png");
	} else if (roomPhase_ == 1) {
		input.attack = roomClock_ > .1f && roomClock_ < .2f;
		if (roomClock_ > .4f) {
			step(body.action == LifeAction::Idle, "no_item_no_morph");
			roomPhase_ = 10;
		}
	} else if (roomPhase_ == 10) {
		if (roomClock_ < .05f) {
			body.mass = body.health = body.maxHealth = 300;
			++life.revision;
		}
		input.move = {0, 0, 1};
		if (roomClock_ > 2.5f && roomClock_ < 2.55f)
			Capture(L"tests/out/slime-life-room-bite.png");
		if (roomClock_ > 5) {
			step(life.absorbed >= 4, "auto_eat");
			Capture(L"tests/out/slime-life-room-meals.png");
			roomPhase_ = 11;
		}
	}
	// 大きい物へ触れると、口を大きく開ける
	else if (roomPhase_ == 11) {
		input.yaw = 1.5708f;
		input.pitch = .15f;
		if (roomClock_ < .05f && !roomMouthPlaced_) {
			roomMouthPlaced_ = true;
			float best = 1e9f, r = DevourBodyRadius(body.mass);
			int target = -1;
			for (size_t i = 0; i < life.props.size(); ++i) {
				const auto& prop = life.props[i];
				if (!prop.active || prop.sealed || prop.beacon || !DevourCanCover(body.mass, prop.radius) ||
				    prop.radius < r * .55f)
					continue;
				float d = LifeDistance(prop.at, body.at);
				if (d < best) {
					best = d;
					target = int(i);
				}
			}
			roomValid_ &= target >= 0;
			if (target >= 0)
				place(life.props[size_t(target)].at + Vec{0, 0, -3.2f * r});
		}
		input.move = {roomClock_ > .5f ? -1.f : 0.f, 0, 0};
		if (roomClock_ > .7f && chrono->DevourBiteAge() > DevourLandAt - .03f && !roomMouthSeen_) {
			roomMouthSeen_ = true;
			Capture(L"tests/out/slime-life-room-mouth.png");
		}
		if (roomClock_ > 2.5f) {
			step(roomMouthSeen_, "mouth");
			roomPhase_ = 13;
		}
	}
	// 坂を登ってテーブルの上へ行ける
	else if (roomPhase_ == 13) {
		input.yaw = 1.5708f;
		input.pitch = .3f;
		if (roomClock_ < .05f)
			place({-70, 0, -10});
		input.move = {0, 0, roomClock_ > .2f ? 1.f : 0.f};
		if (roomClock_ > 7 && roomClock_ < 7.05f)
			Capture(L"tests/out/slime-life-room-table.png");
		if (roomClock_ > 7.2f) {
			step(body.at.y > 26, "table_climb");
			roomPhase_ = 2;
		}
	} else if (roomPhase_ == 2) {
		if (roomClock_ < .05f) {
			place(stage.itemAt + Vec{0, 0, -20});
			body.forward = body.liquidForward = {0, 0, 1};
		}
		input.yaw = 0;
		if (roomClock_ > .1f && roomClock_ < .15f)
			Capture(L"tests/out/slime-life-room-item.png");
		if (roomClock_ > .15f)
			input.move = {0, 0, 1};
		if (roomClock_ > 1.5f)
			step(chrono->DevourItemReady(), "item_taken");
	} else if (roomPhase_ == 3) {
		input.attack = roomClock_ > .1f && roomClock_ < .2f;
		if (roomClock_ > 1) {
			step(body.action == LifeAction::Vacuum && !chrono->DevourItemReady(), "morph");
			Capture(L"tests/out/slime-life-room-vacuum.png");
		}
	} else if (roomPhase_ == 4) {
		if (roomClock_ < .05f)
			chrono->DevourSetMorphLeft(.2f);
		if (roomClock_ > 1)
			step(body.action == LifeAction::Idle || body.action == LifeAction::Restore, "morph_ends");
	} else if (roomPhase_ == 5) {
		if (roomClock_ < .05f) {
			body.mass = body.health = body.maxHealth = DevourGoalMass(stage, stage.goals[0]) + 1;
			++life.revision;
		}
		if (roomClock_ > .5f) {
			step(chrono->DevourRank() == 1 && !chrono->Finished(), "clear_keeps_going");
			Capture(L"tests/out/slime-life-room-clear.png");
			clock.left = .05f;
		}
	} else if (roomPhase_ == 6 && roomClock_ > 1) {
		bool ok = chrono->Finished();
		// プレイ記録が書かれ、結果と時刻が入っている
		{
			std::ifstream log(chrono->DevourLogPath());
			std::string text((std::istreambuf_iterator<char>(log)), {});
			bool logged = text.find("\"result\": \"time_up\"") != std::string::npos &&
			              text.find("\"goalTimes\"") != std::string::npos &&
			              text.find("\"samples\"") != std::string::npos &&
			              std::filesystem::exists("tests/out/playlogs/summary.csv");
			roomValid_ &= logged;
			roomNotes_ += " play_log=" + std::to_string(logged);
		}
		roomValid_ &= ok;
		Capture(L"tests/out/slime-life-room-result.png");
		std::ofstream report("tests/out/slime-life-room.txt");
		report << (roomValid_ ? "PASS" : "FAIL") << roomNotes_ << " finished=" << ok;
		report.flush();
		PostQuitMessage(roomValid_ ? 0 : 2);
		return;
	}
	float before = life.age;
	Game::GameScene::Update();
	++frames_;
	if (roomPhase_ > 0)
		roomClock_ += std::max(life.age - before, 1.f / 120);
	if (frames_ > 3000) {
		std::ofstream("tests/out/slime-life-room.txt") << "FAIL timeout phase=" << roomPhase_ << roomNotes_;
		PostQuitMessage(2);
	}
}
// 部屋の物の大きさの並び (--slime-life-room-sizes): 床の物ごとに、覆うのに要る体の大きさ (cm) と出口の収納ケースからの距離を書き、
// 距離の帯ごとの数と中央値を tests/out/room-sizes.txt にまとめる (出口から奥へ大きい物が広がっているかを見る)
void SlimeLifeValidationScene::UpdateRoomSizes() {
	using namespace Game;
	using namespace Game::Chrono;
	Game::GameScene::Update();
	if (++frames_ < 40)
		return;
	auto* chrono = GetChronoSystem();
	const auto& life = chrono->LifeState();
	const auto& stage = DevourStages()[size_t(chrono->DevourStageIndex())];
	const Vec exit{(RoomExitX0 - 60) * .5f, 0, -172};
	constexpr float kBand = 60;
	std::vector<std::vector<float>> bands(8);
	std::string rows = "x z dist needCm\n";
	int bed = 0, high = 0;
	for (const auto& prop : life.props) {
		if (!prop.active || prop.beacon || prop.orb)
			continue;
		if (prop.at.x < -72 && prop.at.z < -192) {
			++bed;
			continue;
		}
		if (RoomGround(prop.at) > 1) {
			++high;
			continue;
		}
		float need = 1;
		while (need < 400 && !DevourCanCover(DevourGoalMass(stage, need), prop.radius))
			need += .5f;
		const float dx = prop.at.x - exit.x, dz = prop.at.z - exit.z, dist = std::sqrt(dx * dx + dz * dz);
		char line[96];
		sprintf_s(line, "%.0f %.0f %.0f %.1f\n", prop.at.x, prop.at.z, dist, need);
		rows += line;
		if (need < 60)
			bands[std::min(size_t(dist / kBand), bands.size() - 1)].push_back(need);
	}
	std::string text = "band count p25 median p75 max (floor props outside the bed, coverable under 60cm)\n";
	for (size_t i = 0; i < bands.size(); ++i) {
		auto& b = bands[i];
		if (b.empty())
			continue;
		std::sort(b.begin(), b.end());
		char line[128];
		sprintf_s(
		    line, "%3.0f-%3.0f %4zu %5.1f %5.1f %5.1f %5.1f\n", float(i) * kBand, float(i + 1) * kBand, b.size(),
		    b[b.size() / 4], b[b.size() / 2], b[b.size() * 3 / 4], b.back());
		text += line;
	}
	text += "bed " + std::to_string(bed) + " high " + std::to_string(high) + "\n";
	std::ofstream("tests/out/room-sizes.txt") << text << rows;
	PostQuitMessage(0);
}
// チュートリアルの画面を撮る (--slime-life-tutorial-shot と --tutorial-step=N --tutorial-page=P): 操作せずに進め、
// --tutorial-shot-frame=F (省略で 150) のコマの画面を tests/out/tutorial-shot.png に撮る
void SlimeLifeValidationScene::UpdateTutorialShot() {
	GetComponents().get<Game::Chrono::ControlFrame>(FindObjectByName("Player")) = {};
	Game::GameScene::Update();
	const wchar_t* at = wcsstr(GetCommandLineW(), L"--tutorial-shot-frame=");
	if (++frames_ == (at ? _wtoi(at + 22) : 150)) {
		Capture(L"tests/out/tutorial-shot.png");
		PostQuitMessage(0);
	}
}
// ベッドの下のチュートリアル (--slime-life-under-bed --slime-life-smoke --devour-stage=0): 初めての人のように遊ぶ
void SlimeLifeValidationScene::UpdateUnderBed() {
	using namespace Game;
	using namespace Game::Chrono;
	auto player = FindObjectByName("Player");
	auto& input = GetComponents().get<ControlFrame>(player);
	auto* chrono = GetChronoSystem();
	auto& life = const_cast<SlimeLife&>(chrono->LifeState());
	auto& body = life.bodies[0];
	const auto& stage = DevourStages()[size_t(chrono->DevourStageIndex())];
	const auto& tutorial = chrono->DevourTutorialState();
	auto& u = underBed_;
	const float before = life.age;
	auto flat = [](Vec a, Vec b) { return LifeDistance(Vec{a.x, 0, a.z}, Vec{b.x, 0, b.z}); };
	auto face = [&](Vec to) {
		Vec d = to - body.at;
		d.y = 0;
		if (Length(d) > .01f)
			input.yaw = std::atan2(d.x, d.z);
	};
	auto note = [&](const char* name) {
		char line[240];
		snprintf(
		    line, sizeof(line), "%s t=%.1f step=%d cm=%.2f arrow=%.2f sparkle=%.2f key=%.2f body=%.0f,%.0f\n", name,
		    u.clock, tutorial.step, DevourSizeCm(stage, body.mass), tutorial.arrow.alpha, tutorial.sparkle.alpha,
		    tutorial.key.alpha, body.at.x, body.at.z);
		u.notes += line;
	};
	auto shoot = [&](const char* name) {
		note(name);
		std::wstring path = L"tests/out/under-bed-";
		for (const char* p = name; *p; ++p)
			path += wchar_t(*p);
		path += L".png";
		Capture(path.c_str());
	};
	auto finish = [&](bool pass, const char* why) {
		char head[200];
		snprintf(
		    head, sizeof(head), "%s %s at6=%.1f at8=%.1f out=%.1f kickMax=%.2f\n", pass ? "PASS" : "FAIL", why, u.at6,
		    u.at8, u.outAt, u.kickMax);
		std::ofstream("tests/out/under-bed.txt") << head << u.notes;
		PostQuitMessage(pass ? 0 : 2);
	};
	input.move = {};
	input.intro = true;
	input.pitch = .3f;
	if (frames_ < 2) {
		// 体の向きと同じ向き (左の通路の奥) から始める
		face(RoomTutorialCorner);
		++frames_;
		Game::GameScene::Update();
		return;
	}
	const float cm = DevourSizeCm(stage, body.mass);
	// 飲める物のうち一番近い物 (行けなかった物は除く)
	auto nearestFood = [&](Vec& found) {
		float best = 1e9f;
		bool any = false;
		for (const auto& prop : life.props) {
			if (!prop.active || prop.sealed || prop.orb || prop.visual == 0xffffffffu ||
			    !RoomUnderBed(prop.at + Vec{0, 1, 0}) || !DevourCanCover(body.mass, prop.radius))
				continue;
			// 本の仕切りの向こう側の物は選ばない
			if ((prop.at.x < RoomTutorialPartitionX0) != (body.at.x < RoomTutorialPartitionX0))
				continue;
			if (std::any_of(u.skipped.begin(), u.skipped.end(), [&](Vec s) { return flat(s, prop.at) < .5f; }))
				continue;
			const float d = flat(prop.at, body.at);
			if (d < best) {
				best = d;
				found = prop.at;
				any = true;
			}
		}
		return any;
	};
	const Vec caseFront = RoomTutorialExitFront, caseTop{(RoomExitX0 - 60) * .5f, 0, -186};
	const bool gateOpen = chrono->RoomGateOpen();
	if (u.shot == 0 && u.clock >= 1) {
		shoot("1-start");
		++u.shot;
	}
	if (tutorial.step == 0 && (u.shot < 2 || gateOpen) && body.at.z > RoomTutorialCorner.z + 4) {
		// 左の通路をまっすぐ奥へ (物の道を吸収しながら)。最初は閉じた壁を見に行き、開いた後は曲がり角へ戻る
		face(Vec{RoomTutorialCorner.x, 0, body.at.z - 20});
		input.move = {0, 0, 1};
	} else if (tutorial.step == 0 && !gateOpen) {
		// 閉じた壁の前: 壁と札を撮ってから、残っている通路の物を近い順に飲む
		if (u.shot < 2) {
			face(Vec{RoomTutorialPartitionX0, 0, RoomTutorialCorner.z});
			if (u.targetAge <= 0)
				u.targetAge = u.clock;
			if (u.clock >= u.targetAge + 1) {
				shoot("2-gate-closed");
				u.shot = 2;
				u.targetAge = 0;
			}
		} else {
			Vec food{};
			if (nearestFood(food)) {
				face(food);
				input.move = {0, 0, 1};
			}
		}
	} else if (tutorial.step == 0) {
		// 突き当たり: 曲がり角の目印が出るのを待ってから、右の 1 つ目へ向きを変える
		if (u.shot < 3) {
			if (tutorial.arrow.alpha >= 1) {
				char line[120];
				snprintf(line, sizeof(line), "gate open t=%.1f cm=%.3f fix=%.3f\n", u.clock, cm, tutorial.cornerFix);
				u.notes += line;
				shoot("3-corner-arrow");
				u.shot = 3;
				u.targetAge = u.clock;
			}
		} else {
			face(RoomTutorialTurnBite);
			if (u.shot == 3 && u.clock >= u.targetAge + 1) {
				shoot("4-turned");
				++u.shot;
			}
			if (u.shot == 4)
				input.move = {0, 0, 1};
		}
	} else if (tutorial.step >= 0 && tutorial.step <= 2) {
		if (u.at6 < 0 && cm >= 6)
			u.at6 = u.clock;
		// 6.5cm になったら一度、小さいまま収納ケースへ押してみる (旗の揺れ)
		if (!u.pushed && cm >= 6.5f) {
			if (u.pushAt < 0 && flat(body.at, caseFront) > 4) {
				face(caseFront);
				input.move = {0, 0, 1};
			} else {
				if (u.pushAt < 0)
					u.pushAt = u.clock;
				face(caseTop);
				input.move = {0, 0, 1};
				u.kickMax = std::max(u.kickMax, tutorial.flagKick);
				if (u.shot == 4 && u.clock >= u.pushAt + .35f) {
					shoot("5-case-bump");
					++u.shot;
				}
				if (u.clock >= u.pushAt + 1.5f)
					u.pushed = true;
			}
		} else {
			Vec food{};
			if (nearestFood(food)) {
				if (flat(food, u.target) > .5f) {
					u.target = food;
					u.targetAge = 0;
				}
				u.targetAge += std::max(life.age - before, 1.f / 120);
				if (u.targetAge > 6)
					u.skipped.push_back(food);
				face(food);
				input.move = {0, 0, 1};
			}
		}
	} else if (tutorial.step == 3) {
		if (u.at8 < 0) {
			u.at8 = u.clock;
			u.notes += "reached goal\n";
		}
		// 8cm: 少し待ってケースの上の三角を撮り、ケースへ進む
		if (u.clock < u.at8 + .8f) {
			face(caseFront);
		} else {
			if (u.shot <= 5) {
				shoot("6-exit-arrow");
				u.shot = 6;
			}
			if (int(u.clock * 60) % 300 == 0)
				note("walk");
			face(flat(body.at, caseFront) > 4 ? caseFront : caseTop);
			input.move = {0, 0, 1};
		}
	} else if (u.outAt < 0) {
		u.outAt = u.clock;
		note("out");
	}
	if (u.outAt >= 0 && u.clock >= u.outAt + 1.2f) {
		shoot("7-out");
		finish(u.at8 >= 0, "exited");
		return;
	}
	Game::GameScene::Update();
	++frames_;
	u.clock += std::max(life.age - before, 1.f / 120);
	if (u.clock > 240) {
		shoot("8-timeout");
		finish(false, "timeout");
	}
}

// 武器づくりへの門 (--slime-life-exit-gate --room-start-skip --devour-stage=0): 収納ケースの上から始め、閉じた門を撮る。
// 近い飲める物から飲んで材料を 3 つそろえ (門が開く)、一番近い門の台に乗る。半分流れ込んだら台から出て、流れ込みが
// 戻るのを確かめ、乗り直して武器づくりへ進むまで待つ
void SlimeLifeValidationScene::UpdateExitGate() {
	using namespace Game;
	using namespace Game::Chrono;
	auto player = FindObjectByName("Player");
	auto& input = GetComponents().get<ControlFrame>(player);
	auto* chrono = GetChronoSystem();
	auto& life = const_cast<SlimeLife&>(chrono->LifeState());
	auto& body = life.bodies[0];
	const auto& stage = DevourStages()[size_t(chrono->DevourStageIndex())];
	auto& u = exitGate_;
	const float before = life.age;
	auto flat = [](Vec a, Vec b) { return LifeDistance(Vec{a.x, 0, a.z}, Vec{b.x, 0, b.z}); };
	auto face = [&](Vec to) {
		Vec d = to - body.at;
		d.y = 0;
		if (Length(d) > .01f)
			input.yaw = std::atan2(d.x, d.z);
	};
	auto note = [&](const char* name) {
		char line[240];
		snprintf(
		    line, sizeof(line), "%s t=%.1f cm=%.2f materials=%d open=%d in=%d pour=%.2f left=%.1f body=%.0f,%.0f\n",
		    name, u.clock, DevourSizeCm(stage, body.mass), chrono->MaterialCountForCheck(), chrono->ExitGatesOpen(),
		    chrono->ExitGateIn(), chrono->ExitPour(), chrono->DevourClockState().left, body.at.x, body.at.z);
		u.notes += line;
	};
	auto shoot = [&](const char* name) {
		note(name);
		std::wstring path = L"tests/out/exit-gate-";
		for (const char* p = name; *p; ++p)
			path += wchar_t(*p);
		path += L".png";
		Capture(path.c_str());
	};
	auto finish = [&](bool pass, const char* why) {
		char head[200];
		snprintf(
		    head, sizeof(head), "%s %s open=%.1f pourMax=%.2f cancelled=%d stayed=%d\n", pass ? "PASS" : "FAIL", why,
		    u.openAt, u.pourMax, u.cancelled, u.stayed);
		std::ofstream("tests/out/exit-gate.txt") << head << u.notes;
		PostQuitMessage(pass ? 0 : 2);
	};
	input.move = {};
	input.intro = true;
	input.pitch = .3f;
	const auto& gates = chrono->ExitGates();
	if (frames_ < 2 || gates.empty()) {
		++frames_;
		Game::GameScene::Update();
		if (frames_ > 600 && gates.empty())
			finish(false, "no-gates");
		return;
	}
	const auto& gate = gates[0];
	// スタート (カウントダウン) を待つ
	if (chrono->TutorialHoldingForCheck()) {
		face(gate.at);
		Game::GameScene::Update();
		return;
	}
	if (u.phase == 0) {
		// 閉じた門を、ケースの上から見る
		face(gate.at);
		if (u.clock >= .8f) {
			shoot("1-closed");
			u.phase = 1;
		}
	} else if (u.phase == 1) {
		// 近い飲める物から飲んで材料をそろえる (門のまわりと行けなかった物は除く)
		if (chrono->ExitGatesOpen()) {
			u.openAt = u.clock;
			u.phase = 2;
		} else {
			float best = 1e9f;
			Vec food{};
			for (const auto& prop : life.props) {
				if (!prop.active || prop.sealed || prop.orb || prop.visual == 0xffffffffu || prop.at.y > 5 ||
				    RoomUnderBed(prop.at + Vec{0, 1, 0}) || !DevourCanCover(body.mass, prop.radius))
					continue;
				if (std::any_of(u.skipped.begin(), u.skipped.end(), [&](Vec s) { return flat(s, prop.at) < .5f; }))
					continue;
				const float d = flat(prop.at, body.at);
				if (d < best) {
					best = d;
					food = prop.at;
				}
			}
			if (best < 1e9f) {
				if (flat(food, u.target) > .5f) {
					u.target = food;
					u.targetAge = 0;
				}
				u.targetAge += std::max(life.age - before, 1.f / 120);
				if (u.targetAge > 6)
					u.skipped.push_back(food);
				face(food);
				input.move = {0, 0, 1};
			}
		}
	} else if (u.phase == 2) {
		// 開いた直後 (白い積み木が崩れて飛ぶ) を撮ってから、一番近い門の台へ
		if (u.shot < 2)
			face(gate.at);
		if (u.shot == 0 && u.clock >= u.openAt + .35f) {
			shoot("2-open");
			u.shot = 1;
		}
		if (u.shot == 1 && u.clock >= u.openAt + 1.5f) {
			shoot("3-open-after");
			u.shot = 2;
		}
		// 門に背を向けて、画面の端の門への矢印を撮る
		if (u.shot >= 2 && !u.arrowShot) {
			face(body.at * 2.f - gate.at);
			if (u.clock >= u.openAt + 2.6f) {
				shoot("3b-arrow");
				u.arrowShot = true;
			}
		} else if (u.shot >= 2) {
			// 門の上のハンマーの丸を、少し離れた所から撮る
			if (!u.medalShot && flat(body.at, gate.at) < 95) {
				shoot("3c-medal");
				u.medalShot = true;
			}
			// 門の手前 (部屋のまん中の側) へ回ってから、まっすぐくぐる所へ入る
			const float s = Dot(Vec{0, 0, -100} - gate.at, gate.through) > 0 ? 1.f : -1.f;
			const Vec front = gate.at + gate.through * (20 * s);
			const Vec legs[] = {front, front, gate.at};
			if (u.leg < 2 && flat(body.at, legs[u.leg]) < 6)
				++u.leg;
			u.approached = u.leg >= 2;
			face(legs[u.leg]);
			input.move = {0, 0, 1};
			if (chrono->ExitGateIn() >= 0 && flat(body.at, gate.at) < 4)
				u.phase = 3;
		}
	} else if (u.phase == 3) {
		// 台の上で待つ: 半分流れ込んだら撮って、台から出る
		u.pourMax = std::max(u.pourMax, chrono->ExitPour());
		if (chrono->ExitPour() >= .5f) {
			shoot("4-pour");
			u.phase = 4;
		}
	} else if (u.phase == 4) {
		// 台から出る (くぐってきた向きへ戻る): 流れ込みが 0 へ戻ればやめられている
		face(gate.at + gate.through * (Dot(Vec{0, 0, -100} - gate.at, gate.through) > 0 ? 40.f : -40.f));
		input.move = {0, 0, 1};
		if (chrono->ExitGateIn() < 0 && u.shot == 2) {
			shoot("5-step-out");
			u.shot = 3;
		}
		if (chrono->ExitPour() <= 0) {
			u.cancelled = true;
			note("cancelled");
			u.phase = 5;
		}
	} else if (u.phase == 5 || u.phase == 7) {
		// 乗り直して、流れ切るまで待つ
		face(gate.at);
		if (flat(body.at, gate.at) > 3)
			input.move = {0, 0, 1};
		// 流れ切った所 (下の時計が満タン) を、確認の窓の前に撮る
		if (u.shot == 3 && chrono->ExitPour() >= 1) {
			shoot("5b-full");
			u.shot = 4;
		}
		// 確認の窓: 1 回目は「まだ集める」(砂が戻るのを確かめる)、2 回目は「合成に進む」
		if (chrono->ExitAskForCheck() >= .6f) {
			if (u.phase == 5) {
				shoot("5d-ask");
				chrono->PickExitAskForCheck(0);
				u.phase = 6;
			} else {
				chrono->PickExitAskForCheck(1);
				note("ask-go");
			}
		}
		// 暗転の途中・移った直後 (まっ暗)・明けていく途中を撮る
		if (u.shot == 4 && chrono->ExitFadeForCheck() >= .5f) {
			shoot("5c-fade");
			u.shot = 5;
		}
		if (u.phase == 7 && (chrono->BattleActiveForCheck() || chrono->Finished())) {
			if (u.shot < 6) {
				shoot("6-moved");
				u.shot = 6;
				u.movedAt = u.clock;
			}
			if (u.clock >= u.movedAt + .25f) {
				shoot("7-fade-in");
				finish(u.cancelled && u.stayed, "moved");
				return;
			}
		}
	} else if (u.phase == 6) {
		// 「まだ集める」を選んだ後: 台の上にいても砂が戻る。戻りきったら台から出て (流れ込みを止めたのを解く)、乗り直す
		if (chrono->ExitAskForCheck() < 0 && chrono->ExitPour() <= 0) {
			if (!u.stayed) {
				shoot("5e-stayed");
				u.stayed = true;
			}
			face(gate.at + gate.through * (Dot(Vec{0, 0, -100} - gate.at, gate.through) > 0 ? 40.f : -40.f));
			input.move = {0, 0, 1};
			if (!chrono->ExitDeclinedForCheck()) {
				note("stayed");
				u.phase = 7;
			}
		}
	}
	if (u.phase == 2 && u.shot >= 2 && int(u.clock * 2) != int((u.clock - 1.f / 60) * 2)) {
		char line[200];
		snprintf(
		    line, sizeof(line), "  walk t=%.1f at=%.1f,%.1f,%.1f action=%d approached=%d\n", u.clock, body.at.x,
		    body.at.y, body.at.z, int(body.action), u.approached);
		u.notes += line;
	}
	if (u.clock > 150) {
		note("timeout");
		finish(false, "timeout");
	}
	Game::GameScene::Update();
	++frames_;
	u.clock += std::max(life.age - before, 1.f / 120);
}
