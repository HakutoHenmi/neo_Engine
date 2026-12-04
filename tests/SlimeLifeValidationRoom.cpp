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
