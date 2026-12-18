// SlimeLifeDraw.cpp
// スライムと子ども・敵の印の描画と、画面の表示。
#include "SlimeLifeShared.h"

namespace Game {

// 取り込み中の触手の先に、つかんだ物 (または光る球) を描く
void ChronoSystem::DrawLifeTentacles(GameContext& ctx, const LifeBody& body) {
	if (body.action != LifeAction::Engulf)
		return;
	// 取り込みの進み具合
	float phase = body.actionAge / life_.recipe.AbsorbDuration();
	for (size_t i = 0; i < body.grabs.size(); ++i) {
		const auto& grab = body.grabs[i];
		// 本物の対象は取り込むまで残る。その後、見た目は先端と一緒に戻り、
		// 予約した報酬は回復を待つ
		// 対象を確定したか、研究所の見本なら、触手の先に描く
		if (!grab.cancelled && (grab.committed || life_.lab)) {
			// 確定後は触手の先と一緒に戻り、小さくなる
			V at = phase >= LifeTentacleCapturePhase ? LifeTentaclePoint(body, life_.recipe, grab, i, 1) : grab.at;
			float shrink = 1 - .7f * LifeSmooth((phase - LifeTentacleCapturePhase) / (1 - LifeTentacleCapturePhase));
			float radius = (life_.lab ? .27f : LifeOrbRadius(grab.reward)) * shrink;
			bool prop = (grab.target & 0x80000000u) != 0;
			uint32_t index = grab.target & 0x7fffffffu;
			// 街の小物なら実際のモデルで描く
			if (!life_.lab && prop && index < life_.props.size() && !life_.props[index].orb &&
			    DrawCityPropInTentacle(ctx, life_.props[index].visual, at, shrink))
				continue;
			// それ以外は報酬の大きさの色の球
			auto tint = life_.lab ? V{.08f, .72f, 1} : LifeOrbColor(grab.reward);
			Engine::Transform object;
			object.translate = EV(at);
			object.scale = {radius, radius, radius};
			ctx.renderer->DrawMeshInstanced(sphere_, white_, object, {tint.x, tint.y, tint.z, 1});
		}
	}
}
// スライムの生活モードの描画: 群れ・街・変形アイテムの強調・触手・取り込める物
void ChronoSystem::DrawSlimeLife(entt::registry& r, GameContext& ctx) {
	// 群れと街を描く
	DrawSwarm(r, ctx);
	if (!slimePlayerDemo_)
		DrawCityStage(ctx);
	// 信号機の灯器・横断歩道・止まった敵とマーカー
	DrawSignal(ctx);
	// 設置型の掃除機: 台座の上で回り、輪の縁に光の膜を立てる (使える間は橙の膜と広がる波、休み中は灰色の膜と減っていく点)
	if (devour_ && vacuumStation_.active) {
		const auto e = entt::entity(vacuumStationVisual_);
		if (r.valid(e) && r.all_of<TransformComponent>(e)) {
			auto& spin = r.get<TransformComponent>(e);
			spin.rotate.y = life_.age * 1.6f;
			spin.translate.y = devourItemY_ + .5f * std::sin(life_.age * 3);
		}
		const V at = vacuumStation_.at;
		const float ground = InkGround(V{at.x, at.y + 2, at.z}) + .2f, radius = DevourVacuumStationRadius;
		if (vacuumStation_.rest <= 0) {
			for (int k = 0; k < 3; ++k) {
				const float u = std::fmod(life_.age * .7f + float(k) / 3, 1.f);
				Engine::Transform wave;
				wave.translate = {at.x, ground, at.z};
				wave.scale = {radius * (.3f + .7f * u), 1, radius * (.3f + .7f * u)};
				ctx.renderer->DrawMeshInstanced(
				    swarmQuad_, white_, wave, {1, .65f, .08f, .45f * (1 - u)}, "HordeEffect");
			}
		}
		// 休み中は、輪の縁に残り時間の分だけ灰色の点を並べる
		if (vacuumStation_.rest > 0) {
			const float left = vacuumStation_.rest / DevourVacuumStationRest;
			constexpr int dots = 36;
			for (int i = 0; i < dots; ++i) {
				const float a = 6.2831853f * float(i) / float(dots);
				Engine::Transform dot;
				dot.translate = {at.x + std::cos(a) * radius, ground, at.z + std::sin(a) * radius};
				dot.scale = {1.1f, 1, 1.1f};
				const Engine::Vector4 color = float(i) / float(dots) < left ? Engine::Vector4{.35f, .35f, .38f, .7f}
				                                                            : Engine::Vector4{1, .65f, .08f, .35f};
				ctx.renderer->DrawMeshInstanced(swarmQuad_, white_, dot, color, "HordeEffect");
			}
		}
	}
	// 変形アイテム (タイヤ・消火栓) を光らせ、足元の輪と上の矢印で示す
	for (const auto& prop : life_.props)
		if (prop.active && prop.morphItem != LifeMorphItem::None) {
			auto entity = entt::entity(prop.visual);
			auto visual = cityVisuals_.find(prop.visual);
			if (r.valid(entity) && r.all_of<TransformComponent, MeshRendererComponent>(entity) &&
			    visual != cityVisuals_.end()) {
				const auto& v = visual->second;
				auto t = r.get<TransformComponent>(entity).GetTransform();
				// スキャンの中心 (取り込んだときの原点も含む) を基準に広げる
				V center = V{t.translate.x, t.translate.y, t.translate.z} + v.center;
				t.scale = EV(v.scale * 1.035f);
				t.translate = EV(center - v.center * 1.035f);
				ctx.renderer->DrawMeshInstanced(v.mesh, white_, t, {1, .63f, .08f, .8f}, "MorphItemHighlight");
				// 吸収モード: 台座の上で回って弾む
				if (devour_) {
					auto& spin = r.get<TransformComponent>(entity);
					spin.rotate.y = life_.age * 1.6f;
					spin.translate.y = devourItemY_ + .5f * std::sin(life_.age * 3);
				}
			}
			// 吸収モード: 足元で広がる輪 (光の柱は台座と一緒に作ってある)
			if (devour_) {
				float ground = InkGround(prop.at);
				for (int k = 0; k < 3; ++k) {
					float u = std::fmod(life_.age * .7f + float(k) / 3, 1.f);
					Engine::Transform wave;
					wave.translate = {prop.at.x, ground + .2f, prop.at.z};
					wave.scale = {8 + 26 * u, 1, 8 + 26 * u};
					ctx.renderer->DrawMeshInstanced(
					    swarmQuad_, white_, wave, {1, .65f, .08f, .4f * (1 - u)}, "HordeEffect");
				}
				continue;
			}
			Engine::Transform ring;
			ring.translate = {prop.at.x, InkGround(prop.at) + .18f, prop.at.z};
			ring.scale = {3.2f, 1, 3.2f};
			ctx.renderer->DrawMeshInstanced(swarmQuad_, white_, ring, {1, .65f, .08f, .25f}, "HordeEffect");
			float bounce = .4f * std::sin(life_.age * 3);
			V tip{prop.at.x, prop.at.y + 4.8f + bounce, prop.at.z};
			ctx.renderer->DrawLine3D(EV(tip + V{-1, 1, 0}), EV(tip), {1, .72f, .15f, 1});
			ctx.renderer->DrawLine3D(EV(tip + V{1, 1, 0}), EV(tip), {1, .72f, .15f, 1});
		}
	// 部屋のギミックの作動範囲の膜
	// (戦闘フェーズとその後の結果画面ではギミックを使わないので、作動範囲の光の膜を出さない)
	if (devour_ && DevourShelfDive() <= 0 && battle_.tries == 0) {
		DrawGimmickCurtains(ctx);
		DrawVacuumCurtain(ctx);
		DrawExitGateCurtains(ctx);
	}
	// こぼれた液体 (近いものだけ)
	if (devour_)
		DrawDevourSpills(ctx);
	// スライムが通った所のぬれ跡と、大きい物を飲んで育ったときのしずく (結果の「おなかの中」では描かない)
	if (devour_ && DevourShelfDive() <= 0) {
		DrawDevourTrail(ctx);
		DrawDevourGrowth(ctx);
	}
	// 吸収モードの目印 (門と広場の大物): 上に大きな矢印を立てる
	// (結果の「おなかの中」では、体の外の目印を描かない)
	if (devour_ && DevourShelfDive() <= 0)
		for (const auto& prop : life_.props)
			if (prop.active && prop.beacon && !prop.sealed) {
				float size = std::max(3.f, prop.radius * .5f), bounce = size * .2f * std::sin(life_.age * 3);
				V tip{prop.at.x, prop.at.y + prop.radius * 2.4f + size + bounce, prop.at.z};
				V side{size, size, 0}, back{0, size, size};
				for (V wing : {side, V{-side.x, side.y, 0}, back, V{0, back.y, -back.z}})
					ctx.renderer->DrawLine3D(EV(tip + wing), EV(tip), {1, .72f, .15f, 1});
				ctx.renderer->DrawLine3D(EV(tip + V{0, size * 3, 0}), EV(tip), {1, .72f, .15f, 1});
			}
	// 触手を描く (吸収モードでは、体の中で溶けていく物を描く)
	if (devour_ || slimePlayerDemo_)
		DrawDevourMeals(ctx);
	// おみこしの子分
	if (devour_ && DevourShelfDive() <= 0) {
		DrawMikoshiHelpers(ctx);
		DrawHose(ctx);
	} else
		for (const auto& body : life_.bodies)
			DrawLifeTentacles(ctx, body);
	// 子分を縁取る。壁の向こうでも深度を見ない薄い縁が残るので、どこにいても分かる
	if (!life_.lab)
		for (size_t i = 1; i < life_.bodies.size(); ++i) {
			const auto& c = life_.bodies[i];
			if (c.mass <= 0)
				continue;
			V radii = LifeRadii(c, life_.recipe);
			float height = (c.down ? .3f : .75f) * radii.y;
			auto tint = c.down ? Engine::Vector4{.45f, .5f, .55f, 1} : LifeChildTint(c);
			float wide = std::max(1.3f, std::max(radii.x, radii.z) * 1.1f);
			height = std::max(.8f, height);
			Engine::Transform t;
			t.translate = {c.at.x, c.at.y - 1.25f + height, c.at.z};
			t.scale = {wide, height * 1.15f, wide};
			tint.w = c.down ? .25f : .75f;
			ctx.renderer->DrawMeshInstanced(sphere_, white_, t, tint, "SlimeChildGlow");
			tint.w = c.down ? .12f : .5f;
			ctx.renderer->DrawMeshInstanced(sphere_, white_, t, tint, "SlimeChildXRay");
		}
	// モデルの無い取り込める物: 光る球 (報酬の段階の輪付き) か、鎧の破片
	for (const auto& prop : life_.props)
		if (prop.active && !prop.sealed && prop.visual == 0xffffffffu) {
			Engine::Transform t;
			if (prop.orb) {
				float radius = prop.shard > 0 ? prop.shard : LifeOrbRadius(prop.reward);
				auto tint = LifeOrbColor(prop.reward);
				Engine::Vector4 color{tint.x, tint.y, tint.z, 1};
				// 砕けた欠片は元の物から弧を描いて飛んでくる
				V orbAt = prop.at;
				if (prop.shard > 0) {
					float u = std::clamp((life_.age - prop.shardStart) / .45f, 0.f, 1.f);
					orbAt = Lerp(prop.shardFrom, prop.at, u) + V{0, prop.shard * 4 * std::sin(3.1415927f * u), 0};
				}
				t.translate = EV(orbAt);
				t.translate.y += .12f * std::sin(life_.age * 2 + prop.at.x);
				t.scale = {radius, radius, radius};
				ctx.renderer->DrawMeshInstanced(sphere_, white_, t, color);
				t.scale = {radius * .45f, radius * .45f, radius * .45f};
				ctx.renderer->DrawMeshInstanced(sphere_, white_, t, {.9f, 1, 1, 1});
				for (int ring = 0; ring <= LifeOrbTier(prop.reward); ++ring) {
					float reach = radius * (1.25f + float(ring) * .38f);
					for (int segment = 0; segment < 24; ++segment) {
						float a = float(segment) * 6.2831853f / 24, b = float(segment + 1) * 6.2831853f / 24;
						ctx.renderer->DrawLine3D(
						    {prop.at.x + std::cos(a) * reach, prop.at.y - .8f, prop.at.z + std::sin(a) * reach},
						    {prop.at.x + std::cos(b) * reach, prop.at.y - .8f, prop.at.z + std::sin(b) * reach}, color);
					}
				}
				continue;
			}
			t.translate = EV(prop.at);
			float size = prop.required > 100 ? 1.35f : .55f;
			t.scale = {
			    size * swarmMeshes_[0].inverseExtent.x, size * .7f * swarmMeshes_[0].inverseExtent.y,
			    size * swarmMeshes_[0].inverseExtent.z};
			ctx.renderer->DrawMeshInstanced(
			    swarmMeshes_[0].handle, white_, t,
			    prop.required > 100 ? Engine::Vector4{.5f, .6f, .45f, 1} : Engine::Vector4{.65f, .78f, .4f, 1},
			    "Default");
		}
}
// 子分の印: 画面内なら頭上に小さな体力の棒、画面外なら端に向きの矢印を出す
void ChronoSystem::DrawLifeChildMarkers(GameContext& ctx) {
	UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
	auto viewProj = ctx.camera->View() * ctx.camera->Proj();
	for (size_t i = 1; i < life_.bodies.size(); ++i) {
		const auto& c = life_.bodies[i];
		if (c.mass <= 0)
			continue;
		auto tint = c.down ? Engine::Vector4{.45f, .5f, .55f, .8f} : LifeChildTint(c);
		V head = c.at + V{0, LifeRadii(c, life_.recipe).y * 1.6f + .6f, 0};
		DirectX::XMFLOAT4 clip;
		DirectX::XMStoreFloat4(
		    &clip, DirectX::XMVector4Transform(DirectX::XMVectorSet(head.x, head.y, head.z, 1), viewProj));
		float w = std::abs(clip.w) < .001f ? .001f : clip.w, x = (clip.x / w * .5f + .5f) * 1280,
		      y = (.5f - clip.y / w * .5f) * 720;
		if (clip.w > .1f && x > 24 && x < 1256 && y > 24 && y < 696) {
			if (c.down) {
				ui.Dot(x, y, 3, tint);
				continue;
			}
			ui.Fill({x - 15, y - 2, 30, 5}, {.01f, .02f, .02f, .75f});
			ui.Fill({x - 14, y - 1, 28 * std::clamp(c.health / std::max(1.f, c.maxHealth), 0.f, 1.f), 3}, tint);
			continue;
		}
		// 画面外: 中心から子分への向きで、HUD の帯より内側の縁に矢印を置く (後ろ側は向きを反転する)
		float dx = x - 640, dy = y - 320;
		if (clip.w <= .1f) {
			dx = -dx;
			dy = -dy;
		}
		float length = std::sqrt(dx * dx + dy * dy);
		if (length < .01f)
			continue;
		dx /= length;
		dy /= length;
		float reach = std::min(dx != 0 ? (596 / std::abs(dx)) : 1e9f, dy != 0 ? (262 / std::abs(dy)) : 1e9f),
		      ex = 640 + dx * reach, ey = 320 + dy * reach;
		ui.Dot(ex - dx * 10, ey - dy * 10, 11, {.01f, .02f, .02f, .6f});
		float side = 6;
		ui.Line(ex - dx * 16 - dy * side, ey - dy * 16 + dx * side, ex - dx * 4, ey - dy * 4, 3, tint);
		ui.Line(ex - dx * 16 + dy * side, ey - dy * 16 - dx * side, ex - dx * 4, ey - dy * 4, 3, tint);
	}
}
// 今の段階の敵の印: 画面内なら頭上に赤い下向きの印 (建物の向こうでも見える)、画面外なら端に向きの矢印
void ChronoSystem::DrawLifeEnemyMarkers(GameContext& ctx) {
	UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
	auto viewProj = ctx.camera->View() * ctx.camera->Proj();
	const V from = life_.bodies[0].at;
	// 今の段階の生きている敵を近い順に並べる
	std::vector<std::pair<float, const SwarmEnemy*>> targets;
	for (const auto& enemy : swarm_)
		if (SwarmAlive(enemy) && enemy.step == life_.step)
			targets.push_back({LifeDistance(from, enemy.at), &enemy});
	std::sort(targets.begin(), targets.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
	const Engine::Vector4 red{1, .24f, .18f, 1}, dark{.03f, .01f, .01f, .7f};
	float pulse = .5f + .5f * std::sin(life_.age * 6);
	int arrows = 0;
	for (const auto& [distance, enemy] : targets) {
		V head = enemy->at + V{0, 2.4f * enemy->scale + 2, 0};
		DirectX::XMFLOAT4 clip;
		DirectX::XMStoreFloat4(
		    &clip, DirectX::XMVector4Transform(DirectX::XMVectorSet(head.x, head.y, head.z, 1), viewProj));
		float w = std::abs(clip.w) < .001f ? .001f : clip.w, x = (clip.x / w * .5f + .5f) * 1280,
		      y = (.5f - clip.y / w * .5f) * 720;
		// 近いほど大きく濃い
		float closeness = std::clamp(1 - (distance - 40) / 360, .35f, 1.f);
		if (clip.w > .1f && x > 30 && x < 1250 && y > 30 && y < 690) {
			// 下向きの三角 (敵の頭を指す)
			float s = (6 + 5 * closeness) * (1 + .15f * pulse);
			auto color = UI::WithAlpha(red, .55f + .45f * closeness);
			ui.Dot(x, y - s * .5f, s * 1.15f, UI::WithAlpha(dark, .6f * closeness));
			for (float k = 0; k < 1; k += .25f) {
				float half = s * (1 - k);
				ui.Line(x - half, y - s + k * s * 1.6f, x + half, y - s + k * s * 1.6f, s * .45f, color);
			}
			continue;
		}
		// 画面外: 近い 12 体まで、中心から敵への向きで縁に矢印を置く (後ろ側は向きを反転する)
		if (arrows >= 12)
			continue;
		++arrows;
		float dx = x - 640, dy = y - 320;
		if (clip.w <= .1f) {
			dx = -dx;
			dy = -dy;
		}
		float length = std::sqrt(dx * dx + dy * dy);
		if (length < .01f)
			continue;
		dx /= length;
		dy /= length;
		float reach = std::min(dx != 0 ? (596 / std::abs(dx)) : 1e9f, dy != 0 ? (262 / std::abs(dy)) : 1e9f),
		      ex = 640 + dx * reach, ey = 320 + dy * reach;
		float size = 10 + 8 * closeness;
		auto color = UI::WithAlpha(red, .5f + .5f * closeness * (.7f + .3f * pulse));
		ui.Dot(ex - dx * size * .7f, ey - dy * size * .7f, size * .95f, dark);
		// 塗った矢じり: 根元から先へ細くなる線を重ねる
		for (float k = 0; k < 1; k += .2f) {
			float half = size * .65f * (1 - k);
			float bx = ex - dx * size * (1.2f - k), by = ey - dy * size * (1.2f - k);
			ui.Line(bx - dy * half, by + dx * half, bx + dy * half, by - dx * half, size * .25f, color);
		}
	}
}
// スライムの生活モードの UI: 結果・現在の段階・取り込みの大きさ・門の体力・体の状態・操作・変形・消火栓の照準・案内
void ChronoSystem::DrawSlimeLifeUI(entt::registry& r, GameContext& ctx) {
	// UI の準備
	UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
	if (ctx.useOverrideMouse)
		ui.SetPointer(ctx.overrideMouseX, ctx.overrideMouseY);
	auto& body = life_.bodies[0];
	(void)r;
	if (slimePlayerDemo_) {
		DrawSlimePlayerDemoUI(ctx);
		return;
	}
	// ポーズ中: 変形武器を作る画面だけは、止まった画面をポーズメニューの後ろに残す (ほかの HUD は出さない)
	if (ctx.paused) {
		if (BattleActive() && !finished_ && battle_.phase == BattleStep::Craft)
			DrawWeaponCraft(ctx);
		return;
	}
	// 変形の見せ場の間は HUD を隠し、見せ場の画面だけを描く
	if (showcase_.active && !life_.lab) {
		DrawMorphShowcase(ctx);
		return;
	}
	// 終わったら結果を表示する
	// 戦闘フェーズの HUD (DevourBattle.cpp)
	if (BattleActive() && !finished_) {
		DrawDevourBattleUI(ctx);
		// (作る画面は時計が無いので、右上の角に置く)
		UI::Scale::PauseMark(ui, battle_.phase != BattleStep::Craft);
		DrawLabUI(ctx);
		DrawExitFade(ctx);
		return;
	}
	if (finished_) {
		DrawDevourUI(ctx);
		DrawDevourBattleRecord(ctx);
		return;
	}
	{
		// 影付きの文字 (真下へずらした黒の上に重ねる)。align=1 なら x を右端、.5 なら中央にする
		const Engine::Vector4 hazard{.95f, .76f, .19f, 1}, slime{.61f, .89f, .23f, 1}, white{.96f, .96f, .94f, 1},
		    black{.08f, .08f, .08f, 1}, red{.84f, .2f, .16f, 1};
		auto shadowed = [&](const std::string& text, float x, float y, float size, Engine::Vector4 color,
		                    const char* font, float align = 0) {
			x -= ui.Width(text, size, font) * align;
			ui.Text(text, x, y + size * .09f, size, {0, 0, 0, .85f * color.w}, font);
			ui.Text(text, x, y, size, color, font);
		};
		auto spaced = [&](const std::string& text, float x, float y, float size, Engine::Vector4 color, float spacing,
		                  float align = 0) {
			x -= ui.SpacedWidth(text, size, spacing) * align;
			ui.Spaced(text, x + 1, y + 2, size, spacing, {0, 0, 0, .8f * color.w});
			return ui.Spaced(text, x, y, size, spacing, color);
		};
		// 吸収モード: 見出し・残りの敵・門・体力の代わりに、制限時間・大きさの段階・大きさを出す
		DrawDevourUI(ctx);
		DrawGrowthPhaseBar(ctx);
		DrawExitGates(ctx);
		DrawLabGimmicksUI(ctx);
		// 左下: 体力の数値と、工事の縞の上を満たすスライムのゲージ
		// 下中央: 今の形で使う操作だけを 1 枚の札に並べる (ゲーム全体で同じ「黒い台のキー + 名前」の見た目。UI::Scale::PromptBar)
		{
			namespace S = UI::Scale;
			bool unlocked = LifeCanMorph(body, life_.form);
			std::string attack = unlocked ? "変形" : "タックル";
			std::vector<S::Prompt> keys;
			// 変形した直後は、押した「変形」をそのまま残して光らせる (押したキーで変形したことが見て分かるように)
			constexpr float morphEcho = .8f;
			const bool morphEchoing = devour_ && morphPressAge_ < morphEcho;
			const S::Prompt absorbHint{S::KeyAbsorb, "吸収"}, back{S::KeyBack, "戻る"}, jump{S::KeyJump, "ジャンプ"};
			if (morphEchoing)
				keys = {{S::KeyMorph, "変形"}};
			else if (body.action == LifeAction::Hammer)
				keys = {{S::KeyMorph, "叩きつけ"}, {S::KeyMorph, "連続", "長押し"}, absorbHint, jump, back};
			else if (body.action == LifeAction::Hydrant)
				keys = {{S::KeyMorph, "放水"}, {S::KeyAbsorb, "水の防御"}, back};
			else if (body.action == LifeAction::Vacuum)
				// (掃除機のギミックでは吸収 (L) を出さない: 掃除機の間は吸い込むのが吸収の代わり)
				keys = {{S::KeyMorph, "吸い込む", "長押し"}, {S::KeyMove, "移動"}, back};
			else if (body.action == LifeAction::Spring)
				keys = {
				    {S::KeyMorph, "溜める", "長押し"},
				    {S::KeyMorph, "跳ぶ", "離す"},
				    {S::KeyMove, "向き"},
				    absorbHint,
				    back};
			else if (body.action == LifeAction::Tire)
				keys = {
				    {S::KeyMorph, "溜める", "長押し"},
				    {S::KeyMorph, "突進", "離す"},
				    {S::KeyMove, "曲がる"},
				    absorbHint,
				    back};
			else if (body.action == LifeAction::Signal) {
				const auto& signal = life_.signal;
				std::string next = SignalResting(signal)               ? "点検中"
				                   : signal.next == SignalColor::Red   ? "赤：足止め"
				                   : signal.next == SignalColor::Green ? "青：横断歩道"
				                                                       : "黄：マーカー";
				keys = {{S::KeyMorph, next}, absorbHint, back};
			} else if (GimmickRiding())
				GimmickRidePrompts(keys);
			else if (devourItemReady_)
				keys = {{S::KeyMorph, "変形"}};
			// 押したキーの台を光らせる (何を押して何が起きたかが、遊ぶ人にも動画を見る人にも分かるように)
			for (auto& key : keys)
				key.flash = morphEchoing                        ? 1 - morphPressAge_ / morphEcho
				            : S::SameKey(key.key, S::KeyMorph)  ? morphKeyFlash_
				            : S::SameKey(key.key, S::KeyAbsorb) ? absorbKeyFlash_
				                                                : 0.f;
			// 巻尺の上に出す
			S::PromptBar(ui, keys, 640, 568.f, 20.f);
		}
		// タイヤの溜め: 体の足元に、溜まった量のゲージを出す (溜めきると光る)
		if ((body.action == LifeAction::Tire || body.action == LifeAction::Spring) && body.weapon.charging) {
			DirectX::XMFLOAT4 clip;
			V foot = body.at - V{0, 1.25f, 0};
			DirectX::XMStoreFloat4(
			    &clip, DirectX::XMVector4Transform(
			               DirectX::XMVectorSet(foot.x, foot.y, foot.z, 1), ctx.camera->View() * ctx.camera->Proj()));
			if (clip.w > .1f) {
				float gx = std::clamp((clip.x / clip.w * .5f + .5f) * 1280, 90.f, 1190.f),
				      gy = std::clamp((.5f - clip.y / clip.w * .5f) * 720 + 18, 120.f, 560.f),
				      charge = body.weapon.charge;
				bool full = charge >= 1;
				ui.Fill({gx - 62, gy - 2, 124, 12}, black);
				ui.Fill({gx - 60, gy, 120, 8}, UI::WithAlpha(white, .25f));
				ui.Fill({gx - 60, gy, 120 * charge, 8}, full ? hazard : slime);
				if (full)
					ui.Halo(gx, gy + 4, 70, UI::WithAlpha(hazard, .35f + .2f * std::sin(life_.age * 20)));
				spaced(full ? "MAX" : "CHARGE", gx, gy + 12, 12, full ? hazard : white, 3, .5f);
			}
		}
		// 解放のお知らせかメッセージ (見出しの下)
		if (life_.hydrantNotice > 0)
			shadowed(
			    UI::UsingPad() ? "消火栓変形 解放！ 十字キー↓で変形 → RTで放水 / LTで防御"
			                   : "消火栓変形 解放！ 3で変形 → 左クリックで放水 / 右クリックで防御",
			    640, 190, 18, hazard, UI::JapaneseFont, .5f);
		else if (life_.signalNotice > 0)
			shadowed(
			    UI::UsingPad() ? "信号機変形 解放！ 十字キー←で変形 → RTで 赤 → 青 → 黄 の順に信号を出す"
			                   : "信号機変形 解放！ 4で変形 → 左クリックで 赤 → 青 → 黄 の順に信号を出す",
			    640, 190, 18, hazard, UI::JapaneseFont, .5f);
		else if (life_.tireNotice > 0)
			shadowed(
			    UI::UsingPad() ? "タイヤ変形 解放！ 十字キー→で変形 → RT長押しで回転を溜め、離して突進"
			                   : "タイヤ変形 解放！ 左長押しで回転を溜め、離して突進",
			    640, 190, 18, hazard, UI::JapaneseFont, .5f);
		// ランクの知らせ (HUD の赤い札と次の目標) が出ている間は、その下へずらして重ねない
		else if (life_.messageAge > 0)
			UI::Scale::Notice(
			    ui, life_.message, 640,
			    devour_ && !finished_ && devourClock_.flash > 0 && DevourTutorialQuiet() ? UI::Scale::RankNoticeY
			                                                                             : 130.f);
		DrawSignalUI(ctx);
		DrawLifeEnemyMarkers(ctx);
		DrawLifeChildMarkers(ctx);
		// 消火栓の照準: 届かない・遮られるときは金色にして着弾点に印を付ける
		if (hydrantAim_.active) {
			bool obstructed = hydrantAim_.blocked || !hydrantAim_.reachable;
			Engine::Vector4 color = !body.weapon.ready  ? UI::Muted
			                        : obstructed        ? UI::Gold
			                        : hydrantAim_.enemy ? Engine::Vector4{1, .36f, .24f, 1}
			                                            : Engine::Vector4{.65f, 1, 1, 1};
			// 暗い縁で、空・ガラス・明るい水に対しても見やすくする
			for (auto bar :
			     {UI::Rect{626, 359, 8, 2}, UI::Rect{646, 359, 8, 2}, UI::Rect{639, 346, 2, 8},
			      UI::Rect{639, 366, 2, 8}}) {
				ui.Fill({bar.x - 1, bar.y - 1, bar.w + 2, bar.h + 2}, {.015f, .025f, .03f, .9f});
				ui.Fill(bar, color);
			}
			ui.Dot(640, 360, 2.8f, {.015f, .025f, .03f, .9f});
			ui.Dot(640, 360, 1.4f, color);
			if (obstructed) {
				ui.Center(
				    hydrantAim_.blocked ? "射線が遮られています" : "射程外", 640, 386, 13, UI::Gold, UI::JapaneseFont);
				DirectX::XMFLOAT4 clip;
				const auto& point = hydrantAim_.impact;
				DirectX::XMStoreFloat4(
				    &clip,
				    DirectX::XMVector4Transform(
				        DirectX::XMVectorSet(point.x, point.y, point.z, 1), ctx.camera->View() * ctx.camera->Proj()));
				if (clip.w > .1f) {
					float x = (clip.x / clip.w * .5f + .5f) * 1280, y = (.5f - clip.y / clip.w * .5f) * 720;
					if (x > 10 && x < 1270 && y > 110 && y < 575) {
						ui.Line(x - 4, y - 4, x + 4, y + 4, 2, UI::Gold);
						ui.Line(x - 4, y + 4, x + 4, y - 4, 2, UI::Gold);
					}
				}
			}
		}
		// ポーズの印 (ステージの紹介のカットの間は、ほかの HUD と同じく出さない)
		if (!(DevourTutorialCutscene() && devourTutorial_.step == 5))
			UI::Scale::PauseMark(ui, !DevourTutorialGrowing());
		// 最初のチュートリアルの課題と巻尺の説明 (他の表示の上に重ねる)
		DrawDevourTutorial(ctx);
	}
	// 武器づくりへ進む前の確認の窓と、移る前の暗転 (いちばん上に重ねる)
	DrawExitAsk(ctx);
	DrawExitFade(ctx);
}

} // namespace Game
