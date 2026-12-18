// DevourBattleUpdate.cpp
// チャレンジの毎フレームの更新 (始まりの演出・操作・時間切れ)。
#include "DevourBattleShared.h"
#include <chrono>
#include <filesystem>
#include <fstream>

namespace Game {

namespace {
// 確認用 (--shot-perf): 1 秒ごとに、弾の数 (最大)・チャレンジの更新全体と弾の更新の CPU の時間 (平均と最大 ms) を
// tests/out/shot-perf.txt に書く (弾の上限を上げたときの重さを測る)
struct ShotPerf {
	bool on = false;
	std::ofstream out;
	int second = -1, frames = 0, shotsMax = 0;
	double updateSum = 0, updateMax = 0, shotSum = 0, shotMax = 0;
	std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
	void Add(double updateMs, double shotMs, int shots) {
		const int now = int(std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count());
		if (now != second) {
			if (frames > 0) {
				if (!out.is_open()) {
					std::filesystem::create_directories("tests/out");
					out.open("tests/out/shot-perf.txt");
				}
				out << second << "s shots=" << shotsMax << " update_avg=" << updateSum / frames
				    << " update_max=" << updateMax << " shot_avg=" << shotSum / frames << " shot_max=" << shotMax
				    << '\n';
				out.flush();
			}
			second = now;
			frames = shotsMax = 0;
			updateSum = updateMax = shotSum = shotMax = 0;
		}
		++frames;
		shotsMax = std::max(shotsMax, shots);
		updateSum += updateMs;
		updateMax = std::max(updateMax, updateMs);
		shotSum += shotMs;
		shotMax = std::max(shotMax, shotMs);
	}
};
ShotPerf& TheShotPerf() {
	static ShotPerf p{HasArg(L"--shot-perf")};
	return p;
}
double MsSince(std::chrono::steady_clock::time_point t) {
	return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
}
} // namespace

// 戦闘の毎フレームの更新
void ChronoSystem::UpdateDevourBattle(entt::registry& r, Player& p, GameContext& ctx) {
	auto& perf = TheShotPerf();
	const auto perfStart = std::chrono::steady_clock::now();
	double perfShot = 0;
	// スコープを抜けるときに弾の処理にかかった時間を記録する (RAII)
	struct PerfEnd {
		ShotPerf& perf;
		std::chrono::steady_clock::time_point start;
		double& shot;
		const std::vector<BattleShot>& shots;
		~PerfEnd() {
			if (perf.on)
				perf.Add(MsSince(start), shot, int(shots.size()));
		}
	} perfEnd{perf, perfStart, perfShot, battle_.shots};
	auto& b = battle_;
	auto& body = life_.bodies[0];
	auto& ink = r.get<InkPlayer>(player_);
	const auto& stage = CurrentDevourStage();
	const float dt = std::clamp(ctx.dt, 0.f, .05f);
	b.frameDt = dt;
	++battleFrame_;
	// (ヒットストップや説明で抜ける前に測る)
	TickChallengeLog(dt, ctx.input ? ctx.input->FrameIndex() : 0);
	if (lifeHitStop_ > 0) {
		lifeHitStop_ -= dt;
		ctx.renderer->SetWorldFrozen(true);
		InkCamera(r, p, ctx);
		return;
	}
	// 積み木クラッシャーの最初の説明: 読んでいる間はチャレンジの時計も世界も止める (一度だけ)
	if (coach_.hint == HintBlocks) {
		ctx.renderer->SetWorldFrozen(true);
		Engine::WindowDX::SetCursorVisible(false);
		auto* in = Engine::Input::GetInstance();
		const bool pressed = UI::Pressed(DIK_RETURN) || UI::Pressed(DIK_SPACE) || UI::PadPressed(XINPUT_GAMEPAD_A) ||
		                     (in && in->IsMouseTrigger(0));
		TickCoach(dt, 1, pressed);
		InkCamera(r, p, ctx);
		return;
	}
	ctx.renderer->SetWorldFrozen(false);
	// デバッグ実験室: 積み木を戻す・キーの操作 (ギミックの場所へ移ったら、このフレームは終わり)
	if (LabActive() && TickLab(r, ctx, dt))
		return;
	Engine::WindowDX::SetCursorVisible(b.phase == BattleStep::Craft);
	// 変形武器を作る画面 (決めたら始まりの演出へ)
	if (b.phase == BattleStep::Craft) {
		UpdateWeaponCraft(ctx, dt);
		if (b.phase == BattleStep::Craft)
			TickCraftPreview(ctx, dt);
	}
	CraftScreenOpen() = b.phase == BattleStep::Craft;
	life_.age += dt;
	b.messageAge = std::max(0.f, b.messageAge - dt);
	const bool autoPlay = HasArg(L"--devour-battle-auto");
	const float R = DevourBodyRadius(body.mass), unit = battle_.unit;
	// カメラ
	if (ctx.input && b.phase != BattleStep::Over && b.phase != BattleStep::Craft) {
		float y, x;
		Controls::Look(dt, y, x);
		yaw_ += ctx.input->GetMouseDeltaX() * Controls::MouseLook() + y;
		pitch_ = std::clamp(pitch_ + ctx.input->GetMouseDeltaY() * Controls::MouseLook() + x, -.7f, .85f);
	}
	// 始まりの演出
	if (b.phase == BattleStep::Intro) {
		b.intro += dt;
		if (b.intro >= ChallengeIntro) {
			b.phase = BattleStep::Fight;
			b.message = ChallengeOf(b.challenge).goal;
			b.messageAge = 2.5f;
			// (初めてなら、遊び方の説明を出してから始める。説明に遊び方も書くので、知らせは出さない)
			if (b.challenge == ChallengeKind::Blocks && !b.matrix.active && !b.impactCheck && !weaponCheck_.active &&
			    TutorialHintWanted(HintBlocks)) {
				OpenCoach(HintBlocks);
				b.messageAge = 0;
			}
		}
	}
	b.comboClock = std::max(0.f, b.comboClock - dt);
	if (b.comboClock <= 0)
		b.combo = 0;
	for (auto& m : b.impactMemo)
		m.left -= dt;
	b.impactMemo.erase(
	    std::remove_if(b.impactMemo.begin(), b.impactMemo.end(), [](const BattleImpactMemo& m) { return m.left <= 0; }),
	    b.impactMemo.end());
	// 移動 (突進の間は向きに進む)
	V move{};
	// 完全版 飛行機: いつも宙に浮いている (上下は戦う間だけ動かせる)
	const bool planeFlying = WeaponsActive() && b.weapon.special == KitPlane;
	if (b.phase != BattleStep::Fight)
		b.flyClimb = 0;
	if (b.phase == BattleStep::Fight) {
		// (リモコンで時計が止まっている間は、チャレンジの時間が進まない)
		if (b.timeStop > 0)
			b.timeStop -= dt;
		else
			b.clock += dt;
		b.cooldown = std::max(0.f, b.cooldown - dt);
		b.guard = std::max(0.f, b.guard - dt);
		// 自分を強くする効き目: 時間が来たら切れる
		b.fluff = std::max(0.f, b.fluff - dt);
		b.snack = std::max(0.f, b.snack - dt);
		b.regen = std::max(0.f, b.regen - dt);
		V input{};
		Controls::Move(input.x, input.z);
		if (autoPlay) {
			input = {std::sin(life_.age * .7f), 0, .3f * std::cos(life_.age * .5f)};
			// 衛星 (体のまわりでしか当たらない撃ち方)・完全版 ドラゴンの炎 (近くまでしか届かない): 一番近い相手へ近づく
			BattleTarget close;
			if (WeaponsActive() &&
			    (FusePatternOf(b.weapon.lv) == FusePattern::Orbit || b.weapon.special == KitDragon) &&
			    NearestBattleTarget(body.at, 1e9f, close)) {
				V to = close.at - body.at;
				to.y = 0;
				to = Unit(to);
				input = {
				    to.x * std::cos(yaw_) - to.z * std::sin(yaw_), 0, to.x * std::sin(yaw_) + to.z * std::cos(yaw_)};
			}
		}
		// 確認用 (--challenge-matrix): 全部の能力 x チャレンジの実測。歩く向きも実測が決める
		if (b.matrix.active)
			TickChallengeMatrix(ctx, dt, input);
		// 確認用 (--weapon-check): 全部の変形武器の撃ち方を撃って確かめる
		if (weaponCheck_.active && WeaponsActive())
			TickWeaponCheck(ctx, dt, input);
		V wish{
		    input.x * std::cos(yaw_) + input.z * std::sin(yaw_), 0,
		    -input.x * std::sin(yaw_) + input.z * std::cos(yaw_)};
		// 速さは普段の移動と同じ (配合と大きさで決まり、加速と減速もある)
		// (変形武器の体の特徴: 速い・転がるで速く、重いで少し遅く)
		float walk = life_.recipe.Speed() * LifeTravelScale(body) * DevourSpeedScale(body.mass) * WeaponMoveScale();
		// 完全版 飛行機: 速く動く
		if (planeFlying)
			walk *= KitPlaneSpeed;
		// 絵の具の床の上では速い
		for (const auto& pl : b.placed)
			if (pl.kind == BattleAction::Paint) {
				V d = body.at - pl.at;
				d.y = 0;
				if (Length(d) < pl.radius) {
					walk *= BattlePaintBoost;
					break;
				}
			}
		const bool dashing =
		    b.abilityLeft > 0 && DashAction(b.ability) && !(b.ability == BattleAction::Kei && b.abilityAge > kKeiJump);
		if (dashing) {
			b.velocity = b.dashDir * (walk * BattleDashBoost(b.ability));
			body.forward = b.dashDir;
		} else
			b.velocity = LifeMoveVelocity(
			    b.velocity, wish, life_.recipe, true, dt,
			    walk / std::max(.01f, life_.recipe.Speed()) * (b.toolShape == GimmickKomaShape ? .7f : 1.f));
		// 狙って使う形 (盾・ハンマー・剣・水鉄砲・掃除機) の間は、狙っている向き (カメラ) を向く
		const int t = b.toolShape;
		if (!dashing &&
		    (t == BattleShieldShape || t == BattleHammerShape || t == BattleSwordShape || t == GimmickGunShape ||
		     t == BattleVacuumShape || t == BattleShogiShape || t == BattleEraserShape))
			body.forward = Forward(yaw_, 0);
		// 完全版 飛行機: ホバリングなので前へ進み続けない。いつもカメラの向き (撃つ向き) を向き、横や後ろへも動ける
		else if (!dashing && planeFlying)
			body.forward = LifeWeaponFacing(body.forward, Forward(yaw_, 0), dt);
		// 変形武器: 移動の向きへなめらかに回る (撃つ向きは体の向き。一瞬で向きを変えると、大きな形がガクッと回る)
		else if (!dashing && WeaponsActive() && Length(wish) > .1f)
			body.forward = LifeWeaponFacing(body.forward, Unit(wish), dt);
		else if (!dashing && Length(wish) > .1f)
			body.forward = Unit(wish);
		// 完全版 飛行機: Space / A で上がり、Shift・C / LB で下がる (確認用の自動操作では 4 unit の高さまで上がる)
		if (planeFlying) {
			float rise = (Controls::FlyUp() ? 1.f : 0.f) - (Controls::FlyDown() ? 1.f : 0.f);
			if (autoPlay)
				rise = b.flyAlt < unit * 4 ? 1.f : 0.f;
			b.flyClimb += (rise * unit * KitPlaneClimb - b.flyClimb) * std::min(1.f, dt * 8);
		}
		// 使う (押し続けると待ち時間ごとに使う)
		bool fire = Controls::MorphAttack();
		if (autoPlay) {
			// 確認用の自動操作: 一番近い相手を向く
			BattleTarget nearest;
			const bool found = NearestBattleTarget(body.at, 1e9f, nearest);
			if (found) {
				V d = nearest.at - body.at;
				yaw_ = std::atan2(d.x, d.z);
				// (変形武器は体の向きへ撃つので、体も相手へ向ける)
				d.y = 0;
				if (WeaponsActive() && Length(d) > .01f)
					body.forward = Unit(d);
			}
			fire = true;
			// (連打で出す撃ち方は、押す・離すをくり返す)
			if (WeaponsActive() && !KitOwnShot(b.weapon.special) && FusePatternTap(FusePatternOf(b.weapon.lv)))
				fire = fire && std::fmod(b.clock, .3f) < .15f;
		}
		// 確認用 (--challenge-impact-check): 袋は使わず、全部の能力を順に 1 回ずつ使う (一番近い相手がいればそちらを向く)
		if (b.impactCheck) {
			fire = false;
			b.checkClock -= dt;
			if (b.checkClock <= 0 && b.checkNext < int(BattleAction::Count)) {
				b.checkClock = BattleImpactCheckStep;
				BattleTarget nearest;
				if (NearestBattleTarget(body.at, 1e9f, nearest)) {
					V d = nearest.at - body.at;
					yaw_ = std::atan2(d.x, d.z);
				}
				BattleItem item;
				item.radius = b.unit * .5f;
				++b.spent;
				b.abilityLeft = 0;
				StartBattleAbility(ctx, BattleAction(b.checkNext++), item);
			}
		}
		if (b.matrix.active || weaponCheck_.active)
			fire = false;
		// (能力の最中 (突進・回転など) は次を使わない)
		// (変形武器: 押している間、連射の間隔ごとに撃つ。衛星・置き罠は押した瞬間だけ (連打): FusePatternTap)
		if (WeaponsActive()) {
			auto& w = b.weapon;
			if (!KitOwnShot(w.special) && FusePatternTap(FusePatternOf(w.lv))) {
				if (fire && !b.previousFire)
					w.tapBuffer = FuseTapBuffer;
				if (w.tapBuffer > 0 && w.cool <= 0) {
					w.tapBuffer = 0;
					UseBattleWeapon(ctx);
				}
				w.tapBuffer = std::max(0.f, w.tapBuffer - dt);
			} else if (fire)
				UseBattleWeapon(ctx);
		}
		if (WeaponsActive())
			TickBattleWeapons(ctx, dt);
		b.previousFire = fire;
		// チャレンジ: 時間が来たら終わり (こわした数を見せて結果画面へ)
		if (!b.matrix.active && b.clock >= b.time) {
			b.phase = BattleStep::Over;
			b.overAge = 0;
			b.message.clear();
			b.messageAge = 0;
			PlayDevourSound(devourSounds_.rankTop, .8f);
		}
	} else
		b.velocity = LifeMoveVelocity(b.velocity, {}, life_.recipe, true, dt);
	move = b.velocity * dt;
	TickBattleAbility(ctx, dt);
	TickBattlePlaced(ctx, dt);
	TickChallenge(ctx, dt);
	// 形の時間と姿勢: 能力ごとに動かす。時間が来たら液体へ戻る (守っている間は盾のまま)
	if (b.toolShape > 0) {
		b.toolAge += dt;
		b.toolLeft -= dt;
		b.toolPrevious = b.toolPose;
		auto& pose = b.toolPose;
		const float a = b.toolAge;
		switch (b.toolShape) {
		case BattleHammerShape: {
			const float t = std::clamp((a - BattleSmashWindup) / BattleSmashSwing, 0.f, 1.f);
			pose.pitch = -1.1f + 2.6f * t * t;
			break;
		}
		case BattleHeartShape:
			pose.spin += dt * 4;
			break;
		case GimmickHeliShape:
			pose.spin += dt * 28;
			pose.pitch = .15f;
			break;
		case GimmickKomaShape:
			pose.spin += dt * 24;
			pose.roll = .08f * std::sin(a * 9);
			break;
		case GimmickBallShape:
			pose.spin += dt * Length(b.velocity) / std::max(.1f, R * .6f);
			break;
		case GimmickPlaneShape:
			pose.roll = .25f * std::sin(a * 5);
			pose.pitch = -.1f;
			break;
		case BattleEraserShape:
			pose.spin = 1.2f * std::sin(a * 28);
			break;
		case BattleDarumaShape:
			pose.roll = .25f * std::sin(a * 7) * std::exp(-a * .3f);
			break;
		case GimmickDominoShape:
			pose.tip = 1.4f * std::clamp((a - .15f) / .4f, 0.f, 1.f);
			break;
		case BattleSwordShape: {
			const float t = std::clamp(a / .22f, 0.f, 1.f);
			pose.spin = -1.3f + 2.6f * (1 - (1 - t) * (1 - t));
			break;
		}
		case BattleSpringShape:
			pose.squash = a < .45f   ? .5f * a / .45f
			              : a < .65f ? .5f - .9f * (a - .45f) / .2f
			                         : std::max(0.f, -.4f + (a - .65f) * 1.6f);
			pose.squash = std::clamp(pose.squash, -.4f, .5f);
			break;
		default:
			break;
		}
		if (b.toolLeft <= 0 && !(b.toolShape == BattleShieldShape && b.guard > 0)) {
			// 守っている間に別の形を使ったら、終わったあと盾に戻る
			if (b.guard > 0) {
				b.toolShape = BattleShieldShape;
				b.toolAge = 0;
				b.toolLeft = b.guard;
				b.toolPose = b.toolPrevious = {};
			} else
				b.toolShape = 0;
		}
	}
	// 体を動かす: 固い箱は Move で、建物と動かない大きな物は足元の丸で止める
	{
		const float half = std::max(.5f, R * .3f);
		bool grounded = false;
		V at = Move(body.at, move, {half, .5f, half}, grounded);
		for (size_t i = 0; i < life_.props.size(); ++i) {
			const auto& prop = life_.props[i];
			const bool building = std::find(b.buildings.begin(), b.buildings.end(), i) != b.buildings.end();
			if (!building && !(prop.active && prop.foot > 0))
				continue;
			const float footR = prop.foot > 0 ? prop.foot : prop.radius * .7f;
			V d = at - prop.at;
			d.y = 0;
			const float reach = footR + R * .6f, len = Length(d);
			if (len < reach && len > .001f)
				at = at + d * ((reach - len) / len);
		}
		// 積み木は通れない (下の面が体より低いもの。体当たりや能力で壊して進む)
		// (飛んでいる飛行機は、足元より低い積み木の上を通れる)
		const float flyFeet = planeFlying ? body.at.y - ChallengeBodyGround + unit * .15f : -1e9f;
		for (const auto& blk : b.blocks) {
			if (!blk.alive || blk.at.y - blk.size * .5f > at.y + R * .3f || blk.at.y + blk.size * .5f < flyFeet)
				continue;
			V d = at - blk.at;
			d.y = 0;
			const float reach = blk.size * .6f + R * .6f, len = Length(d);
			if (len < reach && len > .001f)
				at = at + d * ((reach - len) / len);
		}
		// 戦う場所から出ない (積み木の街は縁の柵と崖・壁で止める。ほかは戦う円)
		if (BlocksStageActive())
			BlockBlocksStageBody(at, body.at, R);
		else if (b.arenaRadius > 0) {
			V d = at - b.arenaAt;
			d.y = 0;
			const float limit = std::max(1.f, b.arenaRadius - R * .6f), len = Length(d);
			if (len > limit)
				at = b.arenaAt + V{d.x * (limit / len), 0, d.z * (limit / len)};
		}
		// 積み木の街: 体の下の 9 か所から求めた傾いた面に乗る (足元から段以内の面。橋の下を通るときは下の面)。
		// 段より高い所から下りたら、すぐ下へ移さずに落ちる
		if (planeFlying) {
			// 完全版 飛行機: 高さは自分で決める (下の面から KitPlaneHoverMin〜KitPlaneCeiling unit)。体は傾けない
			V slope;
			const float ground = BlocksStageActive() ? BlocksFootprint(at, body.at.y, R, slope) + ChallengeBodyGround
			                                         : InkGround(at) + 1.25f;
			float y = body.at.y + b.flyClimb * dt;
			const float low = ground + unit * KitPlaneHoverMin, high = ground + unit * KitPlaneCeiling;
			if (y < low)
				y += (low - y) * std::min(1.f, dt * 10);
			y = std::min(y, high);
			at.y = y;
			b.flyAlt = y - ground;
			b.fallSpeed = 0;
			b.groundSlope = {};
		} else if (BlocksStageActive())
			at.y = BlocksSettle(at, body.at, R, dt, b.fallSpeed, b.groundSlope);
		else {
			b.stuckTime = 0;
			at.y = InkGround(at) + 1.25f;
			b.fallSpeed = 0;
		}
		// 積み木の街ではまったら抜け出す: 進もうとしている (入力の 1 割より) のに、落ちていない間ずっと動けなかったら、
		// 0.5 秒で近くの空いた所へ出す (坂や橋に上から落ちて、どの向きへも進めなくなったときのため)
		if (BlocksStageActive() && !planeFlying) {
			const float want = Length(V{move.x, 0, move.z}), got = Length(V{at.x - body.at.x, 0, at.z - body.at.z});
			if (want > R * .002f && got < want * .1f && b.fallSpeed <= 0)
				b.stuckTime += dt;
			else
				b.stuckTime = 0;
			if (b.stuckTime > .5f) {
				b.stuckTime = 0;
				if (UnstickBlocksBody(at, R))
					b.fallSpeed = 0;
			}
		}
		const V moved = (at - body.at) * (1 / std::max(dt, 1e-4f));
		body.at = at;
		// 液体の体の動き (中心の遅れ・進む向きへの伸び・核の速さ) を普段の移動と同じように進める。
		// 進めないと粒子の追いつける速さが上がらず、体の後ろが置いていかれて三日月の形になる
		LifeTickMotion(body, life_.recipe, moved, true, false, dt, body.forward);
	}
	// 投げた物・水: 飛んで、物に当たったら消える
	const auto shotStart = std::chrono::steady_clock::now();
	for (auto& s : b.shots) {
		// (変形武器の弾は性質ごとに進める)
		if (s.fused) {
			TickFusedShot(ctx, s, dt);
			continue;
		}
		s.age += dt;
		if (s.mode != BattleAction::Throw) {
			// 飛び道具: 飛び方ごとに進め、当たり方も変える
			s.hitCool = std::max(0.f, s.hitCool - dt);
			s.spin += dt * 12;
			const float speed = Length(V{s.velocity.x, 0, s.velocity.z});
			if (s.mode == BattleAction::Homing) {
				// 紙飛行機: 一番近い相手へ向きを少しずつ曲げる
				BattleTarget target;
				const bool found = NearestBattleTarget(s.at, 1e9f, target);
				if (found && speed > .01f) {
					const float now = std::atan2(s.velocity.x, s.velocity.z);
					V to = target.at - s.at;
					const float want = std::atan2(to.x, to.z);
					const float turn = std::clamp(
					    std::remainder(want - now, 6.2831853f), -BattleHomingTurn * dt, BattleHomingTurn * dt);
					const V d = Forward(now + turn, 0);
					s.velocity = {d.x * speed, 0, d.z * speed};
				}
				s.at.y += ((InkGround(s.at) + R * .6f) - s.at.y) * std::min(1.f, dt * 4);
				// (積み木の街: 上り坂で遅れて丘の中を飛ばないように)
				if (BlocksStageActive())
					s.at.y = std::max(s.at.y, InkGround(s.at) + s.radius);
			}
			if (s.mode == BattleAction::Bounce) {
				s.velocity.y -= unit * 20 * dt;
			}
			const V before = s.at;
			s.at = s.at + s.velocity * dt;
			// 積み木の街: 橋・坂・塔・手すりに当たる (上から落ちたら面の上に乗る。壁は、輪とボールは跳ね返り、ほかは終わる)
			{
				V hit, n;
				bool wall = false;
				if (BlocksSweep(before, s.at, unit * ChallengeBlocksStep, hit, n, wall)) {
					if (s.mode == BattleAction::Bounce) {
						// ボール: 当たった面 (床・坂・壁) の向きで跳ね返る。面から離れる速さは少し落とし、床や坂では跳ねる高さを残す
						const float into = Dot(s.velocity, n);
						if (into < 0) {
							s.velocity = s.velocity - n * (into * 1.82f);
							if (n.y > .3f && Dot(s.velocity, n) < unit * 5)
								s.velocity = s.velocity + n * (unit * 5 - Dot(s.velocity, n));
							s.hit.clear();
						}
						s.at = (wall ? hit : hit + V{0, s.radius, 0});
					} else if (!wall)
						s.at.y = std::max(s.at.y, hit.y);
					else if (s.mode == BattleAction::Disc) {
						// 輪: 床に沿って転がるので、壁の横の向きで跳ね返る
						s.at = hit;
						V side{n.x, 0, n.z};
						side = Length(side) > 1e-3f ? Unit(side) : V{0, 0, 1};
						const float into = Dot(s.velocity, side);
						if (into < 0) {
							s.velocity = s.velocity - side * (2 * into);
							s.hit.clear();
						}
					} else {
						s.at = hit;
						s.age = 99;
					}
				}
			}
			// 飛んだ跡: 後ろから見ると細い物 (鉛筆・紙飛行機・輪・十円玉) も道すじが分かるよう、色の粒を少しの間残す
			if (s.mode != BattleAction::Bounce && s.mode != BattleAction::Fan && s.mode != BattleAction::Sticky &&
			    std::fmod(s.age, .03f) < dt)
				b.fx.push_back({s.at, s.radius * .45f, 0, .28f, ActionColor(s.mode)});
			const float floor = InkGround(s.at) + s.radius;
			if (s.mode == BattleAction::Bounce && s.at.y < floor) {
				s.at.y = floor;
				s.velocity.y = std::max(std::abs(s.velocity.y) * .82f, unit * 5);
			}
			if (s.mode == BattleAction::Disc)
				s.at.y = InkGround(s.at) + unit * .3f;
			// 輪とボールはステージの縁で跳ね返る (跳ね返ったら同じ相手にまた当たれる)
			// (積み木の街は四角い縁の柵で跳ね返る)
			if ((s.mode == BattleAction::Disc || s.mode == BattleAction::Bounce) && BlocksStageActive()) {
				const float edge = ChallengeBlocksHalf * unit - s.radius;
				for (int axis = 0; axis < 2; ++axis) {
					float& pos = axis == 0 ? s.at.x : s.at.z;
					float& v = axis == 0 ? s.velocity.x : s.velocity.z;
					const float mid = axis == 0 ? b.arenaAt.x : b.arenaAt.z, off = pos - mid;
					if (std::abs(off) > edge) {
						pos = mid + std::clamp(off, -edge, edge);
						if (v * off > 0) {
							v = -v;
							s.hit.clear();
						}
					}
				}
			} else if ((s.mode == BattleAction::Disc || s.mode == BattleAction::Bounce) && b.arenaRadius > 0) {
				V o = s.at - b.arenaAt;
				o.y = 0;
				const float len = Length(o);
				if (len > b.arenaRadius - s.radius && len > .01f) {
					const V n = o * (1 / len);
					const float into = Dot(s.velocity, n);
					if (into > 0) {
						s.velocity = s.velocity - n * (2 * into);
						s.hit.clear();
					}
					s.at = b.arenaAt + n * (b.arenaRadius - s.radius) + V{0, s.at.y - b.arenaAt.y, 0};
				}
			}
			// 当たり: 一番近い 1 つに衝撃を出す (同じ相手には続けて当てない)。当たったあとの動きは飛び方ごと
			if (s.hits > 0 && s.hitCool <= 0) {
				BattleImpact i;
				i.action = s.by;
				i.effect = s.mode == BattleAction::Sticky ? ImpactEffect::Stun : ImpactEffect::Hit;
				i.shape = ImpactShape::Sphere;
				i.at = s.at;
				i.reach = s.radius;
				i.flat = s.mode == BattleAction::Disc;
				i.dir = V{s.velocity.x, 0, s.velocity.z};
				i.damage = s.damage;
				i.push = s.push;
				i.limit = 1;
				if (s.mode == BattleAction::Sticky) {
					i.seconds = BattleStickyTime;
					i.bigScale = .4f;
					i.label = "ぺたっ";
				}
				std::vector<BattleTarget> touched;
				if (EmitBattleImpact(ctx, i, &touched, &s.hit) > 0) {
					const BattleTarget& e = touched.front();
					--s.hits;
					s.hit.push_back(e.id);
					b.fx.push_back({s.at, s.radius * 1.4f, 0, .18f, ActionColor(s.mode)});
					if (s.mode == BattleAction::Coin) {
						// 十円玉: 次に近い相手へ跳ね移る (いなければ消える)
						BattleTarget next;
						if (s.hits > 0 && NearestBattleTarget(s.at, R * 9, next, &s.hit)) {
							V to = next.at - s.at;
							to.y = 0;
							s.velocity = Unit(to) * std::max(speed, unit * 16);
							PlayDevourSound(devourSounds_.note, .4f, 1.9f);
						} else
							s.hits = 0;
					} else if (s.mode == BattleAction::Bounce) {
						V away = s.at - e.at;
						away.y = 0;
						away = Length(away) > .01f ? Unit(away) : V{0, 0, 1};
						s.velocity = V{away.x * speed, unit * 7, away.z * speed};
						s.hitCool = .15f;
					} else if (s.mode == BattleAction::Disc) {
						s.hitCool = .08f;
					} else if (
					    s.mode == BattleAction::Homing || s.mode == BattleAction::Fan ||
					    s.mode == BattleAction::Sticky) {
						s.hits = 0;
					}
				}
			}
			if (s.hits <= 0 || s.age > s.life ||
			    (s.mode != BattleAction::Bounce && s.mode != BattleAction::Disc && s.mode != BattleAction::Homing &&
			     s.at.y < InkGround(s.at)))
				s.age = 99;
			continue;
		}
		s.velocity.y -= unit * (s.style == 2 ? 2.f : 6.f) * dt;
		const V before = s.at;
		s.at = s.at + s.velocity * dt;
		// 積み木の街: 橋・坂・塔・手すりに当たる (上から落ちたら面の上。壁には弱く跳ね返る)
		{
			V hit, n;
			bool wall = false;
			if (BlocksSweep(before, s.at, unit * ChallengeBlocksStep, hit, n, wall)) {
				if (!wall)
					s.at.y = std::max(s.at.y, hit.y);
				else {
					s.at = hit;
					const float into = Dot(s.velocity, n);
					if (into < 0)
						s.velocity = (s.velocity - n * (2 * into)) * .5f;
				}
			}
		}
		{
			BattleImpact i;
			i.action = s.by;
			i.shape = ImpactShape::Sphere;
			i.at = s.at;
			i.reach = s.radius;
			i.flat = false;
			i.dir = V{s.velocity.x, 0, s.velocity.z};
			i.damage = s.damage;
			i.push = s.push;
			i.limit = 1;
			std::vector<BattleTarget> touched;
			if (EmitBattleImpact(ctx, i, &touched, &s.hit) > 0) {
				--s.hits;
				s.hit.push_back(touched.front().id);
				s.velocity.x *= ChallengeThrowSlow;
				s.velocity.z *= ChallengeThrowSlow;
				if (s.hits <= 0)
					s.age = 99;
				if (s.style != 2)
					b.fx.push_back(
					    {s.at, s.radius * 1.5f, 0, .2f,
					     s.style == 1 ? Engine::Vector4{1, .6f, .85f, .7f} : Engine::Vector4{1, .8f, .4f, .7f}});
			}
		}
		// 投げた物 (飴玉と水以外) は、当たれる数が残っていれば床を転がる (チャレンジ)
		const float floorY = InkGround(s.at) + s.radius * .5f;
		if (s.style == 0 && s.hits > 0 && s.at.y < floorY) {
			s.at.y = floorY;
			s.velocity.y = 0;
			s.velocity.x *= std::exp(-ChallengeThrowRoll * dt);
			s.velocity.z *= std::exp(-ChallengeThrowRoll * dt);
			if (Length(s.velocity) < unit * 1.2f)
				s.age = 99;
		} else if (s.at.y < InkGround(s.at) || (s.style == 2 && s.age > .8f))
			s.age = 99;
	}
	// (変形武器の弾が分かれてできた弾を足す。進めている間に足すと並びが壊れるので、あとで足す)
	b.shots.insert(b.shots.end(), b.newShots.begin(), b.newShots.end());
	b.newShots.clear();
	perfShot = MsSince(shotStart);
	for (auto& pop : b.pops)
		pop.age += dt;
	b.pops.erase(
	    std::remove_if(b.pops.begin(), b.pops.end(), [](const BattlePop& pop) { return pop.age > 1; }), b.pops.end());
	b.shots.erase(
	    std::remove_if(
	        b.shots.begin(), b.shots.end(),
	        [](const BattleShot& s) { return s.age > (s.mode == BattleAction::Throw ? 3.f : s.life) || s.age >= 99; }),
	    b.shots.end());
	for (auto& f : b.fx)
		f.age += dt;
	b.fx.erase(std::remove_if(b.fx.begin(), b.fx.end(), [](const BattleFx& f) { return f.age > f.life; }), b.fx.end());
	// 終わり: 少し見せてから結果画面へ
	if (b.phase == BattleStep::Over) {
		b.overAge += dt;
		if (b.overAge >= 2.5f) {
			if (autoPlay) {
				std::filesystem::create_directories("tests/out");
				std::ofstream log("tests/out/devour-battle.txt", std::ios::app);
				int left = 0;
				for (const auto& x : b.bag)
					left += int(x.items.size());
				log << "stage=" << stage.id << " challenge=" << ChallengeKindId(b.challenge) << " time=" << b.time
				    << " rank=" << b.rank << " clock=" << b.clock << " spent=" << b.spent
				    << " pattern=" << b.blockPattern << " broken=" << b.broken[0] << "/" << b.broken[1] << "/"
				    << b.broken[2] << " cm=" << DevourSizeCm(stage, body.mass) << " items_left=" << left;
				if (b.crafted)
					log << " weapon=" << b.weapon.name << " pattern=" << FusePatternName(FusePatternOf(b.weapon.lv))
					    << " shots="
					    << FuseShotCount(
					           FusePatternOf(b.weapon.lv), b.weapon.points[0], b.weapon.caps[0], b.weapon.special)
					    << " power=" << CraftPower(b.weapon.points[1], b.weapon.caps[1], b.weapon.special)
					    << " interval="
					    << CraftInterval(
					           b.weapon.points[2], b.weapon.lv[size_t(FuseTrait::Heavy)], b.weapon.caps[2],
					           b.weapon.special);
				log << '\n';
			}
			if (b.impactCheck)
				WriteImpactCheck();
			// (自己ベストを書きかえる前に記録する)
			SaveChallengeLog(true);
			// 自己ベスト (こわした積み木の数) を残す
			if (!b.impactCheck) {
				int& best = challengeBests_[ChallengeBestKey(stage.id, b.challenge)];
				if (BlocksPileCount() > best) {
					best = BlocksPileCount();
					b.newBest = true;
					SaveSlimeLab();
				}
			}
			// 結果画面は吸収の結果 (大きさのランク) を見せるので、体を吸収が終わったときの大きさに戻す
			b.finalCm = DevourSizeCm(stage, body.mass);
			body.mass = b.startMass;
			// 次のステージへはいつでも進める。結果の「クリア」は大きさの目標に届いたか
			b.phase = BattleStep::None;
			Finish(p, DevourRankAt(stage, b.startMass) > 0);
		}
	}
	// 体の位置と見た目を反映する
	auto& transform = r.get<TransformComponent>(player_);
	transform.translate = Write(body.at);
	const float size = LifeScale(body.mass);
	transform.scale = {size, size, size};
	transform.rotate.y = std::atan2(body.forward.x, body.forward.z);
	ink.fluidDirection = body.forward;
	// (接地の印も毎フレーム決める。成長の最後に跳んでいると、空中の扱いのまま残ってしまう)
	p.grounded = b.fallSpeed <= 0;
	// (積み木の街: 体が乗っている傾いた面を流体の床にする。坂でも体の粒子が坂に沿って接地する)
	if (BlocksStageActive() && b.fallSpeed <= 0) {
		ink.groundHeight = body.at.y - ChallengeBodyGround;
		// (傾きは体の形と同じもの (なめらかにした傾き)。目の場所もこれで傾ける)
		ink.groundSlope = lifeTiltWorld_;
	} else {
		ink.groundHeight = InkGround(body.at);
		ink.groundSlope = {};
	}
	ink.airBlend = 0;
	ink.fluidAspect = body.aspect;
	ink.fluidMotion = std::min(
	    1.f, Length(body.velocity) / std::max(1.f, BattleMoveSpeed(battle_.unit, DevourBodyRadius(body.mass))));
	ink.swimming = false;
	ink.phase = SlimePhase::Roaming;
	p.worldScale = p.aimScale = 1;
	p.aiming = false;
	p.action = Action::Free;
	InkCamera(r, p, ctx);
	Presentation(r, p, ctx);
	SyncSlimeBodies(ctx);
}

} // namespace Game
