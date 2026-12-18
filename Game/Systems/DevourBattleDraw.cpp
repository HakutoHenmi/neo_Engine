// DevourBattleDraw.cpp
// チャレンジの描画・画面の表示と、選ぶ札・テスト用の準備。
#include "DevourBattleShared.h"
#include "SlimeDevourShared.h"
#include "../Chrono/RoomRules.h"
#include "../Chrono/WeaponCraftRules.h"
#include "../UI/CoachUI.h"
#include "../UI/UISound.h"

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

// 戦闘の HUD (チリツモの巻尺のデザイン): 上の真ん中に今のフェーズの札とこわした数とコンボ、左上に効き目、右上に残り時間、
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
	// ---- 上の真ん中: 今のフェーズ (③ こわす)。デバッグ実験室では出さない ----
	if (!LabActive())
		DrawPhaseBar(ui, 2, true);
	// ---- 左上: 効いている効き目 ----
	{
		const float x = 24, top = 24;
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
			Plate(ui, {x, top, bw, 32}, cream, 3, 4);
			ui.TextMid(buffs, x + 12, top + 16, 18, Black, Jp);
		}
	}
	// ---- 上の真ん中: こわした積み木の数とコンボ、自己ベスト ----
	{
		const int broken = BlocksPileCount();
		const std::string value = std::to_string(broken);
		const std::string& label = UI::Str("pile.hudBroken");
		const std::string& unit = UI::Str("pile.unit");
		const float uw = ui.Width(unit, 22, Jp) + 6, vw = ui.Width(value, 52, Num) + uw, lw = ui.Width(label, 22, Jp),
		            w = std::max(BlocksCountPlateWidth, vw + lw + 48), x = 640 - w * .5f,
		            top = LabActive() ? 24.f : 100.f;
		Plate(ui, {x, top, w, 70}, Yellow);
		ui.TextMid(label, x + 16, top + 35, 22, Black, Jp);
		ui.TextMid(value, x + w - 16 - vw, top + 35, 52, Black, Num);
		ui.TextMid(unit, x + w - 10 - uw, top + 42, 22, Black, Jp);
		const bool beat = b.best > 0 && broken > b.best;
		const std::string best = beat         ? std::string("自己ベスト更新中！")
		                         : b.best > 0 ? "自己ベスト " + std::to_string(b.best) + unit
		                                      : std::string("初挑戦");
		const float bw = ui.Width(best, 18, Jp) + 24;
		Plate(ui, {640 - bw * .5f, top + 84, bw, 30}, beat ? Red : cream, 3, 4);
		ui.TextMid(best, 640 - bw * .5f + 12, top + 99, 18, beat ? White : Black, Jp);
		if (b.combo > 1) {
			char text[32];
			snprintf(text, sizeof(text), "%dコンボ", b.combo);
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
		    ui, TimeDialCornerX, TimeDialCornerY, std::max(0.f, b.time - b.clock), b.time, life_.age,
		    b.phase == BattleStep::Fight);
	}
	// ---- 下の真ん中: 変形武器のステッカー ----
	if (WeaponsActive())
		DrawWeaponStickers(ctx);
	// こわした数や拾った物の文字 (その場所に浮かべる)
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
		banner(
		    UI::Str("pile.broken") + " " + std::to_string(BlocksPileCount()) + UI::Str("pile.unit"), 40, 310, cream,
		    Black, 1);
		if (BlocksPileCount() > b.best && b.best > 0)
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
		text(
		    UI::Str("pile.hudBroken") + " " + std::to_string(BlocksPileCount()), panel.x + 16, panel.y + 44, 28, white);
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

// ---- 武器づくりへの門 (部屋は Chrono::RoomExitGates、坂の町は slope_town.json の exitGates) ----
namespace {
// 門の台に乗ってから流れ切るまでの秒・自動で移るときの秒・台から出たときに戻る速さ (1 秒あたり)
constexpr float kGatePour = 1.6f, kGateAutoPour = 1.2f, kGatePourBack = 2.5f;
// 流れ切ってから移るまでの間 (流れ込みの割合で。下の時計が砂で満タンになったのを見せてから移る)
constexpr float kGatePourFull = .2f;
// 移る前に暗くする秒・移った後に明けていく秒
constexpr float kGateFadeOut = .4f, kGateFadeIn = .5f;
// 開いたときに白い積み木が崩れて飛ぶ秒・重さ
constexpr float kGatePlugFly = 1.3f, kGatePlugGravity = 160;
// 確認の窓: 出てから押せるまでの秒・「まだ集める」を選んだ後に門の矢印を出さない秒・開いて何秒で門の矢印を揺らして目立たせるか
constexpr float kAskInputDelay = .35f, kAskStayQuiet = 10, kGateArrowNag = 12;
const UI::Scale::InputKey kAskStayKey{"keyboard_backspace", "xbox_button_b"},
    kAskGoKey{"keyboard_enter", "xbox_button_a"};
// 確認の窓のボタン (0 まだ集める・1 合成に進む)
UI::Rect ExitAskButton(int i) {
	return {i == 0 ? 640 - 262.f : 640 + 22.f, 392, 240, 62};
}
const std::string& AskText(const char* key) {
	return Data::Text("ui_text.json", std::string("tutorial.") + key);
}
// フェーズのメダル: 影・墨の縁・中の丸 (shine なら内側を明るく)
void PhaseMedal(UI::Canvas& ui, float x, float y, float r, Engine::Vector4 fill, bool shine) {
	ui.Dot(x + 3, y + 5, r + 4.5f, {0, 0, 0, .35f});
	ui.Dot(x, y, r + 3.5f, UI::Scale::Black);
	ui.Dot(x, y, r, fill);
	if (shine)
		ui.Dot(x, y, r - 4, {1, .87f, .35f, 1});
}
// ハンマーの絵 (変形のアイコン)。丸の半径 r に合わせた大きさ・色の掛け算・揺れ (ラジアン)
void HammerArt(UI::Canvas& ui, float x, float y, float r, Engine::Vector4 tint, float swing) {
	const float w = r * 1.35f;
	ui.ImageRot(
	    "Resources/Textures/UI/HUD/form_hammer.png", {x - w * .5f, y - w * .5f, w, w}, -.35f + swing,
	    {.16f * tint.x, .15f * tint.y, .14f * tint.z, tint.w});
}
} // namespace
// 材料がそろったら門を開ける (口の敷地を外し、白い積み木を手前と奥へ崩す)。体がどの門の台に乗っているかを調べる
void ChronoSystem::TickExitGates(entt::registry& r, float dt) {
	exitGateIn_ = -1;
	if (exitGates_.empty())
		return;
	// (ベッドの下のチュートリアルの間に飲んだ物は、門を開ける材料に数えない)
	if (DevourTutorialHolding())
		gateEatenFrom_ = devourEaten_.size();
	const bool ready =
	    devour_ && !finished_ && BattleEnabled() && !LabGimmicks() && !DevourTutorialHolding() && GateMaterialsReady();
	if (ready && !exitGatesOpen_) {
		exitGatesOpen_ = true;
		exitGatesAge_ = 0;
		std::mt19937 random(4242);
		std::uniform_real_distribution<float> unit(0, 1);
		for (auto& g : exitGates_) {
			if (g.plugLot < stageLots_.size())
				stageLots_[g.plugLot].foot = {-9000, -9000, -8999, -8999};
			for (size_t i = 0; i < g.plugs.size(); ++i) {
				const float side = unit(random) < .5f ? -1.f : 1.f;
				g.velocity[i] = g.through * (side * (25 + 30 * unit(random))) + g.across * ((unit(random) - .5f) * 30) +
				                V{0, 30 + 40 * unit(random), 0};
			}
		}
		PlayDevourSound(devourSounds_.gateOpen, 1);
		// 開いたところを、一番近い門の正面からカメラで見せる (自動で遊ぶ確認用は飛ばす)
		if (!HasArg(L"--devour-battle-auto")) {
			const auto& body = life_.bodies[0];
			exitCut_ = 0;
			exitCutGate_ = 0;
			for (size_t k = 1; k < exitGates_.size(); ++k)
				if (Length(exitGates_[k].at - body.at) < Length(exitGates_[exitCutGate_].at - body.at))
					exitCutGate_ = k;
		}
		PlayDevourSound(devourSounds_.rankTop, .7f, 1.1f);
	}
	if (!exitGatesOpen_)
		return;
	exitGatesAge_ += dt;
	exitArrowQuiet_ = std::max(0.f, exitArrowQuiet_ - dt);
	const auto& body = life_.bodies[0];
	for (size_t k = 0; k < exitGates_.size(); ++k) {
		auto& g = exitGates_[k];
		// 崩れて飛ぶ白い積み木 (床で止まり、少しして消える)
		for (size_t i = 0; i < g.plugs.size(); ++i) {
			if (!r.valid(g.plugs[i]))
				continue;
			auto* t = r.try_get<TransformComponent>(g.plugs[i]);
			auto* mr = r.try_get<MeshRendererComponent>(g.plugs[i]);
			if (!t || !mr)
				continue;
			const float age = exitGatesAge_;
			if (age >= kGatePlugFly) {
				mr->enabled = false;
				continue;
			}
			V at = g.from[i] + g.velocity[i] * age + V{0, -.5f * kGatePlugGravity * age * age, 0};
			// (床は、部屋は 0、坂の町は門の足元)
			at.y = std::max(at.y, g.at.y);
			t->translate = Write(V{at.x, at.y, at.z});
			t->rotate = Write(V{age * (3 + float(i % 3)), age * 2, age * (1.5f + float(i % 2))});
		}
		// くぐる所 (口の幅 × 奥行き) の中にいるか
		const V d = body.at - g.at;
		const bool in = std::abs(Dot(d, g.across)) < g.Open() * .5f && std::abs(Dot(d, g.through)) < g.Mat() &&
		                body.at.y - g.at.y < 20 * g.size;
		if (in)
			exitGateIn_ = int(k);
	}
	if (exitGateIn_ >= 0)
		MarkTutorialHint(HintGate);
}
// 開いた門のくぐる所を示す光の膜: ギミックの作動範囲と同じ膜を、口の幅 × 奥行きの四角の縁から立てる。
// 中にいる間は膜越しに体を見るので、足元の低い縁だけを白っぽく光らせる (高い膜だと手前の面で画面がかすむ)
void ChronoSystem::DrawExitGateCurtains(GameContext& ctx) {
	if (exitGates_.empty() || !exitGatesOpen_ || !devour_ || finished_ || BattleActive() || LabGimmicks())
		return;
	if (!exitCurtain_) {
		// 縁の長さ 2 × 2・高さ 1 の四角の側面 (面ごとに外向きの法線。uv.y が高さ)
		std::vector<Engine::VertexData> vertices;
		std::vector<uint32_t> indices;
		const float corners[5][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}, {-1, -1}};
		for (int side = 0; side < 4; ++side) {
			const float* a = corners[side];
			const float* b = corners[side + 1];
			const float nx = (a[0] + b[0]) * .5f, nz = (a[1] + b[1]) * .5f;
			const uint32_t base = uint32_t(vertices.size());
			for (int i = 0; i < 2; ++i)
				for (int k = 0; k < 2; ++k) {
					const float* c = i == 0 ? a : b;
					vertices.push_back({{c[0], float(k), c[1], 1}, {float(i), float(k)}, {nx, 0, nz}});
				}
			indices.insert(indices.end(), {base, base + 1, base + 3, base, base + 3, base + 2});
		}
		exitCurtain_ = Engine::Renderer::GetInstance()->CreateDynamicMesh(vertices, indices);
	}
	const float appear = std::clamp((exitGatesAge_ - .4f) / .8f, 0.f, 1.f);
	for (size_t k = 0; k < exitGates_.size(); ++k) {
		const auto& g = exitGates_[k];
		const bool in = int(k) == exitGateIn_;
		// (横の面は柱の内側の面と同じ所に来るとちらつくので、少し内へ寄せる)
		const V half = g.across * (g.Open() * .5f - .6f * g.size) + g.through * g.Mat();
		Engine::Transform t;
		t.translate = {g.at.x, g.at.y + .05f, g.at.z};
		// (床の近くだけを光らせる。高くすると、門の口の中に囲いがあるように見える)
		t.scale = {std::abs(half.x), g.Height() * (in ? .12f : .22f) * appear, std::abs(half.z)};
		// (ギミックの膜は橙なので、門は青にして見分ける)
		Engine::Vector4 color = in ? Engine::Vector4{.6f, .88f, 1, .75f} : Engine::Vector4{.2f, .55f, 1, .85f};
		if (in)
			color.w *= .75f + .25f * std::sin(life_.age * 7);
		ctx.renderer->DrawMeshInstanced(exitCurtain_, white_, t, color, "GimmickCurtain");
		// 光の柱: 開いた門から天井へ伸ばし、部屋のどこからでも開いたのが分かるようにする。
		// 開いた直後は太く明るく、その後は細く静かに脈打つ (台の中にいる間は消す: 体を見る邪魔になる)
		if (!in) {
			// (門の上の段から上へ伸ばす。口の中に立てると、門の中に囲いがあるように見える)
			const float burst = std::max(0.f, 1 - exitGatesAge_ / 2.5f),
			            grow = UI::Scale::EaseOut(std::min(1.f, exitGatesAge_ / .5f)), wide = (3 + 5 * burst) * g.size;
			Engine::Transform beam;
			beam.translate = {g.at.x, g.at.y + g.Height() + g.Block() * 2, g.at.z};
			beam.scale = {wide, 300 * g.size * grow, wide};
			ctx.renderer->DrawMeshInstanced(
			    exitCurtain_, white_, beam,
			    {.35f, .72f, 1, (.4f + .5f * burst) * (.85f + .15f * std::sin(life_.age * 3))}, "GimmickCurtain");
		}
	}
}
// 武器づくりへの門の印: 門の上にハンマーの丸と材料の枠、開いたら門への矢印 (DrawExitGateArrow)。
// 台に乗って流れ込んでいる間は、右上の時計の下に「壊す時間」の時計を出し、砂の粒を流し込む
void ChronoSystem::DrawExitGates(GameContext& ctx) {
	namespace S = UI::Scale;
	// (門の無いステージでも、長押しの流れ込みは出す)
	if (!devour_ || finished_ || BattleActive() || LabGimmicks())
		return;
	UI::Coach::OnTop top(ctx.renderer);
	// (紹介のカメラの間は門だけを見せる)
	const bool cutscene = DevourTutorialCutscene();
	const auto camera = ctx.camera->GetPosition();
	const V eye{camera.x, camera.y, camera.z};
	// 門の上の印: ハンマーの丸 (上の真ん中の「武器づくり」のメダルと同じ絵。ここへ来れば次のフェーズ)。
	// 閉じている間は灰色の丸に薄いハンマーと、その下に材料の枠 (3 つ。飲んだ材料の絵がそろった順に入る。同じ物の束は 1 つ目で 1 枠)。
	// 開いたら黄色の丸が跳ねて、ハンマーが打つように揺れる (遠くからも見えるよう、開いた後は遠くまで出す)
	// (ベッドの下のチュートリアルの間は出さない: 壁越しに見えてしまう)
	if (!cutscene && !DevourTutorialHolding()) {
		std::vector<std::string> icons;
		if (!exitGatesOpen_ || exitGatesAge_ < 1.2f) {
			std::map<std::string, int> seen;
			for (size_t k = std::min(gateEatenFrom_, devourEaten_.size()); k < devourEaten_.size(); ++k) {
				const auto& eaten = devourEaten_[k];
				bool building = false;
				ActionOfId(eaten.id, building);
				if (building)
					continue;
				const int index = Collection::IndexOf(eaten.id);
				const int bundle = std::max(1, index < 0 ? 1 : Collection::Entries()[size_t(index)].bundle);
				if (seen[eaten.id]++ % bundle == 0 && icons.size() < size_t(ChallengeMinItems))
					icons.push_back(index < 0 ? "" : Collection::ImagePath(Collection::Entries()[size_t(index)]));
			}
		}
		const float slotsFade = exitGatesOpen_ ? std::max(0.f, 1 - exitGatesAge_ / 1.2f) : 1.f;
		for (const auto& g : exitGates_) {
			// (丸は門の上の端に置く。近くて門の上の端が画面の上の外へ出るときは、画面の中 (上のフェーズの印の下) へ下ろす)
			// (距離は門の大きさで割って測る: 大きな門 (坂の町) は、大きさに合わせて遠くから出す)
			const V head = g.at + V{0, g.Height() + g.Block() + 4 * g.size, 0};
			const float reachMax = exitGatesOpen_ ? 900.f : 420.f, distance = Length(head - eye) / g.size;
			float x = 0, y = 0;
			if (distance > reachMax || !DevourScreen(ctx, head, x, y) || x < -60 || x > 1340 || y < -200 || y > 780)
				continue;
			const float closeness = std::clamp((reachMax - distance) / 80, 0.f, 1.f),
			            size = std::clamp(5200 / std::max(distance, 1.f), 30.f, 60.f), gap = size * .18f,
			            w = size * 3 + gap * 2, age = exitGatesAge_,
			            jump = exitGatesOpen_ && age < .7f ? .45f * std::sin(age / .7f * 3.14159265f) : 0.f,
			            r = std::max(18.f, size * (exitGatesOpen_ ? .62f : .5f)) * (1 + jump),
			            bob = exitGatesOpen_ ? 4 * std::sin(life_.age * 3) : 0.f,
			            my = std::max(y - r * .6f, r + 108) + bob;
			// 材料の枠 (丸の下)
			if (slotsFade > 0) {
				UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
				ui.MultiplyAlpha(closeness * slotsFade);
				const float pop = exitGatesOpen_ ? 1 + .3f * std::sin(exitGatesAge_ * 14) : 1.f, slotTop = my + r + 10;
				for (int i = 0; i < ChallengeMinItems; ++i) {
					const float s = size * pop, sx = x - w * .5f + (size + gap) * float(i) + (size - s) * .5f,
					            sy = slotTop + (size - s) * .5f;
					const bool filled = size_t(i) < icons.size();
					S::Plate(ui, {sx, sy, s, s}, filled ? S::Yellow : S::Cream, 3, 3);
					if (filled && !icons[size_t(i)].empty())
						ui.Image(icons[size_t(i)], {sx + s * .1f, sy + s * .1f, s * .8f, s * .8f});
				}
			}
			// ハンマーの丸 (開いた後も同じ所に残る)
			UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
			ui.MultiplyAlpha(closeness);
			PhaseMedal(ui, x, my, r, exitGatesOpen_ ? S::Yellow : Engine::Vector4{.86f, .84f, .79f, 1}, exitGatesOpen_);
			HammerArt(
			    ui, x, my, r, exitGatesOpen_ ? Engine::Vector4{1, 1, 1, 1} : Engine::Vector4{.75f, .74f, .72f, .55f},
			    exitGatesOpen_ ? .3f * std::sin(life_.age * 6) : 0.f);
		}
	}
	DrawExitGateArrow(ctx);
	// 流れ込み: 右上の時計 (残りが減って見える: SlimeDevourUI) から、下の「壊す時間」の時計へ砂が流れ込む。
	// 下の時計は右上の時計と同じ作り (墨の縁・輪のゲージ・クリーム色の中) を大きくしたもので、
	// 中に砂が下から積もり、輪の赤いゲージが 12 時から時計回りに伸びる。両方が満タンになってから移る
	if (exitPour_ > 0) {
		UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
		constexpr float pi = 3.14159265f;
		// (下の時計は上の時計より大きく、少し左に置く: 画面の右の端からはみ出さないように)
		const float k = 1.25f, left = devourClock_.left, p = std::clamp(exitPour_, 0.f, 1.f),
		            in = S::EaseOut(std::min(1.f, exitPour_ * 6)), full = exitPour_ >= 1 ? 1.f : 0.f,
		            pop = 1 + .07f * full * std::sin(std::min(1.f, (exitPour_ - 1) / kGatePourFull) * pi),
		            scale = k * in * pop, ring = S::TimeDialRadius * scale, width = S::TimeDialWidth * scale,
		            line = 3.5f * scale, inner = ring - width * .5f, outer = ring + width * .5f,
		            cx = S::TimeDialCornerX - S::TimeDialOuter * .3f,
		            cy = S::TimeDialCornerY + S::TimeDialOuter + 40 + S::TimeDialOuter * k, fromX = S::TimeDialCornerX,
		            fromY = S::TimeDialCornerY + S::TimeDialOuter * .55f;
		const Engine::Vector4 sand{.98f, .72f, .16f, 1}, sandTop{1, .86f, .4f, 1}, sandDark{.88f, .58f, .1f, 1},
		    cream{.99f, .97f, .925f, 1}, groove{.84f, .82f, .77f, 1};
		// 輪は短い線をつないで描く (右上の時計と同じ描き方: UI::Scale::TimeDial)
		auto stroke = [&](float from, float to, float rr, float w, Engine::Vector4 tint) {
			if (to <= from)
				return;
			float px = cx + std::sin(from) * rr, py = cy - std::cos(from) * rr;
			ui.Dot(px, py, w * .5f, tint);
			const int count = std::max(1, int(std::ceil(96 * (to - from) / (2 * pi))));
			for (int i = 1; i <= count; ++i) {
				const float a = from + (to - from) * float(i) / float(count);
				const float nx = cx + std::sin(a) * rr, ny = cy - std::cos(a) * rr;
				ui.Line(px, py, nx, ny, w, tint);
				ui.Dot(nx, ny, w * .5f, tint);
				px = nx;
				py = ny;
			}
		};
		// 砂の面の高さ (満タンで中の丸の上の端)。流れている間は面が小さく波打つ
		const float surface = cy + inner - inner * 2 * p;
		auto wave = [&](float x) { return (1 - full) * 2.2f * std::sin(x * .11f + life_.age * 6); };
		// 影・中の丸
		ui.Dot(cx + 4, cy + 6, outer + line + 2, {0, 0, 0, .35f});
		ui.Dot(cx, cy, inner + 1, cream);
		// 積もった砂: 中の丸に収まる細い縦の帯を並べる (帯の上の端が波打つ面。上の数ピクセルは明るく、下は少し濃く)
		if (p > 0) {
			for (float x = -inner; x <= inner; x += 1.5f) {
				const float chord = std::sqrt(std::max(0.f, inner * inner - x * x));
				const float bottom = cy + chord, high = std::max(cy - chord, surface + wave(x));
				if (bottom - high <= .5f)
					continue;
				ui.Fill({cx + x - 1, high, 2.2f, bottom - high}, sand);
				ui.Fill({cx + x - 1, high, 2.2f, std::min(4.f, bottom - high)}, sandTop);
				const float deep = std::max(high, cy + chord * .55f);
				if (bottom > deep)
					ui.Fill({cx + x - 1, deep, 2.2f, bottom - deep}, sandDark);
			}
		}
		// 砂の流れ: 上の時計の下から、揺れながら下の時計の中の砂の面へ落ちる (満タンになったら止まる)
		if (!full) {
			const float landY = std::max(surface, cy - inner + 4);
			for (int i = 0; i < 28; ++i) {
				const float u = std::fmod(life_.age * 1.7f + float(i) / 28.f, 1.f);
				const float sway = std::sin(float(i) * 2.3f + u * 6) * 7 * (1 - u) * (1 - u);
				const float sx = fromX + (cx - fromX) * std::min(1.f, u * 1.6f) + sway,
				            sy = fromY + (landY - fromY) * u, dot = 3.2f + float(i % 3) * .8f;
				ui.Dot(sx, sy, dot, sand);
				ui.Dot(sx - dot * .3f, sy - dot * .3f, dot * .35f, sandTop);
			}
			// 落ちた所のはね
			for (int i = 0; i < 3; ++i) {
				const float t = std::fmod(life_.age * 2.4f + float(i) / 3.f, 1.f), side = i == 1 ? -1.f : 1.f;
				ui.Dot(cx + side * (4 + 14 * t), landY - 10 * t * (1 - t) * 4, 2.6f * (1 - t), sandTop);
			}
		}
		// 輪: 下地と、流れ込んだ割合の赤いゲージ (12 時から時計回り)、外と内の墨の縁
		stroke(0, 2 * pi, ring, width, groove);
		stroke(0, 2 * pi * p, ring, width, S::Red);
		stroke(0, 2 * pi, outer + line * .5f, line, S::Black);
		stroke(0, 2 * pi, inner - line * .5f, line, S::Black);
		// 満タンになった瞬間: 白い光の輪が広がる
		if (full) {
			const float t = std::min(1.f, (exitPour_ - 1) / kGatePourFull);
			stroke(0, 2 * pi, outer + line + 6 + 16 * t, 5 * (1 - t) + .5f, {1, 1, 1, 1 - t});
		}
		if (in > .5f) {
			// 積み木の絵 (中の上の方) と、流れ込んだ時間 (中の下の方)
			const float b = inner * .22f, by = cy - inner * .5f;
			const Engine::Vector4 blocks[] = {S::Yellow, {.35f, .75f, .4f, 1}, {.3f, .55f, .95f, 1}, S::Red};
			auto block = [&](float x, float y, Engine::Vector4 color) {
				ui.Fill({x - 1.5f, y - 1.5f, b + 3, b + 3}, S::Black);
				ui.Fill({x, y, b, b}, color);
			};
			block(cx - b * 1.5f, by, blocks[0]);
			block(cx - b * .5f, by, blocks[1]);
			block(cx + b * .5f, by, blocks[2]);
			block(cx - b * .5f, by - b, blocks[3]);
			const std::string clock = S::Clock(left * p);
			const float size = inner * .62f, w = ui.Width(clock, size, S::Num);
			ui.TextMid(clock, cx - w * .5f, cy + inner * .3f, size, S::Black, S::Num);
			// 名前の札: 丸の下に「壊す時間」
			const std::string name = "壊す時間";
			const float nameSize = 20, plateW = ui.Width(name, nameSize, S::Jp) + 26;
			const UI::Rect plate{cx - plateW * .5f, cy + outer + line + 10, plateW, 34};
			S::Plate(ui, plate, S::Red, 3, 4);
			ui.TextIn(name, plate, nameSize, S::White, S::Jp);
		}
	}
}
// 開いた門への誘導: 一番近い門が画面の外にあるときは、画面の端にハンマーの丸と赤い矢印を出してその方向を指す
// (開いてから kGateArrowNag 秒たっても乗らなければ、揺らして目立たせる)。画面の中にあるときは門の上のハンマーの丸が目印なので出さない。
// 台に乗っている間・流れ込んでいる間・「まだ集める」を選んだ直後・門のカットの間は出さない
void ChronoSystem::DrawExitGateArrow(GameContext& ctx) {
	namespace S = UI::Scale;
	if (!exitGatesOpen_ || exitGates_.empty() || exitGateIn_ >= 0 || exitPour_ > 0 || exitDeclined_ ||
	    exitArrowQuiet_ > 0 || exitCut_ >= 0 || DevourTutorialCutscene())
		return;
	const auto& body = life_.bodies[0];
	const ExitGate* nearest = nullptr;
	for (const auto& g : exitGates_)
		if (!nearest || Length(g.at - body.at) < Length(nearest->at - body.at))
			nearest = &g;
	float x = 0, y = 0;
	const V mark = nearest->at + V{0, 14 * nearest->size, 0};
	UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
	ui.MultiplyAlpha(std::clamp(exitGatesAge_ * 3, 0.f, 1.f));
	const float bob = std::abs(std::sin(exitGatesAge_ * 5.f)) * 12;
	if (DevourScreen(ctx, mark, x, y) && x > 70 && x < 1210 && y > 70 && y < 650)
		return;
	using namespace DirectX;
	XMFLOAT3 view;
	XMStoreFloat3(&view, XMVector3TransformCoord(XMVectorSet(mark.x, mark.y, mark.z, 1), ctx.camera->View()));
	float dx = view.x, dy = view.z < 0 ? 0.f : -view.y * .5f;
	if (view.z < 0 && std::abs(dx) < .001f)
		dx = 1;
	const float length = std::sqrt(dx * dx + dy * dy);
	if (length <= .0001f)
		return;
	dx /= length;
	dy /= length;
	// (上へ向くときは、矢印の先 (揺れて押し出された分も入れて) が上の真ん中のフェーズの印 (下の端 y≈92) にかからない高さで止める)
	// (ハンマーの丸は、矢印の三角の底 (先から 44 * k 内側) より、さらに少し内側に置く: 三角と重ならないように)
	const float nag = exitGatesAge_ > kGateArrowNag ? std::abs(std::sin(life_.age * 5)) : 0.f, k = 1 + .18f * nag,
	            reach = std::min(
	                (640 - 40) / std::max(std::abs(dx), .001f),
	                (dy < 0 ? 185.f : 220.f) / std::max(std::abs(dy), .001f)),
	            push = bob * .6f + 10 * nag, px = 640 + dx * (reach + push), py = 360 + dy * (reach + push), r = 25 * k,
	            gap = 44 * k + r + 6, mx = px - dx * gap, my = py - dy * gap;
	PhaseMedal(ui, mx, my, r, S::Yellow, true);
	HammerArt(ui, mx, my, r, {1, 1, 1, 1}, .3f * std::sin(life_.age * 6));
	UI::Coach::Pointer(ui, px + dx * 5, py + dy * 5, dx, dy, 44 * k, S::White);
	UI::Coach::Pointer(ui, px, py, dx, dy, 34 * k, S::Red);
}
// 流れ切った後の確認の窓: ゲーム全体を止め、左右で選んで決定 (クリック・Enter・Space・A)。Backspace・B は「まだ集める」。
// 合成に進む → 暗転して武器づくりへ。まだ集める → 砂が時計へ戻り、門から出て離すまでは流れ込まない
bool ChronoSystem::TickExitAsk(GameContext& ctx, float dt) {
	if (exitAsk_ < 0)
		return false;
	exitAsk_ += dt;
	ctx.renderer->SetWorldFrozen(true);
	int decide = -1;
	Chrono::ExitAskOpen() = true;
	if (diagnostic_) {
		// 確認用: 検証のシーンが選ぶ (PickExitAskForCheck)
		decide = exitAskForced_;
		exitAskForced_ = -1;
	} else {
		Engine::WindowDX::SetCursorVisible(true);
		UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
		decide = TickAskPanel(ui, exitAsk_, exitAskPick_);
	}
	if (decide >= 0)
		Chrono::ExitAskOpen() = false;
	if (decide == 0) {
		++devourLog_.stays;
		DevourLogEvent("gate_stay");
		exitAsk_ = -1;
		exitDeclined_ = true;
		exitArrowQuiet_ = kAskStayQuiet;
		UI::PlayUISound(UI::UISound::Back);
	} else if (decide == 1) {
		devourLog_.exitBy = exitGateIn_ >= 0 ? "gate" + std::to_string(exitGateIn_ + 1) : "hold";
		DevourLogEvent("gate_go");
		exitAsk_ = -1;
		challengeMoved_ = true;
		exitFade_ = 0;
		UI::PlayUISound(UI::UISound::Confirm);
		PlayDevourSound(devourSounds_.rankUp, .8f);
	}
	return true;
}
int ChronoSystem::TickAskPanel(UI::Canvas& ui, float age, int& pick) {
	if (age < kAskInputDelay)
		return -1;
	int decide = -1;
	const int before = pick;
	if (UI::Pressed(DIK_LEFT) || UI::Pressed(DIK_A) ||
	    UI::PadPressed(XINPUT_GAMEPAD_DPAD_LEFT | Engine::Input::kPadLsLeft))
		pick = 0;
	if (UI::Pressed(DIK_RIGHT) || UI::Pressed(DIK_D) ||
	    UI::PadPressed(XINPUT_GAMEPAD_DPAD_RIGHT | Engine::Input::kPadLsRight))
		pick = 1;
	for (int i = 0; i < 2; ++i) {
		if (!UI::UsingPad() && ui.Hover(ExitAskButton(i)))
			pick = i;
		if (ui.MouseClick(ExitAskButton(i)))
			decide = i;
	}
	if (pick != before)
		UI::PlayUISound(UI::UISound::Move);
	if (UI::Pressed(DIK_RETURN) || UI::Pressed(DIK_SPACE) || UI::PadPressed(XINPUT_GAMEPAD_A))
		decide = pick;
	if (UI::Pressed(DIK_BACK) || UI::PadPressed(XINPUT_GAMEPAD_B))
		decide = 0;
	return decide;
}
// 確認の窓: 画面を少し暗くし、まん中にクリーム色の札 (上の端にハンマーの丸)・問いかけ・赤い注意・2 つのボタン
void ChronoSystem::DrawExitAsk(GameContext& ctx) {
	if (exitAsk_ < 0)
		return;
	UI::Coach::OnTop top(ctx.renderer);
	UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
	DrawAskPanel(
	    ui, exitAsk_, exitAskPick_, AskText("gateAskTitle"),
	    AskText(CurrentDevourStage().map == "slope" ? "gateAskTown" : "gateAskRoom"), AskText("gateAskStay"),
	    AskText("gateAskGo"));
}
void ChronoSystem::DrawAskPanel(
    UI::Canvas& ui, float age, int pick, const std::string& title, const std::string& note, const std::string& left,
    const std::string& right) {
	namespace S = UI::Scale;
	const float in = S::EaseOut(std::min(1.f, age / .25f)), rise = (1 - in) * 30;
	ui.Fill({-20, -20, 1320, 760}, {0, 0, 0, .45f * in});
	ui.MultiplyAlpha(in);
	const UI::Rect panel{330, 220 + rise, 620, 268};
	S::Plate(ui, panel, S::Cream, 4, 6);
	PhaseMedal(ui, 640, panel.y, 34, S::Yellow, true);
	HammerArt(ui, 640, panel.y, 34, {1, 1, 1, 1}, .25f * std::sin(age * 6));
	ui.TextMid(title, 640 - ui.Width(title, 28, S::Jp) * .5f, panel.y + 80, 28, S::Black, S::Jp);
	ui.TextMid(note, 640 - ui.Width(note, 21, S::Jp) * .5f, panel.y + 124, 21, S::Red, S::Jp);
	const bool pad = UI::UsingPad();
	for (int i = 0; i < 2; ++i) {
		const bool picked = pick == i;
		const float lift = picked ? 3.f : 0.f;
		UI::Rect b = ExitAskButton(i);
		b.y += rise - lift;
		S::Plate(ui, b, picked ? (i == 1 ? S::Red : S::Black) : S::Cream, 3, picked ? 5.f : 3.f);
		const auto& key = i == 0 ? kAskStayKey : kAskGoKey;
		const float chip = 34, end = S::KeyChip(ui, key, b.x + 14, b.y + (b.h - chip) * .5f, chip, pad);
		const std::string& label = i == 0 ? left : right;
		const float room = b.x + b.w - end;
		ui.TextMid(
		    label, end + (room - ui.Width(label, 24, S::Jp)) * .5f, b.y + b.h * .5f, 24, picked ? S::White : S::Black,
		    S::Jp);
	}
}
// 移った後の明け (読み込みで止まった 1 コマで明けきらないように、1 コマで進めるのは 1/30 秒まで)
void ChronoSystem::TickExitFade(float dt) {
	if (exitFadeIn_ > 0)
		exitFadeIn_ = std::max(0.f, exitFadeIn_ - std::min(dt, 1.f / 30) / kGateFadeIn);
}
// 武器づくりへ移る前後の暗転: 移る前は exitFade_ (0→1) で暗くし、移った後は exitFadeIn_ (1→0) で明ける
void ChronoSystem::DrawExitFade(GameContext& ctx) {
	const float t = std::clamp(exitFade_ >= 0 ? exitFade_ : exitFadeIn_, 0.f, 1.f), dark = t * t * (3 - 2 * t);
	if (dark <= 0)
		return;
	UI::Coach::OnTop top(ctx.renderer);
	UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
	ui.Fill({-20, -20, 1320, 760}, {0, 0, 0, dark});
}
// 成長の間: 門の台に乗って待つか長押しでチャレンジへ移る。残り ChallengeAutoAt 秒になったら自動で移る。移ったら true。
// どれも残り時間が「壊す時間」の時計へ流れ込む見せ方 (exitPour_) を通り、台から出る・離すと流れ込みが戻ってやめられる
// (チュートリアルの間は時計が止まっているので、自分でも移れない)
bool ChronoSystem::TickChallengeMove(Player& p, float dt, bool held) {
	if (!devour_ || finished_ || !BattleEnabled() || LabGimmicks()) {
		challengeHold_ = 0;
		return false;
	}
	// 流れ切った後: 暗くなりきってから移る (その間は台から出ても戻らない)
	if (exitFade_ >= 0) {
		exitFade_ += dt / kGateFadeOut;
		if (exitFade_ < 1)
			return false;
		exitFade_ = -1;
		exitFadeIn_ = 1;
		exitPour_ = challengeHold_ = 0;
		FinishDevour(p);
		return true;
	}
	if (DevourTutorialHolding()) {
		challengeHold_ = exitPour_ = 0;
		return false;
	}
	// (時間のヒントを Enter / Y で閉じたら、離すまでは数えない: 閉じた押し続けで移らないように)
	if (challengeHoldBlocked_) {
		challengeHoldBlocked_ = held;
		challengeHold_ = 0;
		held = false;
	}
	// 材料が足りないうちは移れない (長押しも数えず、残り時間でも移らない。時間切れなら結果画面へ: FinishDevour)
	if (!GateMaterialsReady()) {
		challengeHold_ = exitPour_ = 0;
		return false;
	}
	const bool autoMove = devourClock_.left <= ChallengeAutoAt, inGate = exitGateIn_ >= 0;
	// 「まだ集める」を選んだ後: 門から出て離すまでは、砂を時計へ戻し続ける (残り時間で自動で移るときは除く)
	if (exitDeclined_ && !autoMove) {
		if (!inGate && !held)
			exitDeclined_ = false;
		exitPour_ = std::max(0.f, exitPour_ - dt * kGatePourBack);
		challengeHold_ = std::min(exitPour_, 1.f) * ChallengeMoveHold;
		return false;
	}
	if (autoMove || inGate || held)
		exitPour_ += dt / (autoMove ? kGateAutoPour : inGate ? kGatePour : ChallengeMoveHold);
	else
		exitPour_ = std::max(0.f, exitPour_ - dt * kGatePourBack);
	challengeHold_ = std::min(exitPour_, 1.f) * ChallengeMoveHold;
	if (exitPour_ >= 1 + kGatePourFull) {
		exitPour_ = 1 + kGatePourFull;
		// 自分で移るときは、もう戻れないことを確かめてから (確認の窓: TickExitAsk)。残り時間で自動で移るときはそのまま
		if (autoMove) {
			challengeMoved_ = false;
			devourLog_.exitBy = "auto";
			exitFade_ = 0;
		} else {
			exitAsk_ = 0;
			exitAskPick_ = 1;
			++devourLog_.asks;
			DevourLogEvent("gate_ask");
		}
	}
	return false;
}

// 武器づくりの材料になる物の数: StartDevourBattle で袋に入れるのと同じ数え方 (建物は除き、bundle 個ずつの束で 1 つ)
int ChronoSystem::ChallengeMaterialCount(size_t from) const {
	std::map<std::string, int> kinds;
	for (size_t i = std::min(from, devourEaten_.size()); i < devourEaten_.size(); ++i) {
		const auto& eaten = devourEaten_[i];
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
// 門を開けて武器づくりへ進めるか: ベッドの下のチュートリアルの後に ChallengeMinItems 個 (出てすぐ開かないように)
bool ChronoSystem::GateMaterialsReady() const {
	return ChallengeMaterialCount(gateEatenFrom_) >= ChallengeMinItems || HasArg(L"--devour-battle-auto");
}

// 画面の上の真ん中の、今のフェーズの印 (文字を使わず絵だけ): スライム (飲みこむ) → ハンマー (武器づくり) → 崩れる積み木 (こわす)。
// 右上の時計と同じ「墨の縁の丸」のメダルを 1 本のレールでつなぎ、進んだ所までのレールを黄色にする。
// 今のメダルは大きな黄色で少し脈打ち、終わったメダルは灰色に緑のチェック、これからのメダルはクリーム色に薄い絵。
// draw が false なら描かずに全体の範囲だけを返す (時間のヒントの窓の場所に使う)
UI::Rect ChronoSystem::DrawPhaseBar(UI::Canvas& ui, int phase, bool draw, float cx, float ready) const {
	using namespace UI::Scale;
	constexpr float big = 33, little = 23, step = 92, line = 3.5f, cy = 54;
	const UI::Rect whole{
	    cx - step - big - line - 4, cy - big - line - 4, (step + big + line + 4) * 2, (big + line + 4) * 2};
	if (!draw)
		return whole;
	const Engine::Vector4 cream{.99f, .97f, .925f, 1}, doneFill{.86f, .84f, .79f, 1}, rail{.25f, .24f, .23f, 1},
	    green{.36f, .76f, .3f, 1};
	// レール: 墨の太い線の中に、進んだ所まで黄色・その先は暗い灰色
	const float x0 = cx - step, x2 = cx + step,
	            reach = cx + step * (float(phase - 1) +
	                                 (ready >= 0 && phase < 2 ? EaseOut(std::min(1.f, ready / .6f)) : 0.f));
	ui.Line(x0, cy + 4, x2, cy + 4, 14, {0, 0, 0, .3f});
	ui.Line(x0, cy, x2, cy, 14, Black);
	ui.Line(x0, cy, x2, cy, 7, rail);
	if (reach > x0)
		ui.Line(x0, cy, reach, cy, 7, Yellow);
	// 絵: 中心 (x, y)・丸の半径・色の掛け算・今のフェーズか
	auto icon = [&](int i, float x, float y, float r, Engine::Vector4 tint, bool now) {
		if (i == 0) {
			// 今のスライム (物差しの UI と同じ画像。今のフェーズなら動く)
			const float w = r * 2.05f, h = w / IdleAspect;
			if (now)
				Slime(ui, x, y + h * .5f, w);
			else
				ui.Photo(SlimeFrame(false, 0), {x - w * .5f, y - h * .5f, w, h}, tint);
		} else if (i == 1) {
			// ハンマー (変形のアイコン)。今のフェーズなら打つように揺れる
			const float w = r * 1.35f, swing = now ? .3f * std::sin(life_.age * 6) : 0.f;
			ui.ImageRot(
			    "Resources/Textures/UI/HUD/form_hammer.png", {x - w * .5f, y - w * .5f, w, w}, -.35f + swing,
			    {.16f * tint.x, .15f * tint.y, .14f * tint.z, tint.w});
		} else {
			// 崩れる積み木: 下に 2 つ、上の 1 つが傾いて飛び、はじける線
			const std::string block = "Resources/Textures/UI/Collection/tsumiki.png";
			const float b = r * .52f, lift = now ? 2.5f * std::abs(std::sin(life_.age * 4)) : 0.f, by = y + r * .05f;
			auto mul = [&](Engine::Vector4 c) {
				return Engine::Vector4{c.x * tint.x, c.y * tint.y, c.z * tint.z, tint.w};
			};
			ui.Image(block, {x - b - 1, by, b, b}, mul({1, .42f, .36f, 1}));
			ui.Image(block, {x + 1, by, b, b}, mul({.42f, .68f, 1, 1}));
			ui.ImageRot(block, {x - b * .5f, by - b - 2 - lift, b, b}, -.4f, mul({1, .85f, .28f, 1}));
			const Engine::Vector4 ink{.16f * tint.x, .15f * tint.y, .14f * tint.z, tint.w};
			const float sx = x + b * .8f, sy = by - b * .75f - lift, k = r / big;
			ui.Line(sx, sy, sx + 5 * k, sy - 5 * k, 2.5f * k, ink);
			ui.Line(sx + 2 * k, sy + 4 * k, sx + 8 * k, sy + 3 * k, 2.5f * k, ink);
			ui.Line(sx - 3 * k, sy - 3 * k, sx - 3 * k, sy - 9 * k, 2.5f * k, ink);
		}
	};
	for (int i = 0; i < 3; ++i) {
		// next: 次へ進めるようになった次のメダル (レールが届いたら跳ねて、光の輪を繰り返し広げる)
		const bool now = i == phase, done = i < phase, next = ready >= .6f && i == phase + 1,
		           checked = done || (now && ready >= .6f);
		const float x = cx + step * float(i - 1), arrived = ready - .6f,
		            jump = next && arrived < .6f ? .4f * std::sin(arrived / .6f * 3.14159265f) : 0.f,
		            r = now    ? big * (1 + .035f * std::sin(life_.age * 3.5f))
		                : next ? little * (1.15f + jump + .04f * std::sin(life_.age * 5))
		                       : little;
		if (next) {
			const float t = std::fmod(arrived, 1.4f) / 1.4f;
			ui.Dot(x, cy, r + line + 4 + 14 * t, {1, .95f, .6f, .6f * (1 - t)});
		}
		// 影・墨の縁・中の丸 (今のメダルは黄色に、内側の明るい縁)
		ui.Dot(x + 3, cy + 5, r + line + 1, {0, 0, 0, .35f});
		ui.Dot(x, cy, r + line, Black);
		ui.Dot(x, cy, r, now ? Yellow : next ? Engine::Vector4{1, .93f, .62f, 1} : done ? doneFill : cream);
		if (now)
			ui.Dot(x, cy, r - 4, {1, .87f, .35f, 1});
		icon(
		    i, x, cy, r,
		    now || next ? Engine::Vector4{1, 1, 1, 1}
		    : done      ? Engine::Vector4{.85f, .85f, .85f, 1}
		                : Engine::Vector4{.75f, .74f, .72f, .55f},
		    now || next);
		// 終わったメダル (と、次へ進めるようになった今のメダル): 右下に緑のチェック
		if (checked) {
			const float bx = x + r * .72f, by = cy + r * .72f;
			ui.Dot(bx, by, 10, Black);
			ui.Dot(bx, by, 7.5f, green);
			ui.Line(bx - 4, by, bx - 1, by + 3, 2.5f, White);
			ui.Line(bx - 1, by + 3, bx + 4, by - 3, 2.5f, White);
		}
	}
	return whole;
}
// 成長の間の今のフェーズの札 (ベッドの下のチュートリアルと紹介のカメラの間は出さない。画面を物と印だけにする)
void ChronoSystem::DrawGrowthPhaseBar(GameContext& ctx) {
	if (!devour_ || finished_ || BattleActive() || !BattleEnabled() || DevourTutorialCutscene() ||
	    DevourTutorialGrowing() || DevourShelfDive() > 0 || LabGimmicks())
		return;
	UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
	DrawPhaseBar(ui, 0, true, 640, exitGatesOpen_ ? exitGatesAge_ : -1.f);
}

// 確認用 (--devour-battle): 吸収を飛ばして、近くの物をいろいろ飲んだことにする
// (種類ごとに近い順に最大 6 個。ステージ全体から集めるので、全部の種類が袋に入る。道をふさぐ物・変形アイテム・建物は除く。デモで全部の能力を試せるよう大きさは問わない)
void ChronoSystem::PrepareBattleForTest(entt::registry& r) {
	const auto& stage = CurrentDevourStage();
	auto& body = life_.bodies[0];
	// 確認用 (--challenge-item-census): ステージにある飲める物を図鑑の項目ごとに数え、能力と一緒に tests/out/item-census-<ステージ>.txt に書いて閉じる
	// (gate は飲める大きさ (cm): 覆える大きさの体の cm。小さい物ほど早く手に入る)
	if (HasArg(L"--challenge-item-census")) {
		// 物の種類ごとの数と、一番小さい大きさ (集計用)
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
