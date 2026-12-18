// SlimeLifeBodies.cpp
// スライムの体を流体に合わせる処理と、フレームごとの入力・時間の処理。
#include "SlimeLifeShared.h"

namespace Game {

// スライムの体 (本体と子) の形を GPU 流体の目標として渡す (液体・武器・触手)
void ChronoSystem::SyncSlimeBodies(GameContext& ctx) {
	// 研究所では顔をカメラに向ける
	ctx.renderer->SetSlimeFaceCamera(life_.lab || (devour_ && finished_) ? 1.f : 0.f);
	// 体ごとの GPU 流体の目標の一覧
	using Target = Engine::Renderer::FluidMorphTarget;
	std::vector<Target> targets;
	targets.reserve(Engine::Renderer::kPlayerFluidParticles);
	// 研究所の開閉が変わったら流体を作り直す
	if (lifeWasLab_ != life_.lab) {
		scene_->ResetFluidPreview();
		lifeWasLab_ = life_.lab;
		lifeReseed_ = true;
		lifePreviewEmitted_ = false;
		lifeLastCounts_ = {};
		++life_.revision;
	}
	// 研究所では見本、それ以外では実際の体を描く
	auto renderedBody = [&](size_t i) -> const LifeBody& {
		return life_.lab ? (i == 0 ? life_.preview : life_.previewChild) : life_.bodies[i];
	};
	static_assert(LifeBodyCount <= Engine::Renderer::kFluidMorphBodyCount);
	const uint32_t allBodies = Engine::Renderer::kFluidMorphAllBodies;
	// 作り直すときは全部の体、そうでなければ数が変わった体だけ
	uint32_t mask = lifeReseed_ ? allBodies : 0;
	for (size_t i = 0; i < LifeBodyCount; ++i) {
		const auto& b = renderedBody(i);
		uint32_t count = life_.lab && i > 1 ? 0 : b.particles;
		if (lifeLastCounts_[i] != count)
			mask = allBodies;
		else if (lifeLastAction_[i] != int(b.action) + (i == 0 ? DevourToolShape() * 64 : 0))
			mask |= 1u << i;
		lifeLastCounts_[i] = count;
		lifeLastAction_[i] = int(b.action) + (i == 0 ? DevourToolShape() * 64 : 0);
	}
	// エディタでの確認を始めた / やめたときも、本体の粒子の割り当てを作り直す (液体と形の点を切り替える)
	{
		bool previewing = devour_ && devourPreviewTime_ >= 0 && !life_.lab;
		if (previewing != devourWasPreview_) {
			devourWasPreview_ = previewing;
			mask |= 1u;
			++life_.revision;
		}
	}
	const float frameDt = std::clamp(ctx.dt, 0.f, .05f);
	// スライムの色
	auto color = LifeColor(life_.recipe.color);
	// 絵の具に飛び込んだら体はその色になる (塗った瞬間は明るく光る)
	if (devour_ && devourPaint_.w > 0) {
		const float glow = 1 + .8f * devourPaintFlash_;
		color = {devourPaint_.x * glow, devourPaint_.y * glow, devourPaint_.z * glow, color.w};
	}
	// 各体: 形・粒子数・大きさ・行動の時間から点の目標を作る
	for (size_t i = 0; i < (life_.lab ? size_t(2) : LifeBodyCount); ++i) {
		const auto& b = renderedBody(i);
		if (b.mass <= 0)
			continue;
		uint32_t count = b.particles;
		// 形の番号 (1: ハンマー, 2: 剣, 3: 飛行機, 4: タイヤ, 5: 消火栓, 0: 液体)
		int shape = LifeActionInfo(b.action).fluidShape;
		// 部屋のギミックに乗っている間は、本体がその道具の形になる
		// (高い所から落ちている間はヘリコプターの形)
		const bool gimmick = devour_ && i == 0 && !life_.lab && DevourToolShape() > 0;
		if (gimmick)
			shape = DevourToolShape();
		// 吸収モードの飛びかかり: 液体の体は楕円体の枠しか持てず、覆いかぶさる形を作れないので、
		// 飛びかかりの間だけ体の各点に行き先を渡して、エディタで作った形 (DevourAnimation) にする。
		// エディタで確認している間は、止まったままその時間の形を見せる
		bool preview = devour_ && i == 0 && devourPreviewTime_ >= 0 && !life_.lab;
		bool biting = devour_ && i == 0 && !life_.lab && devourBiteAge_ >= 0 && b.action == LifeAction::Idle;
		bool wrapping = !gimmick && devour_ && i == 0 && !life_.lab && !b.down &&
		                (b.action == LifeAction::Engulf || preview || biting);
		bool liquid = !LifeWeaponForm(b.action) && !wrapping && !gimmick, weapon = LifeWeaponForm(b.action) && !gimmick;
		const auto& cloud = LifeCloud(shape, count);
		float scale = LifeScale(b.mass), age = preview ? devourPreviewTime_ : biting ? devourBiteAge_ : b.actionAge;
		V radii = LifeRadii(b, life_.recipe);
		std::vector<V> pose;
		std::vector<float> wall;
		V bodyVelocity{};
		float unit = 1, form = 1, poseStep = 0;
		if (wrapping) {
			// 体の半径 (普段の形の大きさ) と、点ごとの前後の順位 (粒子の数ごとに 1 回だけ作る)
			LifeBody rest = b;
			rest.aspect = 1;
			rest.air = 0;
			V restRadii = LifeRadii(rest, life_.recipe);
			unit = std::cbrt(restRadii.x / 2.55f * restRadii.y / 1.8f * restRadii.z / 2.55f) * 2.27f;
			static std::map<uint32_t, std::pair<std::vector<V>, std::vector<float>>> ranks;
			auto& entry = ranks[count];
			if (entry.first.size() != cloud.size()) {
				entry.first.clear();
				for (const auto& p : cloud)
					entry.first.push_back({p.x, p.y, p.z});
				entry.second = DevourRanks(entry.first);
			}
			// 今の形と、点ごとの口の壁の割合。本当に飛びかかっているときは体そのものが進む。確認中は進んだ分を形に足す
			DevourPose(DevourAnim(), age, entry.first, entry.second, pose, 0, &wall);
			if (preview) {
				float travel = DevourLeapProgress(age) * devourPreviewDistance_;
				for (auto& p : pose)
					p.z += travel;
			} else {
				bodyVelocity = {b.velocity.x, 0, b.velocity.z};
				// 飲み込んだ瞬間に上からつぶれて横へ広がる (地面を基準に縦を縮め、量が変わらないよう横へ広げる)
				float squash = DevourSquash(devourGulp_.age, devourGulp_.weight), wide = 1 / std::sqrt(1 - squash);
				for (auto& v : pose) {
					v.x *= wide;
					v.y *= 1 - squash;
					v.z *= wide;
				}
				if (biting)
					for (auto& v : pose)
						v = v * devourBiteScale_;
			}
			// 点の速度は前のフレームの形との差から求める (少し後の形をもう 1 度作ると、飛びかかりの間の処理が倍になる)。
			// 前の形が無い・時間が戻った・止まっている (ヒットストップ・確認中) ときは形の速度を 0 にする
			// (飛びかかりの始めは形へまだ寄せていないので、最初のフレームに速度が無くても目立たない)
			float step = age - devourPoseAge_;
			poseStep = devourPosePrevious_.size() == pose.size() && step > 1e-5f && step < .1f ? step : 0.f;
			// 普段の液体から形へは、各粒子の今の位置からゆっくり寄せる (確認中は形そのものを見せる)
			form = preview ? 1.f : DevourFormBlend(age);
		}
		// 体全体の値 (特に地形へのレイ) を 6600 点それぞれで計算してはいけない。
		// 下で変わるのは点ごとの姿勢と速度だけ
		Target common{};
		common.blend = liquid     ? b.motion
		               : wrapping ? form
		               : gimmick  ? LifeSmooth(DevourToolAge() / Chrono::GimmickFormTime)
		                          : LifeSmooth(age / .25f);
		common.origin = {
		    b.at.x + (liquid ? b.fluidOffset.x : 0), b.at.y - 1.25f + (liquid ? .8f * b.air : 0),
		    b.at.z + (liquid ? b.fluidOffset.z : 0)};
		common.density = LifeDensity(b.mass, count, Engine::Renderer::kPlayerFluidParticles);
		// バネのコイルと掃除機のホースは細いので、粒子の広がりを大きくして線がつながるようにする
		if (b.action == LifeAction::Spring)
			common.density *= .7f;
		if (b.action == LifeAction::Vacuum)
			common.density *= .75f;
		// 大きい物の手前で開く口は、形を devourBiteScale_ 倍 (最大 1.35 倍) に広げる。粒子の数は同じなので、
		// 密度を体積の分 (倍率の 3 乗) だけ下げて粒子どうしの間を広げる。下げないと粒子が普段の間隔に固まろうとして
		// 広がった口の壁を埋めきれず、口の幕に穴が開く (大きい物ほど開きやすい)
		if (biting && devourBiteScale_ > 1)
			common.density /= devourBiteScale_ * devourBiteScale_ * devourBiteScale_;
		// 作った武器の大きな形 (組み立てキットの乗り物) も、広い形を同じ数の粒子で埋めるので密度を下げる
		if (gimmick && shape >= Chrono::WeaponShapeFirst)
			if (const auto* g = Chrono::WeaponShapeOf(shape))
				common.density *= g->density;
		auto heading = liquid ? b.liquidForward : b.forward;
		common.forward = {heading.x, float(i), heading.z};
		common.omega = liquid                           ? life_.recipe.Cohesion()
		               : wrapping                       ? DevourBodyStiffness
		               : b.action == LifeAction::Engulf ? 36.f
		               : b.weapon.active                ? 80.f
		                                                : 32.f;
		// (積み木の街: 床は体が乗っている傾いた面の、体の真ん中での高さ。橋の上下で取り違えないように)
		const bool blocksLand = i == 0 && BlocksStageActive();
		common.material = {
		    life_.recipe.Damping(), life_.recipe.Viscosity(), life_.recipe.SurfaceTension(),
		    life_.lab                              ? 1200.f
		    : blocksLand && battle_.fallSpeed <= 0 ? b.at.y - Chrono::ChallengeBodyGround
		                                           : InkGround(b.at)};
		V drive = liquid ? b.coreVelocity : b.velocity;
		common.motion = {drive.x, drive.y, drive.z, b.air};
		common.shape = {
		    radii.x, b.down ? radii.y * .25f : radii.y, radii.z,
		    liquid    ? 1.f
		    : weapon  ? -float(b.action)
		    : gimmick ? -float(shape)
		              : 0.f};
		common.color = color;
		if (gimmick)
			common.omega = shape == Chrono::GimmickBallShape    ? 70.f
			               : shape == Chrono::GimmickHeliShape  ? 80.f
			               : shape == Chrono::GimmickSheetShape ? 30.f
			                                                    : 48.f;
		// 作った武器の形: 目の所を形から渡す (形の外の箱の真ん中だと、とげや羽で目が顔から外れる)
		if (i == 0) {
			bool eye = false;
			if (gimmick && shape >= Chrono::WeaponShapeFirst)
				if (const auto* g = Chrono::WeaponShapeOf(shape); g && g->hasEye) {
					// (口の中は動かさない: 上あごといっしょにかむと、口の外へ出てしまう)
					const V e =
					    (g->mouth ? g->eye : Chrono::GimmickPosePoint(DevourPoseShape(), g->eye, DevourToolPose())) *
					    scale;
					ctx.renderer->SetSlimeEyeAnchor({e.x, e.y, e.z}, true, g->mouth);
					eye = true;
				}
			if (!eye)
				ctx.renderer->SetSlimeEyeAnchor({}, false);
		}
		if (liquid)
			common.reserved = {
			    b.flowShape.x, b.flowShape.z, b.coreLead.x - b.fluidOffset.x, b.coreLead.z - b.fluidOffset.z};
		// 斜面に沿わせる (吸収モード・液体の体と飛びかかりの形): 体の前後と左右で地面の高さを比べて傾きを求める。
		// 片側だけ高い所 (段差の縁) は傾きにしない。
		//   普段の液体の体: GPU は点の行き先を使わず、体を包む楕円体と床で形を作るので、傾きを blend にまとめて渡し、
		//     GPU 側 (FluidMorph.hlsli の MorphLocal / MorphGround) で楕円体と床を坂に沿って傾ける
		//   飛びかかりの形: 点の行き先で形を作るので、各点を傾きの分だけ上下にずらす
		V slope{};
		// 積み木の街: 体を乗せる面の傾き (縁の 8 か所から求めたもの。傾きの変わる丘のふもとや肩でも 0 にしない) を、体の右と前の向きに直す
		if (blocksLand && !b.down) {
			V f{heading.x, 0, heading.z};
			f = Length(f) > .01f ? Unit(f) : V{0, 0, 1};
			const V right{f.z, 0, -f.x}, g = battle_.groundSlope;
			slope = {std::clamp(Dot(g, right), -1.f, 1.f), 0, std::clamp(Dot(g, f), -1.f, 1.f)};
		} else if (devour_ && !life_.lab && (liquid || wrapping) && !b.down) {
			V f{heading.x, 0, heading.z};
			f = Length(f) > .01f ? Unit(f) : V{0, 0, 1};
			const V right{f.z, 0, -f.x};
			const float span = std::max(1.f, std::max(radii.x, radii.z) * .6f), center = InkGround(b.at);
			auto groundAt = [&](V d) {
				V at = b.at + d;
				at.y = b.at.y + span;
				return InkGround(at);
			};
			auto grade = [&](V axis) {
				const float ahead = (groundAt(axis * span) - center) / span,
				            behind = (center - groundAt(axis * -span)) / span;
				return std::abs(ahead - behind) > .35f ? 0.f : std::clamp((ahead + behind) * .5f, -1.f, 1.f);
			};
			slope = {grade(right), 0, grade(f)};
		}
		auto& tilt = lifeSlope_[i];
		tilt = Lerp(tilt, slope, 1 - std::exp(-10 * frameDt));
		if (i == 0) {
			V hf{heading.x, 0, heading.z};
			hf = Length(hf) > .01f ? Unit(hf) : V{0, 0, 1};
			lifeTiltWorld_ = V{hf.z, 0, -hf.x} * tilt.x + hf * tilt.z;
		}
		// (積み木の街では、武器やギミックの形も点を傾けて坂に沿わせる)
		const bool tilted =
		    (wrapping || (blocksLand && (weapon || gimmick))) && std::abs(tilt.x) + std::abs(tilt.z) > .01f;
		if (liquid)
			common.blend = Engine::Renderer::PackLiquidBlend(b.motion, devour_ ? tilt.x : 0.f, devour_ ? tilt.z : 0.f);
		// (積み木の街: 液体の体は GPU で高さをずらして坂に沿わせるので、坂が急なほど坂に垂直な厚みが薄くなる。その分だけ高さを足して元の厚みに戻す)
		if (blocksLand && liquid)
			common.shape.y *= std::sqrt(1 + tilt.x * tilt.x + tilt.z * tilt.z);
		// 飛びかかりの形: 下の側の点が地面で止まらないよう、流体の床を坂の下の端の高さまで下げる
		if (tilted)
			common.material.w -= (std::abs(tilt.x) + std::abs(tilt.z)) * std::max(radii.x, radii.z) * 1.2f;
		// 形の各点を、体の大きさと姿勢に合わせて目標の位置にする
		for (size_t pointIndex = 0; pointIndex < cloud.size(); ++pointIndex) {
			auto point = cloud[pointIndex];
			V local{point.x, point.y, point.z};
			if (liquid)
				local = {local.x / 2.55f * radii.x, local.y / 1.8f * radii.y, local.z / 2.55f * radii.z};
			V wrapVelocity{}, gimmickVelocity{};
			if (wrapping) {
				local = pose[pointIndex] * unit;
				// 点の速度も渡す。渡さないと粒子は秒速 30 までしか追えず、速く跳ぶ間に置いていかれて平たく流れてしまう
				V d = poseStep > 0 ? (pose[pointIndex] - devourPosePrevious_[pointIndex]) * (unit / poseStep) : V{};
				V f = b.forward;
				// 形の変わる速さは、形へ寄せた割合の分だけ渡す (体そのものの進みはそのまま)
				wrapVelocity = bodyVelocity + (V{f.z, 0, -f.x} * d.x + V{0, d.y, 0} + f * d.z) * form;
			}
			if (weapon)
				local = LifeWeaponPose(b, local, b.weapon.age);
			// ギミックの形: 転がる・倒れる・傾く。点の速度は前のフレームの姿勢との差と体の速さ
			// (形の点は体の向きで回したローカルの座標なので、形の動きの速さも体の向きでワールドの向きに直す。
			//  直さないと +z 以外へ進むとき、回転翼などの速い点が間違った向きへ引かれて形が崩れる)
			if (gimmick) {
				V before = Chrono::GimmickPosePoint(DevourPoseShape(), local, DevourToolPose(true)) * scale;
				local = Chrono::GimmickPosePoint(DevourPoseShape(), local, DevourToolPose());
				const V d = frameDt > 0 ? (local * scale - before) * (1 / frameDt) : V{}, f = heading;
				gimmickVelocity = b.velocity + V{f.z, 0, -f.x} * d.x + V{0, d.y, 0} + V{f.x, 0, f.z} * d.z;
			}
			if (b.down)
				local.y *= .25f;
			if (!liquid && !wrapping)
				local = local * scale;
			Target target = common;
			target.local = {local.x, std::max(.18f, local.y), local.z};
			// 斜面の傾きの分だけ上下にずらす (点の位置は体の右・上・前の向きの座標)
			// (積み木の街では、形をずらさずに回して傾ける: 平たくならない。体の中に浮かべる物も同じ回し方 (BodyTiltApply))
			if (tilted) {
				if (blocksLand) {
					const V turned = BodyTiltApply(V{target.local.x, target.local.y, target.local.z});
					target.local = {turned.x, turned.y, turned.z};
				} else
					target.local.y += tilt.x * local.x + tilt.z * local.z;
			}
			// 形ができる前から点の速度を渡す。渡さないと動いている間は粒子がばねで遅れ続け、形が完成しない
			if (weapon) {
				V velocity = LifeWeaponVelocity(b, {point.x, point.y, point.z}, frameDt);
				target.reserved = {velocity.x, velocity.y, velocity.z, -1};
			}
			if (gimmick)
				target.reserved = {gimmickVelocity.x, gimmickVelocity.y, gimmickVelocity.z, -1};
			// 開いた口の壁だけ形の点へ強く引き、尾と口を開けていない体は液体のように柔らかくする
			if (wrapping) {
				target.reserved = {wrapVelocity.x, wrapVelocity.y, wrapVelocity.z, -1};
				target.omega = DevourStiffness(age, wall[pointIndex]);
			}
			targets.push_back(target);
		}
		// 次のフレームの速度のために今の形を覚える (飛びかかっていないときは忘れる)
		if (i == 0) {
			if (wrapping) {
				devourPosePrevious_ = std::move(pose);
				devourPoseAge_ = age;
			} else
				devourPosePrevious_.clear();
		}
	}
	// 取り込み中の触手を管として渡す
	std::vector<Engine::Renderer::FluidTendril> arms;
	// 取り込み中の体ごとに、つかんだ各対象への触手を節に分けて作る
	for (size_t owner = 0; owner < (life_.lab ? size_t(2) : LifeBodyCount); ++owner) {
		const auto& b = renderedBody(owner);
		if (b.mass <= 0 || b.down || b.action != LifeAction::Engulf)
			continue;
		for (size_t i = 0; i < b.grabs.size(); ++i) {
			const auto& grab = b.grabs[i];
			V previous = LifeTentaclePoint(b, life_.recipe, grab, i, 0);
			float previousRadius = LifeTentacleRadius(b.mass, 0);
			for (int segment = 1; segment <= LifeTentacleSegments; ++segment) {
				float u = float(segment) / LifeTentacleSegments;
				V next = LifeTentaclePoint(b, life_.recipe, grab, i, u);
				float radius = LifeTentacleRadius(b.mass, u);
				if (Length(next - previous) > .001f)
					arms.push_back({EV(previous), previousRadius, EV(next), radius});
				previous = next;
				previousRadius = radius;
			}
		}
	}
	// 飲み込んだ大きい物の周りの皮
	if (devour_ || slimePlayerDemo_)
		DevourMealSkin(arms);
	// 水鉄砲の水
	if (devour_)
		GimmickJets(arms);
	// 触手・変形の目標・色をレンダラーへ渡す
	ctx.renderer->SetFluidTendrils(std::move(arms));
	// 飛び散った体のしずくも描く範囲に入れる
	{
		std::vector<Engine::Vector4> splashes;
		for (const auto& s : devourSplashes_)
			splashes.push_back({s.at.x, s.at.y, s.at.z, s.radius});
		// 消火栓の水が飛ぶ範囲と、落ちた所 (地面に残った水が消えるまで)。
		// 水を画面の上の面で描くときは入れない (体積の升がスライムの体まで粗くなり、重くもなる)
		// (水の道は細く、落ちた水は読み戻した粒を囲む箱だけを入れる。広く入れると升が粗くなり、水がかたまりに見える)
		if (!hose_.arc.empty() && !ctx.renderer->HydrantScreenWater()) {
			constexpr float reach = 1.5f;
			for (const auto* arc : {&hose_.arc, &hose_.arcLeft, &hose_.arcRight})
				for (const auto& p : *arc)
					splashes.push_back({p.x, p.y, p.z, reach});
			for (const auto& p : hose_.water)
				splashes.push_back({p.x, p.y, p.z, 1.f});
			splashes.push_back({hose_.impact.x, hose_.impact.y, hose_.impact.z, 3.f});
		}
		ctx.renderer->SetFluidVolumeExtras(std::move(splashes));
	}
	ctx.renderer->SetFluidMorphTargets(std::move(targets), life_.revision, mask, lifeReseed_, frameDt);
	lifeReseed_ = false;
	ctx.renderer->SetSlimeColor(color);
}
// スライムの生活モードの更新: 入力・変形・移動・接触吸収・取り込み・踏みつけ・子の行動・武器の攻撃・街と敵
bool ChronoSystem::HandleLifeFramePause(entt::registry& r, Player& p, GameContext& ctx, float dt) {
	// 変形の見せ場の間は、プレイヤー以外の時間を止めて見せ場だけを進める
	if (showcase_.active) {
		UpdateMorphShowcase(r, p, ctx, dt);
		return true;
	}
	// 武器づくりへ進む前の確認の窓の間は、ゲーム全体を止めて窓だけを進める (DevourBattleDraw.cpp)
	if (devour_ && TickExitAsk(ctx, dt)) {
		InkCamera(r, p, ctx);
		return true;
	}
	// 門が開いたときのカメラのカットの間も、ゲーム全体を止めてカットだけを進める (DevourTutorial.cpp)
	if (devour_ && TickExitGateCut(r, ctx, dt))
		return true;
	// ヒットストップ: 敵・弾・体・流体を止め、カメラ (揺れ) だけを進める。押した入力は止まった後に受け付ける
	// チュートリアルの巻尺の説明の間は、ゲーム全体を止めて説明だけを進める
	if (devour_ && TickDevourTutorialPause(dt)) {
		ctx.renderer->SetWorldFrozen(true);
		InkCamera(r, p, ctx);
		return true;
	}
	if (lifeHitStop_ > 0) {
		lifeHitStop_ -= dt;
		ctx.renderer->SetWorldFrozen(true);
		InkCamera(r, p, ctx);
		return true;
	}
	return false;
}

LifeUnlocks ChronoSystem::TickLifeFrameTimers(Player& p, GameContext& ctx, float dt) {
	auto& body = life_.bodies[0];
	life_.messageAge = std::max(0.f, life_.messageAge - dt);
	// 世界を動かし、カーソルを隠す
	ctx.renderer->SetWorldFrozen(false);
	Engine::WindowDX::SetCursorVisible(false);
	life_.age += dt;
	life_.morphAge += dt;
	p.stats.seconds += dt;
	// 吸収モードの制限時間
	// エディタでの確認は、エディタが毎フレーム続けている間だけ
	if (devourPreviewHold_ > 0)
		--devourPreviewHold_;
	else
		devourPreviewTime_ = -1;
	// ベッドの下のチュートリアルの間は時間を進めない
	if (devour_ && !finished_ && !DevourTutorialHolding()) {
		float before = devourClock_.left;
		devourClock_.left = std::max(0.f, devourClock_.left - dt);
		TickDevourTimeSounds(before);
	}
	// ランクの知らせはチュートリアルの間も消えていく (時計と一緒に止めると、チュートリアルの後に古い知らせが出る)
	if (devour_ && !finished_)
		devourClock_.flash = std::max(0.f, devourClock_.flash - dt);
	// タイヤと消火栓をこのフレームで解放したか調べるために前の状態を記録する
	bool hadTire = body.tireUnlocked, hadHydrant = body.hydrantUnlocked, hadSignal = body.signalUnlocked,
	     hadVacuum = body.vacuumUnlocked, hadSpring = body.springUnlocked;
	life_.signalNotice = std::max(0.f, life_.signalNotice - dt);
	SignalTick(life_.signal, dt);
	life_.tireNotice = std::max(0.f, life_.tireNotice - dt);
	life_.hydrantNotice = std::max(0.f, life_.hydrantNotice - dt);
	p.invincible = std::max(0.f, p.invincible - dt);
	p.damageAge += dt;
	life_.stompCooldown = std::max(0.f, life_.stompCooldown - dt);
	life_.contactCooldown = std::max(0.f, life_.contactCooldown - dt);
	return {hadTire, hadHydrant, hadSignal, hadVacuum, hadSpring};
}

int ChronoSystem::ReadLifeMorphHotkey(GameContext& ctx, const ControlFrame* control) {
	auto& body = life_.bodies[0];
	// 変形はハンマー (1 / 十字↑)・タイヤ (2 / →)・消火栓 (3 / ↓)・信号機 (4 / ←)
	const auto& forms = LifeForms();
	const int formCount = int(forms.size());
	int formIndex = LifeFormIndex();
	if (control && control->morphForm >= 1 && control->morphForm <= formCount)
		life_.form = forms[size_t(control->morphForm - 1)];
	// 数字キーと十字キーは、押した瞬間にその形へ変形する
	int hotkey = 0;
	if (!control && ctx.input) {
		if (ctx.input->Trigger(DIK_1))
			hotkey = 1;
		else if (ctx.input->Trigger(DIK_2))
			hotkey = 2;
		else if (ctx.input->Trigger(DIK_3))
			hotkey = 3;
		else if (ctx.input->Trigger(DIK_4))
			hotkey = 4;
		else if (formCount > 4) {
			const uint8_t more[] = {DIK_5, DIK_6, DIK_7, DIK_8};
			for (int i = 0; i < 4; ++i)
				if (ctx.input->Trigger(more[i]))
					hotkey = 5 + i;
		}
	}
	if (!control) {
		if (UI::PadPressed(XINPUT_GAMEPAD_DPAD_UP))
			hotkey = 1;
		else if (UI::PadPressed(XINPUT_GAMEPAD_DPAD_RIGHT))
			hotkey = 2;
		else if (UI::PadPressed(XINPUT_GAMEPAD_DPAD_DOWN))
			hotkey = 3;
		else if (UI::PadPressed(XINPUT_GAMEPAD_DPAD_LEFT))
			hotkey = 4;
	}
	// LB / RB: スティックから指を離さずに、解放済みの前後の形へ変形する (解放済みが無ければ隣を選ぶだけ)
	if (!control && hotkey == 0) {
		int step = UI::PadPressed(XINPUT_GAMEPAD_RIGHT_SHOULDER)  ? 1
		           : UI::PadPressed(XINPUT_GAMEPAD_LEFT_SHOULDER) ? 3
		                                                          : 0;
		if (step == 3)
			step = formCount - 1;
		if (step) {
			int pick = (formIndex + step) % formCount;
			for (int i = 0; i < formCount && !LifeCanMorph(body, forms[size_t(pick)]); ++i)
				pick = (pick + step) % formCount;
			hotkey = pick + 1;
		}
	}
	if (control && control->morphNow && control->morphForm >= 1 && control->morphForm <= formCount)
		hotkey = control->morphForm;
	return hotkey;
}

LifeFrameInput ChronoSystem::ReadLifeActionInput(
    entt::registry& r, Player& p, GameContext& ctx, const ControlFrame* control, bool cutscene) {
	auto& body = life_.bodies[0];
	// 入力: 取り込み・変形攻撃・スライムに戻る。変形は 1〜4 キー・十字キー・LB / RB で選ぶ
	bool absorb = !cutscene && (control ? control->absorb : Controls::Absorb());
	bool fire = !cutscene && (control ? control->attack : Controls::MorphAttack());
	bool returnToSlime = !cutscene && (control ? control->returnToSlime : Controls::ReturnToSlime());
	bool firePressed = fire && !life_.previousFire, changedForm = false, returned = false;
	// 押したことを操作の札で見せる (キーの台が光る)
	if (devour_) {
		if (firePressed)
			morphKeyFlash_ = 1;
		if (absorb && !life_.previousAbsorb)
			absorbKeyFlash_ = 1;
	}
	// 部屋のギミック: 輪の中で変形キーを押すと動く (押した入力はギミックが使う)
	if (devour_ && TickGimmickInput(r, p, ctx, firePressed, absorb && !life_.previousAbsorb)) {
		firePressed = false;
		life_.chargeLocked = true;
	}
	// メッセージを出す関数
	auto say = [&](const char* text) {
		life_.message = text;
		life_.messageAge = 2;
	};
	// スライムに戻る
	if (returnToSlime && !life_.previousReturn && LifeWeaponForm(body.action)) {
		LifeReturnToSlime(body);
		life_.tackleTime = 0;
		++life_.revision;
		returned = true;
		say("スライムに戻る / 再び取り込み可能");
	}
	// 武器の形で吸収を押したら、そのままスライムへ戻って吸収する (消火栓は同じボタンが水の防御なので除く)。
	// 戻りきるまでの間は押した入力を覚えておき、離していても戻った瞬間に吸収を始める (吸収モードには吸収ボタンの技が無いので除く)
	if (!devour_ && absorb && !life_.previousAbsorb && LifeWeaponForm(body.action) &&
	    body.action != LifeAction::Hydrant) {
		LifeReturnToSlime(body);
		body.restoreDuration = .2f;
		life_.tackleTime = 0;
		++life_.revision;
		returned = true;
		lifeAbsorbBuffer_ = .8f;
	}
	const auto& forms = LifeForms();
	const int hotkey = ReadLifeMorphHotkey(ctx, control);
	bool morphNow = hotkey > 0;
	if (morphNow)
		life_.form = forms[size_t(hotkey - 1)];
	// 設置型の掃除機: 台座のまわりの輪の中で、休み時間でなければ変形できる
	// (デバッグ実験室では変形をいつでも使えるので、輪の制限をかけない)
	if (devour_ && vacuumStation_.active && devourTestForm_ < 0 && !Chrono::DebugLab().active) {
		const auto& st = vacuumStation_;
		vacuumStation_.inside = !GimmickRiding() &&
		                        Length(V{body.at.x - st.at.x, 0, body.at.z - st.at.z}) < DevourVacuumStationRadius &&
		                        std::abs(body.at.y - st.at.y) < 20;
		if (body.action != LifeAction::Vacuum)
			devourItemReady_ = vacuumStation_.inside && st.rest <= 0 && body.action == LifeAction::Idle;
		if (devourItemReady_) {
			body.vacuumUnlocked = true;
			life_.form = LifeAction::Vacuum;
		} else if (firePressed && vacuumStation_.inside && st.rest > 0 && body.action == LifeAction::Idle) {
			life_.message = "掃除機は休み中… あと " + std::to_string(int(std::ceil(st.rest))) + " 秒";
			life_.messageAge = 1.2f;
		}
	}
	// 攻撃か数字キーを押したとき: 選んだ形が解放済みなら変形し、まだなら (攻撃なら) タックルする
	// 吸収モードの変形は、アイテムを拾って使える状態のときだけ
	bool itemLocked = devour_ && !devourItemReady_;
	if (!itemLocked && !GimmickRiding() && ((firePressed && !returned) || morphNow) && body.cooldown <= 0 &&
	    (body.action == LifeAction::Idle || (LifeWeaponForm(body.action) && body.action != life_.form))) {
		bool unlocked = LifeCanMorph(body, life_.form);
		if (!unlocked) {
			if (firePressed && body.action == LifeAction::Idle) {
				life_.tackleTime = .24f;
				body.cooldown = .45f;
			}
			// 未解放の案内は行動のデータテーブルから引く (必要な量を %d に入れる)
			const auto& info = LifeActionInfo(life_.form);
			if (info.lockedHint) {
				char hint[256];
				snprintf(hint, sizeof(hint), info.lockedHint, int(info.requiredMass));
				say(hint);
			}
		} else if (LifeEnterWeapon(body, life_.form, LifeFacesCamera(life_.form) ? Forward(yaw_, 0) : body.forward)) {
			changedForm = true;
			life_.chargeLocked = true;
			++life_.revision;
			if (devour_)
				PlayDevourSound(devourSounds_.morph, .55f);
			if (devour_) {
				devourItemReady_ = false;
				devourMorphLeft_ = CurrentDevourStage().itemTime;
				morphPressAge_ = 0;
				if (vacuumStation_.active && body.action == LifeAction::Vacuum) {
					vacuumStation_.rest = DevourVacuumStationRest;
					gimmickPressName_ = "掃除機";
					gimmickPressAge_ = 0;
				}
				++devourLog_.morphs;
				DevourLogEvent("morph_start");
			}
			// (吸収モードの掃除機は、下の操作の札で分かるので、変形したときの説明の文は出さない)
			if (const char* hint = LifeEnterHint(body.action, devour_);
			    hint && !(devour_ && body.action == LifeAction::Vacuum))
				say(hint);
		}
	}
	// 信号機: 押すたびに次の色を出す。待ち時間と点検の間は出せない
	else if (firePressed && !returned && body.action == LifeAction::Signal && body.weapon.ready) {
		SignalColor fired;
		if (SignalFire(life_.signal, fired))
			FireSignal(r, p, ctx, fired);
		else if (SignalResting(life_.signal)) {
			life_.message = "信号の点検中… あと " + std::to_string(int(std::ceil(life_.signal.wait))) + " 秒";
			life_.messageAge = 1.2f;
		}
	}
	// 前フレームの入力を記録する
	life_.previousFire = fire;
	life_.previousReturn = returnToSlime;
	return {absorb, fire, firePressed, changedForm, returned};
}

void ChronoSystem::TickLifeTireCharge(GameContext& ctx, Vec wish, const LifeFrameInput& input, float dt) {
	auto& body = life_.bodies[0];
	const bool fire = input.fire, changedForm = input.changedForm;
	// タイヤ: 押している間はその場で回転を溜め (向きはカメラの前へ)、離すと溜めた分だけ突進する
	if (body.action == LifeAction::Tire) {
		if (!fire)
			life_.chargeLocked = false;
		if (LifeTickTireCharge(body, fire && !life_.chargeLocked && !changedForm, dt)) {
			body.attackSerial = ++life_.nextAttack;
			auto* audio = Engine::Audio::GetInstance();
			audio->Play(
			    lifeSplitSounds_[1], false, (.25f + .25f * body.weapon.dashPower) * audio->GetMasterSEVolume(),
			    .7f + .5f * body.weapon.dashPower);
			LifeImpact(ctx, ImpactTireLaunch, body.at, {0, 0, 1}, .5f + body.weapon.dashPower);
		}
		if (body.weapon.charging) {
			V aim = Forward(yaw_, 0);
			aim.y = 0;
			if (Length(wish) > .05f)
				aim = wish;
			body.forward = LifeWeaponFacing(body.forward, Unit(aim), dt);
		}
		body.tireSpin = LifeTireSpinRate(body, dt);
		// 溜めている間は足元に土ぼこりの輪、突進中は通った跡に輪を残す (0.07 秒ごと)
		bool puff = std::fmod(life_.age, .07f) < dt && swarmEffects_.size() < 120;
		float scale = LifeScale(body.mass);
		V foot = body.at - V{0, 1.1f, 0};
		if (puff && body.weapon.charging)
			swarmEffects_.push_back(
			    {foot - body.forward * (1.5f * scale), 0, (1.2f + 1.6f * body.weapon.charge) * scale, 2});
		if (puff && body.weapon.dash > 0)
			swarmEffects_.push_back({foot, 0, (1 + 1.5f * body.weapon.dashPower) * scale, 2});
	} else
		body.tireSpin = 0;
}

} // namespace Game
