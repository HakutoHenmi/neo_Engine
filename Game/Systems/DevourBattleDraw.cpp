// DevourBattleDraw.cpp
// チャレンジの描画・画面の表示と、選ぶ札・テスト用の準備。
#include "DevourBattleShared.h"

namespace Game {

// 見た目: 投げた物・置いた物はその物のモデル (無ければ描かない)、飴玉はアメのモデル。水の粒・効果の粒は描かない
void ChronoSystem::DrawDevourBattle(GameContext& ctx) {
	// 結果の積み木の山: 場に残った積み木と、降ってきて積もる山を描く
	if (finished_) {
		if (BlocksPileResult()) {
			DrawChallenge(ctx);
			DrawBlocksPile(ctx);
		}
		return;
	}
	if (!BattleActive())
		return;
	// 積み木の街のまわりの景色 (変形武器を作る画面では、背景の箱に隠れるので描かない)
	if (BlocksStageActive() && battle_.phase != BattleStep::Craft)
		DrawStageScenery(ctx);
	const auto& b = battle_;
	const auto& body = life_.bodies[0];
	DrawChallenge(ctx);
	// デバッグ実験室の床の輪 (ギミックの場所へ行く)
	DrawLab(ctx);
	// 変形武器を作る画面: 見本の窓にステージが映らないよう、スライムのまわりを背景の箱で囲む
	DrawCraftBackdrop(ctx);
	// (見た目の無い物の代わりの玉・飛んだ跡や当たったときの効果の粒・水の玉・ふわふわの粒は描かない。技の物 (モデル) だけを見せる)
	// 飛ぶ物のモデルは、弾の位置を真ん中にして描く (下の面を弾の位置から半分下げると、寝かせた細長い物 (鉛筆) が丸ごと弾より下になり、
	// 地面すれすれの弾では地面に埋まって見えない)
	auto propAround = [&](uint32_t visual, V at, float size, float yaw, float tilt) {
		auto found = cityVisuals_.find(visual);
		if (found == cityVisuals_.end())
			return;
		const auto& v = found->second;
		const float big = std::max(v.height, 2 * (std::max(v.half.x, v.half.z) + v.round)),
		            half = v.height * (size / std::max(.01f, big)) * .5f;
		DrawBattleProp(ctx, visual, at - V{0, half, 0}, size, yaw, tilt);
	};
	// (F4) 変形武器の形の間は、材料の物を体の中のそれぞれの所に浮かべる (どれを混ぜた武器か分かるように)。形になるにつれて大きくなり、ゆっくり回る
	// (作る画面では、見本の窓に映るスライムにも、今の材料で並べる)
	const bool crafting = b.phase == BattleStep::Craft;
	const BattleWeapon shownWeapon = crafting ? CraftedWeapon() : b.weapon;
	if ((WeaponsActive() || crafting) && b.weaponShape > 0 && b.weaponForm > 0)
		if (const auto* g = WeaponShapeOf(b.weaponShape)) {
			const float scale = LifeScale(body.mass),
			            grow = std::clamp(b.weaponAge / .3f, 0.f, 1.f) * std::clamp(b.weaponForm / .15f, 0.f, 1.f);
			V f = body.forward;
			f.y = 0;
			f = Length(f) > .01f ? Unit(f) : V{0, 0, 1};
			const V right{f.z, 0, -f.x};
			// (J3) 土台に並べる本物のモデル: 並べた所に、形の向きのまま半分沈めて描く (物の場の座標 → モデルの座標は
			// ItemProfileRules.h のそろえ方: 左右前後の真ん中・一番下を 0、一番長い辺を 2。場の原点は profile.look.center)
			if (!g->models.empty()) {
				static std::map<std::string, bool> hasModel;
				for (const auto& m : g->models) {
					if (m.item >= shownWeapon.filled)
						continue;
					const std::string& id = shownWeapon.ids[m.item];
					auto known = hasModel.find(id);
					if (known == hasModel.end())
						known = hasModel.emplace(id, std::filesystem::exists("Resources/Models/Lowpoly/" + id + ".obj"))
						            .first;
					const ItemProfile* prof = ItemProfileOf(id);
					if (!known->second || !prof)
						continue;
					const auto& low = LowModelOf(id);
					const V size = low.hi - low.lo;
					const float kk = 2 / std::max({size.x, size.y, size.z, 1e-4f});
					const V mid{(low.lo.x + low.hi.x) * .5f, low.lo.y, (low.lo.z + low.hi.z) * .5f};
					// 左右に映した物は向きが鏡になるので、左右の向きに一番近い軸を裏返して、回転にする (裏返しの面にしない)
					std::array<V, 3> axes = m.axes;
					if (m.mirrored) {
						int flip = 0;
						for (int a = 1; a < 3; ++a)
							if (std::abs(axes[size_t(a)].x) > std::abs(axes[size_t(flip)].x))
								flip = a;
						axes[size_t(flip)] = axes[size_t(flip)] * -1.f;
					}
					// 形の座標 → 世界: 体の向き (right・上・f) に回し、体の大きさ scale と、形になる途中の大きさ grow をかける
					// (積み木の街では、体の形と同じく坂の傾きに合わせて回す: 坂で物が体の外へ出ないように)
					auto world = [&](V v) {
						v = BodyTiltApply(v);
						return right * v.x + V{0, v.y, 0} + f * v.z;
					};
					// (液体が形に寄るのは少し遅れるので、モデルは形になって MotifModelDelay 秒たってから出す。先に出ると体の外に浮いて見える)
					const float s =
					    m.scale * grow * std::clamp((b.weaponAge - MotifModelDelay) / MotifModelFade, 0.f, 1.f);
					// 車輪・履帯の物: 進んだ長さ ÷ 回る半径 だけ、横 (x) 向きの軸のまわりに回す (前へ進むと上の側が前へ動く向き)。
					// 車輪の輪は輪の中心のまわりに場所ごと回り、その場で回る物は向きだけが回る
					V pos = m.pos;
					if (m.spin) {
						const float a = b.wheelTravel / std::max(m.radius * scale, .05f), c = std::cos(a),
						            sn = std::sin(a);
						auto roll = [&](V v) { return V{v.x, v.y * c - v.z * sn, v.y * sn + v.z * c}; };
						pos = m.pivot + roll(m.pos - m.pivot);
						for (auto& axis : axes)
							axis = roll(axis);
					}
					// (スライムの型に置いた物は、置いた部品の動きで場所と向きを回す: はばたく羽・回るプロペラ・かむあご)
					const V local = m.piece >= 0 ? WeaponShapePoseAs(b.weaponShape, m.piece, pos, b.weaponPose)
					                             : WeaponShapePose(b.weaponShape, pos, b.weaponPose);
					if (m.piece >= 0)
						for (auto& axis : axes) {
							const V moved = WeaponShapePoseAs(b.weaponShape, m.piece, pos + axis, b.weaponPose) - local;
							if (Length(moved) > 1e-4f)
								axis = Unit(moved);
						}
					V origin = local;
					// (raw の物は、モデルの点 at を置いた所に。ほかは物の範囲の真ん中)
					const float offs[3] = {
					    m.raw ? m.at.x * kk : mid.x * kk + prof->look.center.x,
					    m.raw ? m.at.y * kk : mid.y * kk + prof->look.center.y,
					    m.raw ? m.at.z * kk : mid.z * kk + prof->look.center.z};
					for (int a = 0; a < 3; ++a)
						origin = origin - axes[size_t(a)] * (s * offs[a]);
					const V at = body.at + V{0, -1.25f, 0} + world(origin) * scale;
					Engine::Matrix4x4 mat{};
					for (int a = 0; a < 3; ++a) {
						const V row = world(axes[size_t(a)]) * (s * kk * scale);
						mat.m[a][0] = row.x;
						mat.m[a][1] = row.y;
						mat.m[a][2] = row.z;
						mat.m[a][3] = 0;
					}
					mat.m[3][0] = at.x;
					mat.m[3][1] = at.y;
					mat.m[3][2] = at.z;
					mat.m[3][3] = 1;
					if (s * scale > .01f)
						ctx.renderer->DrawMeshInstanced(
						    low.mesh, lowPalette_, mat, {1, 1, 1, 1}, "LowpolySurface", lowMaps_);
				}
			}
			for (int i = 0; i < std::min(g->anchors, shownWeapon.filled); ++i) {
				// (J3) モデルを並べた形では、浮かべるのは 1 つ目の物 (土台の比率を決めた物) だけ
				// (スライムの型では、形に置いた物は浮かべない (anchorFit が 0))
				if (!g->models.empty() && !g->motif.empty() && i > 0)
					break;
				const V local = BodyTiltApply(WeaponShapePose(b.weaponShape, g->anchor[size_t(i)], b.weaponPose));
				const float size = 2 * g->anchorFit[size_t(i)] * scale * grow;
				if (size < .05f)
					continue;
				const V at = body.at + V{0, -1.25f, 0} + right * (local.x * scale) + V{0, local.y * scale, 0} +
				             f * (local.z * scale);
				DrawBattleProp(
				    ctx, shownWeapon.items[size_t(i)].visual, at - V{0, size * .5f, 0}, size,
				    std::atan2(f.x, f.z) + life_.age * .6f * (i % 2 ? -1.f : 1.f), 0);
			}
		}
	// (変形武器を作る画面では、見本の撃ち方の弾を描く)
	for (const auto& s : crafting ? b.craft.demoShots : b.shots) {
		if (s.style == 1) {
			// 飴玉 (アメのモデル。回りながら飛ぶ)
			const auto& m = LowModelOf("candy");
			Engine::Transform t;
			const float scale = LowScaleFor("candy", s.radius * 3.2f);
			t.scale = {scale, scale, scale};
			t.rotate = {s.age * 9, s.age * 6, 0};
			t.translate = EV(s.at - V{0, (m.lo.y + m.hi.y) * .5f * scale, 0});
			ctx.renderer->DrawMeshInstanced(m.mesh, lowPalette_, t, {1, 1, 1, 1}, "LowpolySurface", lowMaps_);
		} else if (s.style == 2)
			continue;
		else if (s.style == 5) {
			// 完全版 ロケットの弾: 噴射口・燃料タンク・ロケットの先のモデルを、飛ぶ向きに縦につないだ小さなロケット (後ろに火)
			// (モデルは立てた形 (y が上)。x 回しで y を前 (z) へ寝かせ、y 回しで飛ぶ向きへ向ける)
			const V dir = Length(s.velocity) > .01f ? Unit(s.velocity) : V{0, 0, 1};
			const float yaw = std::atan2(dir.x, dir.z), pitch = 1.5707963f - std::asin(std::clamp(dir.y, -1.f, 1.f));
			const char* parts[3] = {"rocket_nozzle", "rocket_tank", "rocket_nose"};
			float total = 0;
			for (const char* id : parts) {
				const auto& m = LowModelOf(id);
				total += m.hi.y - m.lo.y;
			}
			const float k = s.size * KitRocketShotLength / std::max(total, .001f);
			float along = -total * k * .5f;
			for (const char* id : parts) {
				const auto& m = LowModelOf(id);
				Engine::Transform t;
				t.scale = {k, k, k};
				t.rotate = {pitch, yaw, s.age * 4};
				t.translate = EV(s.at + dir * (along - m.lo.y * k));
				ctx.renderer->DrawMeshInstanced(m.mesh, lowPalette_, t, {1, 1, 1, 1}, "LowpolySurface", lowMaps_);
				along += (m.hi.y - m.lo.y) * k;
			}
			// 噴射の火 (またたく橙と黄の玉)
			Engine::Transform t;
			const float flame = s.size * .22f * (1 + .25f * std::sin(s.age * 40));
			t.translate = EV(s.at - dir * (total * k * .5f + flame * .8f));
			t.scale = {flame, flame, flame};
			ctx.renderer->DrawMeshInstanced(sphere_, white_, t, {1, .55f, .12f, 1});
			t.translate = EV(s.at - dir * (total * k * .5f + flame * .3f));
			t.scale = {flame * .6f, flame * .6f, flame * .6f};
			ctx.renderer->DrawMeshInstanced(sphere_, white_, t, {1, .95f, .5f, 1});
		} else if (s.style == 3 || s.style == 4) {
			// 魔法の光の弾 (明るい黄色の玉がまたたき、まわりに小さな光の粒が回る) と、海賊船の大砲の玉 (黒い鉄の玉)
			Engine::Transform t;
			t.translate = EV(s.at);
			if (s.style == 3) {
				const float r = s.radius * (1.05f + .2f * std::sin(s.age * 18));
				t.scale = {r, r, r};
				ctx.renderer->DrawMeshInstanced(sphere_, white_, t, {1, .97f, .55f, 1});
				for (int k = 0; k < 3; ++k) {
					const float a = s.age * 9 + float(k) * 2.094f;
					t.translate = EV(s.at + V{std::cos(a), std::sin(a * .7f) * .5f, std::sin(a)} * (s.radius * 1.9f));
					t.scale = {s.radius * .3f, s.radius * .3f, s.radius * .3f};
					ctx.renderer->DrawMeshInstanced(sphere_, white_, t, {.75f, .9f, 1, 1});
				}
			} else {
				t.scale = {s.radius, s.radius, s.radius};
				ctx.renderer->DrawMeshInstanced(sphere_, white_, t, {.16f, .16f, .2f, 1});
			}
		} else if (s.mode != BattleAction::Throw) {
			// 飛び道具: 進む向きを向いて飛ぶ。十円玉と輪とボールは回る
			// (十円玉とトランプは寝かせたモデルなので、起こして面を見せる。鉛筆はモデルの長い向き (x) を進む向きへ向ける)
			float yaw = std::atan2(s.velocity.x, s.velocity.z), tilt = 0;
			if (s.mode == BattleAction::Coin || s.mode == BattleAction::Disc || s.mode == BattleAction::Bounce)
				yaw += s.spin;
			if (s.mode == BattleAction::Coin || s.mode == BattleAction::Fan || s.mode == BattleAction::Sticky)
				tilt = 1.2f;
			if (s.mode == BattleAction::Bounce)
				tilt = s.spin * .7f;
			if (s.mode == BattleAction::Pierce)
				yaw -= 1.5707963f;
			if (cityVisuals_.count(s.visual))
				propAround(s.visual, s.at, s.size, yaw, tilt);
		} else
			DrawCityPropInTentacle(ctx, s.visual, s.at, 1.f);
	}
	// 完全版 消防車の放水: 水の粒を小さな球で描く (流体の計算はしない)。流れる粒は進む向きへ少し伸ばし、
	// 3 つに 1 つは白っぽくして水の筋に見せる。しぶきは消える前に小さくなる
	for (size_t k = 0; k < b.water.size(); ++k) {
		const auto& d = b.water[k];
		Engine::Transform t;
		t.translate = EV(d.at);
		const float fade = d.splash ? std::clamp((d.life - d.age) / .25f, 0.f, 1.f) : 1.f;
		float s = d.size * (d.splash ? .5f + .5f * fade : std::min(1.f, .4f + d.age * 6));
		Engine::Vector4 color = k % 3 == 0 ? Engine::Vector4{.85f, .95f, 1, 1} : Engine::Vector4{.35f, .68f, 1, 1};
		// 炎の粒: 出たては小さく黄色、ふくらみながら橙から赤へ、最後は暗く小さくなって消える
		if (d.fire) {
			const float u = std::clamp(d.age / std::max(d.life, .01f), 0.f, 1.f);
			s = d.size * (.5f + 1.6f * u) * (u > .8f ? (1 - u) / .2f : 1.f);
			color = u < .3f ? Engine::Vector4{1, .95f - u, .4f - u, 1}
			                : Engine::Vector4{1 - .5f * (u - .3f), .65f - .9f * (u - .3f), .1f, 1};
		}
		t.scale = {s, s, s};
		ctx.renderer->DrawMeshInstanced(sphere_, white_, t, color);
	}
	// 置いた物
	for (const auto& pl : b.placed) {
		switch (pl.kind) {
		case BattleAction::Marbles: {
			if (cityVisuals_.count(pl.visual))
				DrawBattleProp(ctx, pl.visual, pl.at - V{0, pl.size * .5f, 0}, pl.size * 1.4f, pl.age * 3, 0);
			break;
		}
		case BattleAction::Tower: {
			// 横に 5 列・縦に 3 段の積み木 (崩れる最後の 0.3 秒は前へ倒れる)
			const V side{pl.dir.z, 0, -pl.dir.x};
			const float yaw = std::atan2(pl.dir.x, pl.dir.z),
			            fall = std::clamp((pl.age - (pl.life - .3f)) / .3f, 0.f, 1.f);
			const float cube = pl.size, rise = std::min(1.f, pl.age / .25f);
			for (int row = 0; row < 3; ++row)
				for (int col = 0; col < 5; ++col) {
					V at = pl.at + side * (pl.radius * (float(col) / 2.f - 1)) +
					       V{0, cube * 1.1f * float(row) * rise, 0} + pl.dir * (cube * 1.4f * float(row) * fall);
					if (cityVisuals_.count(pl.visual))
						DrawBattleProp(ctx, pl.visual, at, cube, yaw + .2f * float((row + col) % 3 - 1), fall * 1.2f);
				}
			break;
		}
		case BattleAction::Domino: {
			const float fall =
			    std::clamp((pl.age - (BattleDominoStart + BattleDominoStep * float(pl.index))) / .15f, 0.f, 1.f);
			const float rise = std::min(1.f, pl.age / .15f);
			if (rise < 1 && pl.index > int(pl.age / .02f))
				break;
			if (cityVisuals_.count(pl.visual))
				DrawBattleProp(ctx, pl.visual, pl.at, pl.size, std::atan2(pl.dir.x, pl.dir.z), 1.45f * fall * fall);
			break;
		}
		case BattleAction::Paint: {
			// 塗った床: 平たくつぶした球 (最後の 1 秒で小さくなる)
			const float fade = std::clamp(pl.life - pl.age, 0.f, 1.f), grow = std::min(1.f, pl.age / .2f);
			Engine::Transform t;
			t.translate = EV(pl.at + V{0, .15f, 0});
			const float r2 = pl.radius * grow * (.6f + .4f * fade);
			t.scale = {r2, .12f, r2};
			ctx.renderer->DrawMeshInstanced(sphere_, white_, t, pl.color);
			break;
		}
		case BattleAction::Read:
			if (cityVisuals_.count(pl.visual))
				DrawBattleProp(ctx, pl.visual, pl.at, pl.size, 0, 0);
			break;
		case BattleAction::Beckon:
			if (cityVisuals_.count(pl.visual))
				DrawBattleProp(
				    ctx, pl.visual, pl.at, pl.size * std::min(1.f, pl.age * 4), 3.14159f + std::sin(pl.age * 12) * .3f,
				    0);
			break;
		case BattleAction::Cage:
			if (cityVisuals_.count(pl.visual))
				DrawBattleProp(ctx, pl.visual, pl.at, pl.size, pl.age * .5f, 3.14159f);
			break;
		case BattleAction::Smell: {
			// においの雲: 地面に広がる緑がかった雲と、ゆらゆら立ちのぼる粒
			const float fade = std::clamp(pl.life - pl.age, 0.f, 1.f), grow = std::min(1.f, pl.age / .3f);
			Engine::Transform t;
			t.translate = EV(pl.at + V{0, .2f, 0});
			const float r2 = pl.radius * grow * (.6f + .4f * fade);
			t.scale = {r2, .15f, r2};
			ctx.renderer->DrawMeshInstanced(sphere_, white_, t, {.65f, .75f, .45f, 1});
			break;
		}
		case BattleAction::Decoy: {
			// ぬいぐるみ: 跳ねる。弾ける直前はふくらむ
			const float hop = std::abs(std::sin(pl.age * 6)) * pl.size * .25f,
			            swell = 1 + .4f * std::clamp((pl.age - (pl.life - .6f)) / .6f, 0.f, 1.f);
			if (cityVisuals_.count(pl.visual))
				DrawBattleProp(ctx, pl.visual, pl.at + V{0, hop, 0}, pl.size * swell * 1.4f, pl.age * 2, 0);
			break;
		}
		default:
			break;
		}
	}
}

// 戦闘の HUD (チリツモの巻尺のデザイン): 左上にチャレンジの名前と遊び方と効き目、上の真ん中にスコアとコンボ、右上に残り時間、
// 下の真ん中に変形武器のステッカー
void ChronoSystem::DrawDevourBattleUI(GameContext& ctx) {
	using namespace UI::Scale;
	// 変形武器を作る画面
	if (battle_.phase == BattleStep::Craft) {
		DrawWeaponCraft(ctx);
		return;
	}
	UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
	auto& b = battle_;
	const auto& info = ChallengeOf(b.challenge);
	const Engine::Vector4 cream{.99f, .97f, .925f, 1}, used{.9f, .84f, .59f, 1}, gray{.6f, .6f, .6f, 1};
	// ---- 左上: チャレンジの名前と遊び方 ----
	{
		const std::string name = info.name, sub = info.goal, status = ChallengeStatus();
		const float x = 24, top = 24,
		            w = std::max({ui.Width(name, 30, Jp), ui.Width(sub, 20, Jp), ui.Width(status, 18, Jp)}) + 32,
		            h = status.empty() ? 90.f : 120.f;
		Plate(ui, {x, top, w, h}, Yellow);
		ui.TextMid(name, x + 16, top + 25, 30, Black, Jp);
		ui.Fill({x, top + 50, w, 3}, Black);
		ui.Text(sub, x + 16, top + 58, 20, Black, Jp);
		if (!status.empty())
			ui.Text(status, x + 16, top + 88, 18, Black, Jp);
		std::string buffs;
		if (b.guard > 0)
			buffs += "守り " + std::to_string(int(std::ceil(b.guard))) + "秒  ";
		if (b.regen > 0)
			buffs += "回復中 " + std::to_string(int(std::ceil(b.regen))) + "秒  ";
		if (b.fluff > 0)
			buffs += "ふわふわ " + std::to_string(int(std::ceil(b.fluff))) + "秒  ";
		if (b.snack > 0)
			buffs += "おやつパワー " + std::to_string(int(std::ceil(b.snack))) + "秒  ";
		if (b.heavy > 0)
			buffs += "重い体 " + std::to_string(int(std::ceil(b.heavy))) + "秒  ";
		if (b.timeStop > 0)
			buffs += "時計停止中  ";
		if (!buffs.empty()) {
			const float bw = ui.Width(buffs, 18, Jp) + 24;
			Plate(ui, {x, top + h + 16, bw, 32}, cream, 3, 4);
			ui.TextMid(buffs, x + 12, top + h + 32, 18, Black, Jp);
		}
	}
	// ---- 上の真ん中: スコアとコンボ、自己ベスト ----
	{
		const std::string value = std::to_string(b.score);
		const float vw = ui.Width(value, 52, Num), lw = ui.Width("スコア", 22, Jp), w = std::max(220.f, vw + lw + 48),
		            x = 640 - w * .5f, top = 24;
		Plate(ui, {x, top, w, 70}, Yellow);
		ui.TextMid("スコア", x + 16, top + 35, 22, Black, Jp);
		ui.TextMid(value, x + w - 16 - vw, top + 35, 52, Black, Num);
		const bool beat = b.best > 0 && b.score > b.best;
		const std::string best = beat         ? std::string("自己ベスト更新中！")
		                         : b.best > 0 ? "自己ベスト " + std::to_string(b.best)
		                                      : std::string("初挑戦");
		const float bw = ui.Width(best, 18, Jp) + 24;
		Plate(ui, {640 - bw * .5f, top + 84, bw, 30}, beat ? Red : cream, 3, 4);
		ui.TextMid(best, 640 - bw * .5f + 12, top + 99, 18, beat ? White : Black, Jp);
		if (b.combo > 1) {
			char text[32];
			snprintf(text, sizeof(text), "%dコンボ ×%.1f", b.combo, ChallengeComboScale(b.combo));
			const float kick = std::clamp((b.comboClock - (ChallengeComboWindow - .2f)) / .2f, 0.f, 1.f),
			            size = 26 * (1 + .25f * kick);
			const float cw = ui.Width(text, size, Jp) + 28;
			Plate(ui, {x + w + 16, top + 12, cw, size * 1.6f}, Red, 3, 4);
			ui.TextMid(text, x + w + 30, top + 12 + size * .8f, size, White, Jp);
		}
	}
	// ---- 右上: 残り時間の円ゲージ。デバッグ実験室は時間なし ----
	if (LabActive()) {
		const std::string label = "時間なし";
		const float w = ui.Width(label, 26, Jp) + 40, x = 1280 - 24 - w;
		Plate(ui, {x, 24, w, 70}, Yellow);
		ui.TextMid(label, x + 20, 24 + 35, 26, Black, Jp);
	} else {
		TimeDial(
		    ui, 1280 - 28 - TimeDialOuter, 28 + TimeDialOuter, std::max(0.f, b.time - b.clock), b.time, life_.age,
		    b.phase == BattleStep::Fight);
	}
	// ---- 下の真ん中: 変形武器のステッカー ----
	if (WeaponsActive())
		DrawWeaponStickers(ctx);
	// 得点や拾った物の文字 (その場所に浮かべる)
	for (const auto& pop : b.pops) {
		float x, y;
		if (!GimmickScreen(ctx, pop.at, x, y))
			continue;
		const float a = 1 - pop.age;
		ui.Text(pop.text, x - ui.Width(pop.text, 24, Jp) * .5f, y - 40 * pop.age, 24, UI::WithAlpha(pop.color, a), Jp);
	}
	// 始まりの演出・知らせ・終わり (黄色の札に墨の文字)
	auto banner = [&](const std::string& text, float size, float y, Engine::Vector4 fill, Engine::Vector4 ink,
	                  float alpha) {
		const float w = ui.Width(text, size, Jp) + 40;
		ui.MultiplyAlpha(alpha);
		Plate(ui, {640 - w * .5f, y, w, size * 1.35f}, fill, 3, 5);
		ui.TextMid(text, 640 - w * .5f + 20, y + size * .675f, size, ink, Jp);
		ui.MultiplyAlpha(alpha > 0 ? 1 / alpha : 1);
	};
	if (b.phase == BattleStep::Intro) {
		const float a = std::min(1.f, b.intro * 3);
		banner("チャレンジ開始！", 30, 190, Red, White, a);
		banner(info.name, 56, 240, Yellow, Black, a);
		banner(info.goal, 24, 330, cream, Black, a);
		banner("制限時間 " + Clock(b.time), 22, 382, cream, Black, a);
	} else if (b.messageAge > 0)
		banner(b.message, 24, 208, cream, Black, std::min(1.f, b.messageAge * 2));
	if (coach_.hint == HintBlocks)
		DrawBlocksCoach(ctx);
	if (b.phase == BattleStep::Over) {
		banner("タイムアップ！", 56, 220, Yellow, Black, 1);
		banner("スコア " + std::to_string(b.score), 40, 310, cream, Black, 1);
		if (b.score > b.best && b.best > 0)
			banner("自己ベスト更新！", 26, 380, Red, White, 1);
	}
}

// 結果画面に重ねるチャレンジの記録と、チャレンジだけやり直す案内
void ChronoSystem::DrawDevourBattleRecord(GameContext& ctx) {
	const auto& b = battle_;
	// (こわした積み木の山の結果では、記録はその画面の中に出す)
	if (b.tries <= 0 || finishAge_ < 1.f || BlocksPileResult())
		return;
	UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
	ui.MultiplyAlpha(std::min(1.f, (finishAge_ - 1) / .4f));
	const Engine::Vector4 hazard{.95f, .76f, .19f, 1}, white{.96f, .96f, .94f, 1}, red{.95f, .35f, .3f, 1};
	const UI::Rect panel{830, 450, 420, 170};
	ui.Fill(panel, {0, 0, 0, .6f});
	auto text = [&](const std::string& s, float x, float y, float size, Engine::Vector4 color) {
		ui.Text(s, x, y, size, color, UI::JapaneseFont);
	};
	{
		text(ChallengeOf(b.challenge).name, panel.x + 16, panel.y + 10, 24, hazard);
		text("スコア " + std::to_string(b.score), panel.x + 16, panel.y + 44, 28, white);
		if (b.newBest)
			text("自己ベスト更新！", panel.x + 230, panel.y + 50, 20, red);
		else {
			const auto best = challengeBests_.find(ChallengeBestKey(CurrentDevourStage().id, b.challenge));
			if (best != challengeBests_.end() && best->second > 0)
				text("自己ベスト " + std::to_string(best->second), panel.x + 230, panel.y + 50, 20, white);
		}
		text(
		    "チャレンジの時間 " + UI::Scale::Clock(b.time) + "   使った物 " + std::to_string(b.spent) + " 回",
		    panel.x + 16, panel.y + 84, 18, white);
	}
	text(std::to_string(b.tries) + " 回目", panel.x + 16, panel.y + 112, 18, white);
	text("L / Bボタン: チャレンジだけやり直す", panel.x + 16, panel.y + 136, 20, hazard);
}

// ---- 変形チャレンジの成長の間の部分 ----
// このステージで挑むチャレンジを決める: --challenge=id で決められる。無ければランダム (どれも遊べるチャレンジの中から)
void ChronoSystem::PickChallenge() {
	// (遊べないチャレンジ (色ぬり) は、指定されても選ばない)
	const int forced = ChallengeIndexOf(ArgText(L"--challenge="));
	if (forced >= 0 && ChallengeReady(ChallengeKind(forced))) {
		challenge_ = ChallengeKind(forced);
		return;
	}
	// デバッグ実験室は積み木
	if (DebugLab().active) {
		challenge_ = ChallengeKind::Blocks;
		return;
	}
	// タイトルの隠しコマンドのチャレンジ直行: 札で選んだチャレンジ
	if (QuickChallenge().active && ChallengeReady(ChallengeKind(QuickChallenge().kind))) {
		challenge_ = ChallengeKind(QuickChallenge().kind);
		return;
	}
	// (ランダムに選ぶのは、できあがっているチャレンジだけ)
	static std::mt19937 random{std::random_device{}()};
	std::vector<ChallengeKind> ready;
	for (int i = 0; i < ChallengeKindCount; ++i)
		if (ChallengeReady(ChallengeKind(i)))
			ready.push_back(ChallengeKind(i));
	challenge_ = ready.empty() ? ChallengeKind::Blocks
	                           : ready[size_t(std::uniform_int_distribution<int>(0, int(ready.size()) - 1)(random))];
}

// 成長の間: 長押しでチャレンジへ移る。残り ChallengeAutoAt 秒になったら自動で移る。移ったら true
// (チュートリアルの間は時計が止まっているので、自分でも移れない)
bool ChronoSystem::TickChallengeMove(Player& p, float dt, bool held) {
	if (!devour_ || finished_ || !BattleEnabled() || LabGimmicks()) {
		challengeHold_ = 0;
		return false;
	}
	if (DevourTutorialHolding()) {
		challengeHold_ = 0;
		return false;
	}
	// (時間のヒントを Enter / Y で閉じたら、離すまでは数えない: 閉じた押し続けで移らないように)
	if (challengeHoldBlocked_) {
		challengeHoldBlocked_ = held;
		challengeHold_ = 0;
		held = false;
	}
	// 材料が足りないうちは移れない (長押しも数えず、残り時間でも移らない。時間切れなら結果画面へ: FinishDevour)
	if (!ChallengeMaterialsReady()) {
		challengeHold_ = 0;
		return false;
	}
	challengeHold_ = held ? challengeHold_ + dt : 0.f;
	if (challengeHold_ >= ChallengeMoveHold) {
		challengeHold_ = 0;
		challengeMoved_ = true;
		PlayDevourSound(devourSounds_.rankUp, .8f);
		FinishDevour(p);
		return true;
	}
	if (devourClock_.left <= ChallengeAutoAt) {
		challengeHold_ = 0;
		FinishDevour(p);
		return true;
	}
	return false;
}

// 武器づくりの材料になる物の数: StartDevourBattle で袋に入れるのと同じ数え方 (建物は除き、bundle 個ずつの束で 1 つ)
int ChronoSystem::ChallengeMaterialCount() const {
	std::map<std::string, int> kinds;
	for (const auto& eaten : devourEaten_) {
		bool building = false;
		ActionOfId(eaten.id, building);
		if (!building)
			++kinds[eaten.id];
	}
	int count = 0;
	for (const auto& [id, n] : kinds) {
		const int index = Collection::IndexOf(id);
		const int bundle = std::max(1, index < 0 ? 1 : Collection::Entries()[size_t(index)].bundle);
		count += (n + bundle - 1) / bundle;
	}
	return count;
}
// 武器づくりへ進めるか (自動で遊ぶ確認用は材料を問わない)
bool ChronoSystem::ChallengeMaterialsReady() const {
	return ChallengeMaterialCount() >= ChallengeMinItems || HasArg(L"--devour-battle-auto");
}

// 成長の間の HUD: 左上のステージの札の下に、このステージのチャレンジ・遊び方・おすすめの能力・移り方を出す
void ChronoSystem::DrawChallengeCard(GameContext& ctx) {
	using namespace UI::Scale;
	if (!devour_ || finished_ || BattleActive() || !BattleEnabled() || DevourTutorialCutscene() ||
	    DevourShelfDive() > 0 || LabGimmicks())
		return;
	UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
	const auto& info = ChallengeOf(challenge_);
	// おすすめの能力の名前 (collection.json の action の名前から)
	std::string recommend;
	for (const auto& key : info.recommend) {
		if (!recommend.empty())
			recommend += "・";
		recommend += BattleActionName(BattleActionOf(key, ""));
	}
	const bool tutorial = DevourTutorialHolding();
	const float untilAuto = std::max(0.f, devourClock_.left - ChallengeAutoAt);
	const bool soon = !tutorial && untilAuto <= 10;
	const std::string tag = "チャレンジ", note = "おすすめ  " + recommend;
	const float x = HudMargin, top = HudMargin + 90 + 24,
	            w = std::max(
	                    {ui.Width(info.name, 26, Jp) + ui.Width(tag, 16, Jp) + 44, ui.Width(info.goal, 18, Jp),
	                     ui.Width(note, 16, Jp), 300.f}) +
	                32,
	            h = tutorial ? 102.f : 144.f;
	Plate(ui, {x, top, w, h}, Cream, 3, 4);
	{
		const float tw = ui.Width(tag, 16, Jp) + 16;
		ui.Fill({x + 12, top + 10, tw, 26}, Red);
		ui.TextMid(tag, x + 20, top + 23, 16, White, Jp);
		ui.TextMid(info.name, x + 24 + tw, top + 23, 26, Black, Jp);
	}
	ui.Text(info.goal, x + 16, top + 42, 18, Black, Jp);
	ui.Text(note, x + 16, top + 70, 16, {.35f, .35f, .35f, 1}, Jp);
	if (tutorial)
		return;
	// 移り方: 長押しのキーと、押している間に満ちるゲージ。自動で移るまでの時間 (残り 10 秒からは赤)
	ui.Fill({x, top + 98, w, 3}, Black);
	// (材料が足りない間は、あといくつ飲めば進めるかを出す。自動では移らない)
	const int materials = ChallengeMaterialCount();
	if (!ChallengeMaterialsReady()) {
		const std::string need = "あと " + std::to_string(ChallengeMinItems - materials) + " 個飲むと武器づくりへ";
		ui.TextMid(need, x + 16, top + 122, 18, Red, Jp);
		return;
	}
	const InputKey key{"keyboard_enter", "xbox_button_y"};
	const float kx = KeyChip(ui, key, x + 14, top + 108, 28, UI::UsingPad()) + 8;
	const std::string how = "長押しで武器づくりへ";
	ui.TextMid(how, kx, top + 122, 18, Black, Jp);

	const float hold = std::clamp(challengeHold_ / ChallengeMoveHold, 0.f, 1.f);
	if (hold > 0) {
		const float gx = kx + ui.Width(how, 18, Jp) + 10, gw = 70;
		ui.Fill({gx, top + 116, gw, 12}, Black);
		ui.Fill({gx + 2, top + 118, (gw - 4) * hold, 8}, Red);
	}
	const std::string autoText = soon ? "あと " + std::to_string(int(std::ceil(untilAuto))) + " 秒で移る"
	                                  : "のこり " + Clock(ChallengeAutoAt) + " で自動";
	ui.Text(
	    autoText, x + w - 16 - ui.Width(autoText, 16, Jp), top + 113, 16,
	    soon ? Red : Engine::Vector4{.35f, .35f, .35f, 1}, Jp);
}

// 確認用 (--devour-battle): 吸収を飛ばして、近くの物をいろいろ飲んだことにする
// (種類ごとに近い順に最大 6 個。ステージ全体から集めるので、全部の種類が袋に入る。道をふさぐ物・変形アイテム・建物は除く。デモで全部の能力を試せるよう大きさは問わない)
void ChronoSystem::PrepareBattleForTest(entt::registry& r) {
	const auto& stage = CurrentDevourStage();
	auto& body = life_.bodies[0];
	// 確認用 (--challenge-item-census): ステージにある飲める物を図鑑の項目ごとに数え、能力と一緒に tests/out/item-census-<ステージ>.txt に書いて閉じる
	// (gate は飲める大きさ (cm): 覆える大きさの体の cm。小さい物ほど早く手に入る)
	if (HasArg(L"--challenge-item-census")) {
		struct Count {
			int n = 0;
			float minCm = 1e9f;
		};
		std::map<std::string, Count> counts;
		for (const auto& prop : life_.props) {
			if (prop.visual == 0xffffffffu || prop.orb)
				continue;
			auto e = entt::entity(prop.visual);
			if (!r.valid(e))
				continue;
			const auto* name = r.try_get<NameComponent>(e);
			if (!name)
				continue;
			const std::string id = Collection::KeyOfName(name->name);
			if (id.empty())
				continue;
			auto& c = counts[id];
			++c.n;
			// 覆える大きさ: 物の半径が体の半径の 0.8 倍以下 (DevourCanCover)。体の半径 3*LifeScale から、その大きさになる cm を出す
			const float scale = prop.radius / (.8f * 3.f);
			c.minCm = std::min(c.minCm, stage.start * std::max(1.f, scale));
		}
		std::filesystem::create_directories("tests/out");
		std::ofstream out("tests/out/item-census-" + stage.id + ".txt");
		for (const auto& [id, c] : counts) {
			bool building = false;
			const BattleAction a = ActionOfId(id, building);
			out << id << '\t' << NameOfId(id) << '\t' << (building ? "(building)" : BattleActionName(a)) << '\t' << c.n
			    << '\t' << c.minCm << '\n';
		}
		PostQuitMessage(0);
	}
	// (--devour-battle-all: ステージの物を全部集め、最後の目標の大きさで始める。全部集めたときの強化の点を確かめる用)
	const bool all = HasArg(L"--devour-battle-all") || DebugLab().active;
	float cm = all ? stage.goals.back() : stage.goals[std::min<size_t>(1, stage.goals.size() - 1)];
	if (const wchar_t* arg = wcsstr(GetCommandLineW(), L"--devour-battle-cm="))
		cm = std::max(stage.start, float(_wtof(arg + 19)));
	const float mass = DevourGoalMass(stage, cm);
	std::vector<size_t> candidates;
	for (size_t i = 0; i < life_.props.size(); ++i) {
		const auto& prop = life_.props[i];
		if (!prop.active || prop.sealed || prop.orb || prop.morphItem != LifeMorphItem::None ||
		    prop.visual == 0xffffffffu)
			continue;
		if (std::find(devourWallProps_.begin(), devourWallProps_.end(), int(i)) != devourWallProps_.end() ||
		    int(i) == devourBarricadeProp_ || int(i) == cityGateProp_)
			continue;
		candidates.push_back(i);
	}
	const V from = body.at;
	std::sort(candidates.begin(), candidates.end(), [&](size_t a, size_t c) {
		return LifeDistance(life_.props[a].at, from) < LifeDistance(life_.props[c].at, from);
	});
	std::map<std::string, int> taken;
	std::vector<size_t> order;
	for (size_t i : candidates) {
		if (!all && order.size() >= 300)
			break;
		auto e = entt::entity(life_.props[i].visual);
		if (!r.valid(e))
			continue;
		const auto* name = r.try_get<NameComponent>(e);
		if (!name)
			continue;
		const std::string id = Collection::KeyOfName(name->name);
		if (id.empty())
			continue;
		bool building = false;
		ActionOfId(id, building);
		if (building)
			continue;
		if (!all && taken[id] >= 6)
			continue;
		++taken[id];
		order.push_back(i);
	}
	for (size_t i : order) {
		const auto& prop = life_.props[i];
		DevourRecordEaten(r, prop.visual);
		if (!devourEaten_.empty() && devourEaten_.back().visual == prop.visual)
			devourEaten_.back().radius = prop.radius;
		DevourRemoveProp(r, i);
	}
	body.mass = mass;
	devourTutorial_.step = -1;
}

} // namespace Game
