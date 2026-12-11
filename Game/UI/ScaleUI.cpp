// ScaleUI.cpp
// 物差しの UI の部品 (矢印・時計・ヒント・HUD) と、画面の出し入れの動き。
#include "ScaleUI.h"

namespace Game::UI::Scale {

std::string Clock(float seconds) {
	int s = int(seconds + .5f);
	char text[16];
	snprintf(text, sizeof(text), "%d:%02d", s / 60, s % 60);
	return text;
}

float EaseOut(float t) {
	t = 1 - Clamp01(t);
	return 1 - t * t * t;
}

float EaseIn(float t) {
	t = Clamp01(t);
	return t * t * t;
}

float Overshoot(float t) {
	t = Clamp01(t) - 1;
	return 1 + 2.7f * t * t * t + 1.7f * t * t;
}

float Drop(float t) {
	t = Clamp01(t);
	if (t < .6f) {
		float u = t / .6f;
		return 1 - u * u;
	}
	float u = (t - .8f) / .2f;
	return .1f * (1 - u * u);
}

void Tape(Canvas& ui, const std::vector<Mark>& marks, float top, float reveal, float height) {
	const float end = 1280 * Clamp01(reveal);
	ui.Fill({-200, top, 200 + (reveal >= 1 ? 1480 : end), 300}, Yellow);
	ui.Fill({0, top, end, 2}, Black);
	for (float x = 0; x < end; x += 8) {
		int i = int(x / 8 + .5f);
		bool big = i % 10 == 0, mid = i % 5 == 0;
		ui.Fill({x, top, big ? 2.6f : 1.4f, height * (big ? 1 : mid ? .7f : .42f)}, Black);
	}
	for (const auto& mark : marks) {
		const float x = TapeX(mark.cm);
		if (x <= end)
			ui.Text(TickText(mark.cm), x + 6, top + height * .5f, 27, mark.red ? Red : Black, Num);
	}
}

void ZoomTape(Canvas& ui, float pxPerCm, float textAlpha, float top, float height) {
	ui.Fill({-200, top, 1480, 300}, Yellow);
	ui.Fill({0, top, 1280, 2}, Black);
	const float unit = std::pow(10.f, std::ceil(std::log10(8 / pxPerCm))), spacing = unit * pxPerCm,
	            rise = Clamp01((spacing - 8) / 72), fine = Clamp01((spacing - 52) / 28),
	            label = Clamp01((spacing - 50) / 30), sub = unit * .1f;
	for (int i = 0;; ++i) {
		const float x = float(i) * sub * pxPerCm;
		if (x > 1284)
			break;
		const bool tenth = i % 10 == 0, half = i % 50 == 0, whole = i % 100 == 0;
		if (!tenth) {
			if (fine <= .05f)
				continue;
			ui.Fill({x, top, 1.4f, height * .42f * fine}, Black);
			continue;
		}
		const float tall = whole ? 1 : half ? (std::max)(.7f, .42f + .58f * rise) : .42f + .58f * rise;
		ui.Fill({x, top, whole || rise > .5f ? 2.6f : 1.4f, height * tall}, Black);
		// (間の文字は目盛りが広がってから出す。小数まで出して、同じ文字が並ばないようにする)
		if (i > 0 && (whole || label > .5f)) {
			const float cm = float(i) * sub;
			char text[16];
			if (cm < 100)
				snprintf(text, sizeof(text), "%gcm", std::round(cm * 10) / 10);
			else if (cm < 100000)
				snprintf(text, sizeof(text), "%gm", std::round(cm / 10) / 10);
			else
				snprintf(text, sizeof(text), "%gkm", std::round(cm / 10000) / 10);
			ui.Text(text, x + 6, top + height * .5f, 27, WithAlpha(Black, textAlpha), Num);
		}
	}
}

void Prop(Canvas& ui, const Sprite& sprite, float cx, float base, float height, float alpha, float lift, float squash) {
	const float h = height * squash, w = height * sprite.aspect * (2 - squash);
	const Rect b{cx - w * .5f, base - h - lift, w, h};
	ui.Image(
	    SpritePath(sprite.name, true), {b.x + height * .1f, base - h * .98f, w, h * .98f},
	    WithAlpha(Shadow, alpha * (lift > 0 ? .5f : 1)));
	ui.Photo(SpritePath(sprite.name), b, WithAlpha(White, alpha));
}

void PropShape(Canvas& ui, const Sprite& sprite, float cx, float base, float height, Engine::Vector4 color) {
	const float w = height * sprite.aspect;
	ui.Image(
	    SpritePath(sprite.name, true), {cx - w * .5f + height * .1f, base - height * .98f, w, height * .98f}, Shadow);
	ui.Image(SpritePath(sprite.name, true), {cx - w * .5f, base - height, w, height}, color);
}

std::string SlimeFrame(bool rolling, int index) {
	char name[48];
	snprintf(name, sizeof(name), "Resources/Textures/UI/Scale/slime_%s_%02d.png", rolling ? "roll" : "idle", index);
	return name;
}

void PreloadSlime(Engine::Renderer* renderer) {
	if (!renderer)
		return;
	for (int i = 0; i < IdleFrames; ++i)
		renderer->LoadTexture2D(SlimeFrame(false, i), false);
	for (int i = 0; i < RollFrames; ++i)
		renderer->LoadTexture2D(SlimeFrame(true, i), false);
}

void Slime(Canvas& ui, float cx, float base, float width, bool rolling) {
	const float t = Seconds(), h = width / (rolling ? RollAspect : IdleAspect);
	int frame = int(t * (rolling ? 14.f : 9.f));
	if (rolling)
		frame %= RollFrames;
	else {
		frame %= IdleFrames * 2 - 2;
		if (frame >= IdleFrames)
			frame = IdleFrames * 2 - 2 - frame;
	}
	ui.Image(
	    "Resources/Textures/UI/Scale/slime_shadow.png",
	    {cx - width * .5f + width * .03f, base - h * .72f, width, h * .72f}, WithAlpha(Shadow, .75f));
	ui.Photo(SlimeFrame(rolling, frame), {cx - width * .5f, base - h, width, h});
}

void LogoGlyph(Canvas& ui, int index, float x, float y, float size, Engine::Vector4 color, float rotation) {
	const float pad = size * .08f;
	ui.ImageRot(
	    "Resources/Textures/UI/Scale/logo" + std::to_string(index) + ".png",
	    {x - pad, y - pad, size + pad * 2, size + pad * 2}, rotation, color);
}

float LogoX(int index) {
	float x = LogoLeft;
	for (int i = 0; i < index; ++i)
		x += LogoSizes[i] * 1.04f;
	return x;
}

void Focus(Canvas& ui, Rect b) {
	if (!ui.Focused(b))
		return;
	const float t = 3;
	ui.Fill({b.x - 5, b.y - 5, b.w + 10, t}, Red);
	ui.Fill({b.x - 5, b.y + b.h + 2, b.w + 10, t}, Red);
	ui.Fill({b.x - 5, b.y - 5, t, b.h + 10}, Red);
	ui.Fill({b.x + b.w + 2, b.y - 5, t, b.h + 10}, Red);
}

void Plate(Canvas& ui, Rect b, Engine::Vector4 fill, float line, float drop) {
	ui.Fill({b.x - line + drop, b.y - line + drop, b.w + 2 * line, b.h + 2 * line}, Black);
	ui.Fill({b.x - line, b.y - line, b.w + 2 * line, b.h + 2 * line}, Black);
	ui.Fill(b, fill);
}

std::string KeyWord(const std::string& name) {
	if (name == "keyboard_enter")
		return "Enter";
	if (name == "keyboard_backspace")
		return "Back";
	if (name == "keyboard_space")
		return "Space";
	return {};
}

std::vector<KeyPart> KeyParts(const InputKey& k, bool pad) {
	std::vector<KeyPart> out;
	const std::string& names = pad ? k.pad : k.key;
	size_t start = 0;
	while (start <= names.size()) {
		const size_t end = names.find(',', start);
		const std::string name = names.substr(start, end == std::string::npos ? std::string::npos : end - start);
		if (!name.empty())
			out.push_back({name, pad ? std::string() : KeyWord(name)});
		if (end == std::string::npos)
			break;
		start = end + 1;
	}
	return out;
}

std::string KeyArtPath(const std::string& name, bool pad) {
	return std::string("Resources/Textures/UI/kenney_input-prompts_1.5/") +
	       (pad ? "Xbox Series/Default/" : "Keyboard & Mouse/Default/") + name + ".png";
}

float KeyChipWidth(Canvas& ui, const InputKey& k, float size, bool pad) {
	const auto parts = KeyParts(k, pad);
	if (parts.size() <= 1 && (parts.empty() || parts[0].word.empty()))
		return size;
	float w = size * .22f;
	for (size_t i = 0; i < parts.size(); ++i)
		w += KeyPartWidth(ui, parts[i], size) + (i ? size * .08f : 0.f);
	return w;
}

float KeyChip(Canvas& ui, const InputKey& k, float x, float y, float size, bool pad, float alpha) {
	const float w = KeyChipWidth(ui, k, size, pad);
	ui.Rounded({x, y, w, size}, WithAlpha(Black, alpha), size * .18f);
	const auto parts = KeyParts(k, pad);
	const bool single = parts.size() == 1 && parts[0].word.empty();
	float ax = x + (single ? size * .08f : size * .11f);
	for (size_t i = 0; i < parts.size(); ++i) {
		const auto& part = parts[i];
		if (i)
			ax += size * .08f;
		if (part.word.empty()) {
			const float art = single ? size * .84f : size * .78f;
			ui.Image(KeyArtPath(part.name, pad), {ax, y + (size - art) * .5f, art, art}, {1, 1, 1, alpha});
		} else {
			const float pw = KeyPartWidth(ui, part, size), ph = size * .7f, ws = KeyWordSize(size);
			ui.Rounded({ax, y + (size - ph) * .5f, pw, ph}, WithAlpha(White, alpha), size * .12f);
			ui.TextMid(
			    part.word, ax + (pw - ui.Width(part.word, ws, Jp)) * .5f, y + size * .5f, ws, WithAlpha(Black, alpha),
			    Jp);
		}
		ax += KeyPartWidth(ui, part, size);
	}
	return x + w;
}

float PromptWidth(Canvas& ui, const Prompt& p, float size, bool pad) {
	float w = KeyChipWidth(ui, p.key, size * 1.55f, pad) + 8 + ui.Width(p.what, size, Jp);
	if (!p.how.empty())
		w += ui.Width(p.how, size * .72f, Jp) + 6;
	if (!p.note.empty())
		w += ui.Width(p.note, size * .72f, Jp) + 8;
	return w;
}

float DrawPrompt(Canvas& ui, const Prompt& p, float x, float y, float size, bool pad) {
	const float chip = size * 1.55f, alpha = p.locked ? .4f : 1.f;
	x = KeyChip(ui, p.key, x, y, chip, pad, alpha) + 8;
	// (文字は、キーの台の上下の真ん中にそろえる)
	const float mid = y + chip * .5f;
	if (!p.how.empty()) {
		ui.TextMid(p.how, x, mid, size * .72f, WithAlpha(Red, alpha), Jp);
		x += ui.Width(p.how, size * .72f, Jp) + 6;
	}
	ui.TextMid(p.what, x, mid, size, p.locked ? Engine::Vector4{.45f, .45f, .45f, 1} : Black, Jp);
	x += ui.Width(p.what, size, Jp);
	if (!p.note.empty()) {
		x += 8;
		ui.TextMid(p.note, x, mid, size * .72f, Red, Jp);
		x += ui.Width(p.note, size * .72f, Jp);
	}
	return x;
}

void PromptBar(Canvas& ui, const std::vector<Prompt>& prompts, float cx, float y, float size) {
	if (prompts.empty())
		return;
	const bool pad = UsingPad();
	const float gap = 26;
	float total = 0;
	for (const auto& p : prompts)
		total += PromptWidth(ui, p, size, pad);
	total += gap * float(prompts.size() - 1);
	const float h = size * 1.55f + 12, x0 = cx - total * .5f;
	Plate(ui, {x0 - 14, y, total + 28, h}, Cream, 3, 4);
	float x = x0;
	for (size_t i = 0; i < prompts.size(); ++i) {
		if (i) {
			ui.Fill({x + gap * .5f - 1, y + 8, 2, h - 16}, {0, 0, 0, .18f});
			x += gap;
		}
		x = DrawPrompt(ui, prompts[i], x, y + 6, size, pad);
	}
}

void PromptBubble(Canvas& ui, const Prompt& p, float cx, float bottom, float pulse) {
	const bool pad = UsingPad();
	const float size = 26, w = PromptWidth(ui, p, size, pad) + 32, h = size * 1.55f + 20,
	            x = std::clamp(cx - w * .5f, HudMargin, 1280 - HudMargin - w), y = bottom - h - 14 - 3 * pulse;
	Plate(ui, {x, y, w, h}, p.locked ? Cream : Yellow, 3, 4);
	const float tx = std::clamp(cx, x + 18, x + w - 18);
	for (int i = 0; i < 12; ++i) {
		const float k = float(i) / 12;
		ui.Fill({tx - 12 * (1 - k), y + h + 3 + k * 12, 24 * (1 - k), 1.2f}, Black);
	}
	DrawPrompt(ui, p, x + 16, y + 10, size, pad);
}

float Hint(
    Canvas& ui, const char* key, const char* pad, const std::string& label, float x, float y, Engine::Vector4 color,
    float size, int padMode) {
	const float chip = size * 1.7f;
	const bool usePad = padMode < 0 ? UsingPad() : padMode > 0;
	x = KeyChip(ui, {key, pad}, x, y, chip, usePad) + 10;
	ui.TextMid(label, x, y + chip * .5f, size, color, Jp);
	return x + ui.Width(label, size, Jp);
}

void Arrow(Canvas& ui, float x, float y, float size, Engine::Vector4 color) {
	const int rows = int(size);
	for (int i = 0; i < rows; ++i) {
		const float f = 1 - std::abs(float(i) / float(rows - 1) * 2 - 1);
		ui.Fill({x, y + float(i), size * .8f * f, 1.2f}, color);
	}
}

std::filesystem::path LabPath() {
	wchar_t buffer[32768]{};
	const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buffer, 32768);
	return n > 0 && n < 32768 ? std::filesystem::path(buffer) / L"LiquidTime" / L"slime-lab-v1.json"
	                          : std::filesystem::path{};
}

std::vector<StageView> LoadStages(int* lastStage) {
	std::array<float, 8> bests{};
	int stage = 0;
	try {
		std::ifstream file(LabPath());
		nlohmann::json data;
		if (file) {
			file >> data;
			stage = data.value("devourStage", 0);
			if (data.contains("devourBests") && data["devourBests"].is_array())
				for (size_t i = 0; i < bests.size() && i < data["devourBests"].size(); ++i)
					bests[i] = data["devourBests"][i].get<float>();
		}
	} catch (...) {
	}
	std::vector<StageView> out;
	bool open = true;
	const auto& stages = Chrono::DevourStages();
	for (size_t i = 0; i < stages.size(); ++i) {
		const auto& s = stages[i];
		StageView v;
		v.name = s.name;
		v.startCm = s.start;
		v.goalCm = s.goals.front();
		v.lastCm = s.goals.back();
		v.time = s.time;
		v.unlocked = open;
		const int rank = bests[i] > 0 ? Chrono::DevourRankAt(s, bests[i]) : 0;
		v.played = bests[i] > 0;
		if (v.played) {
			v.bestCm = Chrono::DevourSizeCm(s, bests[i]);
			v.rank = Chrono::DevourRankName(s, rank);
		}
		open = open && rank > 0;
		out.push_back(std::move(v));
	}
	if (lastStage)
		*lastStage = std::clamp(stage, 0, int(out.size()) - 1);
	return out;
}

void SaveStage(int stage) {
	try {
		const auto path = LabPath();
		if (path.empty())
			return;
		nlohmann::json data = nlohmann::json::object();
		{
			std::ifstream file(path);
			if (file)
				file >> data;
		}
		data["devourStage"] = stage;
		if (!data.contains("version"))
			data["version"] = 2;
		std::filesystem::create_directories(path.parent_path());
		std::ofstream(path) << data.dump();
	} catch (...) {
		OutputDebugStringA("ScaleUI: stage could not be saved.\n");
	}
}

void PlayGulp(bool big) {
	auto* audio = Engine::Audio::GetInstance();
	if (!audio)
		return;
	static const uint32_t light = audio->Load("Resources/Sound/Devour/gulp-small-0.wav"),
	                      heavy = audio->Load("Resources/Sound/Devour/gulp-big.wav");
	audio->Play(big ? heavy : light, false, .7f * audio->GetMasterSEVolume());
}

PauseView MakePauseView(const Chrono::DevourStage& stage, float mass, float timeLeft) {
	PauseView view;
	view.stage = stage.name;
	view.cm = Chrono::DevourSizeCm(stage, mass);
	view.timeLeft = timeLeft;
	for (size_t i = 0; i < stage.goals.size(); ++i)
		view.goals.push_back({Chrono::DevourRankName(stage, int(i) + 1), stage.goals[i]});
	return view;
}

int UpdatePause(Canvas& ui, int& menu) {
	const int step = (Pressed(DIK_DOWN) || Pressed(DIK_S) ? 1 : 0) - (Pressed(DIK_UP) || Pressed(DIK_W) ? 1 : 0);
	if (step) {
		menu = (menu + step + kPauseItemCount) % kPauseItemCount;
		PlayUISound(UISound::Move);
	}
	static float lastX = -1, lastY = -1;
	const auto pointer = ui.Pointer();
	const bool moved = lastX >= 0 && std::abs(pointer[0] - lastX) + std::abs(pointer[1] - lastY) > .5f;
	lastX = pointer[0];
	lastY = pointer[1];
	int chosen = Pressed(DIK_RETURN) ? menu : kPauseNone;
	for (int i = 0; i < kPauseItemCount; ++i) {
		ui.Track(PauseMenu[i], i == 0);
		if (ui.Focused(PauseMenu[i]) || (moved && ui.Hover(PauseMenu[i])))
			menu = i;
		if (ui.Click(PauseMenu[i]))
			chosen = i;
	}
	return chosen;
}

void Pause(Canvas& ui, const PauseView& view, int menu, float age) {
	if (SkipIntro())
		age = 9;
	const float enter = EaseOut(age / .22f), dx = -480 * (1 - enter);
	ui.Fill({-200, -200, 670 + dx, 1120}, Yellow);
	ui.Big(Str("scale.pauseHeading"), 48 + dx, 20, 72, Black, JpBig, JpBigBase);
	ui.Text(view.stage, 50 + dx, 126, 28, Black, Jp);
	const char* labels[3] = {"scale.pauseResume", "scale.pauseGraphics", "scale.pauseTitle"};
	float y = 196;
	for (int i = 0; i < 3; ++i) {
		const bool on = i == menu;
		if (on) {
			Arrow(ui, 48 + dx, y + 16, 30);
			ui.Big(Str(labels[i]), 84 + dx, y, 52, Black, JpBig, JpBigBase);
			y += 82;
		} else {
			ui.Text(Str(labels[i]), 50 + dx, y + 6, 30, Black, Jp);
			y += 48;
		}
	}
	ui.Text(Str("scale.left"), 50 + dx, 392, 22, Black, Jp);
	ui.Text(Clock(view.timeLeft), 50 + dx, 412, 62, Black, Num);
	ui.Text(Str("scale.pauseSize"), 210 + dx, 392, 22, Black, Jp);
	const auto size = SizeText(view.cm);
	ui.Text(size, 210 + dx, 412, 62, Red, Num);
	Hint(ui, "keyboard_escape", "xbox_button_b", Str("scale.pauseResumeShort"), 50 + dx, 508);
	const float top = TapeTop + 100 * (1 - enter);
	Tape(ui, {{5}, {30}, {100}, {500}, {2200}}, top);
	// 巻尺の上の印: ランクの目標と今の大きさ
	for (const auto& [rank, cm] : view.goals) {
		const float x = TapeX(cm);
		ui.Fill({x - 1, top - 16, 2, 16}, Black);
		ui.Fill({x - 11, top - 40, 22, 24}, Black);
		ui.Text(rank, x - 6, top - 40, 20, Yellow, Num);
	}
	const float now = TapeX(view.cm);
	ui.Fill({now - 2, top - 34, 5, 34}, Red);
	ui.Fill({now - 74, top - 62, 76, 28}, Red);
	ui.Text(Str("scale.pauseNow"), now - 64, top - 58, 19, White, Jp);
}

void Notice(Canvas& ui, const std::string& text, float cx, float y, float size, Engine::Vector4 ink, float alpha) {
	const float w = ui.Width(text, size, Jp) + 36;
	(void)alpha;
	Plate(ui, {cx - w * .5f, y, w, size * 1.7f}, Cream);
	ui.TextMid(text, cx - w * .5f + 18, y + size * .85f, size, ink, Jp);
}

std::string HudTick(float cm) {
	char text[16];
	if (cm >= 100)
		snprintf(text, sizeof(text), "%gm", std::round(cm) / 100);
	else
		snprintf(text, sizeof(text), "%gcm", std::round(cm * 10) / 10);
	return text;
}

void HudTape(Canvas& ui, float now, float reveal) {
	const float top = HudTapeTop, height = HudTapeHeight, end = 1280 * Clamp01(reveal);
	ui.Fill({-200, top, 200 + (reveal >= 1 ? 1480 : end), 300}, Yellow);
	ui.Fill({0, top, end, 2}, Black);
	const float low = now, high = now * std::exp((1340 - HudReadX) / HudZoom);
	for (float decade = std::pow(10.f, std::floor(std::log10(low))); decade < high; decade *= 10)
		// 1〜2 は 0.1、2〜5 は 0.2、5〜10 は 0.5 刻み
		for (int i = 0; i < 45; ++i) {
			const float m = i < 10 ? 1 + i * .1f : i < 25 ? 2 + (i - 10) * .2f : i < 35 ? 5 + (i - 25) * .5f : 99;
			if (m >= 10)
				break;
			const float cm = decade * m, x = HudTapeX(cm, now);
			if (x < HudReadX || x > end)
				continue;
			const bool major = i == 0 || i == 5 || i == 10 || i == 15 || i == 25 || i == 29, mid = i % 5 == 0;
			ui.Fill({x, top, major ? 2.6f : 1.4f, height * (major ? 1 : mid ? .7f : .42f)}, Black);
			if (major)
				ui.Text(HudTick(cm), x + 7, top + 18, 26, Black, Num);
		}
}

void TimeDial(Canvas& ui, float cx, float cy, float left, float total, float age, bool alerts, float zone) {
	constexpr float pi = 3.14159265f, full = 2 * pi;
	// ゲージの色の切り替わる点 (割合と色)
	struct Stop {
		float at;
		Engine::Vector4 color;
	};
	static constexpr Stop stops[] = {
	    {0, {.9f, .2f, .17f, 1}},
	    {.25f, {.97f, .52f, .16f, 1}},
	    {.5f, {.96f, .8f, .18f, 1}},
	    {1, {.32f, .74f, .3f, 1}}};
	const float share = total > 0 ? Clamp01(left / total) : 1;
	Engine::Vector4 color = stops[3].color;
	for (int i = 0; i < 3; ++i)
		if (share <= stops[i + 1].at) {
			color = Mix(stops[i].color, stops[i + 1].color, (share - stops[i].at) / (stops[i + 1].at - stops[i].at));
			break;
		}
	// 知らせてからの秒 (負なら知らせていない)。1 分の知らせは全体が 1 分より長いときだけ
	const bool hurry = alerts && left <= TimeDialHurry;
	const float since = hurry ? TimeDialHurry - left : -1,
	            minute = alerts && total > TimeDialMinute + .5f && left <= TimeDialMinute ? TimeDialMinute - left : -1,
	            alert = hurry ? since : minute;
	float scale = 1;
	if (alert >= 0 && alert < TimeDialPopTime)
		scale += TimeDialPop * std::sin(pi * alert / TimeDialPopTime);
	// 震えは知らせた直後だけで、だんだん弱まって止まる
	if (alert >= 0 && alert < TimeDialShakeTime) {
		const float shake = TimeDialShake * (1 - alert / TimeDialShakeTime);
		cx += shake * std::sin(age * 55);
		cy += shake * .6f * std::cos(age * 47);
	}
	const float radius = TimeDialRadius * scale, width = TimeDialWidth * scale, outer = radius + width * .5f;
	// 汗: 10 秒を切った瞬間に左右へ飛び、そのあとも数秒ごとに垂れる
	auto sweat = [&](float t, float side, float spread, float size) {
		if (t < 0 || t > TimeDialSweatLife)
			return;
		const float a = side * spread, speed = 110 * size;
		const float sx = cx + std::sin(a) * outer, sy = cy - std::cos(a) * outer;
		const float vx = std::sin(a) * speed, vy = -std::cos(a) * speed - 50, g = 420;
		const float x = sx + vx * t, y = sy + vy * t + .5f * g * t * t;
		float dx = vx, dy = vy + g * t;
		const float len = std::max(1.f, std::sqrt(dx * dx + dy * dy));
		dx /= len;
		dy /= len;
		const float r = 7 * size * (1 - .3f * t / TimeDialSweatLife),
		            fade = std::clamp((TimeDialSweatLife - t) / .2f, 0.f, 1.f);
		// しずく: 進む向きの後ろへ小さくなる丸を並べる
		const float tail[][2] = {{0, 1}, {.9f, .7f}, {1.6f, .45f}};
		for (const auto& k : tail)
			ui.Dot(x - dx * r * k[0], y - dy * r * k[0], r * k[1] + 2, WithAlpha(Black, fade));
		for (const auto& k : tail)
			ui.Dot(x - dx * r * k[0], y - dy * r * k[0], r * k[1], {.56f, .82f, .98f, fade});
		ui.Dot(x - r * .3f, y - r * .3f, r * .28f, {1, 1, 1, .9f * fade});
	};
	if (hurry) {
		for (int i = 0; i < 6; ++i)
			sweat(since - float(i) * .08f, i % 2 ? 1.f : -1.f, .55f + .14f * float(i / 2), 1.1f - .1f * float(i / 2));
		const float late = since - TimeDialSweatEvery;
		if (late >= 0) {
			const float t = std::fmod(late, TimeDialSweatEvery);
			sweat(t, -1, .7f, .7f);
			sweat(t - .15f, 1, .8f, .6f);
		}
	}
	// 輪は短い線をつないで描く (丸の画像は縁がぼけて小さく見え、弧と縁がずれるので使わない)
	auto stroke = [&](float from, float to, float rr, float w, Engine::Vector4 tint) {
		constexpr int segments = 96;
		if (to <= from)
			return;
		float px = cx + std::sin(from) * rr, py = cy - std::cos(from) * rr;
		ui.Dot(px, py, w * .5f, tint);
		const int count = std::max(1, int(std::ceil(float(segments) * (to - from) / full)));
		for (int i = 1; i <= count; ++i) {
			const float a = from + (to - from) * float(i) / float(count);
			const float nx = cx + std::sin(a) * rr, ny = cy - std::cos(a) * rr;
			ui.Line(px, py, nx, ny, w, tint);
			ui.Dot(nx, ny, w * .5f, tint);
			px = nx;
			py = ny;
		}
	};
	const float inner = radius - width * .5f, line = 3.5f * scale;
	// 影と中の丸 (残り 10 秒からは赤に白い字)
	ui.Dot(cx + 4, cy + 6, outer + line + 2, {0, 0, 0, .35f});
	ui.Dot(cx, cy, inner + 2, hurry ? Red : Engine::Vector4{.99f, .97f, .925f, 1});
	// 下地と残りの弧、外と内の墨の縁。終わりの zone 秒は、下地を薄い赤・残りの弧を赤にして、境目に墨の線を引く
	const float zoneAt = total > 0 && zone > 0 ? full * (1 - Clamp01(zone / total)) : full, from = full * (1 - share);
	stroke(0, zoneAt, radius, width, {.84f, .82f, .77f, 1});
	stroke(zoneAt, full, radius, width, {.94f, .74f, .7f, 1});
	stroke(from, std::max(from, zoneAt), radius, width, color);
	stroke(std::max(from, zoneAt), full, radius, width, {.86f, .22f, .18f, 1});
	if (zoneAt < full)
		ui.Line(
		    cx + std::sin(zoneAt) * (inner - line), cy - std::cos(zoneAt) * (inner - line),
		    cx + std::sin(zoneAt) * (outer + line), cy - std::cos(zoneAt) * (outer + line), 3.5f * scale, Black);
	stroke(0, full, outer + line * .5f, line, Black);
	stroke(0, full, inner - line * .5f, line, Black);
	// 残り 1 分: 円の下に「のこり1分！」の札を少しの間出す (出入りは大きさで見せる)
	if (!hurry && minute >= 0 && minute < TimeDialMinuteNote) {
		const float in = Clamp01(minute / .2f), out = Clamp01((TimeDialMinuteNote - minute) / .2f),
		            grow = std::min(.6f + .4f * in, out);
		if (grow > .05f) {
			const std::string note = "のこり1分！";
			const float size = 22 * grow, w = ui.Width(note, size, Jp) + 28 * grow, h = size * 1.6f,
			            top = cy + outer + 14;
			Plate(ui, {cx - w * .5f, top, w, h}, Red, 3, 4);
			ui.TextMid(note, cx - w * .5f + 14 * grow, top + h * .5f, size, White, Jp);
		}
	}
	const std::string clock = Clock(left);
	const auto ink = hurry ? White : Black;
	const float labelSize = 15 * scale, clockSize = 44 * scale;
	ui.TextMid("のこり", cx - ui.Width("のこり", labelSize, Jp) * .5f, cy - inner * .42f, labelSize, ink, Jp);
	ui.TextMid(clock, cx - ui.Width(clock, clockSize, Num) * .5f, cy + inner * .18f, clockSize, ink, Num);
}

void Hud(Canvas& ui, const HudView& view) {
	const float in = EaseOut(view.age / .7f), dx = (1 - in);
	HudTape(ui, view.shownCm, in);
	// 旗: 近い順に立て、右へはみ出す物は見える端に寄せる。赤い目標を先に置き、他の旗と重なる旗は出さない
	{
		const float rightEdge = view.item ? 1030.f : 1266.f, y = HudTapeTop - 40;
		std::vector<const HudFlag*> order;
		for (const auto& flag : view.flags)
			order.push_back(&flag);
		std::stable_sort(order.begin(), order.end(), [](const HudFlag* a, const HudFlag* b) {
			return a->red != b->red ? a->red : a->cm < b->cm;
		});
		std::vector<std::pair<float, float>> placed;
		for (const HudFlag* flag : order) {
			const float x = HudTapeX(flag->cm, view.shownCm);
			if (x < HudReadX)
				continue;
			// 目盛りの書体には数字しかないので、漢字を含む黒い旗は日本語の書体にする
			const char* font = flag->red ? Num : Jp;
			const float size = flag->red ? 28.f : 24.f, w = ui.Width(flag->label, size, font) + 22,
			            at = (std::min)(x, rightEdge - w);
			if (std::any_of(placed.begin(), placed.end(), [&](const auto& other) {
				    return at < other.second + 6 && at + w + 6 > other.first;
			    }))
				continue;
			placed.push_back({at, at + w});
			const auto color = flag->red || flag->kick > 0 ? Red : Black;
			// 揺れ: 跳ね上がって左右に震える
			const float kick = Clamp01(flag->kick), lift = 16 * kick * kick, shake = 5 * kick * std::sin(view.age * 45),
			            fy = y - lift;
			if (at == x)
				ui.Fill({x - 1.5f, fy, 3, HudTapeHeight + 40 + lift}, color);
			Plate(ui, {at + shake, fy, w, 34}, color, 2, 3);
			ui.TextMid(flag->label, at + 11 + shake, fy + 17, size, flag->red ? White : Yellow, font);
		}
	}
	// 左下: 大きさの札。右の端が巻尺の読み取りの線になる
	const Rect block{-300 * dx, 606, HudReadX, 114};
	ui.Fill({block.x - 200, block.y - 3, block.w + 203, HudTapeTop + HudTapeHeight - block.y + 13}, Black);
	ui.Fill({block.x - 200, block.y, block.w + 200, HudTapeTop + HudTapeHeight - block.y + 10}, Yellow);
	ui.Text(Str("scale.hudSize"), block.x + 18, block.y + 3, 22, Black, Jp);
	{
		const std::string items =
		    std::to_string(view.items) + Str("scale.itemsUnit") + "  " + std::to_string(view.percent) + "%";
		ui.Text(items, block.x + block.w - 14 - ui.Width(items, 22, Jp), block.y + 3, 22, Black, Jp);
	}
	{
		// 大きな数字は小数点以下 2 桁まで (小さい物を 1 つ飲んでも数字が動いて見える)。切り捨てて、目標の値に届いたときだけその値を出す
		std::string value = SizeText(view.cm);
		if (view.cm < 100) {
			char text[32];
			snprintf(text, sizeof(text), "%.2f cm", std::floor(view.cm * 100 + 1e-3f) / 100);
			value = text;
		}
		const auto space = value.find(' ');
		const std::string number = value.substr(0, space),
		                  unit = space == std::string::npos ? "" : value.substr(space + 1);
		// 文字の見た目の下端を札の下に揃える。長い数字は札に収める
		const float room = block.w - 40 - ui.Width(unit, 56, Num),
		            fit = (std::min)(1.f, room / (std::max)(1.f, ui.Width(number, 128, Num))),
		            size = 128 * fit * (1 + .1f * view.pulse);
		ui.Text(number, block.x + 18, 712 - size * .8f, size, view.pulse > 0 ? Red : Black, Num);
		ui.Text(unit, block.x + 26 + ui.Width(number, 128 * fit, Num), 712 - 56 * .8f, 56, Black, Num);
	}
	ui.Fill({HudReadX - 2.5f, block.y, 5, HudTapeTop + HudTapeHeight - block.y}, Red);
	// 札の上: 最高記録の更新とコンボ
	float y = block.y - 14;
	if (view.bestBroken) {
		const float w = ui.Width(Str("scale.hudBest"), 22, Jp) + 28;
		y -= 36;
		Plate(ui, {HudMargin, y, w, 32}, Cream);
		ui.Text(Str("scale.hudBest"), HudMargin + 14, y + 2, 22, Red, Jp);
		y -= 14;
	}
	if (view.combo > 1) {
		const float kick = 1 + .2f * Clamp01(view.comboKick), size = 58 * kick;
		const std::string count = std::to_string(view.combo);
		y -= 66;
		const float w = ui.Width(count, 58, Num);
		Plate(ui, {HudMargin, y, w + 112, 62}, Yellow);
		ui.TextMid(count, HudMargin + 14, y + 31, size, Black, Num);
		ui.TextMid(Str("scale.hudCombo"), HudMargin + 24 + w, y + 31, 26, Black, Jp);
	}
	// 左上: ステージ名とランク、次の目標を 1 枚の札にまとめる
	{
		const float x = HudMargin - 440 * dx, top = HudMargin, stageW = ui.Width(view.stage, 30, Jp),
		            rankW = view.rank.empty() ? 0.f : 48.f,
		            nextW = view.next.empty() ? 0.f : ui.Width(view.next, 24, Jp);
		const float w = (std::max)(stageW + rankW, nextW) + 32, h = view.next.empty() ? 50.f : 90.f;
		Plate(ui, {x, top, w, h}, Yellow);
		ui.TextMid(view.stage, x + 16, top + 25, 30, Black, Jp);
		if (!view.rank.empty()) {
			const float cx = x + w - 30, cy = top + 25;
			ui.Dot(cx, cy, 20, Black);
			ui.Dot(cx, cy, 17, Red);
			const float rw = ui.Width(view.rank, 28, Num);
			ui.TextMid(view.rank, cx - rw * .5f, cy, 28, White, Num);
		}
		if (!view.next.empty()) {
			ui.Fill({x, top + 50, w, 3}, Black);
			ui.TextMid(view.next, x + 16, top + 71.5f, 24, Black, Jp);
		}
		if (!view.gate.empty()) {
			const float gw = ui.Width(view.gate, 20, Jp) + 28;
			Plate(ui, {x, top + h + 14, gw, 34}, Cream);
			ui.TextMid(view.gate, x + 14, top + h + 31, 20, Black, Jp);
		}
	}
	// 右上: 残り時間の円ゲージ (チャレンジと同じ)
	if (!view.hideTime)
		TimeDial(
		    ui, TimeDialCornerX + 340 * dx, TimeDialCornerY, view.time, view.timeTotal, view.age, !view.pouring,
		    view.timeZone);
	// 右下: このステージの変形アイテム
	if (view.item) {
		const float w = 232, x = 1280 - HudMargin - w + 300 * dx, top = 562;
		Plate(ui, {x, top, w, 84}, view.itemLit ? Yellow : Cream);
		ui.Image(std::string("Resources/Textures/UI/HUD/") + view.itemIcon + ".png", {x + 12, top + 12, 60, 60}, Black);
		ui.Text(view.itemName, x + 82, top + 8, 26, Black, Jp);
		// 使えるときは、押すキーを他の操作の案内と同じ黒い台で出す
		if (view.itemKey) {
			const float kx = KeyChip(ui, KeyMorph, x + 82, top + 44, 30, UsingPad()) + 6;
			ui.TextMid(view.itemState, kx, top + 59, 18, Black, Jp);
		} else
			ui.Text(view.itemState, x + 82, top + 48, 18, Black, Jp);
	}
	// ランクが上がった瞬間の知らせ: 上がった瞬間に弾んで出て、次の目標 (何 cm) を同じ知らせの下に 1 行で添える。
	// 別の札で出すと同じ場所に重なるので、1 つにまとめる。終わりの 0.3 秒で消える
	if (view.flash > 0 && !view.rank.empty()) {
		const float pop = Overshoot((1 - Clamp01(view.flash)) * 5), fade = Clamp01(view.flash * 3);
		const std::string text = Str("scale.hudRankUp") + " " + view.rank;
		if (fade > .3f && pop > .05f) {
			const float w = ui.Width(text, 48 * pop, Jp) + 60, h = 78 * pop, top = RankBannerTop;
			Plate(ui, {640 - w * .5f, top, w, h}, Red);
			ui.TextMid(text, 640 - w * .5f + 30, top + h * .5f, 48 * pop, White, Jp);
			if (!view.flashNote.empty()) {
				const float size = 24, nw = ui.Width(view.flashNote, size, Jp) + 36, ny = top + h + 12;
				Plate(ui, {640 - nw * .5f, ny, nw, size * 1.7f}, Cream);
				ui.TextMid(view.flashNote, 640 - nw * .5f + 18, ny + size * .85f, size, Black, Jp);
			}
		}
	}
}

const Reference* PickReference(float cm) {
	static const Reference items[] = {{"Block", 4}, {"Bear", 15}, {"Box", 50}, {"Vending", 183}, {"Car", 346}};
	const Reference* pick = &items[0];
	for (const auto& item : items)
		if (cm / item.length >= 2)
			pick = &item;
	return pick;
}

void ResultButton(Canvas& ui, Rect b, const char* key, const char* pad, const std::string& label, bool primary) {
	ui.Track(b, primary);
	const bool hover = ui.Hover(b);
	const float lift = hover ? 3.f : 0.f;
	ui.Fill({b.x, b.y - lift, b.w, b.h}, primary ? Red : Black);
	if (hover)
		ui.Fill({b.x, b.y + b.h - lift, b.w, 3}, primary ? Black : Red);
	const std::string base = "Resources/Textures/UI/kenney_input-prompts_1.5/";
	ui.Image(
	    UsingPad() ? base + "Xbox Series/Default/" + pad + ".png" : base + "Keyboard & Mouse/Default/" + key + ".png",
	    {b.x + 8, b.y + 7 - lift, 36, 36});
	ui.TextMid(label, b.x + 54, b.y + b.h * .5f - lift, 24, White, Jp);
}

void Result(Canvas& ui, const ResultView& view, float age) {
	if (SkipIntro())
		age = 9;
	static float lastAge = 0;
	auto crossed = [&](float at) { return lastAge < at && age >= at; };
	const float base = 633;
	// 検証の撮影では本物のスライムが無いので、黄色の地に連番を置く
	if (!view.live) {
		Backdrop(ui);
		Slime(ui, (view.bodyLeft + view.bodyRight) * .5f, base, view.bodyRight - view.bodyLeft);
	}
	// 寸法線: 体の左端から右端へ伸び、両端から巻尺へ線を下ろす
	const float measure = EaseOut((age - .95f) / .75f), lineY = (std::max)(view.bodyTop - 24, 36.f),
	            lineEnd = view.bodyLeft + (view.bodyRight - view.bodyLeft) * measure;
	// 体の中へ入ったら (inside)、寸法線は消す
	const float lines = 1 - Clamp01(view.inside * 2.5f);
	if (age > .95f && lines > 0) {
		ui.Fill({view.bodyLeft - 1, lineY, 3, base - lineY}, WithAlpha(Red, .75f * lines));
		ui.Fill({lineEnd - 1, lineY, 3, base - lineY}, WithAlpha(Red, .75f * lines));
		ui.Fill({view.bodyLeft, lineY - 3, lineEnd - view.bodyLeft, 6}, WithAlpha(Red, lines));
		ui.Fill({view.bodyLeft - 3, lineY - 20, 6, 40}, WithAlpha(Red, lines));
		ui.Fill({lineEnd - 3, lineY - 20, 6, 40}, WithAlpha(Red, lines));
	}
	// 巻尺が左から流れ込む
	// 測り始めたら、目盛りは体の左端を 0 とした読みに変わる
	Tape(
	    ui, age < .95f ? std::vector<Mark>{{5}, {30}, {100}, {500}, {2200}} : std::vector<Mark>{}, base,
	    EaseOut((age - .1f) / .7f), 70);
	if (age > .95f && lines > 0) {
		const std::string reading = SizeText(view.cm * measure);
		ui.Text("0", view.bodyLeft + 8, base + 35, 27, WithAlpha(Red, lines), Num);
		ui.Text(reading, lineEnd - ui.Width(reading, 27, Num) - 8, base + 35, 27, WithAlpha(Red, lines), Num);
	}
	// 終了の合図
	if (age < 1.15f) {
		const float in = EaseOut(age / .18f), out = 1 - Clamp01((age - .9f) / .25f);
		const std::string& label = Str("scale.finish");
		const float w = ui.BigWidth(label, 84, JpBig, JpBigBase) + 70;
		ui.Fill({640 - w * .5f * in, 264, w * in, 118}, WithAlpha(Black, out));
		if (in > .9f)
			ui.Big(label, 640 - w * .5f + 35, 274, 84, WithAlpha(Yellow, out), JpBig, JpBigBase);
	}
	// 記録の面: 数字は寸法線と一緒に増える
	const float enter = EaseOut((age - .7f) / .32f), dx = -500 * (1 - enter);
	if (age > .7f) {
		ui.Fill({-200, -200, 680 + dx, 833 + 200}, Yellow);
		ui.Text(view.stage, 48 + dx, 22, 22, Black, Jp);
		const std::string value = SizeText(view.cm * measure);
		const auto space = value.find(' ');
		const std::string number = value.substr(0, space),
		                  unit = space == std::string::npos ? "" : value.substr(space + 1);
		ui.Big(number, 46 + dx, 20, 120, Black, NumBig, NumBigBase);
		ui.Big(unit, 52 + dx + ui.BigWidth(number, 120, NumBig, NumBigBase), 70, 56, Black, NumBig, NumBigBase);
	}
	// 比べる物と記録
	if (age > 1.6f) {
		const float a = EaseOut((age - 1.6f) / .3f);
		float y = 206;
		const Reference* ref = PickReference(view.cm);
		const std::string key = ref->key;
		auto stat = [&](const std::string& head, const std::string& number2, const std::string& tail) {
			float x = 48 + dx;
			ui.Text(head, x, y + 20, 24, WithAlpha(Black, a), Jp);
			x += ui.Width(head, 24, Jp) + 8;
			ui.Text(number2, x, y, 46, WithAlpha(Black, a), Num);
			x += ui.Width(number2, 46, Num) + 8;
			ui.Text(tail, x, y + 20, 24, WithAlpha(Black, a), Jp);
			y += 60;
		};
		stat(
		    Str(("scale.ref" + key).c_str()), std::to_string((std::max)(1, int(view.cm / ref->length))),
		    Str(("scale.unit" + key).c_str()) + Str("scale.compareTail"));
		stat(Str("scale.items"), std::to_string(view.items), Str("scale.itemsUnit"));
		stat(Str("scale.town"), std::to_string(view.percent), "%");
		stat(Str("scale.left"), Clock(view.timeLeft), "");
	}
	// ランク (届かなかったときは「時間切れ」の札) を貼る
	if (age > 1.85f) {
		const float pop = Overshoot((age - 1.85f) / .28f), r = 58 * pop;
		if (!view.rank.empty() && view.won) {
			ui.Dot(388 + dx, 300, r, Red);
			ui.Big(
			    view.rank, 388 + dx - ui.BigWidth(view.rank, 80 * pop, NumBig, NumBigBase) * .5f, 300 - 40 * pop,
			    80 * pop, White, NumBig, NumBigBase);
		} else {
			const std::string label = Str("scale.timeUp");
			const float w = ui.Width(label, 28, Jp) + 24;
			ui.Fill({450 - w + dx, 280, w * pop, 48 * pop}, Red);
			ui.TextMid(label, 462 - w + dx, 280 + 24 * pop, 28, White, Jp);
		}
		if (crossed(1.85f))
			PlayGulp(view.won);
	}
	// 目標との差、または記録の更新
	if (age > 2.05f) {
		if (view.newBest) {
			const std::string label = Str("scale.newBest");
			const float w = ui.Width(label, 20, Jp) + 20;
			ui.Fill({48 + dx, 164, w, 30}, Black);
			ui.TextMid(label, 58 + dx, 179, 20, Yellow, Jp);
		}
		if (!view.won && view.goalCm > view.cm) {
			const std::string text = Str("scale.goalLeft") + SizeText(view.goalCm - view.cm);
			const float w = ui.Width(text, 20, Jp) + 20;
			const float x = view.newBest ? 230.f : 48.f;
			ui.Fill({x + dx, 164, w, 30}, Red);
			ui.TextMid(text, x + 10 + dx, 179, 20, White, Jp);
		}
		// ボタン
		if (view.hasNext)
			ResultButton(ui, ResultNext, "keyboard_n", "xbox_button_a", Str("scale.next"), true);
		ResultButton(
		    ui, view.hasNext ? ResultRetry : ResultRetryOnly, "keyboard_r", "xbox_button_x", Str("scale.retry"),
		    !view.hasNext);
		ResultButton(
		    ui, view.hasNext ? ResultTitle : ResultTitleOnly, "keyboard_tab", "xbox_button_y", Str("scale.title"),
		    false);
	}
	lastAge = age;
}

} // namespace Game::UI::Scale
