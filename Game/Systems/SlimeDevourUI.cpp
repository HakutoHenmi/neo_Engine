// SlimeDevourUI.cpp
// 準備フェーズの画面の表示。
#include "SlimeDevourShared.h"

namespace Game {

// 吸収モードの UI: 右上の制限時間・上の大きさの段階と次の段階までのゲージ・左下の大きさとコンボ・ギミックの操作の吹き出し。終わったら結果
void ChronoSystem::DrawDevourUI(GameContext& ctx) {
	// ステージの紹介の間は HUD を出さない (紹介の黒帯と場所の名前だけにする)
	if (!finished_ && DevourTutorialCutscene() && devourTutorial_.step == 5)
		return;
	UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
	const auto& body = life_.bodies[0];
	const Engine::Vector4 hazard{.95f, .76f, .19f, 1}, slime{.61f, .89f, .23f, 1}, white{.96f, .96f, .94f, 1},
	    black{.08f, .08f, .08f, 1}, red{.9f, .22f, .16f, 1};
	auto shadowed = [&](const std::string& text, float x, float y, float size, Engine::Vector4 color, float align = 0) {
		x -= ui.Width(text, size, UI::JapaneseFont) * align;
		ui.Text(text, x, y + size * .09f, size, {0, 0, 0, .85f * color.w}, UI::JapaneseFont);
		ui.Text(text, x, y, size, color, UI::JapaneseFont);
	};
	const auto& stage = CurrentDevourStage();
	const int goalCount = int(stage.goals.size());
	// 飲み込んだ割合 (落とした球は数えない)
	int total = 0, eaten = 0;
	for (const auto& prop : life_.props)
		if (!prop.orb && prop.visual != 0xffffffffu) {
			++total;
			if (!prop.active)
				++eaten;
		}
	float cm = DevourSizeCm(stage, body.mass), bestMass = devourBests_[size_t(devourStage_)];
	std::string size = DevourSizeText(cm), best = DevourSizeText(DevourSizeCm(stage, bestMass));
	// 積み木クラッシャーを遊んだあとの結果: こわした積み木の山の高さを巻尺で測る (チリも積もれば山となる)
	if (finished_ && BlocksPileResult()) {
		UI::Scale::PileView view;
		view.stage = stage.name;
		view.count = BlocksPileCount();
		view.golds = battle_.broken[2];
		view.best = (std::max)(battle_.best, view.count);
		view.newBest = battle_.newBest;
		view.hasNext = devourStage_ + 1 < int(DevourStages().size());
		view.canRetryChallenge = battle_.tries > 0;
		UI::Scale::PileResult(ui, view, finishAge_);
		return;
	}
	if (finished_) {
		// 結果画面: 大きさを巻尺で見せる。届かなかったら次の目標までの差を出す
		int rank = DevourRankAt(stage, body.mass);
		UI::Scale::ResultView view;
		view.stage = stage.name;
		view.cm = cm;
		view.won = won_;
		view.newBest = devourNewBest_;
		view.rank = rank ? DevourRankName(stage, rank) : "";
		view.goalCm = stage.goals.front();
		view.timeLeft = (std::max)(0.f, devourClock_.left);
		view.items = life_.absorbed;
		view.percent = total ? eaten * 100 / total : 0;
		view.hasNext = devourStage_ + 1 < int(DevourStages().size());
		view.live = true;
		view.inside = DevourShelfDive();
		// 体そのものを画面へ投影して端を取る (手前の面は奥より大きく映るので、中心の深さで測ると線がずれる)
		// 体とカメラが止まったら線も動かさない
		if (!resultScreenSet_ || resultCameraAge_ < kResultSettledAge) {
			using namespace DirectX;
			const XMMATRIX viewProj = ctx.camera->View() * ctx.camera->Proj();
			std::vector<float> xs, ys;
			auto project = [&](V at) {
				XMVECTOR p = XMVector3TransformCoord(XMVectorSet(at.x, at.y, at.z, 1), viewProj);
				xs.push_back((XMVectorGetX(p) + 1) * 640);
				ys.push_back((1 - XMVectorGetY(p)) * 360);
			};
			const V bodyAt = life_.bodies[0].at;
			const auto& fluid = ctx.renderer->GetFluidBodySnapshot();
			const V side{std::cos(yaw_), 0, -std::sin(yaw_)};
			const float reach = DevourBodyRadius(life_.bodies[0].mass);
			const size_t step = std::max<size_t>(1, fluid.offsets.size() / 2048);
			for (size_t i = 0; i < fluid.offsets.size(); i += step) {
				const auto& o = fluid.offsets[i];
				project({fluid.core.x + o.x, fluid.core.y + o.y, fluid.core.z + o.z});
			}
			size_t trim = xs.size() / 200;
			std::sort(xs.begin(), xs.end());
			std::sort(ys.begin(), ys.end());
			if (xs.size() > 2 * trim) {
				xs.erase(xs.end() - trim, xs.end());
				xs.erase(xs.begin(), xs.begin() + trim);
				ys.erase(ys.begin(), ys.begin() + trim);
			}
			for (const auto& arm : ctx.renderer->GetFluidTendrils())
				for (int end = 0; end < 2; ++end) {
					const auto& p = end ? arm.end : arm.start;
					const float radius = end ? arm.endRadius : arm.radius;
					const V at{p.x, p.y, p.z};
					if (Length(at - bodyAt) > reach * 2.5f)
						continue;
					project(at - side * radius);
					project(at + side * radius);
					project(at + V{0, radius, 0});
				}
			if (!xs.empty()) {
				float left = *std::min_element(xs.begin(), xs.end()), right = *std::max_element(xs.begin(), xs.end());
				const float top = *std::min_element(ys.begin(), ys.end()), skin = (right - left) * .03f;
				left -= skin;
				right += skin; // 粒子の中心より皮の分だけ外が見える
				// 粒子の揺れで線が震えないよう、なめらかに追う
				const float follow = resultScreenSet_ ? .2f : 1.f;
				resultScreenSet_ = true;
				resultLeft_ += (left - resultLeft_) * follow;
				resultRight_ += (right - resultRight_) * follow;
				resultTop_ += (top - resultTop_) * follow;
			}
		}
		view.bodyLeft = std::max(resultLeft_, 490.f);
		view.bodyRight = std::min(resultRight_, 1270.f);
		view.bodyTop = resultTop_;
		UI::Scale::Result(ui, view, finishAge_);
		DrawDevourShelfUI(ctx, ui);
		// 終わった直後は、今までの表示を薄くしながら残す
		if (finishAge_ >= .35f)
			return;
		ui.MultiplyAlpha(1 - finishAge_ / .35f);
	}
	// 物差しの表示へ渡す内容をまとめる
	{
		if (devourHudCm_ <= 0 || cm < devourHudCm_ * .5f)
			devourHudCm_ = cm;
		devourHudCm_ += (cm - devourHudCm_) * (1 - std::exp(-8 * std::min(ctx.dt, .05f)));
		UI::Scale::HudView hud;
		const int rank = devourRank_;
		hud.stage = stage.name;
		hud.rank = rank ? DevourRankName(stage, rank) : "";
		hud.cm = cm;
		hud.shownCm = devourHudCm_;
		// (門で流れ込んでいる間は、流れ込んだ分だけ減って見える)
		hud.time = devourClock_.left * (1 - std::clamp(exitPour_, 0.f, 1.f));
		hud.pouring = exitPour_ > 0;
		hud.timeTotal = devourClock_.total;
		// (武器づくりへ進めるステージでは、残り 30 秒で自動で進むので、その 30 秒を輪の上で赤く分ける)
		hud.timeZone = BattleEnabled() && !LabGimmicks() ? Chrono::ChallengeAutoAt : 0.f;
		hud.pulse = devourSizePulse_;
		// ランクの知らせ: 残りの割合と、添える次の目標。チュートリアルの札と重なるので、その間は出さない
		hud.flash =
		    DevourTutorialQuiet() ? std::clamp(devourClock_.flash / UI::Scale::RankFlashSeconds, 0.f, 1.f) : 0.f;
		if (rank > 0)
			hud.flashNote = rank >= goalCount ? std::string("Sランク達成！")
			                                  : (rank == 1 ? std::string("クリア！ ") : std::string()) + "次は " +
			                                        DevourSizeText(stage.goals[size_t(rank)]);
		hud.age = life_.age;
		hud.combo = devourClock_.combo;
		hud.comboKick = devourClock_.comboClock;
		hud.items = life_.absorbed;
		hud.percent = total ? eaten * 100 / total : 0;
		hud.bestBroken = bestMass > 0 && body.mass > bestMass;
		// 目標の旗: まだ届いていないランクを全部立てる
		for (int i = rank; i < goalCount; ++i)
			hud.flags.push_back(
			    {stage.goals[size_t(i)], DevourRankName(stage, i + 1) + " " + DevourSizeText(stage.goals[size_t(i)]),
			     true});
		// チュートリアルの間は段差の大きさを目標にして、時計を出さない
		if (DevourTutorialGrowing()) {
			hud.next = "目標 " + DevourSizeText(DevourTutorialGoal());
			hud.hideTime = true;
		} else if (rank < goalCount) {
			const float to = stage.goals[size_t(rank)];
			hud.next = (rank ? "つぎ ランク" + DevourRankName(stage, rank + 1) : std::string("目標")) + " あと " +
			           DevourSizeText(std::max(0.f, to - cm));
		} else
			hud.next = "Sランク達成！ もっと大きく";
		// 次に飲める壁と門
		for (float gate : stage.gates)
			if (cm < gate) {
				hud.flags.insert(
				    hud.flags.begin(), {gate, "段差 " + DevourSizeText(gate), false, DevourTutorialFlagKick()});
				break;
			}
		if (bestMass > 0 && body.mass <= bestMass) {
			const float mark = DevourSizeCm(stage, bestMass);
			hud.flags.insert(hud.flags.begin(), {mark, "BEST " + best, false});
		}
		// このステージの変形アイテム
		{
			const LifeAction form = devourTestForm_ >= 0 ? LifeAction(devourTestForm_) : DevourItemForm(stage.item);
			const bool active = body.action == form, taken = LifeCanMorph(body, form);
			hud.item = true;
			hud.itemLit = active || devourItemReady_;
			hud.itemIcon = LifeActionInfo(form).icon;
			hud.itemName = LifeActionInfo(form).name;
			hud.itemState = active             ? "のこり " + std::to_string(int(std::ceil(devourMorphLeft_))) + " 秒"
			                : devourItemReady_ ? "で変形"
			                : taken            ? "使用済み"
			                                   : "";
			hud.itemKey = !active && devourItemReady_;
			// まだ見つけていないアイテムと、設置型の掃除機 (台座の光の膜で見せる) の札は出さない
			if (hud.itemState.empty() || vacuumStation_.active)
				hud.item = false;
		}
		UI::Scale::Hud(ui, hud);
	}
	// 漫画の描き文字: ドンと大きく出て、1 字ずつ回りながら飛び散る
	{
		const auto& comic = Comic();
		const char* atlas = "Resources/Textures/UI/Comic/atlas.png";
		const float texture = comic.size;
		const auto piece = [&](const ComicPart& g, float cx, float cy, float k, float spin, float alpha) {
			ui.ImagePart(
			    atlas, {cx - g.w * k * .5f, cy - g.h * k * .5f, g.w * k, g.h * k},
			    {g.w / texture, g.h / texture, g.u / texture, g.v / texture}, spin, {1, 1, 1, alpha});
		};
		const auto word = [&](const std::string& text, float x, float y, float k, float seed, float scatter,
		                      float alpha) {
			const auto found = comic.words.find(text);
			if (found == comic.words.end())
				return;
			const auto& glyphs = found->second;
			const float mid = (float(glyphs.size()) - 1) * .5f;
			for (size_t i = 0; i < glyphs.size(); ++i) {
				const float c = float(i) - mid, fi = float(i), turn = std::sin(seed * 9 + fi * 2.3f);
				piece(
				    glyphs[i], x + glyphs[i].x * k + (c * 150 + turn * 70) * k * scatter,
				    y + glyphs[i].y * k + (-170 * scatter + 420 * scatter * scatter) * k, k * (1 - .2f * scatter),
				    turn * 2.2f * scatter, alpha);
			}
		};
		for (const auto& pop : devourPops_) {
			float x, y;
			if (!DevourScreen(ctx, pop.at, x, y))
				continue;
			const float life = DevourPopLife(pop.kind), u = pop.age / life;
			const float punch = 1 + .35f * std::sin(std::min(1.f, u * 5) * 3.1415927f),
			            scatter = std::max(0.f, (u - .45f) / .55f), alpha = 1 - scatter * scatter * scatter;
			if (pop.kind == 1) {
				const auto& lines = comic.marks.at(pop.weight > .75f ? "heavyLines" : "lightLines");
				piece(
				    lines, x, y, (.28f + .16f * pop.weight) * std::min(1.f, u * 8) * (1 + .25f * scatter),
				    pop.seed * 6.283f, alpha * (1 - scatter));
				word(pop.text, x, y, (.26f + .16f * pop.weight) * (1 + .5f * (punch - 1)), pop.seed, scatter, alpha);
			} else if (pop.kind == 2) {
				// 小さくなった印: 体の周りが暗く沈み、青い下矢印が体の周りから下へ落ちる
				const float reach = DevourBodyRadius(body.mass);
				const V middle = body.at + V{0, reach * .4f, 0};
				float cx, cy, tx, ty;
				if (!DevourScreen(ctx, middle, cx, cy) || !DevourScreen(ctx, middle + V{0, reach, 0}, tx, ty))
					continue;
				const float r = std::max(60.f, std::abs(cy - ty) * 1.5f), fade = std::min(1.f, u * 8) * (1 - u * u);
				ui.Halo(cx, cy, r * 2.3f, {.02f, .05f, .18f, .72f * fade});
				ui.Halo(cx, cy, r * 1.5f, {.01f, .03f, .12f, .5f * fade});
				const auto& arrow = comic.marks.at("arrow");
				for (int i = 0; i < 6; ++i) {
					const float a = pop.seed * 6.283f + float(i) * 1.0472f,
					            t = std::clamp((u - float(i % 3) * .08f) / .72f, 0.f, 1.f),
					            show = std::min(1.f, t * 6) * (1 - t * t * t);
					piece(
					    arrow, cx + std::cos(a) * r * 1.05f, cy + std::sin(a) * r * .5f - r * .45f + t * r * 1.15f,
					    .26f + .08f * float(i % 2), 0, show);
				}
			} else {
				const float k = (.5f + .4f * pop.weight) * punch;
				if (pop.weight >= .6f)
					piece(
					    comic.marks.at("lightLines"), x, y, .42f * std::min(1.f, u * 8), pop.seed * 6.283f,
					    alpha * (1 - scatter));
				word(pop.text, x, y - 30 * u, k, pop.seed, scatter, alpha);
			}
		}
	}
	// ギミックの狙いの印
	DrawGimmickMarks(ui, ctx);
	// その場で押せる操作 (ギミックの作動範囲の中): 体の上に吹き出しで出す。小さすぎるときは薄くして、何 cm から使えるかを添える
	{
		UI::Scale::Prompt prompt;
		float x, y;
		const bool onScreen =
		    DevourScreen(ctx, body.at + V{0, DevourBodyRadius(body.mass) * .9f + 1, 0}, x, y) && y > 90;
		// (押してギミックが動き出した直後は、押した吹き出しを光らせて跳ねさせ、少し残してから消す)
		constexpr float pressEcho = .8f;
		if (!life_.lab && !DevourTutorialPaused() && GimmickNearPrompt(prompt) && onScreen)
			UI::Scale::PromptBubble(ui, prompt, x, std::min(y, 540.f), prompt.locked ? 0.f : std::sin(life_.age * 6));
		else if (!life_.lab && gimmickPressAge_ < pressEcho && onScreen) {
			const float u = gimmickPressAge_ / pressEcho;
			prompt = {UI::Scale::KeyMorph, gimmickPressName_};
			prompt.flash = 1 - u;
			ui.MultiplyAlpha(u < .6f ? 1.f : 1 - (u - .6f) / .4f);
			UI::Scale::PromptBubble(ui, prompt, x, std::min(y, 540.f), 4 * std::sin(std::min(1.f, u * 3) * 3.1415927f));
		}
	}
}

} // namespace Game
