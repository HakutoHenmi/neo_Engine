// SlimeLifeValidationDevour.cpp
// SlimeLifeValidationScene の飲み込みの確認と、画像の撮影・毎フレームの処理。
#include "SlimeLifeValidationScene.h"

void SlimeLifeValidationScene::UpdateDevour() {
	using namespace Game;
	using namespace Game::Chrono;
	// 進み具合 (遅すぎるときの調査用)
	if (frames_ % 60 == 0) {
		trace_ << "devour frame=" << frames_ << " phase=" << devourPhase_
		       << " real=" << std::chrono::duration<float>(std::chrono::steady_clock::now() - start_).count() << '\n';
		trace_.flush();
	}
	auto player = FindObjectByName("Player");
	auto& input = GetComponents().get<ControlFrame>(player);
	input = {};
	input.pitch = .33f;
	auto* chrono = GetChronoSystem();
	auto& life = const_cast<SlimeLife&>(chrono->LifeState());
	auto& body = life.bodies[0];
	auto& controller = GetComponents().get<Player>(player);
	auto& clock = chrono->DevourClockState();
	auto setMass = [&](float mass) {
		body.mass = body.health = body.maxHealth = mass;
		body.action = LifeAction::Idle;
		body.actionAge = 0;
		++life.revision;
	};
	// 物の手前 distance に置き、そちらを向かせる
	auto placeBefore = [&](Vec at, float distance) {
		Vec from = at + Vec{0, 0, -distance};
		from.y = at.y - 1.2f + 1.25f;
		body.at = from;
		body.forward = body.liquidForward = {0, 0, 1};
		controller.velocity = {};
		auto& t = GetComponents().get<TransformComponent>(player);
		t.translate = {from.x, from.y, from.z};
	};
	// 近くの覆える (覆えない) 物で、moreThan より大きい物を探す
	// 坂の町: 物の手前 (-z の向き) の地面が物の足元と同じ高さか (placeBefore で体を置く所。段の上や下に置くと飛びかかりが届かない)
	auto levelBefore = [&](const LifeCollectible& prop, float distance) {
		if (DevourStages()[1].map != "slope")
			return true;
		const float base = SlopeGround(prop.at);
		for (float s = 0; s <= distance; s += 2)
			if (std::abs(SlopeGround(prop.at - Vec{0, 0, s}) - base) > 1)
				return false;
		return true;
	};
	auto nearest = [&](float limit, bool fits, float moreThan = 0, float lessThan = 1e9f) {
		int best = -1;
		float d = limit;
		for (size_t i = 0; i < life.props.size(); ++i) {
			const auto& prop = life.props[i];
			if (!prop.active || prop.visual == 0xffffffffu || prop.reach > 0 || prop.radius <= moreThan ||
			    prop.radius > lessThan || DevourCanCover(body.mass, prop.radius) != fits || !levelBefore(prop, 40))
				continue;
			// (歩き回る物は、置いた所から離れていくので狙わない)
			if (chrono->DevourRouteMover(prop.visual))
				continue;
			// (手前 (placeBefore で体を置く -z の側) にほかの物がある物は狙わない。物が増えて、手前の別の物を先に飲んでいた)
			bool crowded = false;
			for (size_t j = 0; j < life.props.size() && !crowded; ++j) {
				if (j == i || !life.props[j].active)
					continue;
				const Vec gap = life.props[j].at - prop.at;
				crowded = gap.z > -10 && gap.z < 1.5f && std::abs(gap.x) < 3;
			}
			if (crowded)
				continue;
			float distance = LifeDistance(prop.at, body.at);
			if (distance < d) {
				d = distance;
				best = int(i);
			}
		}
		return best;
	};
	devourMaxCombo_ = std::max(devourMaxCombo_, clock.combo);
	auto next = [&]() {
		devourNotes_ += " |p" + std::to_string(devourPhase_) + ":a" + std::to_string(life.absorbed) + "t" +
		                std::to_string(chrono->DevourRank()) + "l" + std::to_string(int(clock.left)) + "f" +
		                std::to_string(chrono->Finished()) + "m" + std::to_string(int(body.mass));
		++devourPhase_;
		devourClock_ = 0;
		devourFresh_ = true;
	};
	float before = life.age;
	const int phaseAtStart = devourPhase_;
	// 実際の遊び方: 開始位置から前へ進んで、触れた物をちゃんと飲み込めるか
	if (devourPhase_ == 0 && frames_ > 30) {
		if (frames_ == 31) {
			devourClock_ = 0;
			devourAbsorbed_ = life.absorbed;
			devourGrounded_ = devourFrames_ = 0;
		}
		input.move = {0, 0, devourClock_ < 6 ? 1.f : 0.f};
		++devourFrames_;
		if (controller.grounded)
			++devourGrounded_;
		if (devourClock_ > 8) {
			bool ok = life.absorbed >= devourAbsorbed_ + 2;
			devourValid_ &= ok;
			devourNotes_ += " play_eaten=" + std::to_string(life.absorbed - devourAbsorbed_) +
			                " grounded=" + std::to_string(devourGrounded_ * 100 / std::max(1, devourFrames_)) + "%";
			next();
			devourPhase_ = 9;
		}
	} else if (devourPhase_ == 9) {
		devourValid_ &=
		    chrono->DevourMode() && chrono->LifeEnemies().empty() && clock.left > DevourStages()[1].time - 12;
		devourTarget_ = nearest(400, true);
		devourValid_ &= devourTarget_ >= 0;
		if (devourTarget_ >= 0) {
			body.action = LifeAction::Idle;
			body.actionAge = 0;
			placeBefore(life.props[size_t(devourTarget_)].at, 8);
			devourMass_ = body.mass;
			devourAbsorbed_ = life.absorbed;
		}
		devourNotes_ += " no_enemies=" + std::to_string(chrono->LifeEnemies().empty());
		next();
		devourPhase_ = 1;
	}
	// 1 個に向かって進み、触れて飲み込んで大きくなったか (飲み込んだ所の画像を撮る)
	else if (devourPhase_ == 1) {
		const bool left = devourTarget_ >= 0 && life.props[size_t(devourTarget_)].active;
		input.move = {0, 0, left && devourClock_ < 2.5f ? 1.f : 0.f};
		if (!left && !devourImages_[0]) {
			Capture(L"tests/out/slime-life-devour-touch.png");
			devourImages_[0] = true;
		}
		if (devourClock_ > 2.6f) {
			bool ok = devourTarget_ >= 0 && life.absorbed > devourAbsorbed_ && body.mass > devourMass_ &&
			          !life.props[size_t(devourTarget_)].active;
			devourValid_ &= ok;
			devourNotes_ += " single=" + std::to_string(ok);
			next();
			devourPhase_ = 3;
		}
	}
	// 大きすぎる車には弾かれる
	else if (devourPhase_ == 3) {
		if (devourFresh_) {
			setMass(300);
			devourTarget_ =
			    nearest(3000, false, 10, 20); // (車ほどの大きさ。家は足元が広く、飛びかかりの届く所に置けない)
			devourValid_ &= devourTarget_ >= 0;
			if (devourTarget_ < 0) {
				next();
				return;
			}
			placeBefore(life.props[size_t(devourTarget_)].at, 16);
			// 手前の小物を選ばないよう、近くの他の物は片付けておく
			for (size_t i = 0; i < life.props.size(); ++i)
				if (int(i) != devourTarget_ && LifeDistance(life.props[i].at, body.at) < 40)
					life.props[i].active = false;
		}
		if (devourFresh_)
			devourBounced_ = false;
		input.move = {0, 0, devourClock_ < 1.5f ? 1.f : 0.f};
		if (devourClock_ > .1f && !devourBounced_ &&
		    Dot(Vec{controller.velocity.x, 0, controller.velocity.z}, body.forward) < -1) {
			Capture(L"tests/out/slime-life-devour-bounce.png");
			devourImages_[3] = true;
			devourBounced_ = true;
		}
		if (devourClock_ > 2) {
			bool ok = devourBounced_ && life.props[size_t(devourTarget_)].active;
			devourValid_ &= ok;
			devourNotes_ += " bounce=" + std::to_string(ok);
			next();
		}
	}
	// 大きくなれば車を丸のみにでき、体の中に見える
	else if (devourPhase_ == 4) {
		if (devourFresh_) {
			setMass(8000);
			devourTarget_ = nearest(3000, true, 10);
			devourValid_ &= devourTarget_ >= 0;
			if (devourTarget_ < 0) {
				next();
				return;
			}
			placeBefore(life.props[size_t(devourTarget_)].at, 40);
			// 車の手前の小物を先に飲まないよう、近くの他の物は片付けておく (坂の町は道ぞいに小物が多い)
			for (size_t i = 0; i < life.props.size(); ++i)
				if (int(i) != devourTarget_ && LifeDistance(life.props[i].at, body.at) < 45)
					life.props[i].active = false;
		}
		const bool carLeft = life.props[size_t(devourTarget_)].active;
		input.move = {0, 0, carLeft && devourClock_ < 3 ? 1.f : 0.f};
		if (!carLeft && !devourImages_[4]) {
			Capture(L"tests/out/slime-life-devour-car.png");
			devourImages_[4] = true;
		}
		if (devourClock_ > 3.2f) {
			bool ok = !life.props[size_t(devourTarget_)].active;
			devourValid_ &= ok;
			devourNotes_ += " car=" + std::to_string(ok);
			next();
		}
	}
	// 家 (建物) も大きさが足りれば丸のみにでき、跡を通れる
	else if (devourPhase_ == 5) {
		if (devourFresh_) {
			devourTarget_ = -1;
			float best = 1e9f;
			for (size_t i = 0; i < life.props.size(); ++i) {
				const auto& prop = life.props[i];
				if (!prop.active || std::max(prop.reach, prop.foot) < 10 || prop.radius > 40)
					continue;
				float d = LifeDistance(prop.at, body.at);
				if (d < best) {
					best = d;
					devourTarget_ = int(i);
				}
			}
			devourValid_ &= devourTarget_ >= 0;
			if (devourTarget_ < 0) {
				next();
				return;
			}
			const auto& house = life.props[size_t(devourTarget_)];
			setMass(DevourMassToCover(house.radius) * 1.05f);
			placeBefore(house.at, std::max(house.reach, house.foot) + 3 * LifeScale(body.mass) + 4);
			// 家の前の塀や庭の小物を先に飲まないよう、近くの他の物は片付けておく (坂の町は家ごとに塀と小物がある)
			for (size_t i = 0; i < life.props.size(); ++i)
				if (int(i) != devourTarget_ &&
				    std::min(LifeDistance(life.props[i].at, house.at), LifeDistance(life.props[i].at, body.at)) <
				        std::max(house.reach, house.foot) + 40) {
					life.props[i].active = false;
					devourCleared_.push_back(i);
				}
		}
		input.move = {0, 0, life.props[size_t(devourTarget_)].active && devourClock_ < 3 ? 1.f : 0.f};
		if (devourClock_ > 3.2f) {
			const auto& house = life.props[size_t(devourTarget_)];
			// 飲み込めて、跡の真ん中を通れる
			const bool eaten = !house.active,
			           pass = chrono->MoveWithinCity(house.at, house.at + Vec{1, 0, 0}, 1).x > house.at.x + .5f;
			bool ok = eaten && pass;
			devourValid_ &= ok;
			for (size_t i : devourCleared_)
				if (i < life.props.size())
					life.props[i].active = true;
			devourCleared_.clear();
			devourNotes_ += " house=" + std::to_string(ok) + " house_eaten=" + std::to_string(eaten) +
			                " house_pass=" + std::to_string(pass) +
			                " house_dy=" + std::to_string(int(house.at.y - body.at.y));
			Capture(L"tests/out/slime-life-devour-house.png");
			next();
			devourPhase_ = 21;
		}
	}
	// 建物を背にすると、カメラは手前へ寄らず、間の建物が透ける
	else if (devourPhase_ == 21) {
		input.yaw = 0;
		if (devourFresh_) {
			setMass(150);
			devourTarget_ = -1;
			float best = 1e9f;
			// (家ほどの大きさの物だけ。坂の町の桜や柿の木は根元が太くても、枝の中にカメラが入るだけで建物の確認にならない)
			for (size_t i = 0; i < life.props.size(); ++i) {
				const auto& prop = life.props[i];
				if (!prop.active || std::max(prop.reach, prop.foot) < 10 || prop.radius > 40 || prop.radius < 24)
					continue;
				// (坂の町は、家の背中の地面が家の敷地と同じ高さの物だけ。段の上から見下ろすと、家は体とカメラの間に入らない)
				if (DevourStages()[1].map == "slope" &&
				    std::abs(
				        SlopeGround(prop.at + Vec{0, 0, std::max(prop.reach, prop.foot) + 8}) - (prop.at.y - 1.2f)) > 1)
					continue;
				float d = LifeDistance(prop.at, body.at);
				if (d < best) {
					best = d;
					devourTarget_ = int(i);
				}
			}
			devourValid_ &= devourTarget_ >= 0;
			if (devourTarget_ < 0) {
				next();
				devourPhase_ = 6;
				return;
			}
			// 建物の北の壁のすぐ外に置き、南 (建物の側) から見る
			const auto& house = life.props[size_t(devourTarget_)];
			Vec at = house.at + Vec{0, 0, std::max(house.reach, house.foot) + 8};
			// (坂の町は家ごとに地面の高さが違うので、家の背中の地面に置く)
			at.y = DevourStages()[1].map == "slope" ? SlopeGround(at) + 1.25f : 1.25f;
			body.at = at;
			body.forward = body.liquidForward = {0, 0, 1};
			controller.velocity = {};
			auto& t = GetComponents().get<TransformComponent>(player);
			t.translate = {at.x, at.y, at.z};
		}
		if (devourClock_ > 1.5f) {
			auto camera = GetCamera().Position();
			float distance = LifeDistance({camera.x, camera.y, camera.z}, body.at);
			float faded = 1;
			for (auto e : GetComponents().view<CameraOccluder>())
				faded = std::min(faded, GetComponents().get<CameraOccluder>(e).opacity);
			bool ok = distance > 12 && faded < .5f;
			devourValid_ &= ok;
			devourNotes_ += " see_through=" + std::to_string(ok) + " cam_dist=" + std::to_string(int(distance)) +
			                " faded=" + std::to_string(faded);
			{
				char where[200];
				snprintf(
				    where, sizeof(where), " cam=(%.0f,%.0f,%.0f) body=(%.0f,%.0f,%.0f)", camera.x, camera.y, camera.z,
				    body.at.x, body.at.y, body.at.z);
				devourNotes_ += where;
				if (DevourStages()[1].map == "slope") {
					snprintf(
					    where, sizeof(where), " ground_cam=%.0f ground_body=%.0f", SlopeGround({camera.x, 0, camera.z}),
					    SlopeGround(body.at));
					devourNotes_ += where;
				}
			}
			Capture(L"tests/out/slime-life-devour-seethrough.png");
			next();
			devourPhase_ = 23;
		}
	}
	// ハンマー: 大きすぎる建物を叩くと砕けて、飲める欠片が散らばる
	else if (devourPhase_ == 23) {
		input.yaw = 0;
		// (このステップの変形アイテムをHammerにして拾った状態にする。本編と同じく、その 1 つの形へ変形する)
		chrono->DevourTestForm(LifeAction::Hammer);
		input.morphForm = 1;
		if (devourFresh_) {
			devourTarget_ = -1;
			float best = 1e9f;
			for (size_t i = 0; i < life.props.size(); ++i) {
				const auto& prop = life.props[i];
				if (!prop.active || std::max(prop.reach, prop.foot) < 10 || prop.radius > 40)
					continue;
				float d = LifeDistance(prop.at, body.at);
				if (d < best) {
					best = d;
					devourTarget_ = int(i);
				}
			}
			devourValid_ &= devourTarget_ >= 0;
			if (devourTarget_ < 0) {
				next();
				devourPhase_ = 24;
				return;
			}
			const auto& house = life.props[size_t(devourTarget_)];
			setMass(DevourMassToShatter(house.radius) * 1.1f);
			placeBefore(house.at, std::max(house.reach, house.foot) + 2 * LifeScale(body.mass));
			devourAbsorbed_ = int(life.props.size());
		}
		input.morphNow = devourClock_ < .05f;
		input.attack = devourClock_ > .5f;
		if (devourClock_ > 2.5f) {
			const auto& house = life.props[size_t(devourTarget_)];
			bool ok = !house.active && int(life.props.size()) == devourAbsorbed_ + DevourShardCount &&
			          DevourCanCover(body.mass, life.props.back().radius);
			devourValid_ &= ok;
			devourNotes_ += " hammer_shatter=" + std::to_string(ok);
			Capture(L"tests/out/slime-life-devour-shatter.png");
			next();
			devourPhase_ = 24;
		}
	}
	// タイヤ: 転がるだけで、普段は沈まない大きさの物を通り道で吸い込む
	else if (devourPhase_ == 24) {
		input.yaw = 0;
		// (このステップの変形アイテムをTireにして拾った状態にする。本編と同じく、その 1 つの形へ変形する)
		chrono->DevourTestForm(LifeAction::Tire);
		input.morphForm = 1;
		if (devourFresh_) {
			setMass(3000);
			body.tireUnlocked = true;
			devourTarget_ = -1;
			float best = 1e9f;
			for (size_t i = 0; i < life.props.size(); ++i) {
				const auto& prop = life.props[i];
				if (!prop.active || prop.reach > 0 || prop.visual == 0xffffffffu ||
				    !DevourCanCover(body.mass, prop.radius))
					continue;
				// (歩き回る物と、転がる道 (手前の -z の側) に覆えない物がある物は狙わない)
				if (chrono->DevourRouteMover(prop.visual) || !levelBefore(prop, 4 * LifeScale(body.mass) + 2))
					continue;
				const float lane = 4 * LifeScale(body.mass);
				bool blocked = false;
				for (const auto& other : life.props) {
					if (&other == &prop || !other.active || DevourCanCover(body.mass, other.radius))
						continue;
					const Vec gap = other.at - prop.at;
					blocked |= gap.z > -lane - other.radius && gap.z < other.radius &&
					           std::abs(gap.x) < lane * .6f + other.radius;
				}
				if (blocked)
					continue;
				float d = LifeDistance(prop.at, body.at);
				if (d < best) {
					best = d;
					devourTarget_ = int(i);
				}
			}
			devourValid_ &= devourTarget_ >= 0;
			if (devourTarget_ < 0) {
				next();
				devourPhase_ = 6;
				return;
			}
			placeBefore(life.props[size_t(devourTarget_)].at, 4 * LifeScale(body.mass));
		}
		input.morphNow = devourClock_ < .05f;
		input.move = {0, 0, devourClock_ > .5f ? 1.f : 0.f};
		if (devourClock_ > 3) {
			const auto& target = life.props[size_t(devourTarget_)];
			bool ok = !target.active;
			devourValid_ &= ok;
			devourNotes_ += " tire_sink=" + std::to_string(ok);
			if (!ok) {
				char why[200];
				snprintf(
				    why, sizeof(why), " tire_target=(%.0f,%.0f,%.0f) r=%.1f body=(%.0f,%.0f,%.0f) action=%d",
				    target.at.x, target.at.y, target.at.z, target.radius, body.at.x, body.at.y, body.at.z,
				    int(body.action));
				devourNotes_ += why;
			}
			next();
			devourPhase_ = 27;
		}
	}
	// 掃除機: 押している間、前の小物を吸い込む
	else if (devourPhase_ == 27) {
		input.yaw = devourClock_ > 1.6f ? 1.5708f : 0;
		input.pitch = .2f;
		// (このステップの変形アイテムをVacuumにして拾った状態にする。本編と同じく、その 1 つの形へ変形する)
		chrono->DevourTestForm(LifeAction::Vacuum);
		input.morphForm = 1;
		if (devourFresh_) {
			setMass(3000);
			body.vacuumUnlocked = true;
			devourTarget_ = -1;
			float best = 1e9f;
			for (size_t i = 0; i < life.props.size(); ++i) {
				const auto& prop = life.props[i];
				if (!prop.active || prop.sealed || prop.reach > 0 || !DevourCanCover(body.mass, prop.radius))
					continue;
				float d = LifeDistance(prop.at, body.at);
				if (d < best) {
					best = d;
					devourTarget_ = int(i);
				}
			}
			devourValid_ &= devourTarget_ >= 0;
			if (devourTarget_ < 0) {
				next();
				devourPhase_ = 28;
				return;
			}
			placeBefore(life.props[size_t(devourTarget_)].at, 14 * LifeScale(body.mass));
			devourAbsorbed_ = life.absorbed;
		}
		input.morphNow = devourClock_ < .05f;
		input.attack = devourClock_ > .5f && devourClock_ < 1.5f;
		input.move = {0, 0, devourClock_ > .9f && devourClock_ < 1.5f ? 1.f : 0.f};
		if (devourClock_ > 1.4f && devourClock_ < 1.45f)
			Capture(L"tests/out/slime-life-devour-vacuum-back.png");
		if (devourClock_ > 1.72f && devourNotes_.find("vacuum_eaten") == std::string::npos) {
			bool ok = life.absorbed > devourAbsorbed_;
			devourValid_ &= ok;
			Capture(L"tests/out/slime-life-devour-vacuum-side.png");
			devourNotes_ += " vacuum_eaten=" + std::to_string(life.absorbed - devourAbsorbed_);
		}
		if (devourClock_ > 2.2f) {
			next();
			devourPhase_ = 28;
		}
	}
	// バネ: 溜めて離すと建物を飛び越えて、向こうの道に着地する
	else if (devourPhase_ == 28) {
		input.yaw = devourClock_ > .4f ? 1.5708f : 0;
		input.pitch = .2f;
		// (このステップの変形アイテムをSpringにして拾った状態にする。本編と同じく、その 1 つの形へ変形する)
		chrono->DevourTestForm(LifeAction::Spring);
		input.morphForm = 1;
		if (devourFresh_) {
			devourTarget_ = -1;
			float best = 1e9f;
			for (size_t i = 0; i < life.props.size(); ++i) {
				const auto& prop = life.props[i];
				if (!prop.active || prop.sealed || std::max(prop.reach, prop.foot) < 10 || prop.radius > 40)
					continue;
				float d = LifeDistance(prop.at, body.at);
				if (d < best) {
					best = d;
					devourTarget_ = int(i);
				}
			}
			devourValid_ &= devourTarget_ >= 0;
			if (devourTarget_ < 0) {
				next();
				devourPhase_ = 6;
				return;
			}
			setMass(6000);
			body.springUnlocked = true;
			const auto& house = life.props[size_t(devourTarget_)];
			placeBefore(house.at, std::max(house.reach, house.foot) + 2 * LifeScale(body.mass));
			devourBaseY_ = body.at.y;
			devourLift_ = 0;
			devourMass_ = body.at.z;
		}
		input.morphNow = devourClock_ < .05f;
		input.attack = devourClock_ > .6f && devourClock_ < 1.4f;
		input.move = devourClock_ > 1.3f && devourClock_ < 1.5f ? Vec{-1, 0, 0} : Vec{};
		if (devourClock_ > 1.2f && devourClock_ < 1.25f)
			Capture(L"tests/out/slime-life-devour-spring-charge.png");
		devourLift_ = std::max(devourLift_, body.at.y - devourBaseY_);
		if (devourClock_ > .52f && devourClock_ < .57f)
			Capture(L"tests/out/slime-life-devour-spring-idle.png");
		if (devourClock_ > 1.75f && devourClock_ < 1.8f)
			Capture(L"tests/out/slime-life-devour-spring-air.png");
		if (devourClock_ > 3.4f) {
			const auto& house =
			    life.props[size_t(devourTarget_)]; // (着地は地面の上。坂の町は段の高さが違う所へ降りることがある)
			const float ground = DevourStages()[1].map == "slope" ? SlopeGround(body.at) : devourBaseY_ - 1.25f;
			const bool landed = std::abs(body.at.y - 1.25f - ground) < 2;
			bool ok = devourLift_ > DevourSpringRise(6000, DevourSpringMinPower) * .8f && house.active &&
			          body.at.z > devourMass_ + 20 && landed;
			devourValid_ &= ok;
			devourNotes_ += " spring_hop=" + std::to_string(ok) + " landed=" + std::to_string(landed) +
			                " house_left=" + std::to_string(house.active) +
			                " lift=" + std::to_string(int(devourLift_)) +
			                " moved=" + std::to_string(int(body.at.z - devourMass_));
			Capture(L"tests/out/slime-life-devour-spring-land.png");
			next();
			devourPhase_ = 6;
		}
	}
	// 大きくなっても遠くまで見え、動いても体が見える (撮った画面で確かめる)
	else if (devourPhase_ == 22) {
		input.yaw = .7f;
		if (devourFresh_) {
			setMass(1.2e6f);
			Vec at{0, 1.25f, 0};
			body.at = at;
			controller.velocity = {};
			auto& t = GetComponents().get<TransformComponent>(player);
			t.translate = {at.x, at.y, at.z};
		}
		if (devourClock_ > 2 && devourClock_ < 6)
			input.move = {0, 0, 1};
		if (devourClock_ > 2.5f && devourNotes_.find("big_still") == std::string::npos) {
			Capture(L"tests/out/slime-life-devour-big-still.png");
			devourNotes_ += " big_still";
		}
		if (devourClock_ > 5.5f) {
			Capture(L"tests/out/slime-life-devour-big-moving.png");
			auto camera = GetCamera().Position();
			devourNotes_ += " big_cam=" + std::to_string(int(LifeDistance({camera.x, camera.y, camera.z}, body.at))) +
			                " big_at=" + std::to_string(int(body.at.x)) + "," + std::to_string(int(body.at.z));
			next();
			devourPhase_ = 25;
		}
	}
	// 大きくなっても液体の体が中心から置いていかれない: 歩く・飛びかかる・タイヤの突進で、粒子の重心のずれを体の半径で測る
	else if (devourPhase_ == 25) {
		constexpr float masses[] = {8000, 120000, 1.2e6f};
		input.yaw = .7f;
		int stage = std::min(2, int(devourClock_ / 9));
		float t = devourClock_ - float(stage) * 9;
		if (stage != devourLagStage_) {
			if (devourLagStage_ >= 0)
				devourNotes_ += " lag" + std::to_string(int(masses[devourLagStage_])) + "=" +
				                std::to_string(devourLag_[0]) + "/" + std::to_string(devourLag_[1]) + "/" +
				                std::to_string(devourLag_[2]);
			devourLagStage_ = stage;
			devourLag_ = {};
			setMass(masses[stage]);
			body.tireUnlocked = true;
			Vec at{0, 1.25f, 0};
			body.at = at;
			controller.velocity = {};
			auto& tr = GetComponents().get<TransformComponent>(player);
			tr.translate = {at.x, at.y, at.z};
		}
		input.move = {0, 0, 1};
		// (このステップの変形アイテムをTireにして拾った状態にする。本編と同じく、その 1 つの形へ変形する)
		chrono->DevourTestForm(LifeAction::Tire);
		input.morphForm = 1;
		input.absorb = t > 2.5f && t < 5.5f;
		input.morphNow = t > 6 && t < 6.05f;
		input.attack = t > 6.8f && t < 7.8f;
		const auto& snapshot = GetRenderer()->GetFluidBodySnapshot();
		if (t > .6f && !snapshot.offsets.empty()) {
			Vec mean{};
			for (auto o : snapshot.offsets) {
				mean.x += o.x;
				mean.z += o.z;
			}
			mean = mean * (1.f / float(snapshot.offsets.size()));
			float lag = std::sqrt(mean.x * mean.x + mean.z * mean.z) / DevourBodyRadius(body.mass);
			auto& slot = devourLag_[t < 2.5f ? 0 : t < 6 ? 1 : 2];
			slot = std::max(slot, lag);
			devourLagWorst_ = std::max(devourLagWorst_, lag);
		}
		if (devourClock_ > 27) {
			devourNotes_ += " lag" + std::to_string(int(masses[2])) + "=" + std::to_string(devourLag_[0]) + "/" +
			                std::to_string(devourLag_[1]) + "/" + std::to_string(devourLag_[2]);
			devourValid_ &= devourLagWorst_ < 1;
			setMass(masses[0]);
			next();
			devourPhase_ = 7;
		}
	}
	// 時間は減り、目標に届くとランクが上がる
	else if (devourPhase_ == 6) {
		const auto& stage = DevourStages()[1];
		if (devourFresh_)
			devourLeft_ = clock.left;
		if (devourClock_ > 1 && devourNotes_.find("ticking") == std::string::npos) {
			bool ticking = clock.left < devourLeft_ - .8f && clock.left > devourLeft_ - 1.3f;
			setMass(DevourGoalMass(stage, stage.goals[0]) + 1);
			devourNotes_ += " ticking=" + std::to_string(ticking);
			devourValid_ &= ticking;
		}
		if (devourClock_ > 1.4f) {
			bool ok = chrono->DevourRank() >= 1;
			devourValid_ &= ok;
			devourNotes_ += " rank_up=" + std::to_string(ok);
			next();
			devourPhase_ = 22;
		}
	}
	// S ランクでも終わらず、時間切れで終わって結果を出す
	else if (devourPhase_ == 7) {
		const auto& stage = DevourStages()[1];
		if (devourFresh_)
			setMass(DevourGoalMass(stage, stage.goals.back()) + 1);
		if (devourClock_ > .3f && devourNotes_.find("keeps_going") == std::string::npos) {
			bool ok = chrono->DevourRank() == int(stage.goals.size()) && !chrono->Finished();
			devourValid_ &= ok;
			devourNotes_ += " keeps_going=" + std::to_string(ok);
			clock.left = .05f;
		}
		if (devourClock_ > 1.5f) {
			bool ok = chrono->Finished();
			devourValid_ &= ok;
			Capture(L"tests/out/slime-life-devour-timeup.png");
			devourNotes_ += " timeup=" + std::to_string(ok);
			next();
		}
	} else if (devourPhase_ == 8) {
		std::ofstream report("tests/out/slime-life-devour.txt");
		report << (devourValid_ ? "PASS" : "FAIL") << devourNotes_ << " mass=" << body.mass
		       << " absorbed=" << life.absorbed << " left=" << clock.left << '\n';
		report.flush();
		PostQuitMessage(devourValid_ ? 0 : 2);
		return;
	}
	Game::GameScene::Update();
	++frames_;
	if (devourPhase_ == phaseAtStart) {
		devourFresh_ = false;
		devourClock_ += std::max(life.age - before, 1.f / 120);
	}
	if (frames_ > 20000) {
		std::ofstream report("tests/out/slime-life-devour.txt");
		report << "FAIL timeout phase=" << devourPhase_ << devourNotes_ << '\n';
		PostQuitMessage(2);
	}
}

void SlimeLifeValidationScene::UpdateSpriteCapture() {
	using namespace Game;
	using namespace Game::Chrono;
	auto* render = Engine::Renderer::GetInstance();
	auto player = FindObjectByName("Player");
	auto& input = GetComponents().get<ControlFrame>(player);
	input = {};
	input.pitch = .08f;
	auto* chrono = GetChronoSystem();
	auto& life = const_cast<SlimeLife&>(chrono->LifeState());
	auto& body = life.bodies[0];
	chrono->DevourClockState().left = 170;
	GetComponents().get<Player>(player).invincible = 60;
	if (!spriteHidden_) {
		spriteHidden_ = true;
		spriteCube_ = render->LoadObjMesh("Resources/Models/cube/cube.obj");
		spriteWhite_ = render->LoadTexture2D("Resources/Textures/white1x1.png");
		std::filesystem::create_directories("tests/out/sprite");
	}
	if (++spriteFrame_ % 30 == 1)
		for (auto [e, mr] : const_cast<entt::registry&>(GetRegistry()).view<MeshRendererComponent>().each())
			mr.enabled = false;
	// 周りの物に反応して口を開かないよう、飲める物を無くす
	for (auto& prop : life.props)
		prop.sealed = true;
	const bool rolling = spritePose_ >= SpriteIdle;
	if (spritePose_ >= SpriteIdle + SpriteRoll) {
		std::ofstream("tests/out/sprite/done.txt") << "PASS";
		PostQuitMessage(0);
		return;
	}
	// 待機の間は顔をカメラへ向ける。転がる間は右へ動かす
	if (!rolling)
		body.forward = body.liquidForward = {0, 0, -1};
	else
		input.move = {1, 0, 0};
	const int warm = spritePose_ == 0 ? 150 : spritePose_ == SpriteIdle ? 60 : rolling ? 4 : 6;
	if (spriteStep_ < warm) {
		render->SetWorldFrozen(false);
		spriteBack_ = {.96f, .77f, 0, 1};
		Game::GameScene::Update();
		++spriteStep_;
		return;
	}
	render->SetWorldFrozen(true);
	const int local = spriteStep_ - warm;
	++spriteStep_;
	wchar_t path[96];
	const wchar_t* kind = rolling ? L"roll" : L"idle";
	const int index = rolling ? spritePose_ - SpriteIdle : spritePose_;
	if (local == 5) {
		swprintf_s(path, L"tests/out/sprite/%s_%02d_a.png", kind, index);
		Capture(path);
		spriteBack_ = {.02f, .2f, .92f, 1};
	}
	if (local == 11) {
		swprintf_s(path, L"tests/out/sprite/%s_%02d_b.png", kind, index);
		Capture(path);
		++spritePose_;
		spriteStep_ = 0;
	}
}

void SlimeLifeValidationScene::UpdateResultCapture() {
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
	GetComponents().get<Player>(player).invincible = 60;
	if (!chrono->Finished()) {
		const auto& stage = chrono->DevourStageInfo();
		if (frames_ == 60) {
			const wchar_t* goal = wcsstr(GetCommandLineW(), L"--result-goal=");
			const int index = goal ? _wtoi(goal + 14) : 0;
			const float size =
			    goal ? stage.goals[std::min<size_t>(size_t(std::max(index, 0)), stage.goals.size() - 1)] * 1.02f
			         : stage.goals.front() * .9f;
			if (index >= 0) {
				body.mass = body.health = body.maxHealth = DevourGoalMass(stage, size);
				++life.revision;
			}
		}
		if (frames_ > 60) {
			input.move = {0, 0, 1};
			input.yaw = resultPlay_ * .5f;
			resultPlay_ += 1.f / 60;
		}
		if (resultPlay_ > 6 && !hudShot_) {
			hudShot_ = true;
			Capture(L"tests/out/hud-play.png");
		}
		if (resultPlay_ > 9) {
			// --result-all-kinds: 終わる直前に、ステージの物を種類ごとに 1 つずつ飲みこんだことにする (升に全部の種類を並べる)
			if (clock.left > .01f && wcsstr(GetCommandLineW(), L"--result-all-kinds"))
				chrono->RecordAllKindsForTest(GetRegistry());
			clock.left = .01f;
		}
		if (frames_ > 40000) {
			PostQuitMessage(2);
			return;
		}
		resultFinished_ = std::chrono::steady_clock::now();
		Game::GameScene::Update();
		++frames_;
		return;
	}
	Game::GameScene::Update();
	++frames_;
	const float age = std::chrono::duration<float>(std::chrono::steady_clock::now() - resultFinished_).count();
	// 測るまでと、体の中へ入って飲みこんだ物を並べるまで。最後の 1 枚は升を 1 つ大きく見せる
	// (--result-all-kinds では升が多いので、全部が並び終わる 18 秒の 1 枚を足す)
	const bool allKinds = wcsstr(GetCommandLineW(), L"--result-all-kinds") != nullptr;
	const float at[] = {.12f,
	                    .4f,
	                    .75f,
	                    1.1f,
	                    1.5f,
	                    2.f,
	                    2.8f,
	                    3.3f,
	                    3.9f,
	                    4.6f,
	                    6.f,
	                    9.f,
	                    allKinds ? 18.f : 10.5f,
	                    allKinds ? 19.5f : 10.6f};
	const int shots = allKinds ? 14 : 13;
	if (resultShot_ == shots - 1 && age >= at[resultShot_] - .6f)
		chrono->OpenShelfDetailForTest(0);
	if (resultShot_ < shots && age >= at[resultShot_]) {
		wchar_t path[64];
		swprintf_s(path, L"tests/out/result-seq-%d.png", resultShot_++);
		Capture(path);
	}
	if (resultShot_ >= shots) {
		std::ofstream("tests/out/result-seq.txt") << "PASS absorbed=" << life.absorbed << " mass=" << body.mass
		                                          << " shelf=" << chrono->ShelfCellCountForTest();
		// 結果からタイトルへの切り替えも見るときは、外から画面を撮るので終わらない
		if (wcsstr(GetCommandLineW(), L"--slime-result-to-title"))
			Engine::SceneManager::GetInstance()->RequestCoveredChange("Title");
		else
			PostQuitMessage(0);
	}
}

void SlimeLifeValidationScene::Capture(const wchar_t* path) {
	DirectX::ScratchImage image;
	auto result = DirectX::CaptureTexture(
	    window_->Queue(), window_->GetCurrentBackBufferResource(), false, image, D3D12_RESOURCE_STATE_PRESENT,
	    D3D12_RESOURCE_STATE_PRESENT);
	if (SUCCEEDED(result))
		result = DirectX::SaveToWICFile(
		    *image.GetImage(0, 0, 0), DirectX::WIC_FLAGS_NONE, DirectX::GetWICCodec(DirectX::WIC_CODEC_PNG), path);
	trace_ << "capture=" << result << '\n';
}

void SlimeLifeValidationScene::Initialize(Engine::WindowDX* window, const Engine::SceneParameters&) {
	window_ = window;
	Engine::SceneParameters params;
	params.stagePath = Game::Data::MainStagePath();
	Game::GameScene::Initialize(window, params);
	GetComponents().emplace<Game::Chrono::ControlFrame>(FindObjectByName("Player"));
	start_ = std::chrono::steady_clock::now();
	trace_.open("tests/out/slime-life-trace.txt");
	auto* renderer = Engine::Renderer::GetInstance();
	auto settings = renderer->GetGraphicsSettings();
	settings.rtShadows = settings.rtReflections = settings.rtIndirect = false;
	renderer->ApplyGraphicsSettings(settings);
}

void SlimeLifeValidationScene::Update() {
	// 撮影用の起動引数と、部屋のテスト。それ以外はステージ 2 (坂の町、吸収モード) のテスト
	if (wcsstr(GetCommandLineW(), L"--slime-sprite-capture")) {
		UpdateSpriteCapture();
		return;
	}
	if (wcsstr(GetCommandLineW(), L"--slime-result-capture")) {
		UpdateResultCapture();
		return;
	}
	if (wcsstr(GetCommandLineW(), L"--slime-life-room-camera")) {
		UpdateRoomCamera();
		return;
	}
	if (wcsstr(GetCommandLineW(), L"--slime-life-slope-tour")) {
		UpdateSlopeTour();
		return;
	}
	if (wcsstr(GetCommandLineW(), L"--slime-life-slope-perf")) {
		UpdateSlopePerf();
		return;
	}
	if (wcsstr(GetCommandLineW(), L"--slime-life-slope-ride")) {
		UpdateSlopeRide();
		return;
	}
	if (wcsstr(GetCommandLineW(), L"--slime-life-slope-festival")) {
		UpdateSlopeFestival();
		return;
	}
	if (wcsstr(GetCommandLineW(), L"--slime-life-slope-wire-perf")) {
		UpdateWirePerf();
		return;
	}
	if (wcsstr(GetCommandLineW(), L"--slime-life-slope-hose-perf")) {
		UpdateHosePerf();
		return;
	}
	if (wcsstr(GetCommandLineW(), L"--slime-life-room-intro")) {
		UpdateRoomIntro();
		return;
	}
	if (wcsstr(GetCommandLineW(), L"--slime-life-slope-intro")) {
		UpdateSlopeIntro();
		return;
	}
	if (wcsstr(GetCommandLineW(), L"--slime-life-room-vacuum")) {
		UpdateRoomVacuum();
		return;
	}
	if (wcsstr(GetCommandLineW(), L"--slime-life-under-bed")) {
		UpdateUnderBed();
		return;
	}
	if (wcsstr(GetCommandLineW(), L"--slime-life-exit-gate")) {
		UpdateExitGate();
		return;
	}
	if (wcsstr(GetCommandLineW(), L"--slime-life-tutorial-shot")) {
		UpdateTutorialShot();
		return;
	}
	if (wcsstr(GetCommandLineW(), L"--slime-life-room-sizes")) {
		UpdateRoomSizes();
		return;
	}
	if (wcsstr(GetCommandLineW(), L"--slime-life-slope-gates")) {
		UpdateSlopeGates();
		return;
	}
	if (wcsstr(GetCommandLineW(), L"--slime-life-slope-rings")) {
		UpdateSlopeRings();
		return;
	}
	if (wcsstr(GetCommandLineW(), L"--slime-life-room-mouth")) {
		UpdateRoomMouth();
		return;
	}
	if (wcsstr(GetCommandLineW(), L"--slime-life-room-bed")) {
		UpdateRoomBed();
		return;
	}
	if (wcsstr(GetCommandLineW(), L"--slime-life-room-surfaces")) {
		UpdateRoomSurfaces();
		return;
	}
	if (wcsstr(GetCommandLineW(), L"--slime-life-room")) {
		UpdateRoom();
		return;
	}
	UpdateDevour();
}

void SlimeLifeValidationScene::Draw() {
	// スライムの撮影: 背景の壁と床 (世界の物は隠してある)
	if (spriteCube_) {
		auto* render = Engine::Renderer::GetInstance();
		auto& body = GetChronoSystem()->LifeState().bodies[0];
		GetCamera().SetProjection(.34f, 1266.f / 729.f, .1f, 2000);
		Engine::Transform wall;
		wall.translate = {body.at.x, 100, body.at.z + 60};
		wall.scale = {600, 300, 1};
		render->DrawMesh(spriteCube_, spriteWhite_, wall, spriteBack_);
		Engine::Transform floor;
		floor.translate = {body.at.x, -20, body.at.z};
		floor.scale = {600, 20.02f, 600};
		render->DrawMesh(spriteCube_, spriteWhite_, floor, spriteBack_);
	}
	Game::GameScene::Draw();
}
