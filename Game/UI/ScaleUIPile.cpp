// ScaleUIPile.cpp
// 積み木の山の結果の画面 (山の積み方と描画)。
#include "ScaleUI.h"

namespace Game::UI::Scale {

const std::vector<Chrono::PileShell>& PileShells(int count) {
	static int lastCount = -1;
	static std::vector<Chrono::PileShell> shells;
	if (lastCount != count) {
		shells = Chrono::ChallengePileShells(count);
		lastCount = count;
	}
	return shells;
}

int PileRows(int count) {
	static int lastCount = -1, rows = 0;
	if (lastCount != count) {
		rows = Chrono::ChallengePileRows(Chrono::ChallengePileLayout(PileCore(count)));
		lastCount = count;
	}
	return rows;
}

float PileShellAt(int count, int k) {
	float at = PileCompareAt(count) + 1.2f;
	for (int j = 0; j < k; ++j)
		at += PileShellTime(j) * .7f;
	return at;
}

int PileShellLanded(float shellAt, int k, int blocks, float age) {
	const float f = Clamp01((age - shellAt) / PileShellTime(k));
	return (std::min)(blocks, int(float(blocks) * std::pow(f, 1 / .9f) + 1e-3f));
}

const Chrono::PileSpire& PileSpireOf(int count) {
	static int lastCount = -1;
	static Chrono::PileSpire spire;
	if (lastCount != count) {
		spire = Chrono::ChallengePilePlan(count).spire;
		lastCount = count;
	}
	return spire;
}

float PileSpireAt(int count) {
	const auto& shells = PileShells(count);
	if (shells.empty())
		return PileCompareAt(count) + 1.2f;
	const int last = int(shells.size()) - 1;
	return PileShellAt(count, last) + PileShellTime(last) + .2f;
}

float PileSpireTime(int count) {
	const auto& sp = PileSpireOf(count);
	const float f = Clamp01(
	    float(sp.blocks) / float((std::max)(1, Chrono::ChallengePileMoonCount - Chrono::ChallengePileSpireFrom)));
	return PileSpireShort + (PileSpireLong - PileSpireShort) * f + (sp.moon ? PileSpireTail : 0);
}

float PileSpireLandedSmooth(int count, float age) {
	const auto& sp = PileSpireOf(count);
	const float time = PileSpireTime(count), f = Clamp01((age - PileSpireAt(count)) / time);
	return float(sp.blocks) * PileSpireCurve(f, sp.moon ? PileSpireTail / time : 0);
}

int PileSpireLanded(int count, float age) {
	const auto& sp = PileSpireOf(count);
	const float time = PileSpireTime(count), f = Clamp01((age - PileSpireAt(count)) / time);
	return (std::min)(sp.blocks, int(float(sp.blocks) * PileSpireCurve(f, sp.moon ? PileSpireTail / time : 0) + 1e-3f));
}

float PileEnd(int count) {
	const auto& shells = PileShells(count);
	if (PileSpireOf(count).blocks > 0)
		return PileSpireAt(count) + PileSpireTime(count) + (PileSpireOf(count).moon ? 1.8f : .5f);
	if (shells.empty())
		return PileCompareAt(count) + 1.3f;
	const int last = int(shells.size()) - 1;
	return PileShellAt(count, last) + PileShellTime(last) + .3f;
}

float PileEchoMeters(int count, float age) {
	float top = float(PileRows(count));
	const auto& shells = PileShells(count);
	float at = PileShellAt(count, 0);
	for (int k = 0; k < int(shells.size()) && age >= at; ++k) {
		top = (std::max)(
		    top,
		    Chrono::ChallengePileShellTop(shells[size_t(k)], PileShellLanded(at, k, shells[size_t(k)].blocks, age)));
		at += PileShellTime(k) * .7f;
	}
	const auto& sp = PileSpireOf(count);
	if (sp.blocks > 0 && age >= PileSpireAt(count))
		top = (std::max)(top, sp.Top(PileSpireLanded(count, age)));
	return top * Chrono::ChallengePileBlockCm / 100;
}

void PileLanded(int count, float age, int& landed, int& rows) {
	static int lastCount = -1;
	static std::vector<Chrono::PileSlot> slots;
	if (lastCount != count) {
		slots = Chrono::ChallengePileLayout(PileCore(count));
		lastCount = count;
	}
	landed = rows = 0;
	for (int i = 0; i < int(slots.size()) && age >= PileLand(i, count); ++i) {
		landed = i + 1;
		rows = (std::max)(rows, slots[size_t(i)].row + 1);
	}
	const auto& shells = PileShells(count);
	float at = PileShellAt(count, 0);
	for (int k = 0; k < int(shells.size()) && age >= at; ++k) {
		landed += PileShellLanded(at, k, shells[size_t(k)].blocks, age);
		at += PileShellTime(k) * .7f;
	}
	if (PileSpireOf(count).blocks > 0 && age >= PileSpireAt(count)) {
		// (月にとどく数より多いときは、塔は月で止まるが、数は本当にこわした数まで数える)
		const int blocks = PileSpireOf(count).blocks;
		landed += int(
		    std::round(double(PileSpireLanded(count, age)) * double(count - landed) / double((std::max)(1, blocks))));
	}
}

const PileReference* PilePick(float m) {
	static const PileReference items[] = {{&Tsumiki, "pile.refTsumiki"},         {&Mikan, "pile.refMikan"},
	                                      {&Nuigurumi, "pile.refNuigurumi"},     {&Kago, "pile.refKago"},
	                                      {&Danboru, "pile.refDanboru"},         {&Neko, "pile.refNeko"},
	                                      {&Shitsugaiki, "pile.refShitsugaiki"}, {&Inugoya, "pile.refInugoya"},
	                                      {&Jitensha, "pile.refJitensha"},       {&Jihanki, "pile.refJihanki"},
	                                      {&KeiCar, "pile.refKeiCar"},           {&MyHouse, "pile.refMyHouse"},
	                                      {nullptr, "pile.refDenchu", 12},       {nullptr, "pile.refDaibutsu", 15},
	                                      {nullptr, "pile.refMansion", 30},      {nullptr, "pile.refLiberty", 46},
	                                      {nullptr, "pile.refTokyoTower", 333},  {nullptr, "pile.refSkytree", 634},
	                                      {nullptr, "pile.refFuji", 3776},       {nullptr, "pile.refEverest", 8849},
	                                      {nullptr, "pile.refAirplane", 10000},  {nullptr, "pile.refMeteor", 100000},
	                                      {nullptr, "pile.refIss", 400000},      {nullptr, "pile.refEarth", 1000000},
	                                      {nullptr, "pile.refGeo", 35786000}};
	const PileReference* pick = nullptr;
	for (const auto& item : items)
		if (m > item.Meters())
			pick = &item;
	return pick;
}

std::string PileHeightText(float m) {
	if (m < 1)
		return SizeText(m * 100);
	char text[32];
	if (m < 10)
		snprintf(text, sizeof(text), "%.2f m", m);
	else if (m < 100)
		snprintf(text, sizeof(text), "%.1f m", m);
	else if (m < 1000)
		snprintf(text, sizeof(text), "%.0f m", m);
	else if (m < 100000)
		snprintf(text, sizeof(text), "%.1f km", m / 1000);
	else
		snprintf(text, sizeof(text), "%.0f km", m / 1000);
	return text;
}

void PileBand(Canvas& ui, const std::string& label, float cx, float y, float size, float in, float alpha) {
	const float w = ui.BigWidth(label, size, JpBig, JpBigBase) + size * .85f;
	ui.Fill({cx - w * .5f * in, y, w * in, size * 1.4f}, WithAlpha(Black, alpha));
	if (in > .9f)
		ui.TextMid(label, cx - w * .5f + size * .42f, y + size * .7f, size, WithAlpha(Yellow, alpha), JpBig);
}

void PileResult(Canvas& ui, const PileView& view, float age) {
	if (SkipIntro())
		age = 99;
	static float lastAge = 0;
	auto crossed = [&](float at) { return lastAge < at && age >= at; };
	const int count = view.count;
	int landed = 0, rows = 0, fullLanded = 0, fullRows = 0;
	PileLanded(count, age, landed, rows);
	PileLanded(count, 1e9f, fullLanded, fullRows);
	// (始めの山の高さ。殻を積む間は PileEchoMeters)
	const float nowCm = float(rows) * Chrono::ChallengePileBlockCm,
	            fullCm = PileShells(count).empty() ? float(fullRows) * Chrono::ChallengePileBlockCm
	                                               : PileEchoMeters(count, 1e9f) * 100;
	const float compareAt = PileCompareAt(count), end = PileEnd(count);
	// 終了の合図 (大きさの結果と同じ)
	if (age < 1.15f)
		PileBand(ui, Str("scale.finish"), 640, 264, 84, EaseOut(age / .18f), 1 - Clamp01((age - .9f) / .25f));
	// 記録の札 (左): ステージ・山の高さ (積もるにつれて増える)・こわした数と金・自己ベスト・比べる物・ランクの判
	const float enter = EaseOut((age - .7f) / .32f), dx = -480 * (1 - enter);
	if (age > .7f) {
		Plate(ui, {24 + dx, 20, 420, 396}, Cream, 3, 6);
		ui.Text(view.stage, 46 + dx, 32, 20, Black, Jp);
		ui.Text(Str("pile.heading"), 46 + dx, 60, 24, Black, Jp);
		// 山の高さは 1 つの数で出す: こわした積み木が積もる間はその高さ、そのあと同じ積み木で山を包んで積み続ける間は、包んだ山のてっぺん
		const bool shells = count > 0 && !PileShells(count).empty();
		const float nowM = shells && age >= PileShellAt(count, 0) ? PileEchoMeters(count, age) : nowCm / 100;
		const std::string value = PileHeightText(nowM);
		const auto space = value.find(' ');
		const std::string number = value.substr(0, space),
		                  unit = space == std::string::npos ? "" : value.substr(space + 1);
		ui.Big(number, 44 + dx, 82, 100, Black, NumBig, NumBigBase);
		ui.Big(unit, 52 + dx + ui.BigWidth(number, 100, NumBig, NumBigBase), 124, 46, Black, NumBig, NumBigBase);
		float y = 206;
		auto stat = [&](const std::string& head, const std::string& number2, const std::string& tail, float x) {
			ui.Text(head, x, y + 14, 22, Black, Jp);
			x += ui.Width(head, 22, Jp) + 8;
			ui.Text(number2, x, y, 38, Black, Num);
			x += ui.Width(number2, 38, Num) + 6;
			ui.Text(tail, x, y + 14, 22, Black, Jp);
			return x + ui.Width(tail, 22, Jp) + 22;
		};
		const int golds = (std::min)(view.golds, (std::max)(0, landed - (count - view.golds)));
		float x = stat(Str("pile.broken"), std::to_string(landed), Str("pile.unit"), 46 + dx);
		stat(Str("pile.gold"), std::to_string(golds), Str("pile.unit"), x);
		y += 50;
		stat(Str("pile.best"), std::to_string(view.best), Str("pile.unit"), 46 + dx);
		// 比べる物: 山が積み終わったら、最後の高さを越えた一番高い物 (写真のある物は写真も) と「〜より高い！」
		const float compareShow = shells ? end - .2f : compareAt;
		if (age > compareShow) {
			const float a = EaseOut((age - compareShow) / .3f);
			const float finalM = shells ? PileEchoMeters(count, 1e9f) : fullCm / 100;
			if (const auto* ref = PilePick(finalM)) {
				float w = 0;
				if (ref->sprite) {
					const float h = 46;
					w = h * ref->sprite->aspect + 12;
					ui.Photo(SpritePath(ref->sprite->name), {46 + dx, 342 - h * a, w - 12, h * a});
				}
				ui.Text(Str(ref->name) + Str("pile.taller"), 46 + dx + w, 308, 24, WithAlpha(Black, a), Jp);
			} else
				ui.Text(Str("pile.small"), 46 + dx, 308, 24, WithAlpha(Black, a), Jp);
		}
		// ランクの判 (大きさの結果と同じ赤い丸)
		if (age > compareAt + .2f) {
			const float pop = Overshoot((age - compareAt - .2f) / .28f), r = 52 * pop;
			const std::string rank = Chrono::ChallengePileRank(count);
			ui.Dot(372 + dx, 120, r, Red);
			ui.Big(
			    rank, 372 + dx - ui.BigWidth(rank, 72 * pop, NumBig, NumBigBase) * .5f, 120 - 36 * pop, 72 * pop, White,
			    NumBig, NumBigBase);
			if (crossed(compareAt + .2f))
				PlayGulp(true);
		}
		if (age > compareAt + .4f && view.newBest) {
			const std::string& label = Str("scale.newBest");
			const float w = ui.Width(label, 18, Jp) + 18;
			ui.Fill({424 - w + dx, 186, w, 26}, Black);
			ui.TextMid(label, 433 - w + dx, 199, 18, Yellow, Jp);
		}
	}
	// 積み終わり: 「チリも積もれば山となる」(終了の合図と同じ黒い帯。記録の札の右の空いた所の真ん中)
	if (age > compareAt + .5f) {
		PileBand(ui, Str("pile.catch"), 862, 30, 46, EaseOut((age - compareAt - .5f) / .2f), 1);
		if (crossed(compareAt + .5f))
			PlayUISound(UISound::Confirm);
	}
	// どこまでとどいたか (チリも積もれば山となるの帯の下に、同じ黒い帯。山の高さで決まる。殻を積むときは積み終わってから)
	const float reachAt = PileShells(count).empty() ? compareAt + .8f : end - .2f;
	if (count > 0 && age > reachAt) {
		const float m = fullCm / 100;
		const char* key = PileSpireOf(count).moon ? "pile.reachMoon"
		                  : m < 300               ? "pile.reachHill"
		                  : m < 1000              ? "pile.reachSky"
		                  : m < 10000             ? "pile.reachCloud"
		                  : m < 100000            ? "pile.reachEdge"
		                  : m < 1000000           ? "pile.reachSpace"
		                  : m < 20000000          ? "pile.reachEarth"
		                                          : "pile.reachPlanet";
		PileBand(ui, Str(key), 862, 104, 38, EaseOut((age - reachAt) / .2f), 1);
		if (crossed(reachAt))
			PlayGulp(true);
	}
	// ボタン (演出が終わってから)。途中は「とばす」(ボタンと同じ黒い札)
	if (age >= end) {
		if (view.hasNext)
			ResultButton(ui, ResultNext, "keyboard_n", "xbox_button_a", Str("scale.next"), true);
		ResultButton(
		    ui, view.hasNext ? ResultRetry : ResultRetryOnly, "keyboard_r", "xbox_button_x", Str("scale.retry"),
		    !view.hasNext);
		ResultButton(
		    ui, view.hasNext ? ResultTitle : ResultTitleOnly, "keyboard_tab", "xbox_button_y", Str("scale.title"),
		    false);
		if (view.canRetryChallenge)
			ResultButton(ui, ResultChallenge, "keyboard_l", "xbox_button_b", Str("pile.retryChallenge"), false);
	} else if (age > .7f) {
		const std::string& skip = Str("pile.skip");
		const float w = ui.Width(skip, 20, Jp) + 62;
		const Rect b{1256 - w, 676, w, 36};
		ui.Fill(b, WithAlpha(Black, .85f));
		const std::string root = "Resources/Textures/UI/kenney_input-prompts_1.5/";
		ui.Image(
		    UsingPad() ? root + "Xbox Series/Default/xbox_button_a.png"
		               : root + "Keyboard & Mouse/Default/keyboard_enter.png",
		    {b.x + 6, b.y + 4, 28, 28});
		ui.TextMid(skip, b.x + 42, b.y + b.h * .5f, 20, White, Jp);
	}
	lastAge = age;
}

} // namespace Game::UI::Scale
