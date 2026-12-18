// SlimeLifeMovement.cpp
// スライムの移動・着地・接触・体の動作と、1 フレームの更新。
#include "SlimeLifeShared.h"

namespace Game {

LifeMovement ChronoSystem::IntegrateLifeMovement(
    entt::registry& r, Player& p, GameContext& ctx, Vec wish, float dt, float speed, bool pouncing, bool jumped) {
	auto& body = life_.bodies[0];
	// 次の位置を街の通れる範囲に収め、接地を判定する
	V old = body.at, next = old + p.velocity * dt;
	// バネで跳んでいる間は建物の上を越えるので、決まった弧をたどる
	// ギミックに乗っている間も、決まった動きをたどる
	const bool riding = devour_ && GimmickRiding();
	bool hopping = devourHop_.active || riding;
	if (riding) {
		next = GimmickStep(r, p, ctx, dt, wish);
		if (GimmickRiding())
			p.velocity = dt > 0 ? (next - old) * (1 / dt) : V{};
	} else if (hopping) {
		next = DevourHopStep(dt);
		p.velocity = dt > 0 ? (next - old) * (1 / dt) : V{};
	} else {
		V radii = LifeRadii(body, life_.recipe);
		V wanted = next;
		next = ConstrainLifeMovement(old, next, std::max(radii.x, radii.z) * .7f);
		// 吸収モード: 壁や飲めない物へ勢いよくぶつかると弾かれる (変形中と飛びかかり中は別の動き)
		if (devour_ && !pouncing && !LifeWeaponForm(body.action) && dt > 0) {
			V lost = wanted - next;
			lost.y = 0;
			float hit = Length(lost) / dt, impact = DevourBumpImpact(hit, speed);
			// ベッドの下 (チュートリアルの場所) では、本の壁にぶつかっても弾かずに止めるだけにする
			const bool gentle = CurrentDevourStage().map == "room" && Chrono::RoomUnderBed(old);
			if (impact > 0 && devourBumpCool_ <= 0 && !gentle)
				DevourBump(r, p, ctx, old + Unit(lost) * 4.f, impact);
			next = DevourPropBlock(r, p, ctx, old, next, speed);
			// ギミックの看板の柱は弾かずに横へ滑らせる (土台は InkGround の坂で乗り越える)
			next = GimmickSignSlide(next, DevourBodyRadius(body.mass));
		}
		if (next.x == old.x)
			p.velocity.x = 0;
		if (next.z == old.z)
			p.velocity.z = 0;
	}
	// 段差が高すぎれば水平に動かない
	float floor = InkGround(old), nextFloor = InkGround(next);
	// 吸収モードでは、体の大きさに合う段差は乗り越えられる。体の前の端で調べて、家具にめり込まないようにする
	float climb = devour_ ? LifeScale(body.mass) : 0;
	bool stepped = false;
	bool blocked = false;
	V pushDir{};
	if (devour_ && !hopping) {
		V move = next - old;
		move.y = 0;
		// 壁や段差の縁で止められて動けないときは、押している向きで調べる
		if (Length(move) <= .001f) {
			move = wish;
			move.y = 0;
		}
		if (Length(move) > .001f) {
			// 体の前の端で調べる。通れる範囲で止める距離 (体の幅の 0.7 倍) より手前しか見ないと、
			// 体が前後に伸びて大きいときに段差の手前で止まったまま縁が見つからず、跳べなくなる
			const V radii = LifeRadii(body, life_.recipe);
			const float reach = std::max(radii.x * .6f, std::max(radii.x, radii.z) * .7f + 1);
			const V probe = next + Unit(move) * reach;
			float edge = InkGround(probe);
			// (坂の町の石段は、段ではなくまっすぐな坂として上る。体の前の端までに坂が上がる分は段差に数えない。
			//  数えると大きな体では石段の坂そのものが段差になり、止まっては段差ジャンプで跳ぶのをくり返してガクガクしていた)
			if (CurrentDevourStage().map == "slope" && Chrono::SlopeOnStairs(probe, 0))
				edge -= reach * Chrono::SlopeStairsGrade;
			if (edge > old.y + .1f + climb) {
				next.x = old.x;
				next.z = old.z;
				nextFloor = floor;
				blocked = true;
				pushDir = Unit(move);
			}
		}
	}
	// 段差ジャンプ: 跳び越えられる高さの段差へ押し続けると、ぴょんと上へ跳ぶ
	if (blocked && p.grounded && !LifeWeaponForm(body.action)) {
		devourStepPush_ += dt;
		float radius = DevourBodyRadius(body.mass), reach = LifeRadii(body, life_.recipe).x * .6f + radius * .5f;
		V landing = old + pushDir * reach;
		landing.y = old.y + DevourStepHeight(body.mass);
		float top = InkGround(landing);
		// ベッドの下のチュートリアルの間は、巻尺の段差の旗 (8cm) に届くまで収納ケースを越えさせない
		// (跳べる高さは体の半径の 2 倍なので、旗より少し小さい 7cm でも越えられてしまう)
		const bool waitFlag =
		    DevourTutorialGrowing() && DevourSizeCm(CurrentDevourStage(), body.mass) + 1e-3f < DevourTutorialGoal();
		if (!waitFlag && devourStepPush_ >= DevourStepHold && top - floor <= DevourStepHeight(body.mass) &&
		    DevourWalkable(landing, radius * .7f)) {
			devourStepPush_ = 0;
			landing.y = top + 1.25f;
			devourHop_ = {true, false, old, landing, 0, DevourStepTime, radius * .5f + 1, true};
			body.springStretch = .35f;
		}
	} else if (!hopping)
		devourStepPush_ = 0;
	const float stairsRise = devour_ && CurrentDevourStage().map == "slope" && Chrono::SlopeOnStairs(next, 0)
	                             ? LifeDistance(V{old.x, 0, old.z}, V{next.x, 0, next.z}) * Chrono::SlopeStairsGrade
	                             : 0.f;
	if (!hopping && nextFloor > old.y + .1f + climb + stairsRise) {
		next.x = old.x;
		next.z = old.z;
		nextFloor = floor;
	} else if (!hopping && p.grounded && nextFloor > floor + .15f + LifeDistance(old, next) * .65f)
		stepped = true;
	// 接地を判定し、地面へ合わせる
	bool grounded = p.grounded;
	p.grounded =
	    !hopping &&
	    SlimeGrounded(old.y, next.y, p.velocity.y, p.grounded, jumped, floor, nextFloor, LifeDistance(old, next));
	// 吸収モードは面より下へ沈まない (坂で浮いた直後に足元が上がると、面の中へ抜けて落ち続ける)
	if (stepped || (devour_ && !hopping && next.y <= nextFloor + 1.25f))
		p.grounded = true;
	if (p.grounded) {
		next.y = nextFloor + 1.25f;
		p.velocity.y = 0;
		p.recoveryPoint = next;
	}
	// 体の位置と動きを更新する (タイヤは転がった分だけ回す)
	body.at = next;
	LifeTickMotion(body, life_.recipe, p.velocity, p.grounded, !grounded && p.grounded, dt, body.forward);
	if (devourHop_.landed) {
		if (devourHop_.step) {
			devourHop_.landed = false;
			body.springStretch = .25f;
		} else
			DevourSpringLand(r, ctx);
	}
	if (body.action == LifeAction::Tire)
		body.tireAngle = std::remainder(
		    body.tireAngle + Dot(body.at - old, body.forward) / (LifeTireRadius * LifeScale(body.mass)) +
		        body.tireSpin * dt,
		    6.2831853f);
	return {old, nextFloor, grounded};
}

LifeMovement ChronoSystem::UpdateLifeMovement(
    entt::registry& r, Player& p, GameContext& ctx, const ControlFrame* control, const LifeFrameInput& frameInput,
    bool cutscene, float dt) {
	auto& body = life_.bodies[0];
	const bool fire = frameInput.fire, changedForm = frameInput.changedForm;
	// 移動とジャンプ (カメラ基準)
	V input{};
	if (!cutscene) {
		if (control)
			input = Unit(control->move);
		else
			Controls::Move(input.x, input.z);
	}
	// ステージの始まりのドーム型は、最初の移動かボタンの操作でゆっくり普段の形へ戻す
	if (!cutscene && (Length(input) > .05f || frameInput.fire || frameInput.absorb))
		devourWaiting_ = false;
	if (!devourWaiting_)
		body.dome *= std::exp(-5 * dt);
	V wish{
	    input.x * std::cos(yaw_) + input.z * std::sin(yaw_), 0, -input.x * std::sin(yaw_) + input.z * std::cos(yaw_)};
	// 体の向きを更新する
	LifeUpdateFacing(body, wish, Forward(yaw_, 0), dt);
	TickLifeTireCharge(ctx, wish, frameInput, dt);
	// ジャンプ (空中で押すと踏みつけ)
	// 吸収モードにジャンプは無い (高い所へは坂で登る)
	bool jump = !devour_ && (control ? control->jump : Controls::Jump()), jumped = jump && !prevSpace_ && p.grounded;
	if (jumped) {
		p.velocity.y = life_.recipe.Bounce();
		body.reboundAvailable = true;
	} else if (jump && !prevSpace_ && !p.grounded && life_.stompCooldown <= 0) {
		life_.stomping = true;
		p.velocity.y = -32;
	}
	prevSpace_ = jump;
	// 吸収モードの飛びかかり: 溜め・跳ぶ・覆うの間は入力で動かさず、飛びかかりの速度に任せる
	if (devour_ || slimePlayerDemo_) {
		TickDevourBody(r, p, ctx, dt);
		// 掃除機とバネは、変形した押しっぱなしを離してから使える
		if ((body.action == LifeAction::Vacuum || body.action == LifeAction::Spring) && !fire)
			life_.chargeLocked = false;
		bool held = fire && !life_.chargeLocked && !changedForm;
		TickDevourVacuum(r, ctx, dt, held);
		TickDevourSpring(p, dt, held, wish);
		// 吸収モードの変形は時間が来たらスライムへ戻る (跳んでいる間は着地を待つ)
		if (devour_ && LifeWeaponForm(body.action) && !devourHop_.active) {
			devourMorphLeft_ -= dt;
			if (devourMorphLeft_ <= 0) {
				DevourLogEvent("morph_end");
				LifeReturnToSlime(body);
				body.restoreDuration = .2f;
				life_.tackleTime = 0;
				++life_.revision;
			}
		}
	}
	bool pouncing = devour_ && body.action == LifeAction::Engulf && body.actionAge < DevourCoverEnd;
	// 移動の速さ (配合と行動で変わる)
	// 吸収モードでは、大きくなるほど速く動く (体の大きさに対して同じくらいの速さに感じるように)
	float speed = life_.recipe.Speed() * LifeTravelScale(body) * (devour_ ? DevourSpeedScale(body.mass) : 1.f);
	if (devourSucking_)
		speed *= DevourVacuumSlow;
	if (devourHeavy_ > 0)
		speed *= 1 - (1 - DevourHeavySlow) * DevourHeavyShare(DevourSizeCm(CurrentDevourStage(), body.mass));
	else if (devourChew_ > 0)
		speed *= .65f;
	// 弾かれた直後は動けない
	if (devourStun_ > 0) {
		devourStun_ = std::max(0.f, devourStun_ - dt);
		wish = {};
	}
	if (body.action == LifeAction::Spring && body.weapon.charging)
		speed *= .2f;
	// タックル中は前へ速く進む
	if (life_.tackleTime > 0) {
		life_.tackleTime = std::max(0.f, life_.tackleTime - dt);
		wish = body.forward;
		speed = 25;
	}
	// タイヤは専用の速度、それ以外は配合の速度
	if (body.action == LifeAction::Tire && body.weapon.ready)
		p.velocity = LifeTireChargeVelocity(
		    body, p.velocity, wish, life_.recipe, p.grounded, dt, devour_ ? DevourSpeedScale(body.mass) : 1.f);
	else if (!pouncing)
		p.velocity = LifeMoveVelocity(p.velocity, wish, life_.recipe, p.grounded, dt, speed / life_.recipe.Speed());
	// 重力
	p.velocity.y -= life_.recipe.Gravity() * dt;
	// 高い所から落ちるとヘリコプターになって、回転翼でゆっくり降りる
	if (devour_)
		TickDevourHeli(p, dt, wish, pouncing || devourHop_.active || GimmickRiding() || LifeWeaponForm(body.action));
	return IntegrateLifeMovement(r, p, ctx, wish, dt, speed, pouncing, jumped);
}

void ChronoSystem::UpdateLifeTireDashHits(entt::registry& r, Player& p, GameContext& ctx, Vec old) {
	auto& body = life_.bodies[0];
	// タイヤの突進: 通り道の敵に 1 回ずつ当て、バリケードや門も壊す。壁で止まったら突進を終える
	if (body.action == LifeAction::Tire && body.weapon.dash > 0) {
		float power = body.weapon.dashPower, reach = LifeTireRadius * LifeScale(body.mass) * .9f;
		uint64_t hitKey = body.attackSerial * 2;
		int hits = 0;
		for (auto& enemy : swarm_)
			if (SwarmAlive(enemy) && enemy.lifeHitRevision != hitKey &&
			    LifeSegmentDistance(enemy.at, old, body.at) < reach + enemy.scale) {
				enemy.lifeHitRevision = hitKey;
				LifeHit(r, p, ctx, enemy.id, LifeTireDashDamage(body, power), LifeAction::Tire, old);
				++hits;
				if (swarmEffects_.size() < 128)
					swarmEffects_.push_back({enemy.at, 0, 2 + 2 * power, 2});
			}
		if (hits) {
			LifeImpact(ctx, ImpactTireHit, body.at, {0, 1, 0}, .7f + .6f * power);
			auto* audio = Engine::Audio::GetInstance();
			audio->Play(hitSound_, false, .5f * audio->GetMasterSEVolume(), 1.1f);
		}
		if (!slimePlayerDemo_)
			CityTireDashHits(r, ctx, body, hitKey);
		if (devour_ && power >= DevourTireSmashPower)
			DevourSmash(r, ctx, reach);
		if (p.velocity.x == 0 && p.velocity.z == 0) {
			body.weapon.dash = 0;
			LifeImpact(ctx, ImpactTireCrash, body.at, body.forward * -1.f + V{0, .5f, 0});
		}
	}
}

void ChronoSystem::CollectLifeContacts(entt::registry& r, Vec old) {
	auto& body = life_.bodies[0];
	auto& ink = r.get<InkPlayer>(player_);
	// 十分に大きければ、触れた物や敵をそのまま吸収する
	int touchCount = 0;
	float touchGrowth = 0;
	// 吸収モードでは、覆える物は触れるだけで体の中へ引き込む
	// (目標の発表・ステージの紹介・カウントダウンの間は飲まない。車や鳩が体に触れても、始まる前に大きくならない)
	if (devour_) {
		if (!DevourTutorialCutscene())
			DevourTouch(r, old);
	} else
		for (size_t i = 0; i < life_.props.size(); ++i) {
			auto& prop = life_.props[i];
			if (!prop.active)
				continue;
			if (LifeCollectTouch(life_, 0x80000000u | uint32_t(i), prop.at, prop.required, 0, 1, prop.reward, old)) {
				prop.active = false;
				++touchCount;
				touchGrowth += prop.reward;
				if (prop.visual != 0xffffffffu) {
					auto entity = entt::entity(prop.visual);
					if (r.valid(entity))
						r.get<MeshRendererComponent>(entity).enabled = false;
				}
			}
		}
	for (auto& enemy : swarm_)
		if (SwarmAlive(enemy)) {
			auto drop = CityEnemyDrop(enemy);
			if (LifeCollectTouch(
			        life_, enemy.id, enemy.at, drop.required, enemy.health, enemy.maxHealth, drop.reward, old)) {
				enemy.health = 0;
				enemy.phase = SwarmPhase::Dead;
				++ink.swarmKills;
				++touchCount;
				touchGrowth += drop.reward;
			}
		}
	// 吸収したらメッセージ・音・エフェクトを出す
	if (touchCount) {
		life_.message = "接触吸収 " + std::to_string(touchCount) + "個 / 成長 +" + LifeNumber(touchGrowth);
		life_.messageAge = 1.5f;
		auto* audio = Engine::Audio::GetInstance();
		audio->Play(lifeEngulfSound_, false, .35f * audio->GetMasterSEVolume(), 1.2f);
		if (swarmEffects_.size() < 128)
			swarmEffects_.push_back({body.at, 0, 2 * LifeScale(body.mass), 2});
	}
}

void ChronoSystem::UpdateLifeAbsorptionInput(Player&, GameContext&, bool absorb, float dt) {
	auto& body = life_.bodies[0];
	// 吸収モードには吸収ボタンの技は無い (物は触れて飲む。飛びかかりは無くした)
	if (devour_)
		lifeAbsorbBuffer_ = 0;
	// 取り込みを始める (対象が無ければ知らせる)
	else if (LifeWantsAbsorb(absorb || lifeAbsorbBuffer_ > 0, body)) {
		if (StartLifeAbsorb(0))
			lifeAbsorbBuffer_ = 0;
		else if ((absorb && !life_.previousAbsorb) || (!absorb && lifeAbsorbBuffer_ > 0)) {
			lifeAbsorbBuffer_ = 0;
			life_.message = "NO ABSORBABLE TARGET / WEAKEN OR GROW FIRST";
			life_.messageAge = 2;
		}
	}
	lifeAbsorbBuffer_ = std::max(0.f, lifeAbsorbBuffer_ - dt);
	life_.previousAbsorb = absorb;
}

void ChronoSystem::ApplyLifeLanding(entt::registry& r, Player& p, GameContext& ctx, bool grounded) {
	auto& body = life_.bodies[0];
	// 空中から着地したら踏みつけ (範囲内の敵にダメージ)
	if (!grounded && p.grounded && life_.stomping) {
		life_.stomping = false;
		life_.stompCooldown = .7f;
		++life_.stomps;
		float radius = life_.recipe.StompRadius() * LifeScale(body.mass),
		      damage = life_.recipe.StompDamage() * LifeScale(body.mass);
		int hits = 0;
		for (const auto& enemy : swarm_)
			if (SwarmAlive(enemy) && LifeDistance(enemy.at, body.at) < radius + enemy.scale) {
				LifeHit(r, p, ctx, enemy.id, damage, LifeAction::Idle, body.at);
				++hits;
			}
		swarmEffects_.push_back({body.at, 0, radius, 2});
		life_.message = "踏みつけ " + LifeNumber(damage) + "ダメージ / " + std::to_string(hits) + "体に命中";
		life_.messageAge = 2;
		LifeImpact(ctx, hits ? ImpactStomp : ImpactStompMiss, body.at, {0, 1, 0}, .6f + .8f * life_.recipe.Ratio(1));
	}
	if (!grounded && p.grounded && body.reboundAvailable) {
		body.reboundAvailable = false;
		p.velocity.y = life_.recipe.Rebound();
		if (p.velocity.y > 0)
			p.grounded = false;
	}
}

void ChronoSystem::SyncLifeTransform(entt::registry& r, float nextFloor) {
	const auto& body = life_.bodies[0];
	auto& ink = r.get<InkPlayer>(player_);
	// プレイヤーの位置と大きさ、液体の見た目の値を反映する
	auto& transform = r.get<TransformComponent>(player_);
	transform.translate = Write(body.at);
	float size = LifeScale(body.mass);
	transform.scale = {size, size, size};
	transform.rotate.y = std::atan2(body.forward.x, body.forward.z);
	ink.fluidDirection = body.liquidForward;
	ink.groundHeight = nextFloor;
	ink.groundSlope = {};
	ink.airBlend = body.air;
	ink.fluidAspect = body.aspect;
	ink.fluidMotion = body.motion;
	ink.swimming = false;
	ink.phase = SlimePhase::Roaming;
}

void ChronoSystem::TickLifeBodyGrabs(entt::registry& r, size_t index) {
	auto& b = life_.bodies[index];
	auto& ink = r.get<InkPlayer>(player_);
	if (b.action != LifeAction::Engulf || devour_)
		return;
	int captured = 0;
	float gained = 0;
	bool remaining = false;
	// 各触手: 取り消し・確定済みならとばす
	for (auto& grab : b.grabs) {
		if (grab.cancelled || grab.committed)
			continue;
		// つかんだ対象の今の位置 (小物か敵)
		V targetAt{};
		bool valid = false;
		bool prop = (grab.target & 0x80000000u) != 0;
		uint32_t id = grab.target & 0x7fffffffu;
		if (prop && id < life_.props.size()) {
			const auto& object = life_.props[id];
			targetAt = object.at;
			valid = object.active && LifeCanAbsorb(b.mass, object.required);
		} else if (!prop)
			for (const auto& enemy : swarm_)
				if (enemy.id == id) {
					targetAt = enemy.at;
					valid = SwarmAlive(enemy) &&
					        LifeCanAbsorb(b.mass, CityEnemyRequired(enemy), enemy.health, enemy.maxHealth);
					break;
				}
		// 対象が無くなったか手放したら取り消す
		if (!valid || !LifeHoldGrab(b, targetAt, life_.recipe)) {
			grab.cancelled = true;
			grab.cancelAge = b.actionAge;
			continue;
		}
		grab.at = targetAt;
		remaining = true;
		// 確定の時点に来たら取り込みを確定し、対象を消す
		if (b.actionAge >= life_.recipe.AbsorbDuration() * LifeTentacleCapturePhase && LifeCommitGrab(life_, b, grab)) {
			++captured;
			gained += grab.reward;
			if (prop) {
				auto& object = life_.props[id];
				object.active = false;
				if (object.visual != 0xffffffffu) {
					auto e = entt::entity(object.visual);
					if (r.valid(e))
						r.get<MeshRendererComponent>(e).enabled = false;
				}
			} else
				for (auto& enemy : swarm_)
					if (enemy.id == id) {
						enemy.health = 0;
						enemy.phase = SwarmPhase::Dead;
						++ink.swarmKills;
						break;
					}
		}
	}
	// 取り込んだら音とメッセージ
	if (captured) {
		auto* a = Engine::Audio::GetInstance();
		a->Play(lifeEngulfSound_, false, .6f * a->GetMasterSEVolume(), 1 + .1f * life_.recipe.Ratio(0));
		if (index == 0) {
			life_.message = std::to_string(captured) + "個まとめて取り込み / 成長 +" + LifeNumber(gained);
			life_.messageAge = 1.7f;
		}
	}
	// 残りが無ければスライムに戻る
	if (!remaining && !b.committed) {
		LifeReturnToSlime(b);
		++life_.revision;
	}
}

void ChronoSystem::TickLifeBodyWeapon(
    entt::registry& r, Player& p, GameContext& ctx, size_t index, const LifeFrameInput& input, float dt) {
	auto& b = life_.bodies[index];
	const bool firePressed = input.firePressed, fire = input.fire, changedForm = input.changedForm,
	           returned = input.returned;
	if (!LifeWeaponForm(b.action))
		return;
	// 形ができたら武器の攻撃を進める (押した瞬間・押し続け)
	// 粒子がそろったら完成。そろわなくても 0.8 秒で使えるようにする (見た目はその後も形へ寄る)
	// 吸収モードは止まらずに使えるよう、もっと早く使えるようにする
	bool formed = b.actionAge >= (devour_ ? .15f : .3f) &&
	              (b.actionAge >= (devour_ ? .35f : .8f) ||
	               ctx.renderer->FluidMorphReady(life_.revision, index, 1.f * LifeScale(b.mass)));
	if (LifeTickWeapon(
	        life_, b, dt, index == 0 && firePressed && !changedForm, index == 0 && fire && !returned, formed)) {
		auto* audio = Engine::Audio::GetInstance();
		audio->Play(
		    lifeSplitSounds_[0], false, .16f * audio->GetMasterSEVolume(),
		    b.action == LifeAction::Hammer ? 1.8f : 1.2f);
	}
	for (int pulse = 0; pulse < 2; ++pulse) {
		bool hit = false;
		uint64_t hitKey = b.attackSerial * 2 + uint64_t(pulse);
		for (auto& enemy : swarm_)
			if (SwarmAlive(enemy) && enemy.lifeHitRevision != hitKey &&
			    LifeWeaponTouches(b, enemy.at, 1.25f * enemy.scale, pulse)) {
				enemy.lifeHitRevision = hitKey;
				LifeHit(r, p, ctx, enemy.id, LifeWeaponDamage(b), b.action, b.at);
				++life_.hammerHits;
				hit = true;
			}
		if (index == 0 && !slimePlayerDemo_)
			CityWeaponHits(r, ctx, b, pulse, hitKey);
		if (index == 0 && devour_ && b.action == LifeAction::Hammer)
			DevourHammerHits(r, ctx, b, pulse);
		if (hit) {
			LifeImpact(
			    ctx, b.action == LifeAction::Hammer ? ImpactHammerHit : ImpactBladeHit,
			    b.at + b.forward * (3 * LifeScale(b.mass)), b.action == LifeAction::Hammer ? V{0, 1, 0} : b.forward);
			if (swarmEffects_.size() < 128)
				swarmEffects_.push_back({b.at + b.forward * (3 * LifeScale(b.mass)), 0, 3 * LifeScale(b.mass), 2});
		}
	}
}

void ChronoSystem::TickLifeBodyRecovery(LifeBody& b) {
	const auto& body = life_.bodies[0];
	if (((b.action == LifeAction::Engulf && !devour_) || b.action == LifeAction::Restore) &&
	    b.actionAge >= LifeDuration(b, life_.recipe)) {
		// 回復の終わりに成長を反映し、メッセージを出す
		if (b.action == LifeAction::Restore) {
			b.action = LifeAction::Idle;
			float gained = LifeCompleteGrowth(life_, b);
			b.cooldown = .25f;
			if (gained > 0) {
				life_.message = "吸収して成長！ 本体 " + LifeNumber(body.mass) + " / 子分 " +
				                std::to_string(life_.ChildCount()) + "体";
				life_.messageAge = 2;
			}
		} else
			b.action = LifeAction::Restore;
		b.actionAge = 0;
		b.target = 0xffffffffu;
		b.grabs.clear();
		++life_.revision;
	}
}

void ChronoSystem::TickLifeBodyActions(
    entt::registry& r, Player& p, GameContext& ctx, const LifeFrameInput& input, float dt) {
	// 各体 (本体と子) の更新
	for (size_t index = 0; index < life_.bodies.size(); ++index) {
		auto& b = life_.bodies[index];
		if (b.mass <= 0)
			continue;
		b.age += dt;
		b.cooldown = std::max(0.f, b.cooldown - dt);
		b.actionAge += dt;
		// 子: 本体から離れて自分で狩りをする
		if (index > 0)
			TickLifeChild(r, p, ctx, index, dt);
		// 取り込み中: つかんだ物が手放されないか調べ、時間が来たら取り込みを確定する
		TickLifeBodyGrabs(r, index);
		// 大きさが足りなくなった武器はスライムに戻る
		if (LifeWeaponForm(b.action) && !LifeCanMorph(b, b.action)) {
			LifeReturnToSlime(b);
			++life_.revision;
		}
		// 武器の形: 攻撃の当たりを 2 回に分けて調べ、敵や門にダメージを与える
		TickLifeBodyWeapon(r, p, ctx, index, input, dt);
		// 取り込み → 回復 → 待機の順に進め、回復の終わりで成長を反映する
		TickLifeBodyRecovery(b);
	}
}

void ChronoSystem::UpdateLifeContactDamage(entt::registry& r, Player& p, GameContext& ctx, Vec old, float dt) {
	auto& body = life_.bodies[0];
	// 転がるタイヤやタックルが触れた敵にダメージ
	// 突進の当たりは上で調べるので、ここは普通に転がっているときとタックルだけ (盾や装甲は崩せない)
	bool rolling = body.action == LifeAction::Tire && body.weapon.ready && body.weapon.dash <= 0;
	if (life_.contactCooldown <= 0 && LifeDistance(old, body.at) > dt * (rolling ? 10.f : 5.f) &&
	    (body.action == LifeAction::Idle || rolling)) {
		for (const auto& enemy : swarm_)
			if (SwarmAlive(enemy) &&
			    (rolling ? LifeSegmentDistance(enemy.at, old, body.at) : LifeDistance(enemy.at, body.at)) <
			        2.7f * LifeScale(body.mass) + enemy.scale) {
				LifeHit(r, p, ctx, enemy.id, (rolling ? 20.f : 12.f) * LifeScale(body.mass), LifeAction::Idle, body.at);
				life_.contactCooldown = .55f;
				break;
			}
	}
}

void ChronoSystem::NotifyLifeUnlocks(entt::registry& r, GameContext& ctx, const LifeUnlocks& previous) {
	const auto& body = life_.bodies[0];
	const bool hadTire = previous.tire, hadHydrant = previous.hydrant, hadSignal = previous.signal,
	           hadVacuum = previous.vacuum, hadSpring = previous.spring;
	// タイヤや消火栓を初めて解放したら、その形を選んだ状態にして知らせる
	if (!devour_ && !hadTire && body.tireUnlocked) {
		life_.form = LifeAction::Tire;
		life_.tireNotice = 6;
		StartMorphShowcase(r, ctx, LifeAction::Tire);
	}
	if (!hadHydrant && body.hydrantUnlocked) {
		life_.form = LifeAction::Hydrant;
		life_.hydrantNotice = 6;
		StartMorphShowcase(r, ctx, LifeAction::Hydrant);
	}
	if (!hadSignal && body.signalUnlocked) {
		life_.form = LifeAction::Signal;
		life_.signalNotice = 6;
		StartMorphShowcase(r, ctx, LifeAction::Signal);
	}
	// 吸収モードの変形アイテムは、拾ったら好きなときに 1 回使える
	if (devour_ && ((!hadTire && body.tireUnlocked) || (!hadVacuum && body.vacuumUnlocked) ||
	                (!hadSpring && body.springUnlocked))) {
		devourItemReady_ = true;
		devourLog_.itemTaken = devourLog_.elapsed;
		DevourLogEvent("item_taken");
		PlayDevourSound(devourSounds_.morph, .7f, 1.25f);
		life_.message = "変形アイテムを手に入れた！ 左クリック / RTで変形";
		life_.messageAge = 3;
	}
}

void ChronoSystem::FinishLifeFrame(
    entt::registry& r, Player& p, GameContext& ctx, const ControlFrame* control, bool cutscene, float dt) {
	auto& body = life_.bodies[0];
	// 体力・新しい材料の解放・演出。全段階を終えたらクリア
	p.mass = body.mass;
	auto& health = r.get<HealthComponent>(player_);
	health.SetMaxHp(body.maxHealth);
	health.SetHp(body.health);
	health.SetDead(body.health <= 0);
	// 5 回取り込んだら泡の材料を解放する
	if (life_.absorbed >= 5 && lifeMaterials_ < 4) {
		lifeMaterials_ = 4;
		SaveSlimeLab();
	}
	// 旧モードの値を戻し、演出と体の形を反映する
	p.worldScale = p.aimScale = 1;
	p.aiming = false;
	p.action = Action::Free;
	Presentation(r, p, ctx);
	SyncSlimeBodies(ctx);
	// 体力が尽きたら負け、最後の段階の敵を全滅させたら勝ち
	if (devour_) {
		// 吸収モード: 目標に届いたら大きく知らせる。時間切れ (か全部食べ尽くす) で結果を出す
		const auto& stage = CurrentDevourStage();
		int rank = DevourRankAt(stage, body.mass);
		// 「ランク X」と次の目標 (何 cm) は HUD の 1 つの知らせにまとめて出す (UI::Scale::Hud)。ここでは別の札を出さない
		if (!finished_ && rank > devourRank_) {
			devourRank_ = rank;
			devourClock_.flash = UI::Scale::RankFlashSeconds;
			bool top = rank == int(stage.goals.size());
			LifeImpact(ctx, ImpactDevourTier, body.at, {0, 1, 0});
			PlayDevourSound(top ? devourSounds_.rankTop : devourSounds_.rankUp, .8f);
		}
		bool cleared = std::none_of(
		    life_.props.begin(), life_.props.end(), [](const LifeCollectible& prop) { return prop.active; });
		// 計測用 (--load-profile-auto): 1 回目は 2.5 秒で結果画面を出し、結果を開くときの引っかかりも記録する
		static bool autoFinished = false;
		if (!finished_ && !autoFinished && life_.age > 2.5f && wcsstr(GetCommandLineW(), L"--load-profile-auto")) {
			autoFinished = true;
			Engine::LoadProfile::Record("drive", "result: auto finish", 0);
			FinishDevour(p);
		}
		// 変形チャレンジへ: 長押しで自分で移るか、残り 30 秒で自動で移る (チュートリアルの間と、目標の発表の間は移らない)
		if (!finished_ && !cutscene &&
		    TickChallengeMove(p, dt, !control && (Controls::Key(VK_RETURN) || Controls::Pad(XINPUT_GAMEPAD_Y))))
			return;
		if (!finished_ && (devourClock_.left <= 0 || cleared))
			FinishDevour(p);
	} else if (body.health <= 0)
		Finish(p, false);
}

void ChronoSystem::UpdateSlimeLife(entt::registry& r, Player& p, GameContext& ctx) {
	// 本体・入力の記録
	auto& ink = r.get<InkPlayer>(player_);
	auto& body = life_.bodies[0];
	auto* control = r.try_get<ControlFrame>(player_);
	float dt = std::clamp(ctx.dt, 0.f, .05f);
	diagnostic_ = control != nullptr;
	body.previousForward = body.forward;
	if (slimePlayerDemo_)
		UpdateSlimePlayerDemo(r, p, ctx);
	if (HandleLifeFramePause(r, p, ctx, dt))
		return;
	const auto previousUnlocks = TickLifeFrameTimers(p, ctx, dt);
	// カメラの向き
	// 目標の発表とステージの紹介の間は、操作を受け付けない (世界は動かしたまま、体はその場で待つ)
	const bool cutscene = devour_ && DevourTutorialCutscene();
	if (!cutscene && control) {
		yaw_ = control->yaw;
		pitch_ = control->pitch;
	} else if (!cutscene && ctx.input) {
		float y, x;
		Controls::Look(dt, y, x);
		yaw_ += ctx.input->GetMouseDeltaX() * Controls::MouseLook() + y;
		pitch_ = std::clamp(pitch_ + ctx.input->GetMouseDeltaY() * Controls::MouseLook() + x, -.7f, .85f);
	}
	if (devour_) {
		TickDevourTutorial(r, dt, !control || control->intro);
		TickExitGates(r, dt);
	}
	// 右スティックの押し込みで、カメラを体の後ろへ向け直す
	if (!control && UI::PadPressed(XINPUT_GAMEPAD_RIGHT_THUMB)) {
		V facing = body.forward;
		facing.y = 0;
		if (Length(facing) > .01f)
			yaw_ = std::atan2(facing.x, facing.z);
	}
	const auto frameInput = ReadLifeActionInput(r, p, ctx, control, cutscene);
	const auto movement = UpdateLifeMovement(r, p, ctx, control, frameInput, cutscene, dt);
	UpdateLifeTireDashHits(r, p, ctx, movement.previous);
	CollectLifeContacts(r, movement.previous);
	UpdateLifeAbsorptionInput(p, ctx, frameInput.absorb, dt);
	ApplyLifeLanding(r, p, ctx, movement.wasGrounded);
	SyncLifeTransform(r, movement.groundHeight);
	TickLifeBodyActions(r, p, ctx, frameInput, dt);
	UpdateLifeContactDamage(r, p, ctx, movement.previous, dt);
	// 狙いと発射は、体の移動と向きの後のこのフレームのカメラを使う
	InkCamera(r, p, ctx);
	if (devour_)
		DevourTourCamera(ctx);
	UpdateHydrantAim(ctx);
	UpdateHydrantWater(r, p, ctx, dt, frameInput.fire, frameInput.absorb);
	// 街のステージを更新する
	if (!slimePlayerDemo_)
		UpdateCityStage(r, p, ctx, dt);
	NotifyLifeUnlocks(r, ctx, previousUnlocks);
	// 街の敵を更新する
	ink.swarmSpawned = int(swarm_.size());
	// 信号機の横断歩道と輪を進める
	UpdateSignalEffects(r, p, ctx, dt);
	// エフェクトの時間を進めて古いものを消す
	for (auto& effect : swarmEffects_)
		effect.age += dt;
	swarmEffects_.erase(
	    std::remove_if(swarmEffects_.begin(), swarmEffects_.end(), [](const SwarmEffect& e) { return e.age > .7f; }),
	    swarmEffects_.end());
	FinishLifeFrame(r, p, ctx, control, cutscene, dt);
}

} // namespace Game
