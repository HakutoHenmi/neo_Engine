// SlimeLifeRulesTestsDevour.cpp
// スライムの規則のテスト: 飲み込みと仕掛け。
#include "SlimeLifeRulesTestsShared.h"

// 吸収モード: 覆える大きさ・成長・段階と時間・飛びかかりの目標と形

using namespace Game::Chrono;

void TestDevour() {
	CheckLife(
	    DevourComboPitch(0) == 1 && DevourComboPitch(1) == 1 && DevourComboPitch(2) > 1,
	    "combo notes do not start at the base note and rise");
	for (int combo = 1; combo < 200; ++combo)
		CheckLife(
		    DevourComboPitch(combo) >= 1 && DevourComboPitch(combo) <= 2.0001f,
		    "combo note left the range the audio engine can play");
	for (int combo = 1; combo < 6; ++combo)
		CheckLife(DevourComboPitch(combo + 1) > DevourComboPitch(combo), "first combo notes do not climb the scale");
	// 開始の体はゴミ袋を覆えるが、車は覆えない。車は成長すれば覆える
	CheckLife(
	    DevourCanCover(LifeStartMass, 1.7f) && !DevourCanCover(LifeStartMass, 13), "start body cover limit is wrong");
	CheckLife(
	    DevourCanCover(DevourMassToCover(13) + 1, 13) && !DevourCanCover(DevourMassToCover(13) * .9f, 13),
	    "mass needed to cover disagrees with the cover rule");
	// 軽トラの 4 つの車輪の間: すき間より大きな体は閉じ込められる (外へ出す)。小さな体・外にいる体・2 本の柱の間は閉じ込めない
	{
		const std::vector<Vec> wheels{{-11, 2, -6}, {11, 2, -6}, {-11, 2, 6}, {11, 2, 6}};
		CheckLife(DevourTrappedAmongFeet(wheels, 0, 0, 10), "big body between truck wheels is not trapped");
		CheckLife(!DevourTrappedAmongFeet(wheels, 0, 0, 3), "small body between truck wheels can walk out");
		CheckLife(!DevourTrappedAmongFeet(wheels, 0, 20, 10), "body outside the wheels is trapped");
		CheckLife(!DevourTrappedAmongFeet({{-5, 1, 0}, {5, 1, 0}}, 0, 0, 10), "two posts cannot trap a body");
	}
	// 大きい物ほど増える。覆える一番大きな物でも、体が一度に倍にはならない
	CheckLife(DevourReward(13) > DevourReward(1.7f) * 50, "growth does not scale with object size");
	for (float mass : {100.f, 4000.f, 120000.f}) {
		float largest = DevourBodyRadius(mass) * DevourCoverRatio;
		CheckLife(
		    DevourReward(largest) < mass * .08f && DevourReward(largest) > mass * .02f,
		    "one bite grows too much or too little");
	}
	// 坂の町: 道は勾配の上限 (16%) 以内で、地面の上を通る。石段の下の端と上の端は地面 (道と境内) につながる
	{
		const auto& d = SlopeData();
		const float u = d.unit;
		for (const auto& road : d.roads) {
			for (size_t i = 1; i < road.path.size(); ++i) {
				const Vec a = road.path[i - 1], b = road.path[i];
				const float run = Length(Vec{b.x - a.x, 0, b.z - a.z});
				CheckLife(std::abs(b.y - a.y) <= run * .16f + .01f, "slope town road is too steep");
			}
			for (size_t i = 0; i < road.path.size(); i += 5) {
				const Vec p = road.path[i];
				if (SlopeOnStairs(p, u))
					continue;
				CheckLife(std::abs(SlopeGround(p) - p.y) < .6f * u, "slope town road does not sit on the ground");
			}
		}
		for (const auto& s : d.stairs) {
			const Vec axis = Unit(Vec{s.to.x - s.from.x, 0, s.to.z - s.from.z});
			CheckLife(
			    std::abs(SlopeGround(s.from - axis * (1.5f * u)) - s.from.y) < .8f * u,
			    "slope town stairs do not start on the ground");
			CheckLife(
			    std::abs(SlopeGround(s.to + axis * (1.5f * u)) - s.to.y) < .8f * u,
			    "slope town stairs do not end on the ground");
		}
	}
	// ステージ: 開始の量で開始の大きさ、目標は大きくなる順、最初の目標でクリア、最後の目標で S ランク
	for (const auto& stage : DevourStages()) {
		CheckLife(
		    std::abs(DevourSizeCm(stage, LifeStartMass) - stage.start) < .001f &&
		        DevourRankAt(stage, LifeStartMass) == 0 && DevourRankName(stage, 0) == "D",
		    "stage start is wrong");
		int count = int(stage.goals.size());
		CheckLife(
		    DevourRankAt(stage, DevourGoalMass(stage, stage.goals[0])) == 1 &&
		        DevourRankAt(stage, DevourGoalMass(stage, stage.goals.back())) == count &&
		        DevourRankName(stage, count) == "S" && DevourRankName(stage, count - 1) == "A",
		    "stage ranks are wrong");
		CheckLife(stage.time > 0 && stage.itemTime > 0, "stage times are wrong");
	}
	CheckLife(
	    DevourStages()[0].time == 150 && DevourStages()[0].start == 5 && DevourStages()[0].goals[0] == 15 &&
	        DevourStages()[0].goals[1] == 20 && DevourStages()[0].gates[0] == 8 && DevourSizeText(15) == "15.0 cm" &&
	        DevourSizeText(12600) == "126.00 m",
	    "first stage rules are wrong");
	// 成長と剥がれは上限と開始の大きさを守る
	LifeBody body;
	body.mass = body.health = body.maxHealth = DevourMaxMass - 10;
	CheckLife(DevourGrow(body, 50) == 10 && body.mass == DevourMaxMass, "growth exceeds the devour cap");
	// 飲み込んだ量は少しずつ体へ移り、フレームの速さによらず同じ時間で全部移る
	{
		float pending = 0;
		CheckLife(
		    DevourSwallow(DevourMaxMass - 10, pending, 6) == 6 && DevourSwallow(DevourMaxMass - 10, pending, 6) == 4 &&
		        pending == 10,
		    "swallowing ignores the devour cap");
		for (int hz : {30, 60, 120}) {
			LifeBody eater;
			eater.mass = eater.health = eater.maxHealth = 1000;
			float left = 0;
			DevourSwallow(eater.mass, left, 160);
			for (int frame = 0; frame < hz / 10; ++frame)
				DevourDigest(eater, left, 1.f / float(hz));
			CheckLife(
			    eater.mass > 1000 + 160 * .35f && eater.mass < 1000 + 160 * .65f,
			    "digesting is instant or depends on the frame rate");
			for (int frame = 0; frame < hz; ++frame)
				DevourDigest(eater, left, 1.f / float(hz));
			CheckLife(
			    left == 0 && std::abs(eater.mass - 1160) < .01f && eater.health == eater.mass,
			    "digesting loses mass or never ends");
		}
	}
	// タイヤの速さは大きさの倍率に合わせて上がる
	{
		SlimeRecipe recipe;
		LifeBody tire;
		tire.mass = 5000;
		CheckLife(
		    std::abs(LifeTireDashSpeed(tire, recipe, 1, 3) - 3 * LifeTireDashSpeed(tire, recipe, 1)) < .01f,
		    "tire speed ignores the devour scale");
	}
	// 砕けるのは覆えない物のうち 1.5 倍までで、必要な量で砕ける。欠片は覆える大きさで、量は元より少ない
	for (float mass : {200.f, 20000.f}) {
		float r = DevourBodyRadius(mass) * DevourCoverRatio;
		CheckLife(
		    !DevourCanShatter(mass, r * .9f) && DevourCanShatter(mass, r * 1.4f) && !DevourCanShatter(mass, r * 1.6f),
		    "shatter size is wrong");
		CheckLife(
		    DevourCanShatter(DevourMassToShatter(r * 1.4f) * 1.01f, r * 1.4f) &&
		        !DevourCanShatter(DevourMassToShatter(r * 1.4f) * .9f, r * 1.4f),
		    "mass to shatter is wrong");
		CheckLife(
		    DevourCanCover(mass, r * 1.5f * .35f) && DevourShardShare < 1,
		    "shards cannot be eaten or are worth too much");
	}
	// 掃除機: 本体・ホース・柄・吸い口がつながった形で、上の弧の下は空いている
	CheckLife(
	    DevourInsideVacuum({DevourVacuumBodyX, 1.9f, -2}) &&
	        DevourInsideVacuum({DevourVacuumBodyX + 2.2f, 1.1f, -2.4f}) &&
	        DevourInsideVacuum({DevourVacuumMouthX + 2.5f, .5f, 6}) && !DevourInsideVacuum({0, 1, 2.5f}) &&
	        !DevourInsideVacuum({DevourVacuumMouthX + 2.5f, 3, 6}),
	    "vacuum shape is wrong");
	// 坂の町のおみこしとこま: 形 (こまの胴と軸・とがった先の外、おみこしの担ぎ棒の先と横棒の端) と、こまが壁で跳ね返る向き
	CheckLife(
	    GimmickInsideKoma({0, 2, 0}) && GimmickInsideKoma({0, 4.5f, 0}) && !GimmickInsideKoma({2.6f, .3f, 0}) &&
	        GimmickInsideMikoshi({GimmickMikoshiPoleX, .55f + GimmickMikoshiLift, 4.2f}) &&
	        GimmickInsideMikoshi({3, .55f + GimmickMikoshiLift, GimmickMikoshiCrossZ}) &&
	        !GimmickInsideMikoshi({0, .3f, 0}) && GimmickShape(GimmickKomaShape) && GimmickShape(GimmickMikoshiShape),
	    "festival shapes are wrong");
	{
		const Vec back = KomaReflect({1, 0, 0}, {-1, 0, 0}), slant = KomaReflect(Unit(Vec{1, 0, 1}), {-1, 0, 0});
		CheckLife(
		    back.x < -.99f && std::abs(slant.x + .7071f) < .01f && std::abs(slant.z - .7071f) < .01f,
		    "koma bounce is wrong");
	}
	// バネ: 上下の板の間に隙間の広いコイルがある (真ん中は空洞)
	{
		int solid = 0;
		for (int i = 0; i < 200; ++i)
			solid += DevourInsideSpring(
			    {DevourSpringCoil,
			     DevourSpringPlate + .01f + (DevourSpringHeight - 2 * DevourSpringPlate) * float(i) / 200, 0});
		CheckLife(
		    DevourInsideSpring({0, .15f, 0}) && DevourInsideSpring({0, DevourSpringHeight - .15f, 0}) &&
		        !DevourInsideSpring({0, DevourSpringHeight * .5f, 0}) && solid > 40 && solid < 130 &&
		        DevourSpringPitch > 2 * DevourSpringTube + 1,
		    "spring coil is not readable");
	}
	// 掃除機は前の小さい物だけ届き、後ろと大きい物は届かない
	CheckLife(
	    DevourVacuumReaches({}, {0, 0, 1}, {0, 0, 20}, 1000, 3) &&
	        !DevourVacuumReaches({}, {0, 0, 1}, {0, 0, -20}, 1000, 3) &&
	        !DevourVacuumReaches({}, {0, 0, 1}, {0, 0, 20}, 1000, 9) &&
	        !DevourVacuumReaches({}, {0, 0, 1}, {0, 0, 60}, 1000, 3),
	    "vacuum reach is wrong");
	// バネは溜めるほど遠く高く、どの大きさでも体より高く跳ぶ
	for (float mass : {500.f, 450000.f})
		CheckLife(
		    DevourSpringRange(mass, 1) > DevourSpringRange(mass, .5f) &&
		        DevourSpringRise(mass, DevourSpringMinPower) > DevourBodyRadius(mass) * 5,
		    "spring reach is wrong");
	// 部屋の高さ: 坂はつながっていて登れる傾きで、床は 0
	// 部屋: ベッドと机は下を通れて上にも乗れる。こたつの布団と座布団はなだらかで、そのまま登れる
	CheckLife(
	    RoomGround({0, 0, -100}) == 0 && RoomGround({-180, 1, -240}) == 0 &&
	        RoomGround({-180, 50, -240}) == RoomQuiltTop && RoomGround({235, 1, -264}) == 0 &&
	        RoomGround({235, 80, -264}) > 86,
	    "room heights are wrong");
	CheckLife(
	    RoomTop({100, 0, -264}) == 0 && RoomGround({148, 1, -264}) == 0 && RoomGround({186, 88, -264}) == RoomDeskTop,
	    "removed desk rail leaves invisible ground or honey endpoints miss the floor/desk");
	CheckLife(
	    RoomGround({-120, 0, 176}) == RoomKotatsuTop && RoomGround({-238, 0, 100}) == 0 &&
	        RoomGround({-200, 0, 100}) > 0 && RoomGround({-200, 0, 100}) < RoomKotatsuTop &&
	        RoomTop({-180, 0, -240}) == RoomQuiltTop,
	    "kotatsu quilt is not a hill");
	for (const auto& s : RoomSurfaces) {
		if (s.hill > 0 && s.base == 0)
			CheckLife(s.h0 / s.hill < .6f, "room hill is too steep");
		else if (s.h0 != s.h1)
			CheckLife(std::abs(s.h1 - s.h0) / (s.foot.x1 - s.foot.x0) < .6f, "room ramp is too steep");
	}
	// ベッドの下の収納ケースは開始の大きさでは跳べず、ケースの目標の大きさで跳べる。階段はその大きさで 1 段ずつ登れる
	{
		const auto& room = DevourStages()[0];
		CheckLife(
		    DevourStepHeight(LifeStartMass) < RoomCaseHeight &&
		        DevourStepHeight(DevourGoalMass(room, room.gates[0])) > RoomCaseHeight &&
		        RoomStairRise < RoomCaseHeight,
		    "step hop does not gate the bed");
		CheckLife(
		    RoomGround({(RoomExitX0 - 60) * .5f, 0, -186}) == RoomCaseHeight && RoomTop({-180, 0, -170}) == RoomBedTop,
		    "bed stairs or cases are wrong");
	}
	// 体に対して小さい物は価値が下がり、大きい物は満額。基準が 0 なら下げない
	CheckLife(
	    DevourFoodValue(1000, 5, .35f) == 1 && DevourFoodValue(1000, 7, .35f) > 1.5f &&
	        DevourFoodValue(1000, 1, .35f) < .3f && DevourFoodValue(1000, .01f, .35f) == .1f &&
	        DevourFoodValue(1000, .01f, 0) == 1,
	    "food value is wrong");
	// 限界ギリギリの物は大きく育つが重く、飲めない物へ速くぶつかると縮む。ゆっくりなら何も失わない
	CheckLife(
	    DevourHeavyTime(1000, 3) == 0 && DevourHeavyTime(1000, 7.5f) > 1 && DevourBumpImpact(1, 10) == 0 &&
	        DevourBumpImpact(10, 10) == 1,
	    "heavy or bump rule is wrong");
	CheckLife(
	    DevourBumpLoss(LifeStartMass, 1) == 0 && std::abs(DevourBumpLoss(1000, 1) - 100) < .01f &&
	        DevourBumpPops(1) == 5 && DevourBumpStun(1) > DevourBumpStun(0),
	    "bump loss is wrong");
	// 大きい物ほど大きく口を開ける
	CheckLife(
	    DevourMouthScale(1000, 7) > DevourMouthScale(1000, 2) && DevourMouthScale(1000, 7) < 1.4f,
	    "mouth scale is wrong");
	// 大きい物ほど時間をかけて飲み込み、後から飲んだ物に埋もれるほど中心へ沈む
	CheckLife(
	    DevourBiteTime(1000, 1) < DevourBiteTime(1000, 7) && DevourBiteTime(1000, 7) < .6f &&
	        DevourMealDepth(0) > .9f && DevourMealDepth(.3f) < DevourMealDepth(.1f) && DevourMealDepth(5) >= .3f,
	    "bite time or meal depth is wrong");
	// 飲み込みの重さは数か増えた割合で上がり、つぶれは重いほど大きく、揺れて収まる
	CheckLife(
	    DevourGulpWeight(1, 1, 1000) == .2f && DevourGulpWeight(5, 1, 1000) == 1 && DevourGulpWeight(1, 160, 1000) == 1,
	    "gulp weight ignores the count or the share");
	CheckLife(
	    DevourSquash(.07f, 1) > DevourSquash(.07f, .2f) && DevourSquash(.07f, 1) < .4f && DevourSquash(0, 1) == 0 &&
	        DevourSquash(.3f, 1) < 0 && DevourSquash(.7f, 1) == 0,
	    "squash does not hit, rebound and settle");
	CheckLife(
	    DevourShed(LifeStartMass, 20) == 0 && DevourShed(1000, 10) > 10 &&
	        1000 - DevourShed(1000, 5000) == LifeStartMass,
	    "shedding shrinks below the start size");
	// 吸収のアニメーション: 塊とキー
	{
		const auto anim = DevourDefaultAnimation();
		CheckLife(
		    anim.keys.size() >= 3 && anim.keys.front().time == 0 &&
		        std::abs(anim.keys.back().time - DevourPounceTime) < 1e-4f,
		    "devour animation does not span the pounce");
		for (const auto& key : anim.keys)
			CheckLife(key.blobs.size() == anim.names.size(), "devour key has the wrong blob count");
		// キーの上ではそのキーの値、キーの間ではなめらかに変わる (急に飛ばない)
		auto at0 = DevourSampleBlobs(anim, anim.keys[2].time);
		CheckLife(Length(at0[0].at - anim.keys[2].blobs[0].at) < 1e-4f, "sampling a key does not return the key");
		for (float t = 0; t < DevourPounceTime; t += .01f) {
			auto a = DevourSampleBlobs(anim, t), b = DevourSampleBlobs(anim, t + .001f);
			for (size_t i = 0; i < a.size(); ++i)
				CheckLife(
				    Length(a[i].at - b[i].at) < .05f && Length(a[i].size - b[i].size) < .05f,
				    "devour animation jumps between keys");
		}
		// 粒子の割り当て: 全部の点がどれかの塊の中に入り、体の量は始めと終わりで普段の体と同じ
		std::vector<Vec> rest;
		for (uint32_t i = 1; rest.size() < 600; ++i) {
			Vec p{
			    (Engine::FluidShape::Halton(i, 2) * 2 - 1) * 2.55f, Engine::FluidShape::Halton(i, 3) * 1.8f,
			    (Engine::FluidShape::Halton(i, 5) * 2 - 1) * 2.55f};
			if (p.x * p.x / 6.5025f + p.y * p.y / 3.24f + p.z * p.z / 6.5025f <= 1)
				rest.push_back(p);
		}
		auto rank = DevourRanks(rest);
		std::vector<Vec> pose;
		// 全部の点がどれかの塊の中に入る (アメーバは仮足・波・傾きの分の箱の中)
		// (後ろの粒子は少し前の時間の形へ寄るので、今と少し前の両方の塊で確かめる)
		for (float t : {0.f, DevourWindup + DevourLeap * .5f, DevourLandAt, DevourCoverEnd}) {
			DevourPose(anim, t, rest, rank, pose);
			auto blobs = DevourSampleBlobs(anim, t);
			auto late = DevourSampleBlobs(anim, std::max(0.f, t - DevourFollowLag));
			for (size_t i = 0; i < late.size(); ++i)
				if (late[i].kind == DevourBlobKind::Gulp && blobs[i].kind == DevourBlobKind::Gulp)
					blobs.push_back(late[i]);
			for (const auto& p : pose) {
				bool inside = p.y <= .031f;
				// 大口は今と少し前の箱を合わせた範囲 (2 つの間の位置もとる)
				for (size_t i = 0; i < late.size(); ++i)
					if (late[i].kind == DevourBlobKind::Gulp && blobs[i].kind == DevourBlobKind::Gulp) {
						auto box = [](const DevourBlob& b, Vec& lo, Vec& hi) {
							float g = (1 + DevourGulpFlare) * (1 + b.wave) * (1 + .8f * b.wave);
							lo = {b.at.x - b.size.x * (g + b.twist), b.at.y - b.size.y * g, b.at.z - b.size.z};
							hi = {b.at.x + b.size.x * (g + b.twist), b.at.y + b.size.y * g, b.at.z + b.size.z * 1.35f};
						};
						Vec lo0, hi0, lo1, hi1;
						box(blobs[i], lo0, hi0);
						box(late[i], lo1, hi1);
						inside |= p.x >= std::min(lo0.x, lo1.x) - .01f && p.x <= std::max(hi0.x, hi1.x) + .01f &&
						          p.y >= std::min(lo0.y, lo1.y) - .01f && p.y <= std::max(hi0.y, hi1.y) + .01f &&
						          p.z >= std::min(lo0.z, lo1.z) - .01f && p.z <= std::max(hi0.z, hi1.z) + .01f;
					}
				for (const auto& b : blobs) {
					Vec d = p - b.at;
					if (b.kind == DevourBlobKind::Lump) {
						d = {d.x / b.size.x, d.y / b.size.y, d.z / b.size.z};
						inside |= Length(d) <= 1.01f;
					} else if (b.kind == DevourBlobKind::Tail)
						inside |= std::abs(d.x) <= b.size.x + 2 * b.wave + .01f && std::abs(d.y) <= b.size.y + .01f &&
						          std::abs(d.z) <= b.size.z + .01f;
					else if (b.kind == DevourBlobKind::Gulp)
						inside |= std::abs(d.x) <=
						              b.size.x * ((1 + DevourGulpFlare) * (1 + b.wave) * (1 + .8f * b.wave) + b.twist) +
						                  .01f &&
						          std::abs(d.y) <=
						              b.size.y * (1 + DevourGulpFlare) * (1 + b.wave) * (1 + .8f * b.wave) + .01f &&
						          d.z >= -b.size.z - .01f && d.z <= b.size.z * 1.35f + .01f;
					else if (b.kind == DevourBlobKind::Amoeba) {
						float r = (1 + 1.25f * b.reach) * (1 + b.wave) + .01f;
						inside |= std::abs(d.x) <= b.size.x * r && std::abs(d.y) <= b.size.y + .01f &&
						          std::abs(d.z) <= b.size.z * (r + .5f * b.curl);
					} else
						inside |= std::abs(d.x) <= b.size.x * (1 + .5f * b.reach + b.wave * 2) + .01f &&
						          std::abs(d.y) <= b.size.y * (1 + .5f * b.reach + b.wave * 2) + .01f &&
						          d.z >= -b.size.z - b.wave - .01f && d.z <= b.size.z * 1.25f + b.reach + b.wave + .01f;
				}
				CheckLife(inside, "devour particle is outside every blob");
			}
		}
		// 体はちぎれない: どの時間でも、各点のいちばん近い点までの距離が普段の体の 2.5 倍を超えない (離れた粒が無い)
		{
			auto gap = [&](const std::vector<Vec>& points) {
				float worst = 0;
				for (size_t i = 0; i < points.size(); ++i) {
					float nearest = 1e9f;
					for (size_t j = 0; j < points.size(); ++j)
						if (i != j)
							nearest = std::min(nearest, Length(points[i] - points[j]));
					worst = std::max(worst, nearest);
				}
				return worst;
			};
			DevourPose(anim, 0, rest, rank, pose);
			float base = gap(pose);
			for (float t = 0; t <= DevourPounceTime; t += DevourPounceTime / 12) {
				DevourPose(anim, t, rest, rank, pose);
				CheckLife(gap(pose) < base * 2.5f, "devour body tears apart");
			}
		}
		// 口: 飛び込んだ時は体と同じくらい大きく開いて中が空き (前の方の点は軸から離れる)、後ろは尾のように細い。
		// 包み終えると唇が巻き込んで口が小さくなる
		{
			auto mouth = [&](float t, float& hole, float& rim, float& tail) {
				DevourPose(anim, t, rest, rank, pose);
				auto blobs = DevourSampleBlobs(anim, t);
				const auto& b = blobs[0];
				hole = 1e9f;
				rim = 0;
				tail = 0;
				for (const auto& p : pose) {
					Vec d = p - b.at;
					float u = (d.z / b.size.z + 1) * .5f,
					      r = std::sqrt(d.x * d.x / (b.size.x * b.size.x) + d.y * d.y / (b.size.y * b.size.y));
					if (u > .85f && p.y > .05f) {
						hole = std::min(hole, r);
						rim = std::max(rim, r);
					}
					if (u < .15f)
						tail = std::max(tail, std::abs(d.x) / b.size.x);
				}
			};
			float hole, rim, tail;
			mouth(DevourLandAt, hole, rim, tail);
			CheckLife(
			    anim.keys.size() > 2 && DevourSampleBlobs(anim, DevourLandAt)[0].kind == DevourBlobKind::Gulp,
			    "default animation has no gaping mouth");
			CheckLife(hole > .35f, "mouth is not open at landing");
			CheckLife(rim > .9f && tail < rim * .55f, "body does not flow back from a wide mouth");
			float closedHole, closedRim, closedTail;
			mouth(DevourCoverEnd, closedHole, closedRim, closedTail);
			(void)closedHole;
			(void)closedTail;
			CheckLife(closedRim < rim * .8f, "mouth lips do not curl in to close");
			// 口の周りだけ形を保ち、胴体は普段の液体のように柔らかい。溜めと満足の終わりは全身が柔らかい
			CheckLife(
			    DevourStiffness(DevourLandAt, 1) > 3 * DevourStiffness(DevourLandAt, 0) &&
			        DevourStiffness(DevourLandAt, 0) <= DevourBodyStiffness + .01f,
			    "devour mouth is not firmer than its liquid body");
			{
				std::vector<float> wall;
				DevourPose(anim, DevourLandAt, rest, rank, pose, 0, &wall);
				size_t firm = 0, softTail = 0, tailCount = 0;
				for (size_t i = 0; i < rest.size(); ++i) {
					firm += wall[i] > .9f;
					if (rank[i] < .08f) {
						++tailCount;
						softTail += wall[i] < .2f;
					}
				}
				CheckLife(
				    firm > rest.size() / 3 && softTail == tailCount,
				    "open mouth walls are not firm while the tail stays liquid");
				DevourPose(anim, 0, rest, rank, pose, 0, &wall);
				float most = 0;
				for (float w : wall)
					most = std::max(most, w);
				DevourPose(anim, DevourPounceTime, rest, rank, pose, 0, &wall);
				for (float w : wall)
					most = std::max(most, w);
				CheckLife(most < .01f, "devour body is stiff outside the gaping mouth");
			}
			// 普段の液体から形へは、今の粒子の位置からゆっくり寄せる (飛びかかりの最初に形へはまらない)
			CheckLife(
			    DevourFormBlend(0) < 1e-4f && DevourFormBlend(DevourWindup) < .4f &&
			        DevourFormBlend(DevourLandAt) > .999f,
			    "devour pose snaps the liquid into shape");
			// 口の周りの壁には、どの向きにも同じくらいの粒子がある (左右や上が薄くなって穴が開かない)
			{
				DevourPose(anim, DevourLandAt, rest, rank, pose);
				auto blobs = DevourSampleBlobs(anim, DevourLandAt);
				const auto& b = blobs[0];
				std::array<int, 6> sector{};
				for (const auto& p : pose) {
					Vec d = p - b.at;
					if (d.z < .75f * b.size.z || d.y < 0)
						continue;
					float angle = std::atan2(d.y / b.size.y, d.x / b.size.x);
					++sector[size_t(std::clamp(int(angle / 3.1415927f * 6), 0, 5))];
				}
				int least = *std::min_element(sector.begin(), sector.end()),
				    most = *std::max_element(sector.begin(), sector.end());
				CheckLife(
				    least > 0 && float(least) > .6f * float(most),
				    "mouth wall particles bunch up and leave thin holes");
			}
			// 口を開けている間も、後ろ側は底を地面に着けている (浮いた管にならない)
			{
				DevourPose(anim, DevourLandAt, rest, rank, pose);
				float low = 1e9f;
				for (size_t i = 0; i < rest.size(); ++i)
					if (rank[i] < .3f)
						low = std::min(low, pose[i].y);
				CheckLife(low < .12f, "rear of the gaping body floats above the ground");
			}
			CheckLife(std::abs(DevourGulp(0, .5f, 0).volume - 1) < .02f, "closed mouth is not an ellipsoid volume");
		}
		// 最後は普段の体に戻る (全部の粒子が最初の塊へ)
		{
			auto blobs = DevourSampleBlobs(anim, DevourPounceTime);
			auto start = DevourBlobStarts(blobs);
			size_t inBody = 0;
			for (size_t i = 0; i < rest.size(); ++i)
				inBody += DevourBlobOf(rank[i], start) == 0;
			CheckLife(inBody >= rest.size() - 2, "body does not swallow everything at the end");
		}
		CheckLife(
		    std::abs(DevourVolume(anim.keys.front().blobs) / DevourBodyVolume - 1) < .05f &&
		        std::abs(DevourVolume(anim.keys.back().blobs) / DevourBodyVolume - 1) < .05f,
		    "devour animation does not start and end at the body volume");
		// 後ろの点は前の塊へ行かない (塊の並び順が後ろ → 前)
		DevourPose(anim, DevourLandAt, rest, rank, pose);
		size_t back = 0, front = 0;
		for (size_t i = 0; i < rest.size(); ++i) {
			if (rank[i] < .2f && pose[i].z < 0)
				++back;
			if (rank[i] > .97f && pose[i].z > .8f)
				++front;
		}
		CheckLife(back > 0 && front > 0, "devour particles are not assigned back to front");
		// キーを足す・塊を足して消す
		auto edit = anim;
		int key = DevourEnsureKey(edit, .2f);
		CheckLife(
		    edit.keys.size() == anim.keys.size() + 1 && std::abs(edit.keys[size_t(key)].time - .2f) < 1e-5f &&
		        DevourEnsureKey(edit, .2f) == key,
		    "adding a key failed");
		const size_t blobCount = edit.names.size();
		DevourAddBlob(edit, "しっぽ", {});
		CheckLife(
		    edit.names.size() == blobCount + 1 && edit.keys[0].blobs.size() == blobCount + 1, "adding a blob failed");
		DevourRemoveBlob(edit, 0);
		CheckLife(
		    edit.names.size() == blobCount && edit.names.back() == "しっぽ" &&
		        edit.keys.back().blobs.size() == blobCount,
		    "removing a blob failed");
	}
	CheckLife(
	    DevourLeapProgress(DevourWindup) == 0 && DevourLeapProgress(DevourCoverEnd) > .999f &&
	        DevourLeapProgress(DevourLandAt) > .8f && DevourLeapProgress(DevourWindup + DevourLeap * .5f) > .45f,
	    "leap does not burst out and stop on the target");
	CheckLife(DevourPounceTime < .85f, "pounce is too slow to chain");
	puts("PASS devour: cover/sink sizes, growth per bite, tiers and time bonus, caps and shape phases");
}
// 部屋のギミック: 形の体積・だるま落としの狙い・ボウリングのピン・道のたどり方・家具の上の面
void TestGimmick() {
	// チュートリアルの場所: 開始の位置はベッドの下、収納ケースの上・外の床・ベッドの上は外
	CheckLife(
	    RoomUnderBed({-200, 1, -245}) && !RoomUnderBed({-200, 9.6f, -186}) && !RoomUnderBed({-66, 9.6f, -240}) &&
	        !RoomUnderBed({-200, 1, -150}) && !RoomUnderBed({-200, 58, -245}),
	    "tutorial area is the floor under the bed");
	// 体の中の物を集める芯は、散らした先も形の中にある (物が形からはみ出して形を崩さない)
	for (int shape = GimmickBallShape; shape <= GimmickHeliShape; ++shape) {
		const auto core = GimmickShapeCore(shape);
		const float d = core.thin * GimmickMealSpread;
		for (Vec dir : {Vec{1, 0, 0}, Vec{-1, 0, 0}, Vec{0, 1, 0}, Vec{0, -1, 0}, Vec{0, 0, 1}, Vec{0, 0, -1}})
			CheckLife(GimmickInside(shape, core.center + dir * d), "gimmick meal core stays inside the shape");
	}
	// 形は普段の体と同じくらいの体積 (粒子の数は決まっているので、大きすぎると表面が途切れ、小さすぎると詰まる)
	const float body = 4.18879f * 2.55f * 1.8f * 2.55f;
	for (int shape = GimmickBallShape; shape <= GimmickHeliShape; ++shape) {
		const auto box = GimmickShapeBounds(shape);
		int inside = 0;
		const int n = 40;
		for (int i = 0; i < n; ++i)
			for (int j = 0; j < n; ++j)
				for (int k = 0; k < n; ++k) {
					Vec p{(-1 + 2 * (i + .5f) / n) * box.x, (j + .5f) / n * box.y, (-1 + 2 * (k + .5f) / n) * box.z};
					if (GimmickInside(shape, p))
						++inside;
				}
		const float volume = float(inside) / float(n * n * n) * 8 * box.x * box.y * box.z * .5f;
		CheckLife(volume > body * .45f && volume < body * 1.4f, "gimmick shape volume is far from the body volume");
	}
	// ヘリコプター: 回転翼の先は軸の周りを回り (高さは変わらない)、胴は回らない。高い所から落ち始めたときだけなる
	{
		GimmickPose pose;
		pose.spin = 1.5708f;
		Vec tip = GimmickPosePoint(GimmickHeliShape, {0, GimmickRotorY, GimmickRotorReach * .9f}, pose),
		    hull = GimmickPosePoint(GimmickHeliShape, {0, 2, 1}, pose);
		CheckLife(
		    std::abs(tip.y - GimmickRotorY) < 1e-3f && std::abs(tip.x) > GimmickRotorReach * .85f &&
		        Length(hull - Vec{0, 2, 1}) < 1e-3f,
		    "helicopter rotor does not spin about its mast");
		// こぼれた液体: 蜂蜜とのりは机の高さをゆっくり (数秒) 落ち、ジュースは 1 秒もかからない。粘性は前後の粒の速さへ寄せる
		CheckLife(
		    SpillFallTime(SpillParamsOf(SpillKind::Honey), 86.4f) > 7 &&
		        SpillFallTime(SpillParamsOf(SpillKind::Glue), 86.4f) >
		            SpillFallTime(SpillParamsOf(SpillKind::Honey), 86.4f) &&
		        SpillFallTime(SpillParamsOf(SpillKind::Juice), 86.4f) < 1.6f,
		    "spill viscosity does not change the fall");
		CheckLife(
		    std::abs(SpillViscous(SpillParamsOf(SpillKind::Honey), 0, 5, 1) - 5) < .01f &&
		        SpillViscous(SpillParamsOf(SpillKind::Juice), 0, 5, .1f) < .3f,
		    "spill viscosity does not pull drops together");
		CheckLife(
		    GimmickHeliStarts(30, 1, -5, false) && !GimmickHeliStarts(5, 1, -5, false) &&
		        !GimmickHeliStarts(30, 1, -5, true) && !GimmickHeliStarts(30, 1, 2, false),
		    "helicopter starts at the wrong time");
	}
	// 形の姿勢: 転がっても大きさは変わらず、ドミノは前へ倒れる
	CheckLife(
	    std::abs(
	        Length(
	            GimmickPosePoint(GimmickBallShape, {0, 2 * GimmickBallRadius, 0}, {3.1415927f}) -
	            Vec{0, GimmickBallRadius, 0}) -
	        GimmickBallRadius) < .01f,
	    "rolling ball changes size");
	{
		GimmickPose pose;
		pose.tip = 1.5708f;
		Vec top = GimmickPosePoint(GimmickDominoShape, {0, GimmickDominoHeight, 0}, pose);
		CheckLife(top.z > GimmickDominoHeight * .9f && top.y < 2, "domino does not fall forward");
	}
	// 狙いは上下に往復し、一番下は胴の最初の輪、一番上は頭
	CheckLife(
	    GimmickAim(0) == 0 && std::abs(GimmickAim(GimmickAimPeriod * .5f) - 1) < 1e-4f &&
	        GimmickAim(GimmickAimPeriod * .25f) > .45f,
	    "aim does not sweep up and down");
	CheckLife(
	    GimmickAimTarget(0, 5) == 0 && GimmickAimTarget(1, 5) == 5 && GimmickAimTarget(1, 1) == 1 &&
	        GimmickAimTarget(.2f, 0) == 0,
	    "aim targets the wrong piece");
	// ボウリング: 真ん中を通せばストライク、端を通すと少ししか倒れない
	{
		std::vector<Vec> pins;
		const float spacing = 9.6f, pinR = 3.1f, ball = 5;
		for (int row = 0; row < 4; ++row)
			for (int k = 0; k <= row; ++k)
				pins.push_back({float(row) * spacing, 0, (float(k) - float(row) * .5f) * 7.68f});
		auto count = [&](float lateral) {
			int n = 0;
			for (bool d : GimmickPinsDown(pins, lateral, ball, pinR, spacing))
				n += d ? 1 : 0;
			return n;
		};
		CheckLife(count(0) == 10, "center hit is not a strike");
		CheckLife(count(13) < 5, "edge hit knocks too many pins");
		CheckLife(count(30) == 0, "a miss knocks pins");
	}
	// 道: 真上へ登る区間でも、水平の向きは前後の区間から取る
	{
		std::vector<Vec> path{{0, 0, 0}, {0, 0, 10}, {0, 20, 10}, {0, 20, 20}};
		CheckLife(std::abs(GimmickPathLength(path) - 40) < 1e-4f, "path length");
		Vec d;
		Vec mid = GimmickPathPoint(path, 20, &d);
		CheckLife(std::abs(mid.y - 10) < 1e-4f && d.y > .99f, "path point on the wall");
		Vec h = GimmickPathHeading(path, 20);
		CheckLife(std::abs(h.z - 1) < 1e-4f && std::abs(h.y) < 1e-4f, "heading on the wall is not horizontal");
		CheckLife(std::abs(GimmickPathPoint(path, 99).y - 20) < 1e-4f, "path end");
	}
	// 本棚とおもちゃ箱の上に乗れる (下にいる間は床)
	CheckLife(
	    std::abs(RoomGround({282, RoomShelfTop + 1, -60}) - RoomShelfTop) < .01f && RoomGround({282, 1, -60}) < .01f,
	    "bookshelf top");
	CheckLife(
	    std::abs(RoomGround({-232, RoomToyboxTop + 1, -20}) - RoomToyboxTop) < .01f &&
	        RoomGround({-232, 1, -20}) < .01f,
	    "toybox top");
	CheckLife(
	    GimmickSameColor(.92f, .28f, .24f, .92f, .28f, .24f) && !GimmickSameColor(.92f, .28f, .24f, .3f, .55f, .92f),
	    "paint color match");
	puts(
	    "PASS gimmick: shape volumes, poses, daruma aim, bowling pins, paths over furniture, furniture tops, paint colors");
}
