// SlimeLifeValidationPerf.cpp
// SlimeLifeValidationScene の重さの計測と部屋の確認。
#include "SlimeLifeValidationScene.h"

void SlimeLifeValidationScene::UpdateWirePerf() {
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
		wirePerfLast_ = std::chrono::steady_clock::now();
		return;
	}
	if (frames_ == 40) {
		const auto views = chrono->TownGimmicks();
		const TownGimmickView* pick = nullptr;
		for (const auto& v : views)
			if (v.kind == int(GimmickKind::Wire) && (!pick || v.edges > pick->edges))
				pick = &v;
		if (!pick) {
			std::ofstream("tests/out/slope-wire-perf.txt") << "no wire\n";
			PostQuitMessage(2);
			return;
		}
		float best = 1e9f;
		for (const auto& v : views)
			if (v.kind == int(GimmickKind::Wire) && &v != pick) {
				Vec d = v.at - pick->at;
				d.y = 0;
				if (Length(d) > 1 && Length(d) < best) {
					best = Length(d);
					wirePerfToward_ = Unit(d);
				}
			}
		Vec at = pick->at + Vec{.8f * m, 0, 0};
		at.y = SlopeGround(at) + 1.25f;
		body.at = at;
		GetComponents().get<Player>(player).velocity = {};
		GetComponents().get<TransformComponent>(player).translate = {at.x, at.y, at.z};
		chrono->RequestFluidReseed();
		wirePerfCsv_ = "t,ms,turn_deg,speed,riding\n";
	}
	// (カメラは最初の向きのまま。スティックを前・後ろと 2.5 秒ごとに入れ替える)
	const float phase = std::fmod(std::max(0.f, wirePerfClock_ - 1.f), 5.f);
	const float stick = wirePerfClock_ < 1 ? 0.f : phase < 2.5f ? 1.f : -1.f;
	input.yaw = std::atan2(wirePerfToward_.x, wirePerfToward_.z);
	input.pitch = .35f;
	input.attack = wirePerfClock_ < .05f;
	input.move = {0, 0, stick};
	const Vec before = body.at;
	const float age = life.age;
	Game::GameScene::Update();
	++frames_;
	const float dt = std::max(life.age - age, 1.f / 120);
	wirePerfClock_ += dt;
	const auto now = std::chrono::steady_clock::now();
	const float ms = std::chrono::duration<float, std::milli>(now - wirePerfLast_).count();
	wirePerfLast_ = now;
	Vec f = body.at - before;
	f.y = 0;
	f = Length(f) > .05f ? Unit(f) : wirePerfForward_;
	const float turn = std::acos(std::clamp(Dot(f, wirePerfForward_), -1.f, 1.f)) * 57.2958f;
	wirePerfForward_ = f;
	if (turn > 90) {
		wirePerfFlip_ = wirePerfClock_;
		++wirePerfFlips_;
	}
	const bool riding = chrono->GimmickRidingNow();
	// (カメラが 1 秒にどれだけ動いたか・体が電線の速さの 7 割より遅く進んだコマ = 引っかかったコマ)
	const auto eyeNow = GetCamera().Position();
	const Vec eye{eyeNow.x, eyeNow.y, eyeNow.z};
	const float camStep = Length(eye - wirePerfEye_) / dt / m;
	wirePerfEye_ = eye;
	const float speed = Length(body.at - before) / dt / m;
	if (wirePerfClock_ > 2.2f && riding) {
		const int k = wirePerfFlip_ >= 0 && wirePerfClock_ - wirePerfFlip_ < .4f ? 1 : 0;
		wirePerfSum_[k] += ms;
		wirePerfMax_[k] = std::max(wirePerfMax_[k], ms);
		wirePerfCamMax_[k] = std::max(wirePerfCamMax_[k], camStep);
		++wirePerfCount_[k];
		if (speed > .5f && speed < WireSpeed / m * .7f)
			++wirePerfStalls_;
	}
	char line[120];
	snprintf(line, sizeof(line), "%.3f,%.1f,%.0f,%.1f,%d\n", wirePerfClock_, ms, turn, speed, int(riding));
	wirePerfCsv_ += line;
	if (wirePerfClock_ > 16) {
		std::ofstream("tests/out/slope-wire-perf.csv") << wirePerfCsv_;
		char text[300];
		snprintf(
		    text, sizeof(text),
		    "flips=%d stalls=%d cam_after_flip=%.1fm/s cam_other=%.1fm/s after_flip avg=%.1fms max=%.1fms (%d frames) other avg=%.1fms max=%.1fms (%d frames)\n",
		    wirePerfFlips_, wirePerfStalls_, wirePerfCamMax_[1], wirePerfCamMax_[0],
		    wirePerfSum_[1] / std::max(1, wirePerfCount_[1]), wirePerfMax_[1], wirePerfCount_[1],
		    wirePerfSum_[0] / std::max(1, wirePerfCount_[0]), wirePerfMax_[0], wirePerfCount_[0]);
		std::ofstream("tests/out/slope-wire-perf.txt") << text;
		PostQuitMessage(0);
	}
}

void SlimeLifeValidationScene::UpdateSlopePerf() {
	using namespace Game;
	using namespace Game::Chrono;
	auto player = FindObjectByName("Player");
	auto& input = GetComponents().get<ControlFrame>(player);
	input = {};
	auto* chrono = GetChronoSystem();
	auto& life = const_cast<SlimeLife&>(chrono->LifeState());
	auto& body = life.bodies[0];
	// 名前・位置 (メートル)・向き・カメラの上下の角度・前へ進む入力・体の大きさ (cm)
	struct Shot {
		const char* name;
		float x, z, yaw, pitch, move, cm;
	};
	static const Shot shots[] = {
	    {"stairs-up", -53.6f, 67.9f, -.667f, .3f, 1, 100}, {"stairs-up-big", -53.6f, 67.9f, -.667f, .3f, 1, 250},
	    {"road-still", -8, -96.7f, 0, .3f, 0, 100},        {"road-walk", -8, -96.7f, 0, .3f, 1, 100},
	    {"slope-walk", -14, -75, -.67f, .3f, 1, 150},      {"pit-still", 7.5f, -88, 0, .3f, 0, 100},
	    {"pit-push", 7.5f, -88, 0, .3f, 1, 100},           {"river-push", -40, -116, 0, .3f, 1, 100},
	    {"low-road", -8, -96.7f, 0, -.7f, 0, 100},         {"low-slope-up", -14, -75, -.67f, -.7f, 0, 150},
	    {"low-slope-down", -30, -55, 2.5f, -.7f, 0, 150},  {"low-walk", -14, -75, -.67f, -.7f, 1, 150}};
	constexpr int count = int(std::size(shots));
	const float m = SlopeData().unit;
	constexpr float settle = 1, measure = 4;
	if (frames_ < 40) {
		++frames_;
		Game::GameScene::Update();
		Engine::Renderer::GetInstance()->SetFluidProfilerEnabled(true);
		return;
	}
	const auto& shot = shots[size_t(perfShot_)];
	input.yaw = shot.yaw;
	input.pitch = shot.pitch;
	if (perfClock_ == 0) {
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
		perfSum_ = perfMax_ = 0;
		perfFrames_ = 0;
		perfCamera_.clear();
		perfBody_.clear();
		perfLow_ = 1e9f;
		perfLast_ = std::chrono::steady_clock::now();
		perfUpdate_ = perfUpdateMax_ = perfGpuMax_ = perfGpuTotal_ = perfSubsteps_ = 0;
		perfGpu_ = {};
		perfGpuFrames_ = 0;
	}
	if (perfClock_ > settle)
		input.move = {0, 0, shot.move};
	float before = life.age;
	const auto updateStart = std::chrono::steady_clock::now();
	Game::GameScene::Update();
	++frames_;
	perfClock_ += std::max(life.age - before, 1.f / 120);
	const auto now = std::chrono::steady_clock::now();
	const double ms = std::chrono::duration<double, std::milli>(now - perfLast_).count();
	perfLast_ = now;
	if (perfClock_ > settle) {
		const double updateMs = std::chrono::duration<double, std::milli>(now - updateStart).count();
		perfUpdate_ += updateMs;
		perfUpdateMax_ = std::max(perfUpdateMax_, updateMs);
		const auto& stats = Engine::Renderer::GetInstance()->GetFluidProfileStats();
		if (stats.valid && stats.framesSinceSample == 0) {
			for (size_t k = 0; k < perfGpu_.size(); ++k)
				perfGpu_[k] += stats.lastMs[k];
			perfGpuTotal_ += stats.totalMs;
			perfGpuMax_ = std::max(perfGpuMax_, double(stats.lastMs[Engine::Renderer::SceneRender]));
			perfSubsteps_ += stats.substeps;
			++perfGpuFrames_;
		}
		perfSum_ += ms;
		perfMax_ = std::max(perfMax_, ms);
		++perfFrames_;
		const auto eye = GetCamera().Position();
		perfCamera_.push_back({eye.x, eye.y, eye.z});
		perfBody_.push_back(body.at);
		perfLow_ = std::min(perfLow_, eye.y - SlopeGround({eye.x, 0, eye.z}));
	}
	if (perfClock_ >= settle + measure) {
		// カメラの揺れ: 位置の 2 階差分 (なめらかに動けば小さい)。高さだけの揺れも別に出す
		double shake = 0, shakeY = 0, bodyShake = 0, bodyShakeY = 0;
		for (size_t i = 2; i < perfCamera_.size(); ++i) {
			const Vec a = perfCamera_[i - 2], b = perfCamera_[i - 1], c = perfCamera_[i];
			const Vec d = c - b * 2.f + a;
			shake += Length(d);
			shakeY += std::abs(d.y);
			const Vec e = perfBody_[i] - perfBody_[i - 1] * 2.f + perfBody_[i - 2];
			bodyShake += Length(e);
			bodyShakeY += std::abs(e.y);
		}
		const double n = double(std::max<size_t>(1, perfCamera_.size() - 2));
		char line[320];
		snprintf(
		    line, sizeof(line),
		    "%s frame_ms=%.1f max_ms=%.1f shake=%.3f shake_y=%.3f body_shake=%.3f body_shake_y=%.3f camera_low=%.2f body=(%.0f,%.0f,%.0f) ground=%.1f\n",
		    shot.name, perfSum_ / std::max(1, perfFrames_), perfMax_, shake / n, shakeY / n, bodyShake / n,
		    bodyShakeY / n, perfLow_, body.at.x, body.at.y, body.at.z, SlopeGround(body.at));
		perfNotes_ += line;
		{
			static const char* names[] = {"sim",       "shapes", "splat",   "filter",      "raymarch", "impostors",
			                              "fshadow",   "scene",  "sshadow", "rt_accel",    "rt_trace", "rt_denoise",
			                              "dlss_prep", "dlss",   "rt_comp", "screen_water"};
			const double g = std::max(1, perfGpuFrames_);
			std::string text =
			    "  update_ms=" + std::to_string(perfUpdate_ / std::max(1, perfFrames_)) +
			    " update_max=" + std::to_string(perfUpdateMax_) + " gpu_frame_max=" + std::to_string(perfGpuMax_) +
			    " gpu_total=" + std::to_string(perfGpuTotal_ / g) + " substeps=" + std::to_string(perfSubsteps_ / g);
			for (size_t k = 0; k < perfGpu_.size(); ++k) {
				char cell[48];
				snprintf(cell, sizeof(cell), " %s=%.2f", names[k], perfGpu_[k] / g);
				text += cell;
			}
			{
				const auto& lod = Engine::Renderer::GetInstance()->GetSceneryLodStats();
				char cell[200];
				snprintf(
				    cell, sizeof(cell), " | shadow draws=%u inst_calls=%u inst=%u tris=%.0fk visible_tris=%.0fk",
				    lod.shadowDraws, lod.shadowInstancedCalls, lod.shadowInstances,
				    double(lod.shadowAllIndices) / 3000., double(lod.visibleIndices) / 3000.);
				text += cell;
				const auto* rd = Engine::Renderer::GetInstance();
				snprintf(
				    cell, sizeof(cell), " | particles=%u boxes=%zu spheres=%zu", rd->gpuFluidActiveParticleCount_,
				    rd->gpuFluidAABBs_.size(), rd->gpuFluidSplashSpheres_.size());
				text += cell;
			}
			perfNotes_ += text + "\n";
		}
		{
			std::string csv = "tests/out/slope-perf-" + std::string(shot.name) + ".csv";
			std::ofstream trace(csv);
			trace << "cx,cy,cz,bx,by,bz" << std::endl;
			for (size_t i = 0; i < perfCamera_.size(); ++i)
				trace << perfCamera_[i].x << "," << perfCamera_[i].y << "," << perfCamera_[i].z << "," << perfBody_[i].x
				      << "," << perfBody_[i].y << "," << perfBody_[i].z << std::endl;
		}
		std::wstring path = L"tests/out/slope-perf-";
		for (const char* c = shot.name; *c; ++c)
			path += wchar_t(*c);
		path += L".png";
		Capture(path.c_str());
		perfClock_ = 0;
		if (++perfShot_ >= count) {
			std::ofstream("tests/out/slope-perf.txt") << perfNotes_;
			PostQuitMessage(0);
		}
	}
	if (frames_ > 20000) {
		std::ofstream("tests/out/slope-perf.txt") << "timeout\n" << perfNotes_;
		PostQuitMessage(2);
	}
}

void SlimeLifeValidationScene::UpdateHosePerf() {
	using namespace Game;
	using namespace Game::Chrono;
	auto player = FindObjectByName("Player");
	auto& input = GetComponents().get<ControlFrame>(player);
	input = {};
	auto* chrono = GetChronoSystem();
	auto& life = const_cast<SlimeLife&>(chrono->LifeState());
	auto& body = life.bodies[0];
	const float m = SlopeData().unit;
	auto* renderer = Engine::Renderer::GetInstance();
	if (frames_ < 40) {
		++frames_;
		Game::GameScene::Update();
		hosePerfLast_ = std::chrono::steady_clock::now();
		renderer->SetFluidProfilerEnabled(true);
		return;
	}
	// 区間: 名前・始まり・測り始め・終わり (乗った時からの秒。乗る前は -3 から)
	struct Phase {
		const char* name;
		float begin, measure, end;
	};
	static const Phase phases[] = {
	    {"idle", -3, -2, 0}, {"near", 0, 1.5f, 4.5f}, {"far", 4.5f, 6.5f, 9.5f}, {"after", 9.5f, 10.5f, 13.5f}};
	if (hosePerfPhase_ < 0) {
		const auto views = chrono->TownGimmicks();
		const TownGimmickView* best = nullptr;
		float d = 1e9f;
		for (const auto& v : views)
			if (v.kind == int(GimmickKind::Hose)) {
				Vec e = v.at - Vec{-17 * m, 0, 40 * m};
				e.y = 0;
				if (Length(e) < d) {
					d = Length(e);
					best = &v;
				}
			}
		if (!best) {
			std::ofstream("tests/out/slope-hose-perf.txt") << "no hydrant\n";
			PostQuitMessage(2);
			return;
		}
		const DevourStage* slope = &DevourStages().back();
		for (const auto& s : DevourStages())
			if (s.map == "slope")
				slope = &s;
		body.mass = body.health = body.maxHealth = DevourGoalMass(*slope, 250);
		++life.revision;
		Vec at = best->at;
		at.y = SlopeGround(at) + 1.25f;
		body.at = at;
		body.action = LifeAction::Idle;
		GetComponents().get<Player>(player).velocity = {};
		GetComponents().get<TransformComponent>(player).translate = {at.x, at.y, at.z};
		chrono->RequestFluidReseed();
		hosePerfPhase_ = 0;
		hosePerfClock_ = -3;
		hosePerfSum_ = {};
		hosePerfCpu_ = chrono->HoseCpuMs();
	}
	const auto& phase = phases[size_t(hosePerfPhase_)];
	// 入力: 0 秒で乗る、近くは下向き・4.5 秒からは水平に近く (遠く) を照準で狙う、9.5 秒でやめる
	const float down = std::atan2(.38f, -.92f);
	input.yaw = down;
	input.pitch = hosePerfClock_ < 4.5f ? .4f : .12f;
	input.attack = (hosePerfClock_ >= 0 && hosePerfClock_ < .05f) || (hosePerfClock_ >= 9.5f && hosePerfClock_ < 9.55f);
	const float before = life.age;
	Game::GameScene::Update();
	++frames_;
	hosePerfClock_ += std::max(life.age - before, 1.f / 120);
	// 着いた水を低い所から近くで見る (撮るだけ。時間は測る区間の外)
	if (hosePerfClock_ > 2.6f && hosePerfClock_ < 3.2f) {
		const Vec at = chrono->HoseImpact(), from = chrono->HoseNozzle();
		Vec d = at - from;
		d.y = 0;
		d = Length(d) > .1f ? Unit(d) : Vec{0, 0, 1};
		const Vec side{d.z, 0, -d.x};
		const Vec eye = at - d * 18.f + side * 10.f + Vec{0, 9, 0};
		const Vec to = at - eye;
		GetCamera().SetPosition(eye.x, eye.y, eye.z);
		GetCamera().SetRotation(std::atan2(-to.y, std::sqrt(to.x * to.x + to.z * to.z)), std::atan2(to.x, to.z), 0);
		if (hosePerfClock_ > 3.1f && !hosePerfLook_) {
			hosePerfLook_ = true;
			Capture(L"tests/out/slope-hose-perf-look.png");
		}
	}
	const auto now = std::chrono::steady_clock::now();
	const double ms = std::chrono::duration<double, std::milli>(now - hosePerfLast_).count();
	hosePerfLast_ = now;
	const double cpu = chrono->HoseCpuMs();
	const double hoseMs = cpu - hosePerfCpu_;
	hosePerfCpu_ = cpu;
	if (hosePerfClock_ >= phase.measure) {
		auto& s = hosePerfSum_;
		s.wall += ms;
		s.wallMax = std::max(s.wallMax, ms);
		s.hose += hoseMs;
		s.cell += renderer->volumePreviousVoxelSize_;
		s.particles = std::max(s.particles, renderer->gpuFluidActiveParticleCount_);
		++s.frames;
		const auto& stats = renderer->GetFluidProfileStats();
		if (stats.valid && stats.framesSinceSample == 0) {
			for (size_t k = 0; k < s.gpu.size(); ++k)
				s.gpu[k] += stats.lastMs[k];
			s.substeps += stats.substeps;
			++s.gpuFrames;
		}
		s.boxes = std::max(s.boxes, renderer->gpuFluidAABBs_.size());
		s.spheres = std::max(s.spheres, renderer->gpuFluidSplashSpheres_.size());
	}
	if (hosePerfClock_ >= phase.end) {
		const auto& s = hosePerfSum_;
		const double n = std::max(1, s.frames), g = std::max(1, s.gpuFrames);
		char line[600];
		snprintf(
		    line, sizeof(line),
		    "%s frame_ms=%.2f max_ms=%.1f hose_cpu_ms=%.3f cell=%.3f particles=%u gpu: sim=%.2f shapes=%.2f splat=%.2f filter=%.2f raymarch=%.2f impostors=%.2f shadow=%.2f screen_water=%.2f scene=%.2f substeps=%.2f boxes=%zu spheres=%zu riding=%d\n",
		    phase.name, s.wall / n, s.wallMax, s.hose / n, s.cell / n, s.particles,
		    s.gpu[Engine::Renderer::FluidSimulation] / g, s.gpu[Engine::Renderer::FluidShapes] / g,
		    s.gpu[Engine::Renderer::FluidSplat] / g, s.gpu[Engine::Renderer::FluidFiltering] / g,
		    s.gpu[Engine::Renderer::FluidRaymarch] / g, s.gpu[Engine::Renderer::FluidImpostors] / g,
		    s.gpu[Engine::Renderer::FluidShadow] / g, s.gpu[Engine::Renderer::FluidScreenWater] / g,
		    s.gpu[Engine::Renderer::SceneRender] / g, s.substeps / g, s.boxes, s.spheres,
		    int(chrono->GimmickRidingNow()));
		hosePerfNotes_ += line;
		std::wstring path = L"tests/out/slope-hose-perf-";
		for (const char* c = phase.name; *c; ++c)
			path += wchar_t(*c);
		path += L".png";
		Capture(path.c_str());
		// 消火栓の水の粒のうち、町の地面より 1 以上下に沈んだもの・地面の上にあるもの・空中のもの
		{
			int sunk = 0, ground = 0, air = 0;
			for (const auto& q : renderer->GetHydrantWaterSnapshot().particles) {
				if (q.at.y < -500)
					continue;
				const float floor = SlopeGround({q.at.x, 0, q.at.z});
				if (q.at.y < floor - 1)
					++sunk;
				else if (q.at.y < floor + 1.5f)
					++ground;
				else
					++air;
			}
			hosePerfNotes_ += "  water sunk=" + std::to_string(sunk) + " ground=" + std::to_string(ground) +
			                  " air=" + std::to_string(air) + "\n";
		}
		hosePerfSum_ = {};
		if (++hosePerfPhase_ >= int(std::size(phases))) {
			std::ofstream("tests/out/slope-hose-perf.txt") << hosePerfNotes_;
			PostQuitMessage(0);
		}
	}
	if (frames_ > 20000) {
		std::ofstream("tests/out/slope-hose-perf.txt") << "timeout\n" << hosePerfNotes_;
		PostQuitMessage(2);
	}
}

void SlimeLifeValidationScene::UpdateRoomMouth() {
	using namespace Game;
	using namespace Game::Chrono;
	auto player = FindObjectByName("Player");
	auto& input = GetComponents().get<ControlFrame>(player);
	input = {};
	input.pitch = .25f;
	auto* chrono = GetChronoSystem();
	auto& life = const_cast<SlimeLife&>(chrono->LifeState());
	auto& body = life.bodies[0];
	const auto& stage = DevourStages()[size_t(chrono->DevourStageIndex())];
	if (frames_ < 40) {
		++frames_;
		Game::GameScene::Update();
		return;
	}
	if (mouthTargets_.empty()) {
		body.mass = body.health = body.maxHealth = DevourGoalMass(stage, 10);
		++life.revision;
		// 覆える物のうち、体に比べて大きい物 (.55〜.8) を大きい順に、場所が散るように選ぶ
		const float r = DevourBodyRadius(body.mass);
		std::vector<std::pair<float, int>> list;
		for (size_t i = 0; i < life.props.size(); ++i) {
			const auto& prop = life.props[i];
			if (!prop.active || prop.sealed || prop.beacon || !DevourCanCover(body.mass, prop.radius) ||
			    prop.radius < r * .55f)
				continue;
			list.push_back({-prop.radius, int(i)});
		}
		std::sort(list.begin(), list.end());
		for (const auto& [radius, i] : list) {
			bool apart = true;
			for (int k : mouthTargets_)
				if (LifeDistance(life.props[size_t(k)].at, life.props[size_t(i)].at) < 40)
					apart = false;
			if (apart)
				mouthTargets_.push_back(i);
			if (mouthTargets_.size() >= 5)
				break;
		}
		if (mouthTargets_.empty()) {
			std::ofstream("tests/out/room-mouth.txt") << "FAIL no target";
			PostQuitMessage(2);
			return;
		}
	}
	const int target = mouthTargets_[size_t(mouthCase_)];
	const auto& prop = life.props[size_t(target)];
	const float r = DevourBodyRadius(body.mass);
	if (mouthClock_ == 0) {
		Vec at = prop.at + Vec{0, 0, -3.2f * r};
		at.y = RoomGround(at + Vec{0, 1, 0}) + 1.25f;
		body.at = at;
		body.forward = body.liquidForward = {0, 0, 1};
		GetComponents().get<Player>(player).velocity = {};
		auto& t = GetComponents().get<TransformComponent>(player);
		t.translate = {at.x, at.y, at.z};
		mouthShot_ = 0;
	}
	input.yaw = 0;
	input.move = {0, 0, mouthClock_ > .4f ? 1.f : 0.f};
	const float before = life.age;
	Game::GameScene::Update();
	++frames_;
	mouthClock_ += std::max(life.age - before, 1.f / 120);
	// 口を開け始めてからの 4 コマ (口の時間で撮る)
	static constexpr float ages[] = {.2f, .28f, .36f, .5f};
	const float bite = chrono->DevourBiteAge();
	if (mouthShot_ < 4 && bite >= ages[mouthShot_]) {
		std::wstring path =
		    L"tests/out/room-mouth-" + std::to_wstring(mouthCase_) + L"-" + std::to_wstring(mouthShot_) + L".png";
		Capture(path.c_str());
		char line[200];
		snprintf(
		    line, sizeof(line), " case%d(r=%.2f ratio=%.2f at=%.0f,%.0f,%.0f bite=%.2f)", mouthCase_, prop.radius,
		    prop.radius / (r * DevourCoverRatio), prop.at.x, prop.at.y, prop.at.z, bite);
		if (mouthShot_ == 0)
			mouthNotes_ += line;
		++mouthShot_;
	}
	if (mouthClock_ > 3.f) {
		mouthClock_ = 0;
		if (++mouthCase_ >= int(mouthTargets_.size())) {
			std::ofstream("tests/out/room-mouth.txt") << "DONE" << mouthNotes_;
			PostQuitMessage(0);
		}
	}
	if (frames_ > 8000) {
		std::ofstream("tests/out/room-mouth.txt") << "FAIL timeout" << mouthNotes_;
		PostQuitMessage(2);
	}
}

void SlimeLifeValidationScene::UpdateRoomBed() {
	using namespace Game;
	using namespace Game::Chrono;
	auto player = FindObjectByName("Player");
	auto& input = GetComponents().get<ControlFrame>(player);
	input = {};
	input.pitch = .35f;
	input.yaw = 3.1416f;
	auto* chrono = GetChronoSystem();
	auto& life = const_cast<SlimeLife&>(chrono->LifeState());
	auto& body = life.bodies[0];
	const auto& stage = DevourStages()[size_t(chrono->DevourStageIndex())];
	if (frames_ < 40) {
		++frames_;
		Game::GameScene::Update();
		return;
	}
	static constexpr float sizes[] = {18, 10};
	// 枕の上と、枕の横の掛け布団の上: カメラの向きを変えても、乗っているベッドが透けないか (8.6cm)
	struct PillowCase {
		const char* name;
		Vec at;
		float yaw;
	};
	static const PillowCase pillows[] = {
	    {"pillow-x", {-266, 63.2f, -240}, 1.5708f},
	    {"pillow-z", {-266, 63.2f, -250}, 0},
	    {"pillow-back", {-266, 63.2f, -240}, -1.5708f},
	    {"quilt-by-pillow", {-222, RoomQuiltTop, -240}, -1.5708f}};
	const int climbs = int(std::size(sizes)), total = climbs + int(std::size(pillows));
	if (bedCase_ >= climbs) {
		const auto& c = pillows[size_t(bedCase_ - climbs)];
		input.yaw = c.yaw;
		if (bedClock_ == 0) {
			body.mass = body.health = body.maxHealth = DevourGoalMass(stage, 8.6f);
			++life.revision;
			const Vec at = c.at + Vec{0, 1.25f, 0};
			body.at = at;
			body.forward = body.liquidForward = {std::sin(c.yaw), 0, std::cos(c.yaw)};
			GetComponents().get<Player>(player).velocity = {};
			auto& t = GetComponents().get<TransformComponent>(player);
			t.translate = {at.x, at.y, at.z};
		}
		const float before = life.age;
		Game::GameScene::Update();
		++frames_;
		bedClock_ += std::max(life.age - before, 1.f / 120);
		if (bedClock_ >= 1.5f) {
			float opacity = 1;
			for (auto e : GetComponents().view<CameraOccluder, NameComponent>())
				if (GetComponents().get<NameComponent>(e).name == "Chrono Lowpoly bed")
					opacity = GetComponents().get<CameraOccluder>(e).opacity;
			const bool solid = opacity > .9f;
			char line[160];
			snprintf(line, sizeof(line), " %s_bed_opacity=%.2f", c.name, opacity);
			bedNotes_ += line;
			bedValid_ &= solid;
			std::wstring path = L"tests/out/room-bed-";
			for (const char* p = c.name; *p; ++p)
				path += wchar_t(*p);
			path += L".png";
			Capture(path.c_str());
			bedClock_ = 0;
			if (++bedCase_ >= total) {
				std::ofstream("tests/out/room-bed.txt") << (bedValid_ ? "PASS" : "FAIL") << bedNotes_;
				PostQuitMessage(bedValid_ ? 0 : 2);
			}
		}
		if (frames_ > 6000) {
			std::ofstream("tests/out/room-bed.txt") << "FAIL timeout" << bedNotes_;
			PostQuitMessage(2);
		}
		return;
	}
	if (bedClock_ == 0) {
		// ベッドの上に置かれた物の数 (埋もれていないかは撮った画像で見る)
		if (bedCase_ == 0) {
			int onBed = 0;
			for (const auto& prop : life.props) {
				if (!prop.active || prop.visual == 0xffffffffu)
					continue;
				if (prop.at.x < -300 || prop.at.x > -60 || prop.at.z < -300 || prop.at.z > -180 || prop.at.y < 40)
					continue;
				++onBed;
			}
			bedNotes_ += " bed_props=" + std::to_string(onBed);
			bedValid_ &= onBed > 0;
		}
		body.mass = body.health = body.maxHealth = DevourGoalMass(stage, sizes[bedCase_]);
		++life.revision;
		const Vec at{-180, RoomBedTop + 1.25f, -172};
		body.at = at;
		body.forward = body.liquidForward = {0, 0, -1};
		GetComponents().get<Player>(player).velocity = {};
		auto& t = GetComponents().get<TransformComponent>(player);
		t.translate = {at.x, at.y, at.z};
	}
	input.move = {0, 0, bedClock_ > .4f ? 1.f : 0.f};
	const float before = life.age;
	Game::GameScene::Update();
	++frames_;
	bedClock_ += std::max(life.age - before, 1.f / 120);
	if (bedClock_ >= 3.5f) {
		const bool onBed = body.at.z < -190 && body.at.y > RoomMattressTop;
		char line[160];
		snprintf(
		    line, sizeof(line), " climb%.0fcm=%d(at=%.1f,%.1f,%.1f)", sizes[bedCase_], int(onBed), body.at.x, body.at.y,
		    body.at.z);
		bedNotes_ += line;
		bedValid_ &= onBed;
		std::wstring path = L"tests/out/room-bed-" + std::to_wstring(bedCase_) + L".png";
		Capture(path.c_str());
		bedClock_ = 0;
		++bedCase_;
	}
	if (frames_ > 4000) {
		std::ofstream("tests/out/room-bed.txt") << "FAIL timeout" << bedNotes_;
		PostQuitMessage(2);
	}
}

void SlimeLifeValidationScene::UpdateRoomSurfaces() {
	using namespace Game;
	using namespace Game::Chrono;
	if (frames_ < 40) {
		++frames_;
		Game::GameScene::Update();
		return;
	}
	auto& reg = GetComponents();
	auto* render = Engine::Renderer::GetInstance();
	auto* chrono = GetChronoSystem();
	std::set<uint32_t> pickups;
	for (const auto& prop : chrono->LifeState().props)
		if (prop.visual != 0xffffffffu)
			pickups.insert(prop.visual);
	// 置いた物の三角形 (ワールド座標)
	struct Mesh {
		std::string name;
		Vec lo, hi;
		std::vector<std::array<Vec, 3>> tris;
	};
	std::vector<Mesh> meshes;
	for (auto e : reg.view<MeshRendererComponent, TransformComponent, NameComponent>()) {
		const auto& name = reg.get<NameComponent>(e).name;
		if (name.rfind("Chrono Lowpoly", 0) != 0 && name.rfind("Chrono Room", 0) != 0)
			continue;
		if (pickups.count(uint32_t(e)))
			continue;
		const auto& mr = reg.get<MeshRendererComponent>(e);
		if (!mr.enabled || !mr.modelHandle)
			continue;
		auto* model = render->GetModel(mr.modelHandle);
		if (!model)
			continue;
		const auto& t = reg.get<TransformComponent>(e);
		const auto world = DirectX::XMMatrixScaling(t.scale.x, t.scale.y, t.scale.z) *
		                   DirectX::XMMatrixRotationRollPitchYaw(t.rotate.x, t.rotate.y, t.rotate.z) *
		                   DirectX::XMMatrixTranslation(t.translate.x, t.translate.y, t.translate.z);
		const auto& data = model->GetData();
		std::vector<Vec> points;
		for (const auto& v : data.vertices) {
			DirectX::XMFLOAT3 p;
			DirectX::XMStoreFloat3(
			    &p, DirectX::XMVector3TransformCoord(
			            DirectX::XMVectorSet(v.position.x, v.position.y, v.position.z, 1), world));
			points.push_back({p.x, p.y, p.z});
		}
		Mesh m;
		m.name = name;
		m.lo = {1e9f, 1e9f, 1e9f};
		m.hi = {-1e9f, -1e9f, -1e9f};
		for (const auto& p : points) {
			m.lo = {std::min(m.lo.x, p.x), std::min(m.lo.y, p.y), std::min(m.lo.z, p.z)};
			m.hi = {std::max(m.hi.x, p.x), std::max(m.hi.y, p.y), std::max(m.hi.z, p.z)};
		}
		if (data.indices.empty())
			for (size_t i = 0; i + 2 < points.size(); i += 3)
				m.tris.push_back({points[i], points[i + 1], points[i + 2]});
		else
			for (size_t i = 0; i + 2 < data.indices.size(); i += 3)
				m.tris.push_back({points[data.indices[i]], points[data.indices[i + 1]], points[data.indices[i + 2]]});
		meshes.push_back(std::move(m));
	}
	// 真上からの線が当たる一番上の面 (limit より上は天井や照明なので数えない)。当たった物の名前も返す
	auto topAt = [&](float x, float z, float limit, std::string& hit) {
		float best = -1e9f;
		for (const auto& m : meshes) {
			if (x < m.lo.x || x > m.hi.x || z < m.lo.z || z > m.hi.z || m.lo.y > limit)
				continue;
			for (const auto& tri : m.tris) {
				const Vec a = tri[0], b = tri[1], c = tri[2];
				const float d = (b.z - c.z) * (a.x - c.x) + (c.x - b.x) * (a.z - c.z);
				if (std::abs(d) < 1e-6f)
					continue;
				const float u = ((b.z - c.z) * (x - c.x) + (c.x - b.x) * (z - c.z)) / d,
				            v = ((c.z - a.z) * (x - c.x) + (a.x - c.x) * (z - c.z)) / d, w = 1 - u - v;
				if (u < 0 || v < 0 || w < 0)
					continue;
				const float y = u * a.y + v * b.y + w * c.y;
				if (y <= limit && y > best) {
					best = y;
					hit = m.name;
				}
			}
		}
		return best;
	};
	std::ofstream report("tests/out/room-surfaces.txt");
	int worst = 0;
	for (size_t s = 0; s < RoomSurfaces.size(); ++s) {
		const auto& f = RoomSurfaces[s].foot;
		for (float u : {.5f, .25f, .75f})
			for (float v : {.5f, .25f, .75f}) {
				if ((u == .5f) != (v == .5f))
					continue;
				const float x = f.x0 + (f.x1 - f.x0) * u, z = f.z0 + (f.z1 - f.z0) * v;
				const float rule = RoomTop({x, 0, z});
				std::string hit;
				const float top = topAt(x, z, rule + 12, hit);
				const float diff = top - rule;
				char line[200];
				snprintf(
				    line, sizeof(line), "surface%02zu at=(%.0f,%.0f) rule=%.2f mesh=%.2f diff=%+.2f %s\n", s, x, z,
				    rule, top, diff, hit.c_str());
				report << line;
				if (diff > .3f)
					++worst;
			}
	}
	report << "sinking_points=" << worst << "\n";
	// 丸みのある面 (こたつ布団・座布団) の縁から中心への断面
	struct Profile {
		const char* name;
		Vec from, to;
	};
	for (const auto& p :
	     {Profile{"kotatsu", {-238, 0, 176}, {-120, 0, 176}}, Profile{"zabuton", {-299, 0, 176}, {-262, 0, 176}}}) {
		report << "profile " << p.name << ":";
		for (int i = 0; i <= 16; ++i) {
			const Vec at = Lerp(p.from, p.to, float(i) / 16);
			std::string hit;
			const float rule = RoomTop(at), top = topAt(at.x, at.z, rule + 12, hit);
			char cell[64];
			snprintf(cell, sizeof(cell), " %.0f:%.1f/%.1f", Length(at - p.from), rule, top);
			report << cell;
		}
		report << "\n";
	}
	report.close();
	PostQuitMessage(0);
}
