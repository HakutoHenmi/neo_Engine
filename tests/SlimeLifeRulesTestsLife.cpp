// SlimeLifeRulesTestsLife.cpp
// スライムの規則のテスト: 吸収・武器・街・タイヤ・消火栓・合図。
#include "SlimeLifeRulesTestsShared.h"

using namespace Game::Chrono;

void TestLifeBatchAbsorb() {
	SlimeLife life;
	LifeInitializeBodies(life, 6600);
	auto& body = life.bodies[0];
	body.at = {0, 1.25f, 0};
	for (uint32_t i = 0; i < 3; ++i)
		CheckLife(LifeAddGrab(life, body, i, {float(i) - 1, .5f, 3}, 15, 0, 1, 12), "front batch target rejected");
	CheckLife(
	    body.grabs.size() == 3 && life.ReservedMass() == 136, "batch does not reserve all growth before commitment");
	CheckLife(!LifeAddGrab(life, body, 0, {0, .5f, 3}, 15, 0, 1, 12), "duplicate target added twice");
	CheckLife(
	    !LifeAddGrab(life, body, 4, {0, .5f, -3}, 15, 0, 1, 12) &&
	        !LifeAddGrab(life, body, 5, {0, .5f, 3}, 130, 0, 1, 12) &&
	        !LifeAddGrab(life, body, 6, {0, .5f, 3}, 15, 10, 30, 12),
	    "batch bypasses cone/size/weakness gates");
	auto& child = life.bodies[1];
	child.mass = 20;
	child.at = body.at;
	child.forward = body.forward;
	CheckLife(!LifeAddGrab(life, child, 1, {0, .5f, 3}, 15, 0, 1, 12), "child stole a target held by the parent");
	body.at = {0, 1.25f, 9};
	body.forward = {1, 0, 0};
	CheckLife(LifeHoldGrab(body, body.grabs[0].at, life.recipe), "walking past or turning away cancels a latched hand");
	CheckLife(!LifeHoldGrab(body, {0, .5f, 40}, life.recipe), "escaping enemy cannot break an individual grab");
	body.grabs[1].cancelled = true;
	CheckLife(
	    !LifeTargetReserved(life, 1) && life.ReservedMass() == 144,
	    "cancelled hand did not release its target/capacity");
	CheckLife(
	    LifeCommitGrab(life, body, body.grabs[0]) && !LifeCommitGrab(life, body, body.grabs[0]) &&
	        !LifeCommitGrab(life, body, body.grabs[1]),
	    "commit duplicated growth or collected a cancelled target");
	CheckLife(
	    LifeCommitGrab(life, body, body.grabs[2]) && body.pendingGrowth == 24 && life.absorbed == 2 &&
	        life.ReservedMass() == 144,
	    "partial batch growth was lost or counted twice");
	LifeReturnToSlime(body);
	CheckLife(
	    body.grabs.empty() && !LifeTargetReserved(life, 0) && body.pendingGrowth == 24,
	    "interruption lost committed growth or retained target reservations");
	LifeCompleteGrowth(life, body);
	CheckLife(body.mass == 124 && life.ReservedMass() == 144, "restoration created/lost batch mass");
	SlimeLife capped;
	LifeInitializeBodies(capped, 6600);
	capped.bodies[0].mass = LifeMaxMass - 30;
	auto& full = capped.bodies[0];
	CheckLife(
	    LifeAddGrab(capped, full, 1, {0, 0, 3}, 15, 0, 1, 20) &&
	        !LifeAddGrab(capped, full, 2, {0, 0, 3}, 15, 0, 1, 20) &&
	        LifeAddGrab(capped, full, 3, {0, 0, 3}, 15, 0, 1, 10) && capped.ReservedMass() == LifeMaxMass,
	    "batch does not enforce total reserved mass cap");
	LifeCommitGrab(capped, full, full.grabs[0]);
	CheckLife(capped.ReservedMass() == LifeMaxMass, "committing one hand changed reserved total");
	full.grabs[1].cancelled = true;
	CheckLife(capped.ReservedMass() == LifeMaxMass - 10, "one cancelled hand does not release exactly its reward");
	for (int hz : {30, 60, 120}) {
		LifeBody moving;
		moving.mass = 100;
		moving.action = LifeAction::Engulf;
		Vec velocity{};
		float distance = 0;
		for (int i = 0; i < hz; ++i) {
			velocity = LifeMoveVelocity(velocity, {0, 0, 1}, life.recipe, true, 1.f / hz, LifeTravelScale(moving));
			distance += velocity.z / hz;
		}
		CheckLife(distance > life.recipe.Speed() * .65f, "absorb movement still stalls the player");
		CheckLife(!LifeWantsAbsorb(true, moving), "held input restarts an unfinished grab");
		moving.action = LifeAction::Idle;
		CheckLife(
		    LifeWantsAbsorb(true, moving) && !LifeWantsAbsorb(false, moving),
		    "hold/release cannot control subsequent batches");
	}
	LifeBody tentacle;
	tentacle.mass = 100;
	tentacle.health = 100;
	tentacle.at = {0, 1.25f, 0};
	SlimeRecipe recipe;
	CheckLife(recipe.AbsorbDuration() + .12f < .55f && recipe.AbsorbRange() > 10, "tentacles are still short/slow");
	for (size_t count : {size_t(1), size_t(12), size_t(48)})
		for (size_t g = 0; g < count; ++g) {
			float angle = (float(g) / float(count) - .5f) * 1.2f;
			LifeGrab grab;
			grab.at = {std::sin(angle) * 10, .7f, std::cos(angle) * 10};
			tentacle.actionAge = 0;
			auto root = LifeTentaclePoint(tentacle, recipe, grab, g, 0);
			CheckLife(
			    Length(LifeTentaclePoint(tentacle, recipe, grab, g, 1) - root) < .001f,
			    "tentacle appears at the target before extending");
			tentacle.actionAge = .14f;
			CheckLife(
			    Length(LifeTentaclePoint(tentacle, recipe, grab, g, 1) - grab.at) < .01f,
			    "tentacle does not reach its own object within 140ms");
			for (int frame = 0; frame <= 40; ++frame) {
				tentacle.actionAge = recipe.AbsorbDuration() * float(frame) / 40;
				for (int segment = 0; segment <= LifeTentacleSegments; ++segment) {
					auto point = LifeTentaclePoint(tentacle, recipe, grab, g, float(segment) / LifeTentacleSegments);
					CheckLife(
					    std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z),
					    "tentacle curve became nonfinite");
				}
			}
			CheckLife(
			    Length(
			        LifeTentaclePoint(tentacle, recipe, grab, g, 1) - LifeTentaclePoint(tentacle, recipe, grab, g, 0)) <
			        .001f,
			    "tentacle does not retract into the body");
			tentacle.actionAge = .15f;
			grab.cancelled = true;
			grab.cancelAge = .05f;
			CheckLife(
			    Length(
			        LifeTentaclePoint(tentacle, recipe, grab, g, 1) - LifeTentaclePoint(tentacle, recipe, grab, g, 0)) <
			        .001f,
			    "cancelled tentacle keeps reaching");
		}
	CheckLife(LifeTentacleRadius(100, 0) < .5f && LifeTentacleRadius(100, 1) < .14f, "tentacle is still a broad hand");
	for (float mass : {100.f, 600.f, LifeMaxMass})
		for (const auto& mix : std::array<std::array<int, 4>, 3>{{{100, 0, 0, 0}, {0, 100, 0, 0}, {0, 0, 100, 0}}}) {
			recipe.mix = mix;
			tentacle.mass = mass;
			tentacle.aspect = .48f;
			tentacle.fluidOffset = {-.4f, 0, .2f};
			LifeGrab grab;
			grab.at = {3, .5f, 10};
			auto root = LifeTentaclePoint(tentacle, recipe, grab, 2, 0);
			auto radii = LifeRadii(tentacle, recipe);
			Vec offset = root - tentacle.at - tentacle.fluidOffset;
			offset.y += 1.25f;
			float inside = offset.x * offset.x / (radii.x * radii.x) + offset.y * offset.y / (radii.y * radii.y) +
			               offset.z * offset.z / (radii.z * radii.z);
			CheckLife(inside < .9f, "tentacle root detaches from a flattened or grown liquid body");
		}
	puts(
	    "PASS batch absorption: 1/12/48 fast tentacles, reservations/cap, partial cancellation, interruption, growth and held movement at 30/60/120Hz");
}
void TestLifeWeapons() {
	for (int hz : {30, 60, 120}) {
		SlimeLife life;
		LifeInitializeBodies(life, 6600);
		auto& body = life.bodies[0];
		body.mass = 480;
		CheckLife(LifeEnterWeapon(body, LifeAction::Hammer, {0, 0, 1}), "unlocked hammer rejected");
		for (int frame = 0; frame < hz * 3; ++frame) {
			body.actionAge += 1.f / hz;
			LifeTickWeapon(life, body, 1.f / hz, false, false, true);
		}
		CheckLife(body.action == LifeAction::Hammer && !body.weapon.active, "weapon expired or attacked without input");
		int taps = 0;
		for (int frame = 0; frame < hz * 4; ++frame)
			if (LifeTickWeapon(life, body, 1.f / hz, frame == 0, true, true))
				++taps;
		CheckLife(
		    taps >= 6 && body.action == LifeAction::Hammer, "held toy hammer cannot repeat without leaving its form");
		for (int frame = 0; frame < hz; ++frame)
			LifeTickWeapon(life, body, 1.f / hz, false, false, true);
		CheckLife(
		    !body.weapon.active && body.action == LifeAction::Hammer,
		    "hammer release does not settle into the held form");
		CheckLife(LifeEnterWeapon(body, LifeAction::Sword, {0, 0, 1}), "unlocked sword rejected");
		CheckLife(LifeTickWeapon(life, body, 0, true, false, true), "first slash did not begin");
		for (int cut = 0; cut < 3; ++cut) {
			bool queued = false, advanced = false;
			uint64_t serial = body.attackSerial;
			for (int frame = 0; frame < hz * 2; ++frame) {
				bool press = !queued && body.weapon.age > LifeWeaponDuration(body.action) - .18f;
				queued |= press;
				bool started = LifeTickWeapon(life, body, 1.f / hz, press, false, true);
				if (started) {
					CheckLife(body.attackSerial > serial, "queued sword sweep reused its hit identity");
					advanced = true;
					break;
				}
			}
			CheckLife(advanced, "sword recovery dropped the buffered sweep");
		}
		for (int frame = 0; frame < hz * 2; ++frame)
			LifeTickWeapon(life, body, 1.f / hz, false, false, true);
		CheckLife(
		    body.action == LifeAction::Sword && !body.weapon.active, "finished combo returned to slime automatically");
		CheckLife(LifeTickWeapon(life, body, 0, true, false, true), "new sword sweep rejected after recovery");
		body.pendingGrowth = 12;
		LifeReturnToSlime(body);
		CheckLife(
		    body.action == LifeAction::Restore && !body.weapon.active && body.weapon.buffer == 0 &&
		        body.pendingGrowth == 12,
		    "manual return retains a damaging swing or loses growth");
		CheckLife(!LifeTickWeapon(life, body, .05f, true, true, true), "restoring body started a weapon attack");
	}
	SlimeLife life;
	LifeInitializeBodies(life, 6600);
	auto& body = life.bodies[0];
	CheckLife(
	    !LifeEnterWeapon(body, LifeAction::Sword, {0, 0, 1}) && body.action == LifeAction::Idle,
	    "persistent morph bypasses size gate");
	body.mass = 300;
	LifeEnterWeapon(body, LifeAction::Sword, {0, 0, 1});
	LifeTickWeapon(life, body, .05f, true, false, false);
	CheckLife(!body.weapon.active, "unformed fluid deals weapon attacks");
	LifeTickWeapon(life, body, .3f, false, false, false);
	LifeTickWeapon(life, body, 0, false, false, true);
	CheckLife(!body.weapon.active, "expired formation buffer attacked without a new press");
	for (auto form : {LifeAction::Hammer, LifeAction::Sword, LifeAction::Plane}) {
		body.mass = 480;
		LifeEnterWeapon(body, form, {0, 0, 1});
		body.weapon.active = true;
		body.at = {0, 1.25f, 0};
		body.weapon.previousAge = .27f;
		body.weapon.age = .30f;
		Vec contact = form == LifeAction::Hammer  ? Vec{0, 4.8f, 0}
		              : form == LifeAction::Sword ? Vec{0, .9f, 5}
		                                          : Vec{0, .8f, 2};
		contact = LifeWeaponPose(body, contact, .29f) * LifeScale(body.mass);
		CheckLife(
		    LifeWeaponTouches(body, contact, .2f, 0) && !LifeWeaponTouches(body, {100, 1, 100}, 1, 0),
		    "weapon collision does not follow the rendered motion");
		Vec point{.3f, 4, 2}, rest = LifeWeaponPose(form, point, false, 0);
		auto end = LifeWeaponPose(form, point, true, LifeWeaponDuration(form));
		CheckLife(Length(rest - end) < .001f, "attack recovery snaps instead of returning to the same weapon stance");
		for (int sample = 0; sample <= 120; ++sample) {
			auto p = LifeWeaponPose(form, point, true, float(sample) / 120 * LifeWeaponDuration(form));
			CheckLife(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z), "weapon motion became nonfinite");
		}
	}
	body.action = LifeAction::Sword;
	body.weapon.active = true;
	body.weapon.previousAge = .27f;
	body.weapon.age = .30f;
	float from, to;
	CheckLife(
	    LifeWeaponHitInterval(body, 0, from, to) && !LifeWeaponHitInterval(body, 1, from, to),
	    "sword sweep has an extra combo hit");
	LifeStopWeaponAttack(body);
	CheckLife(
	    !LifeWeaponHitInterval(body, 1, from, to) && body.action == LifeAction::Sword,
	    "cancelled attack still damages or loses its form");
	body.action = LifeAction::Hammer;
	body.mass = 600;
	body.age = 1.1f;
	body.velocity = {};
	body.forward = {0, 0, 1};
	body.weapon = {};
	Vec sample{1, 4.8f, .6f};
	auto present = LifeWeaponPose(body, sample, 0);
	body.age -= 1.f / 60;
	auto previous = LifeWeaponPose(body, sample, 0);
	body.age += 1.f / 60;
	auto velocity = LifeWeaponVelocity(body, sample, 1.f / 60);
	CheckLife(
	    Length(present - previous) > .0001f &&
	        Length(velocity - (present - previous) * (LifeScale(body.mass) * 60)) < .002f,
	    "idle liquid pose and uploaded velocity disagree");
	CheckLife(Length(velocity) < 2, "idle liquid deformation is too fast");
	auto headAxis = LifeWeaponPose(LifeAction::Hammer, {2.2f, 4.8f, 0}, false, 0) -
	                LifeWeaponPose(LifeAction::Hammer, {-2.2f, 4.8f, 0}, false, 0);
	CheckLife(
	    std::abs(headAxis.z) > 4 && std::abs(headAxis.x) < .01f, "hammer head is sideways to its vertical swing plane");
	auto lift = LifeWeaponPose(LifeAction::Hammer, {0, 4.8f, 0}, true, .10f),
	     impact = LifeWeaponPose(LifeAction::Hammer, {0, 4.8f, 0}, true, .37f);
	CheckLife(impact.y < lift.y - 1 && impact.z > lift.z + 2, "hammer does not swing down and forward");
	float low = 100, high = -100;
	for (int i = 0; i < 60; ++i) {
		auto p = LifeWeaponPoseAt(LifeAction::Sword, {0, .9f, 5}, true, float(i) / 60 * .64f, 0);
		low = std::min(low, p.y);
		high = std::max(high, p.y);
	}
	CheckLife(high - low < .0001f, "sword sweep leaves the horizontal plane");
	for (int hz : {30, 60, 120}) {
		Vec facing{0, 0, 1};
		for (int i = 0; i < hz; ++i) {
			auto next = LifeWeaponFacing(facing, {1, 0, 0}, 1.f / hz);
			CheckLife(
			    std::abs(std::atan2(next.x, next.z) - std::atan2(facing.x, facing.z)) <= 6.f / hz + .0001f,
			    "weapon facing snaps during travel");
			facing = next;
		}
		CheckLife(facing.x > .999f, "weapon facing never reaches travel direction");
	}
	body.previousForward = {0, 0, 1};
	body.forward = {std::sin(.03f), 0, std::cos(.03f)};
	velocity = LifeWeaponVelocity(body, {2.2f, 4.8f, 0}, 1.f / 60);
	CheckLife(std::abs(velocity.x) > 1, "weapon target velocity omits heading rotation");
	puts(
	    "PASS persistent weapons: manual return, formation gating, held vertical hammer, repeated single horizontal sword sweep, shared pose/collision, smooth heading/angular velocity, 30/60/120Hz");
}
void TestCityStage() {
	CityGates closed{}, open = CityGates::AllOpen();
	// Start, every spawn and the route through all four areas lie on the floor.
	CheckLife(CityWalkable(CityStart(), 4, closed), "stage start is blocked");
	for (Vec at :
	     {Vec{0, 0, -1180}, Vec{40, 0, -1046}, Vec{102, 0, -1000}, Vec{102, 0, -900}, Vec{102, 0, -600},
	      Vec{-60, 0, -400}, Vec{270, 0, -10}, Vec{102, 0, 380}, Vec{102, 0, 450}, Vec{-140, 0, 700}, Vec{340, 0, 880},
	      Vec{102, 0, 930}, Vec{102, 0, 1336}, Vec{-250, 0, 1690}, Vec{450, 0, 980}})
		CheckLife(CityWalkable(at, 3, open), "stage route is not walkable");
	// Closed exits block; opened exits let the body through. Walls block in every area.
	CheckLife(CityWalls().size() >= 2, "the alley needs several walls to break");
	for (size_t i = 0; i < CityWalls().size(); ++i) {
		Vec c = CityWalls()[i].Center();
		CityGates one = closed;
		one.wallsOpen = 1u << i;
		CheckLife(!CityWalkable(c, 3, closed) && CityWalkable(c, 3, one), "alley wall gating is wrong");
	}
	CheckLife(!closed.AlleyOpen() && open.AlleyOpen(), "alley exit state is wrong");
	CheckLife(
	    !CityWalkable(CityBarricadeCenter(), 3, closed) && CityWalkable(CityBarricadeCenter(), 3, open),
	    "barricade gating is wrong");
	CheckLife(
	    !CityWalkable(CityGateCenter(), 3, closed) && CityWalkable(CityGateCenter(), 3, open),
	    "shutter gate gating is wrong");
	CheckLife(
	    !CityWalkable({40, 0, -1180}, 3, open) && !CityWalkable({60, 0, -960}, 3, open) &&
	        !CityWalkable({-60, 0, -200}, 3, open) && !CityWalkable({20, 0, 400}, 3, open) &&
	        !CityWalkable({40, 0, 930}, 3, open) && !CityWalkable({102, 0, 1760}, 3, open),
	    "walls do not block");
	Vec slid = CityConstrain({10, 0, -1180}, {40, 0, -1170}, 4, closed);
	CheckLife(slid.x < 18 && slid.z > -1180.01f, "walls do not slide the body");
	// Pushing straight along a wall into an inner corner rounds it instead of pinning the body.
	Vec cornered = CityConstrain({17.92f, 0, -1060}, {18.22f, 0, -1060}, 4.3f, closed);
	CheckLife(Length(cornered - Vec{17.92f, 0, -1060}) > .1f, "body pinned in an inner corner");
	Vec stopped = CityConstrain({0, 0, -1140}, {0, 0, -1110}, 4, closed);
	CheckLife(stopped.z < -1126, "the first alley wall lets the body pass");
	stopped = CityConstrain({102, 0, 380}, {102, 0, 420}, 4, closed);
	CheckLife(stopped.z < 410, "barricade lets the body pass");
	// The alley has no enemies; the tire and signal items lie in their own areas.
	CheckLife(
	    CityStepSpawns(0).empty() && CityStepInfo(0).area == CityArea::Alley, "the alley must be free of enemies");
	CheckLife(
	    CityAreaAt(CityTireItem()) == CityArea::Avenue && CityWalkable(CityTireItem(), 2, closed),
	    "tire item is not at the avenue entrance");
	CheckLife(
	    CityAreaAt(CitySignalItem()) == CityArea::Crossing && CityWalkable(CitySignalItem(), 2, open),
	    "signal item is off the crossing");
	for (const auto& fire : CityFires())
		CheckLife(
		    CityAreaAt(fire.at) == CityArea::Fire && CityWalkable(fire.at, fire.radius * .5f, open),
		    "fire spot is outside the fire scene");
	// The avenue is long and wide enough for tire dashes.
	CheckLife(
	    CityWalk()[3].x1 - CityWalk()[3].x0 >= 200 && CityWalk()[3].z1 - CityWalk()[3].z0 >= 1000,
	    "avenue is too small for the tire");
	// Steps: areas in order, every enemy spawns on the floor, roles grow with the stage.
	int total = 0;
	CityArea area = CityArea::Alley;
	float previousRequired = 0;
	for (int step = 0; step < CityStepCount; ++step) {
		auto spawns = CityStepSpawns(step);
		CheckLife(step == 0 || !spawns.empty(), "empty stage step");
		CheckLife(int(CityStepInfo(step).area) >= int(area), "stage steps go back an area");
		area = CityStepInfo(step).area;
		static float required = 0;
		if (step == 0 || CityStepInfo(step - 1).area != area)
			required = 0;
		for (const auto& spawn : spawns) {
			auto enemy = CitySpawnEnemy(spawn, uint32_t(++total), step);
			CheckLife(
			    CityWalkable(spawn.at, std::min(enemy.scale, 6.f), open) && CityAreaAt(spawn.at) == area,
			    "enemy spawns outside its area");
			CheckLife(CityWalkable(spawn.patrol, 1, open), "patrol point is off the floor");
			CheckLife(
			    enemy.health > 0 && CityEnemyRequired(enemy) > 0 && CityEnemyReward(enemy) > 0 && enemy.step == step,
			    "invalid city enemy stats");
			required = std::max(required, CityEnemyRequired(enemy));
		}
		// Each area's largest absorb requirement exceeds every earlier area's (the empty alley needs none).
		if (step + 1 == CityStepCount || CityStepInfo(step + 1).area != area) {
			CheckLife(spawns.empty() || required > previousRequired, "later areas need less size");
			previousRequired = std::max(previousRequired, required);
		}
	}
	CheckLife(
	    total == CityEnemyTotal() && CityStepInfo(CityStepCount - 1).area == CityArea::Crossing,
	    "stage totals disagree");
	CheckLife(
	    CityAreaAt({0, 0, -1180}) == CityArea::Alley && CityAreaAt({102, 0, -300}) == CityArea::Avenue &&
	        CityAreaAt({102, 0, 600}) == CityArea::Fire && CityAreaAt(CityCrossing()) == CityArea::Crossing,
	    "area lookup is wrong");
	// Shields block frontal non-sword hits; the sword and attacks from behind get through.
	SwarmEnemy shield;
	shield.kind = uint8_t(CityEnemy::Shield);
	shield.at = {0, 0, 0};
	shield.heading = {0, 0, -1};
	CheckLife(
	    CityShieldBlocks(shield, {0, 0, -5}, false) && !CityShieldBlocks(shield, {0, 0, -5}, true) &&
	        !CityShieldBlocks(shield, {0, 0, 5}, false),
	    "shield facing rules are wrong");
	// A cannon shell lands on its target.
	Vec from{0, 5, 0}, target{30, 0, 40}, v = CityShellVelocity(from, target, 1.7f), at = from;
	for (int i = 0; i < 1700; ++i) {
		v.y -= 30 * .001f;
		at = at + v * .001f;
	}
	CheckLife(Length(at - target) < .2f, "cannon shell misses its target");
	puts(
	    "PASS city stage: walkable 4-area route, wall sliding, alley wall/barricade/shutter gating, enemy-free alley, item and fire placement, 8 steps in area order, shields and shells");
}
void TestTireMorph() {
	SlimeLife life;
	LifeInitializeBodies(life, 6600);
	auto& body = life.bodies[0];
	body.at = {0, 1.25f, 0};
	life.props.push_back({{0, .5f, 4}, 15, 12, true, 0xffffffffu, false, LifeMorphItem::Tire});
	CheckLife(
	    !LifeEnterWeapon(body, LifeAction::Tire, {0, 0, 1}) && !body.tireUnlocked,
	    "tire morph unlocked without absorbing a tire");
	CheckLife(
	    LifeAddGrab(life, body, 0x80000000u, life.props[0].at, 15, 0, 1, 12) && !body.tireUnlocked,
	    "reserving a tire unlocked its form");
	body.grabs[0].cancelled = true;
	CheckLife(!LifeCommitGrab(life, body, body.grabs[0]) && !body.tireUnlocked, "cancelled tire unlocks");
	LifeReturnToSlime(body);
	body.action = LifeAction::Idle;
	CheckLife(LifeAddGrab(life, body, 0x80000000u, life.props[0].at, 15, 0, 1, 12), "cannot reserve a released tire");
	CheckLife(LifeCommitGrab(life, body, body.grabs[0]) && body.tireUnlocked, "committed tire does not unlock");
	CheckLife(!LifeCommitGrab(life, body, body.grabs[0]) && body.pendingGrowth == 12, "tire absorption credited twice");
	LifeReturnToSlime(body);
	LifeCompleteGrowth(life, body);
	CheckLife(
	    LifeEnterWeapon(body, LifeAction::Tire, {0, 0, 1}) && body.mass == 112, "starting-size tire morph rejected");
	LifeTickWeapon(life, body, .1f, true, true, true);
	CheckLife(body.weapon.ready && !body.weapon.active, "movement form queues a weapon attack");
	LifeReturnToSlime(body);
	CheckLife(body.tireUnlocked && LifeEnterWeapon(body, LifeAction::Tire, {0, 0, 1}), "return consumes tire unlock");
	LifeTakeHit(life, 2);
	CheckLife(body.tireUnlocked && LifeCanMorph(body, LifeAction::Tire), "damage split loses item unlock");
	LifeInitializeBodies(life, 6600);
	CheckLife(!life.bodies[0].tireUnlocked, "new run keeps tire unlock");
	body.mass = 180;
	body.at = {0, 1.25f, 8};
	CheckLife(
	    LifeCollectTouch(life, 0x80000000u, life.props[0].at, 15, 0, 1, 12, {0, 1.25f, 0}) && body.tireUnlocked,
	    "contact absorption misses tire unlock");
	SlimeLife childLife;
	LifeInitializeBodies(childLife, 6600);
	childLife.props = life.props;
	auto& child = childLife.bodies[1];
	child.mass = 20;
	child.health = 20;
	child.action = LifeAction::Engulf;
	child.grabs.push_back({0x80000000u, life.props[0].at, 12});
	CheckLife(
	    LifeCommitGrab(childLife, child, child.grabs[0]) && childLife.bodies[0].tireUnlocked,
	    "child tire does not unlock main body");
	for (int hz : {30, 60, 120}) {
		LifeBody tire;
		tire.mass = 100;
		tire.action = LifeAction::Tire;
		tire.tireUnlocked = true;
		Vec velocity{};
		for (int i = 0; i < hz * 2; ++i)
			velocity = LifeTireMoveVelocity(tire, velocity, {0, 0, 1}, life.recipe, true, 1.f / hz);
		CheckLife(
		    velocity.z > life.recipe.Speed() * 2 && std::abs(velocity.x) < .001f,
		    "tire does not provide faster straight travel");
		auto moving = velocity;
		LifeUpdateFacing(tire, {1, 0, 0}, {0, 0, 1}, 1.f / hz);
		CheckLife(tire.forward.z > .98f, "tire turns instantly");
		velocity = LifeTireMoveVelocity(tire, velocity, {}, life.recipe, true, 1.f / hz);
		CheckLife(velocity.z > moving.z * .9f && velocity.z < moving.z, "tire stops instantly or fails to brake");
		for (int i = 0; i < hz * 4; ++i)
			velocity = LifeTireMoveVelocity(tire, velocity, {}, life.recipe, true, 1.f / hz);
		CheckLife(Length(velocity) < .1f, "released wheel never stops");
	}
	CheckLife(
	    !LifeInsideTire({0, LifeTireRadius, 0}) && LifeInsideTire({0, LifeTireRadius, LifeTireMajor}),
	    "tire has no central hole");
	for (int i = 0; i < 90; ++i) {
		auto point = LifeTirePose({0, LifeTireRadius, LifeTireMajor}, float(i) * .13f);
		CheckLife(LifeInsideTire(point) && point.y >= 0, "rolling tire deforms or passes through floor");
	}
	puts(
	    "PASS tire: item gate, cancelled/manual/contact/child absorption, reusable unlock/reset, acceleration/turn/braking at 30/60/120Hz, hollow rolling shape");
}
void TestHydrantMorph() {
	for (float mass : {100.f, 905.f, 6000.f})
		for (float yaw : {0.f, 1.2f, -2.5f}) {
			Vec forward{std::sin(yaw), 0, std::cos(yaw)}, right{forward.z, 0, -forward.x};
			Vec offset = LifeHydrantCameraOffset(mass, forward);
			float scale = LifeScale(mass);
			CheckLife(
			    Dot(offset, right) > 3.7f * scale && offset.y > 5.6f * scale - 1.25f &&
			        Dot(offset, forward) < -8.9f * scale,
			    "hydrant camera is not above the right shoulder");
			LifeBody body;
			body.mass = mass;
			body.at = {0, 1.25f, 0};
			body.forward = forward;
			Vec nozzle = LifeHydrantNozzle(body);
			for (float range : {4.f, 20.f, 55.f, 90.f})
				for (float height : {.5f, 6.f, 18.f}) {
					Vec target = nozzle + forward * range + right * 3;
					target.y = height;
					Vec velocity;
					float flight;
					bool reached = LifeHydrantLaunch(nozzle, target, velocity, flight);
					if (reached) {
						CheckLife(
						    std::abs(Length(velocity) - HydrantJetSpeed) < .002f &&
						        Length(LifeHydrantTrajectory(nozzle, velocity, flight) - target) < .002f,
						    "camera/nozzle parallax or water drop is not corrected");
						for (int hz : {60, 120, 240}) {
							Vec at = nozzle, v = velocity;
							float time = 0;
							while (time < flight) {
								float dt = std::min(1.f / hz, flight - time);
								v.y -= HydrantGravity * dt;
								at = at + v * dt;
								time += dt;
							}
							CheckLife(Length(at - target) < .85f, "aim misses under the GPU's symplectic integration");
						}
					}
				}
		}
	{
		Vec velocity;
		float flight;
		CheckLife(
		    !LifeHydrantLaunch({0, 1, 0}, {0, 200, 200}, velocity, flight) && std::isfinite(flight) &&
		        std::abs(Length(velocity) - HydrantJetSpeed) < .001f,
		    "unreachable aim produces invalid water");
		CheckLife(
		    LifeHydrantLaunch({0, 10, 0}, {0, 1, 0}, velocity, flight) &&
		        Length(LifeHydrantTrajectory({0, 10, 0}, velocity, flight) - Vec{0, 1, 0}) < .001f,
		    "vertical aim is singular");
	}
	for (bool contact : {false, true}) {
		SlimeLife life;
		LifeInitializeBodies(life, 6600);
		auto& body = life.bodies[0];
		body.at = {0, 1.25f, 0};
		life.props.push_back({{0, .5f, 3}, 15, 24, true, 0xffffffffu, false, LifeMorphItem::Hydrant});
		CheckLife(!LifeEnterWeapon(body, LifeAction::Hydrant, {0, 0, 1}), "hydrant bypasses item gate");
		if (contact) {
			body.mass = 180;
			CheckLife(
			    LifeCollectTouch(life, 0x80000000u, life.props[0].at, 15, 0, 1, 24, body.at),
			    "hydrant contact pickup failed");
		} else {
			CheckLife(
			    LifeAddGrab(life, body, 0x80000000u, life.props[0].at, 15, 0, 1, 24) && !body.hydrantUnlocked,
			    "hydrant reservation grants ability");
			CheckLife(LifeCommitGrab(life, body, body.grabs[0]), "hydrant commit failed");
			LifeReturnToSlime(body);
			LifeCompleteGrowth(life, body);
		}
		CheckLife(
		    body.hydrantUnlocked && !body.tireUnlocked && LifeEnterWeapon(body, LifeAction::Hydrant, {0, 0, 1}),
		    "hydrant pickup unlocks wrong form");
		LifeTickWeapon(life, body, .1f, true, true, true);
		CheckLife(body.weapon.ready && !body.weapon.active, "hydrant queues melee attack");
		body.actionAge = 2;
		LifeTakeHit(life, 2);
		LifeRetargetWeapon(body);
		CheckLife(
		    body.action == LifeAction::Hydrant && body.weapon.ready && body.actionAge == 2,
		    "damage split interrupts a formed hydrant stream");
		LifeReturnToSlime(body);
		CheckLife(LifeEnterWeapon(body, LifeAction::Hydrant, {0, 0, 1}), "return consumes hydrant");
		LifeRetargetWeapon(body);
		CheckLife(!body.weapon.ready, "retargeting bypasses initial hydrant formation");
		LifeTakeHit(life, 2);
		CheckLife(body.hydrantUnlocked, "split loses hydrant unlock");
		LifeInitializeBodies(life, 6600);
		CheckLife(!body.hydrantUnlocked, "restart preserves hydrant unlock");
	}
	CheckLife(
	    LifeInsideHydrant({0, 2, 0}) && LifeInsideHydrant({2, 2.9f, 0}) && LifeInsideHydrant({0, 3.1f, 2}) &&
	        !LifeInsideHydrant({2, 4, 2}),
	    "hydrant body or nozzle is missing");
	CheckLife(
	    LifeHydrantLiveWater(1.1f, 0, {0, 0, 48}) && LifeHydrantLiveWater(1.2f, 0, {0, 0, 18}),
	    "airborne attack/guard water ignored");
	CheckLife(
	    !LifeHydrantLiveWater(1, 0, {0, 0, 48}) && !LifeHydrantLiveWater(1.2f, .5f, {0, 0, 18}) &&
	        !LifeHydrantLiveWater(1.2f, 0, {}),
	    "unrelated water or a puddle can attack/block");
	CheckLife(
	    LifeHydrantWaterTouches({0, 2, 4}, {0, 0, 48}, {0, 2, 3}, .3f, .03f) &&
	        !LifeHydrantWaterTouches({0, 2, 4}, {0, 0, 48}, {3, 2, 3}, .3f, .03f),
	    "swept water hit test misses or reaches off-axis targets");
	CheckLife(
	    LifeWaterSegmentDistance({-2, 0, 0}, {2, 0, 0}, {0, -2, 0}, {0, 2, 0}) < 1e-5f &&
	        LifeWaterSegmentDistance({-2, 0, 0}, {2, 0, 0}, {0, -2, 3}, {0, 2, 3}) > 2.9f,
	    "crossing water/projectile paths are not swept");
	puts(
	    "PASS hydrant: absorbed-item gate, manual/contact unlock, reusable form/reset, nozzle shape, live-water filtering and swept attack/defense");
}
// タイヤ: 押している間はその場で溜め、離すと溜めに応じて突進する。短い押しは突進しない
void TestTireCharge() {
	SlimeRecipe recipe;
	LifeBody body;
	body.mass = 100;
	body.health = body.maxHealth = 100;
	body.tireUnlocked = true;
	CheckLife(LifeEnterWeapon(body, LifeAction::Tire, {0, 0, 1}), "tire not entered");
	CheckLife(!LifeTickTireCharge(body, true, .1f) && !body.weapon.charging, "charged before the tire was formed");
	body.weapon.ready = true;
	Vec velocity{0, 0, 20};
	for (int i = 0; i < 3; ++i) {
		LifeTickTireCharge(body, true, 1.f / 60);
		velocity = LifeTireChargeVelocity(body, velocity, {}, recipe, true, 1.f / 60);
	}
	CheckLife(
	    !LifeTickTireCharge(body, false, 1.f / 60) && body.weapon.dash == 0, "a tap dashed without enough charge");
	for (int i = 0; i < 120; ++i) {
		LifeTickTireCharge(body, true, 1.f / 60);
		velocity = LifeTireChargeVelocity(body, velocity, {}, recipe, true, 1.f / 60);
		body.tireSpin = LifeTireSpinRate(body, 1.f / 60);
	}
	CheckLife(
	    body.weapon.charge == 1 && Length(velocity) < 1 &&
	        body.tireSpin > Game::Data::SlimeSettings()->tireSpinMax * .8f,
	    "charging does not stop in place and spin up");
	CheckLife(
	    LifeTickTireCharge(body, false, 1.f / 60) && body.weapon.dashPower == 1 && body.weapon.dash > 0,
	    "release did not start a full dash");
	velocity = LifeTireChargeVelocity(body, velocity, {}, recipe, true, 1.f / 60);
	Vec roll = LifeTireMoveVelocity(body, {}, {0, 0, 1}, recipe, true, 10);
	CheckLife(velocity.z > Length(roll) * 2.5f, "full dash is not much faster than rolling");
	CheckLife(!LifeTickTireCharge(body, true, 1.f / 60) && !body.weapon.charging, "recharged during a dash");
	CheckLife(LifeTireDashGateDamage(1) >= CityBarricadeHealth(), "a full dash cannot break the barricade at once");
	CheckLife(
	    LifeTireDashDamage(body, 1) >= CityStats(CityEnemy::Guard).health, "a full dash cannot defeat an alley guard");
	std::puts(
	    "PASS tire charge: stops in place, tap/min charge, full dash speed, no recharge mid-dash, one-hit barricade and guard");
}
// 信号機: 赤 → 青 → 黄の順だけ、色ごとの待ちと黄の後の点検、足止め・整列・マーカー
void TestSignal() {
	SignalState s;
	SignalColor fired;
	CheckLife(
	    SignalFire(s, fired) && fired == SignalColor::Red && s.next == SignalColor::Green && s.wait == SignalStepWait,
	    "red is not first");
	CheckLife(!SignalFire(s, fired), "signal fired during the step wait");
	SignalTick(s, SignalStepWait);
	CheckLife(SignalFire(s, fired) && fired == SignalColor::Green, "green does not follow red");
	SignalTick(s, SignalStepWait);
	CheckLife(
	    SignalFire(s, fired) && fired == SignalColor::Yellow && SignalResting(s) && s.wait == SignalRestTime,
	    "yellow does not start the long rest");
	SignalTick(s, SignalRestTime - .1f);
	CheckLife(!SignalFire(s, fired) && SignalResting(s), "red repeated before the rest ended");
	SignalTick(s, .1f);
	CheckLife(SignalFire(s, fired) && fired == SignalColor::Red, "cycle did not restart at red");
	std::vector<SwarmEnemy> enemies(3);
	for (size_t i = 0; i < 3; ++i) {
		enemies[i].health = enemies[i].maxHealth = 100;
		enemies[i].scale = 1;
		enemies[i].phase = SwarmPhase::Dash;
	}
	enemies[0].at = {5, 0, 0};
	enemies[1].at = {-10, 0, 8};
	enemies[2].at = {80, 0, 0};
	CheckLife(
	    SignalStopEnemies(enemies, {}, 30) == 2 && enemies[0].signalStop == SignalStopTime &&
	        enemies[0].phase == SwarmPhase::Chase && enemies[2].signalStop == 0,
	    "red stops the wrong enemies or keeps their dash");
	auto line = SignalLinePositions({0, 0, 10}, {1, 0, 0}, 3, 5);
	CheckLife(
	    line.size() == 3 && line[0].x == -5 && line[1].x == 0 && line[2].x == 5 && line[1].z == 10,
	    "green line is not centred and evenly spaced");
	Vec walker;
	CheckLife(
	    SignalWalkerAt({}, {1, 0, 0}, {0, 0, 1}, 10, 1, 1, 0, SignalWalkDelay + SignalWalkTime * .5f, walker) &&
	        std::abs(walker.x) < .01f && walker.z < 0 && walker.z > -SignalCrossNear - 1.5f &&
	        !SignalWalkerAt({}, {1, 0, 0}, {0, 0, 1}, 10, 1, 1, 0, SignalWalkDelay + SignalWalkTime + .1f, walker),
	    "walker does not cross the crosswalk once");
	// 横断歩道は逆の端からも敷ける。範囲と人影の届く距離は成長に合わせて広がる
	CheckLife(
	    SignalWalkerAt({}, {1, 0, 0}, {0, 0, 1}, 10, 1, -1, 0, SignalWalkDelay + .01f, walker) && walker.x > 5 &&
	        SignalStripeTime(9, 10) < SignalLayTime && SignalStripeTime(1, 10) > 0,
	    "crosswalk cannot be laid from the other side");
	CheckLife(
	    SignalStopRadius(LifeMaxMass) > SignalStopRadius(LifeStartMass) * 3 &&
	        SignalMarkReach(900) > SignalMarkReach(100) * 2 &&
	        SignalWalkerReach(3.4f, SignalReach(900)) > SignalWalkerReach(3.4f, 1) + 5,
	    "signal ranges do not grow with the body");
	SwarmEnemy marked;
	marked.health = 1;
	marked.signalMark = SignalMarkTime;
	marked.signalMarkAt = marked.at;
	CheckLife(
	    SignalTickMark(marked, 1) == 0 && SignalTickMark(marked, SignalMarkTime) == 1 && marked.signalMark == 0,
	    "timed marker did not burst once");
	marked.signalMark = SignalMarkTime;
	marked.at = {SignalMarkMove + .1f, 0, 0};
	CheckLife(SignalTickMark(marked, .01f) == 2, "moving with a marker did not burst");
	CheckLife(SignalMarkDamage(600, true) > SignalMarkDamage(600, false) * 2, "moving burst is not much stronger");
	std::puts(
	    "PASS signal: fixed red/green/yellow order, step waits and long rest, stop radius, centred line, crossing walkers, timed/moving markers");
}
