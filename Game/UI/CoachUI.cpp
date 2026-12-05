// CoachUI.cpp
// チュートリアルの説明カードの大きさの計算・置き場所と描画。
#include "CoachUI.h"

namespace Game::UI::Coach {

OnTop::OnTop(Engine::Renderer* r) : renderer(r) {
	if (renderer)
		renderer->SetOverlayQueue(true);
}

OnTop::~OnTop() {
	if (renderer)
		renderer->SetOverlayQueue(false);
}

std::string Plain(const std::string& text) {
	std::string out;
	for (char ch : text)
		if (ch != '*')
			out += ch;
	return out;
}

void Rich(
    Canvas& ui, const std::string& text, float x, float y, float size, Engine::Vector4 ink, Engine::Vector4 accent) {
	bool hot = false;
	std::string run;
	auto flush = [&] {
		if (run.empty())
			return;
		const float w = ui.Width(run, size, Scale::Jp);
		if (hot)
			// (蛍光ペン: 字の下半分に少し傾いた黄色の帯。両端は少しはみ出す)
			ui.Line(x - 3, y + size * .86f, x + w + 3, y + size * .8f, size * .42f, WithAlpha(Scale::Yellow, .9f));
		ui.Text(run, x, y, size, hot ? accent : ink, Scale::Jp);
		x += w;
		run.clear();
	};
	for (char ch : text) {
		if (ch == '*') {
			flush();
			hot = !hot;
		} else
			run += ch;
	}
	flush();
}

std::string Put(std::string text, const std::string& key, const std::string& value) {
	const std::string mark = "{" + key + "}";
	for (size_t at = text.find(mark); at != std::string::npos; at = text.find(mark, at + value.size()))
		text.replace(at, mark.size(), value);
	return text;
}

void Dim(Canvas& ui, Rect hole, float alpha) {
	const Engine::Vector4 c{0, 0, 0, alpha};
	if (hole.w <= 0 || hole.h <= 0) {
		ui.Fill({-400, -400, 2080, 1520}, c);
		return;
	}
	ui.Fill({-400, -400, 2080, 400 + hole.y}, c);
	ui.Fill({-400, hole.y + hole.h, 2080, 1120 - hole.y - hole.h}, c);
	ui.Fill({-400, hole.y, 400 + hole.x, hole.h}, c);
	ui.Fill({hole.x + hole.w, hole.y, 1680 - hole.x - hole.w, hole.h}, c);
}

void TapeFrame(Canvas& ui, Rect r, float reveal, float time) {
	reveal = Scale::Clamp01(reveal);
	if (reveal <= 0)
		return;
	const float band = 11, edge = 2;
	const float lengths[4] = {r.w + band, r.h + band, r.w + band, r.h + band};
	const float total = lengths[0] + lengths[1] + lengths[2] + lengths[3];
	float left = total * reveal, walked = 0;
	// 帯の始まりの点・伸びる向き・外の向き
	struct Side {
		float x, y, dx, dy, nx, ny;
	};
	const Side sides[4] = {
	    {r.x - band, r.y, 1, 0, 0, -1},
	    {r.x + r.w, r.y - band, 0, 1, 1, 0},
	    {r.x + r.w + band, r.y + r.h, -1, 0, 0, 1},
	    {r.x, r.y + r.h + band, 0, -1, -1, 0}};
	// 伸びている帯の先 (巻尺の金具を付ける所)
	Rect claw{};
	for (int i = 0; i < 4 && left > 0; ++i) {
		const auto& s = sides[i];
		const float len = std::min(lengths[i], left);
		left -= len;
		// 帯の四角 (伸びる向きに len、外の向きに band)
		const float x0 = s.x, y0 = s.y, x1 = s.x + s.dx * len + s.nx * band, y1 = s.y + s.dy * len + s.ny * band;
		const Rect b{std::min(x0, x1), std::min(y0, y1), std::abs(x1 - x0), std::abs(y1 - y0)};
		ui.Fill(Grow(b, edge), Scale::Black);
		ui.Fill(b, Scale::Yellow);
		// 目盛り: 8 ごと。5 つ目は長く、10 個目はもっと長い (帯の窓の側の線から外へ)
		for (float d = 4; d < len; d += 8) {
			const int k = int((walked + d) / 8);
			const float tall = band * (k % 10 == 0 ? .9f : k % 5 == 0 ? .62f : .36f), wide = k % 5 == 0 ? 2.f : 1.2f;
			const float px = s.x + s.dx * d, py = s.y + s.dy * d;
			if (s.dy == 0)
				ui.Fill({px - wide * .5f, s.ny < 0 ? r.y - tall : r.y + r.h, wide, tall}, Scale::Black);
			else
				ui.Fill({s.nx > 0 ? r.x + r.w : r.x - tall, py - wide * .5f, tall, wide}, Scale::Black);
		}
		walked += len;
		const float tipX = s.x + s.dx * len, tipY = s.y + s.dy * len;
		claw = s.dy == 0 ? Rect{tipX - 3, b.y - 4, 6, b.h + 8} : Rect{b.x - 4, tipY - 3, b.w + 8, 6};
	}
	// 伸びている間は、帯の先に巻尺の金具 (黒い爪)
	if (reveal < 1)
		ui.Fill(claw, Scale::Black);
	// 巻き終わると、帯の外にうっすら光る線が脈打つ
	if (reveal >= 1) {
		const float glow = .25f + .25f * std::sin(time * 5);
		const Rect o = Grow(r, band + edge + 3);
		ui.Fill({o.x, o.y - 2, o.w, 2}, WithAlpha(Scale::Yellow, glow));
		ui.Fill({o.x, o.y + o.h, o.w, 2}, WithAlpha(Scale::Yellow, glow));
		ui.Fill({o.x - 2, o.y, 2, o.h}, WithAlpha(Scale::Yellow, glow));
		ui.Fill({o.x + o.w, o.y, 2, o.h}, WithAlpha(Scale::Yellow, glow));
	}
}

void Pointer(Canvas& ui, float x, float y, float dx, float dy, float size, Engine::Vector4 color) {
	const float len = std::sqrt(dx * dx + dy * dy);
	if (len < .001f || size < 2)
		return;
	dx /= len;
	dy /= len;
	const float px = -dy, py = dx;
	auto triangle = [&](float grow, Engine::Vector4 c) {
		const float s = size + grow, half = s * .62f;
		const float ax = x + dx * grow, ay = y + dy * grow, bx = x - dx * s, by = y - dy * s;
		const int n = int(half * 1.4f);
		for (int k = 0; k <= n; ++k) {
			const float u = float(k) / float(n) * 2 - 1;
			ui.Line(ax, ay, bx + px * half * u, by + py * half * u, 2.4f, c);
		}
	};
	triangle(3.5f, Scale::Black);
	triangle(0, color);
}

float FlowWidth(Canvas& ui, const Card& c) {
	float w = 0;
	for (size_t i = 0; i < c.flow.size(); ++i)
		w += ui.Width(c.flow[i], FlowSize, Scale::Jp) + 32 + (i ? FlowArrow : 0.f);
	return w;
}

float IconsWidth(Canvas& ui, const Card& c) {
	if (c.icons.empty())
		return 0;
	float w = IconStep * float(c.icons.size()) - (IconStep - IconSize);
	// (名前が絵より広いときは、はみ出す分を足す)
	w += std::max(0.f, ui.Width(c.icons.back().name, 16, Scale::Jp) - IconSize) * .5f;
	return w;
}

float KeysWidth(Canvas& ui, const Card& c, bool pad) {
	float w = 0;
	for (size_t i = 0; i < c.keys.size(); ++i)
		w += Scale::PromptWidth(ui, c.keys[i], KeySize, pad) + (i ? 26.f : 0.f);
	return w;
}

Rect Measure(Canvas& ui, const Card& c, bool pad) {
	float w = std::max(
	    {RichWidth(ui, c.body, c.bodySize), IconsWidth(ui, c), KeysWidth(ui, c, pad), 420.f,
	     RichWidth(ui, c.lead, LeadSize), RichWidth(ui, c.iconTitle, SubSize), FlowWidth(ui, c),
	     ui.Width(c.head, 22, Scale::Jp) + 40 + 18 * float(c.count)});
	for (const auto& s : c.subs)
		w = std::max(w, RichWidth(ui, s, SubSize));
	for (const auto& s : c.foot)
		w = std::max(w, RichWidth(ui, s, SubSize));
	w += CardPad * 2;
	float h = HeadHeight + 16 + c.bodySize * 1.35f;
	if (!c.lead.empty())
		h += LeadSize * 1.5f;
	if (!c.flow.empty())
		h += 8 + FlowTag + FlowHeight + 10;
	if (!c.subs.empty())
		h += 6 + SubLine * float(c.subs.size());
	if (!c.icons.empty())
		h += 18 + (c.iconTitle.empty() ? 0.f : SubLine) + IconSize + 26;
	if (!c.foot.empty())
		h += 8 + SubLine * float(c.foot.size());
	if (!c.keys.empty())
		h += 16 + KeySize * 1.55f + 4;
	h += c.next.empty() ? 18.f : 58.f;
	return {0, 0, w, h};
}

void DrawCard(Canvas& ui, const Card& c, float x, float y, float age, bool pad, float drop) {
	using namespace Scale;
	const Rect size = Measure(ui, c, pad);
	const float fall = 1 - Overshoot(age / DropTime);
	y -= drop * fall;
	const Rect b{x, y, size.w, size.h};
	Plate(ui, b, Cream, 3, 6);
	// 見出しの帯とページの印
	ui.Fill({b.x, b.y, b.w, HeadHeight}, Black);
	ui.TextMid(c.head, b.x + 16, b.y + HeadHeight * .5f, 22, Yellow, Jp);
	for (int i = 0; i < c.count; ++i) {
		const float dx = b.x + b.w - 22 - 18 * float(c.count - 1 - i), dy = b.y + HeadHeight * .5f;
		ui.Dot(dx, dy, i == c.page ? 6.f : 4.5f, i == c.page ? Yellow : WithAlpha(White, .35f));
	}
	// マスキングテープ (左上と右上に斜めに貼る)
	const Engine::Vector4 tape = WithAlpha(Engine::Vector4{.98f, .9f, .55f, 1}, .82f);
	ui.Line(b.x - 14, b.y + 10, b.x + 34, b.y - 12, 18, tape);
	ui.Line(b.x + b.w - 34, b.y - 12, b.x + b.w + 14, b.y + 10, 18, tape);
	float cy = b.y + HeadHeight + 14;
	if (!c.lead.empty()) {
		Rich(ui, c.lead, b.x + CardPad, cy, LeadSize);
		cy += LeadSize * 1.5f;
	}
	Rich(ui, c.body, b.x + CardPad, cy, c.bodySize);
	cy += c.bodySize * 1.35f;
	auto lines = [&](const std::vector<std::string>& list) {
		for (const auto& s : list) {
			Rich(ui, s, b.x + CardPad, cy, SubSize, WithAlpha(Black, .78f));
			cy += SubLine;
		}
	};
	// 流れの札: 今のフェーズは赤い札に「いまここ」の旗 (弾みながら)、ほかはクリーム色。間に矢印
	if (!c.flow.empty()) {
		cy += 8 + FlowTag;
		float fx = b.x + CardPad;
		for (size_t i = 0; i < c.flow.size(); ++i) {
			if (i) {
				const float ax = fx + 8, ay = cy + FlowHeight * .5f;
				ui.Line(ax, ay, ax + FlowArrow - 22, ay, 3, Black);
				ui.Line(ax + FlowArrow - 28, ay - 7, ax + FlowArrow - 18, ay, 3, Black);
				ui.Line(ax + FlowArrow - 28, ay + 7, ax + FlowArrow - 18, ay, 3, Black);
				fx += FlowArrow;
			}
			const bool now = int(i) == c.flowNow;
			const float w = ui.Width(c.flow[i], FlowSize, Jp) + 32;
			Plate(ui, {fx, cy, w, FlowHeight}, now ? Red : White, 2, now ? 4.f : 2.f);
			ui.TextMid(c.flow[i], fx + 16, cy + FlowHeight * .5f, FlowSize, now ? White : WithAlpha(Black, .55f), Jp);
			if (now && !c.flowNowLabel.empty()) {
				const float tw = ui.Width(c.flowNowLabel, 15, Jp) + 14, bob = 2 * std::sin(Seconds() * 5);
				const float tx = fx + w * .5f - tw * .5f, ty = cy - FlowTag + bob;
				ui.Rounded({tx, ty, tw, 20}, Yellow, 5);
				ui.TextMid(c.flowNowLabel, tx + 7, ty + 10, 15, Black, Jp);
			}
			fx += w;
		}
		cy += FlowHeight + 10;
	}
	if (!c.subs.empty()) {
		cy += 6;
		lines(c.subs);
	}
	if (!c.icons.empty()) {
		cy += 18;
		if (!c.iconTitle.empty()) {
			Rich(ui, c.iconTitle, b.x + CardPad, cy, SubSize);
			cy += SubLine;
		}
		// 絵は 1 つずつ少し遅れて、ぽんと出る
		float ix = b.x + CardPad;
		for (size_t i = 0; i < c.icons.size(); ++i) {
			const float pop = Overshoot((age - .2f - .08f * float(i)) / .3f), s = IconSize * pop;
			const Rect art{ix + (IconSize - s) * .5f, cy + (IconSize - s) * .5f, s, s};
			if (pop > 0) {
				ui.Rounded(Grow(art, 3), Black, 12);
				ui.Rounded(art, White, 10);
				if (!c.icons[i].image.empty())
					ui.Photo(c.icons[i].image, Grow(art, -5));
			}
			const float nw = ui.Width(c.icons[i].name, 16, Jp);
			ui.Text(c.icons[i].name, ix + IconSize * .5f - nw * .5f, cy + IconSize + 4, 16, Black, Jp);
			if (!c.iconJoin.empty() && i + 1 < c.icons.size()) {
				const float jw = ui.Width(c.iconJoin, 28, Jp);
				ui.TextMid(
				    c.iconJoin, ix + IconSize + (IconStep - IconSize - jw) * .5f, cy + IconSize * .5f, 28, Red, Jp);
			}
			ix += IconStep;
		}
		cy += IconSize + 26;
	}
	if (!c.foot.empty()) {
		cy += 8;
		lines(c.foot);
	}
	if (!c.keys.empty()) {
		cy += 16;
		float kx = b.x + CardPad;
		for (size_t i = 0; i < c.keys.size(); ++i) {
			if (i) {
				ui.Fill({kx + 12, cy + 4, 2, KeySize * 1.55f - 8}, WithAlpha(Black, .18f));
				kx += 26;
			}
			kx = DrawPrompt(ui, c.keys[i], kx, cy, KeySize, pad);
		}
		cy += KeySize * 1.55f + 4;
	}
	// 次へ進む操作 (読む時間をおいてから、ゆっくり上下に揺れて出る)
	if (!c.next.empty()) {
		ui.Fill({b.x + 20, b.y + b.h - 50, b.w - 40, 2}, WithAlpha(Black, .15f));
		if (age >= NextDelay) {
			const float in = EaseOut((age - NextDelay) / .2f), bob = 2.5f * std::sin(Seconds() * 6);
			const float nx = b.x + b.w - 24 - ui.Width(c.next, 22, Jp);
			KeyChip(ui, KeyNext, nx - 46, b.y + b.h - 42 + bob + 8 * (1 - in), 36, pad, in);
			ui.TextMid(c.next, nx, b.y + b.h - 24 + bob + 8 * (1 - in), 22, WithAlpha(Black, in), Jp);
		}
	}
}

float Overlap(Rect a, Rect b) {
	const float w = std::min(a.x + a.w, b.x + b.w) - std::max(a.x, b.x),
	            h = std::min(a.y + a.h, b.y + b.h) - std::max(a.y, b.y);
	return w > 0 && h > 0 ? w * h : 0.f;
}

Rect PlaceCard(Rect card, bool focused, Rect focus) {
	const float gap = 40, margin = 24;
	if (!focused)
		return {640 - card.w * .5f, 360 - card.h * .5f - 10, card.w, card.h};
	auto fit = [&](float x, float y) {
		return Rect{
		    std::clamp(x, margin, 1280 - margin - card.w), std::clamp(y, margin + 10, 720 - margin - card.h), card.w,
		    card.h};
	};
	const float cx = focus.x + focus.w * .5f - card.w * .5f, cy = focus.y + focus.h * .5f - card.h * .5f;
	const Rect spots[4] = {
	    fit(cx, focus.y + focus.h + gap), fit(cx, focus.y - gap - card.h), fit(focus.x + focus.w + gap, cy),
	    fit(focus.x - gap - card.w, cy)};
	const Rect keep = Grow(focus, 16);
	int best = 0;
	for (int i = 0; i < 4; ++i)
		if (Overlap(spots[i], keep) < Overlap(spots[best], keep))
			best = i;
	return spots[best];
}

void Present(Canvas& ui, const Card& card, const Page& p, bool pad) {
	using namespace Scale;
	const float fade = Clamp01(p.total / .2f);
	const float open = EaseOut(p.age / IrisTime);
	const Rect hole = p.focused ? Lerp(p.from, p.to, open) : Rect{};
	Dim(ui, hole, (p.focused ? DimAlpha : DimAlpha * .8f) * fade);
	if (p.focused)
		TapeFrame(ui, hole, (p.age - TapeDelay) / TapeTime, Seconds());
	const Rect size = Measure(ui, card, pad), place = PlaceCard(size, p.focused, p.to);
	DrawCard(ui, card, place.x, place.y, p.age, pad, p.first ? 40.f : 14.f);
	// 札から窓へ向く三角: いつも札の縁のすぐ外に出す (札の中や札の縁に重ならないように)。
	// 向きは、札が窓から離れていれば窓の縁 (巻尺の外) の札に一番近い所へ、重なっていれば窓の真ん中へ
	if (p.focused && p.age > DropTime * .8f) {
		const Rect target = Grow(p.to, 22);
		const float ccx = place.x + place.w * .5f, ccy = place.y + place.h * .5f;
		const float bob = 5 * (1 + std::sin(Seconds() * 6.5f)), in = EaseOut((p.age - DropTime * .8f) / .2f);
		float dx = p.to.x + p.to.w * .5f - ccx, dy = p.to.y + p.to.h * .5f - ccy;
		if (Overlap(place, target) <= 0) {
			dx = std::clamp(ccx, target.x, target.x + target.w) - ccx;
			dy = std::clamp(ccy, target.y, target.y + target.h) - ccy;
		}
		float len = std::sqrt(dx * dx + dy * dy);
		if (len < 1)
			dx = 0, dy = 1, len = 1;
		dx /= len;
		dy /= len;
		// (札の真ん中から向きに進んで、札の縁 (影の分も) を出るまでの長さ)
		const float edge = std::min(
		    std::abs(dx) > .001f ? (place.w * .5f + 8) / std::abs(dx) : 1e9f,
		    std::abs(dy) > .001f ? (place.h * .5f + 8) / std::abs(dy) : 1e9f);
		const float mark = 20, reach = edge + 6 + mark + bob;
		Pointer(ui, ccx + dx * reach, ccy + dy * reach, dx, dy, mark * in);
	}
}

} // namespace Game::UI::Coach
