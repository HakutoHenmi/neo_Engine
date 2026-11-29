// ScaleUI.h
// 「物差し」の UI: タイトル・セレクト・リザルトで共通の巻尺・小道具・スライム・ロゴ・保存した記録。
// 積み木クラッシャーの結果は、こわした積み木の山を縦の巻尺で測る (PileResult。チリも積もれば山となる)。
// 巻尺は対数の目盛りで、5cm から 126m までを 1 本に載せる。画像は Resources/Textures/UI/Scale/
// (Docs/UIDesign/chiritsumo/bake_sprites.py でゲームのモデルから書き出した物)。
#pragma once
#include "GameUI.h"
#include "../Chrono/DevourStageRules.h"
#include "../Chrono/ChallengeRules.h"
#include "UISound.h"
#include "../../externals/nlohmann/json.hpp"
#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <Windows.h>

namespace Game::UI::Scale {
// 配色: 巻尺の黄色・墨・目標の赤・影
inline const Engine::Vector4 Yellow{.961f, .769f, 0, 1}, Black{.067f, .067f, .067f, 1}, Red{.78f, .141f, .118f, 1},
    Shadow{.23f, .16f, 0, .3f}, Silhouette{.72f, .56f, .02f, 1}, White{1, 1, 1, 1}, SlimeFill{.5f, .76f, .2f, 1};
// フォント: 数字は Anton、日本語は Zen Kaku Gothic New。"#" の後ろは大きな文字用の解像度
inline constexpr const char* Num = "Resources/Fonts/Anton/Anton-Regular.ttf";
inline constexpr const char* Jp = "Resources/Fonts/ZenKakuGothicNew/ZenKakuGothicNew-Black.ttf";
inline constexpr const char* NumBig = "Resources/Fonts/Anton/Anton-Regular.ttf#256";
inline constexpr const char* JpBig = "Resources/Fonts/ZenKakuGothicNew/ZenKakuGothicNew-Black.ttf#192";
inline constexpr float NumBigBase = 256, JpBigBase = 192;
// 巻尺の決まった位置と長さ (設計座標)
inline constexpr float TapeTop = 620, TapeLength = 1120, SmallestCm = 5, LargestCm = 3000;
// 大きさ (cm) を巻尺の横の位置へ変える
inline float TapeX(float cm) {
	return TapeLength * std::log((std::max)(cm, SmallestCm) / SmallestCm) / std::log(LargestCm / SmallestCm);
}
// 文字の大きさの表記 (1 m からは m で出す)。Chrono::DevourSizeText と同じ
inline std::string SizeText(float cm) {
	return Chrono::DevourSizeText(cm);
}
// 整数の分:秒
inline std::string Clock(float seconds) {
	int s = int(seconds + .5f);
	char text[16];
	snprintf(text, sizeof(text), "%d:%02d", s / 60, s % 60);
	return text;
}

// 動きの曲線: 0〜1 を受け取る
inline float Clamp01(float t) {
	return std::clamp(t, 0.f, 1.f);
}
inline float EaseOut(float t) {
	t = 1 - Clamp01(t);
	return 1 - t * t * t;
}
inline float EaseIn(float t) {
	t = Clamp01(t);
	return t * t * t;
}
// 少し行き過ぎて戻る
inline float Overshoot(float t) {
	t = Clamp01(t) - 1;
	return 1 + 2.7f * t * t * t + 1.7f * t * t;
}
// 上から落ちて弾む高さ (1 → 0)
inline float Drop(float t) {
	t = Clamp01(t);
	if (t < .6f) {
		float u = t / .6f;
		return 1 - u * u;
	}
	float u = (t - .8f) / .2f;
	return .1f * (1 - u * u);
}

// 検証の撮影では、登場の動きを飛ばして完成の画面を撮る
inline bool SkipIntro() {
	return wcsstr(GetCommandLineW(), L"--ui-smoke") != nullptr;
}

// 画像の種類: ゲームのモデルを撮影した画像 (scripts/lowpoly/render_sprites.py)。名前・縦横比 (幅 / 高さ)・実物の長さと高さ (cm)
struct Sprite {
	const char* name;
	float aspect, cm, tall;
};
inline constexpr Sprite Tsumiki{"tsumiki", 1.016f, 4, 4}, Mikan{"mikan", 1.131f, 7, 6.3f},
    Nuigurumi{"nuigurumi", .774f, 15, 15.6f}, Kago{"kago", 1.88f, 30, 10}, Neko{"neko", .574f, 46, 46},
    Danboru{"danboru", 1.31f, 50, 35}, Shitsugaiki{"shitsugaiki", 1.143f, 80, 62}, Inugoya{"inugoya", 1.154f, 102, 88},
    Jitensha{"jitensha", 1.43f, 174, 92}, Jihanki{"jihanki", .597f, 183, 183}, KeiCar{"kei_car", 1.779f, 346, 162},
    MyHouse{"my_house", 1.227f, 920, 790};
// 巻尺の上の実物の位置と、画面の高さ。実物の差は画面に収まらないので、大きい物ほど縮めて高さの順を保つ
inline float PropX(const Sprite& sprite) {
	return (std::max)(36.f, TapeX(sprite.cm));
}
inline float PropHeight(const Sprite& sprite) {
	return 26 * std::pow(sprite.tall / 4, .42f);
}
inline std::string SpritePath(const char* name, bool silhouette = false) {
	return std::string("Resources/Textures/UI/Scale/") + name + (silhouette ? "_sil.png" : ".png");
}

// 画面全体の黄色の地
inline void Backdrop(Canvas& ui) {
	ui.Clear(Yellow);
}
// 目盛りの文字: 小数を付けない大きさの表記
inline std::string TickText(float cm) {
	return cm >= 100 ? std::to_string(int(cm / 100 + .5f)) + "m" : std::to_string(int(cm + .5f)) + "cm";
}
// 目盛りの文字: 大きさ (cm) と赤くするか
struct Mark {
	float cm;
	bool red = false;
};
// 巻尺: reveal は左から伸びる割合 (0〜1)。下の余りを地の色で隠し、物の影が目盛りにかからないようにする
inline void Tape(Canvas& ui, const std::vector<Mark>& marks, float top = TapeTop, float reveal = 1, float height = 80) {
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
// 縮んでいく巻尺: pxPerCm は 1cm の長さ。小さくなるほど目盛りが左へ詰まり、右から新しい目盛りが現れる。
// 目盛りが細かくなりすぎたら 10 倍の単位へ移る。移る前後で線の高さと文字がつながるようにしている
inline void ZoomTape(Canvas& ui, float pxPerCm, float textAlpha = 1, float top = TapeTop, float height = 80) {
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
// 物を床の上に置く: cx は中央、base は床の高さ、height は高さ。squash は着地のつぶれ (1 で変形なし)
inline void Prop(
    Canvas& ui, const Sprite& sprite, float cx, float base, float height, float alpha = 1, float lift = 0,
    float squash = 1) {
	const float h = height * squash, w = height * sprite.aspect * (2 - squash);
	const Rect b{cx - w * .5f, base - h - lift, w, h};
	ui.Image(
	    SpritePath(sprite.name, true), {b.x + height * .1f, base - h * .98f, w, h * .98f},
	    WithAlpha(Shadow, alpha * (lift > 0 ? .5f : 1)));
	ui.Photo(SpritePath(sprite.name), b, WithAlpha(White, alpha));
}
// 形だけの物 (未解放のステージ)
inline void PropShape(
    Canvas& ui, const Sprite& sprite, float cx, float base, float height, Engine::Vector4 color = Silhouette) {
	const float w = height * sprite.aspect;
	ui.Image(
	    SpritePath(sprite.name, true), {cx - w * .5f + height * .1f, base - height * .98f, w, height * .98f}, Shadow);
	ui.Image(SpritePath(sprite.name, true), {cx - w * .5f, base - height, w, height}, color);
}
// スライム: ゲームの GPU 流体を撮影した連番 (Docs/UIDesign/chiritsumo/matte_slime.py)。透明度があるので後ろの物が透ける
inline constexpr int IdleFrames = 12, RollFrames = 10;
inline constexpr float IdleAspect = 2.241f, RollAspect = 2.159f;
inline std::string SlimeFrame(bool rolling, int index) {
	char name[48];
	snprintf(name, sizeof(name), "Resources/Textures/UI/Scale/slime_%s_%02d.png", rolling ? "roll" : "idle", index);
	return name;
}
// 再生の途中で読み込みが起きないよう、先に全部のコマを読む
inline void PreloadSlime(Engine::Renderer* renderer) {
	if (!renderer)
		return;
	for (int i = 0; i < IdleFrames; ++i)
		renderer->LoadTexture2D(SlimeFrame(false, i), false);
	for (int i = 0; i < RollFrames; ++i)
		renderer->LoadTexture2D(SlimeFrame(true, i), false);
}
// 床に座るスライムを描く。cx は中央、width は体の幅。待機は往復、転がるときは繰り返しで再生する
inline void Slime(Canvas& ui, float cx, float base, float width, bool rolling = false) {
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
// ロゴの 1 文字: 100 の升の左上と大きさ。画像には周りに 8 の余白がある
inline void
    LogoGlyph(Canvas& ui, int index, float x, float y, float size, Engine::Vector4 color = Black, float rotation = 0) {
	const float pad = size * .08f;
	ui.ImageRot(
	    "Resources/Textures/UI/Scale/logo" + std::to_string(index) + ".png",
	    {x - pad, y - pad, size + pad * 2, size + pad * 2}, rotation, color);
}
// タイトルとロードに並ぶ物 (小さい順) と、ロゴの大きさと位置
struct LineupProp {
	const Sprite* sprite;
	float cx, height;
};
inline LineupProp Place(const Sprite& sprite) {
	return {&sprite, PropX(sprite), PropHeight(sprite)};
}
inline constexpr int LineupCount = 9;
// 小さい順に、物と物のすき間が同じになるように並べる
inline const std::array<LineupProp, LineupCount> Lineup = [] {
	const Sprite* const order[LineupCount] = {&Tsumiki,     &Mikan,   &Nuigurumi, &Kago,   &Danboru,
	                                          &Shitsugaiki, &Jihanki, &KeiCar,    &MyHouse};
	constexpr float left = 96, right = 1256;
	float widths = 0;
	for (const auto* sprite : order)
		widths += PropHeight(*sprite) * sprite->aspect;
	const float gap = (right - left - widths) / float(LineupCount - 1);
	std::array<LineupProp, LineupCount> out{};
	float x = left;
	for (int i = 0; i < LineupCount; ++i) {
		const float height = PropHeight(*order[i]), width = height * order[i]->aspect;
		out[size_t(i)] = {order[i], x + width * .5f, height};
		x += width + gap;
	}
	return out;
}();
inline constexpr float LogoBase = 346, LogoLeft = 427, LogoSizes[4] = {80, 127, 193, 293};
inline float LogoX(int index) {
	float x = LogoLeft;
	for (int i = 0; i < index; ++i)
		x += LogoSizes[i] * 1.04f;
	return x;
}
// ゲームパッドでフォーカスされた矩形の周りの赤い枠
inline void Focus(Canvas& ui, Rect b) {
	if (!ui.Focused(b))
		return;
	const float t = 3;
	ui.Fill({b.x - 5, b.y - 5, b.w + 10, t}, Red);
	ui.Fill({b.x - 5, b.y + b.h + 2, b.w + 10, t}, Red);
	ui.Fill({b.x - 5, b.y - 5, t, b.h + 10}, Red);
	ui.Fill({b.x + b.w + 2, b.y - 5, t, b.h + 10}, Red);
}
// ゲーム中の札: 吹き出しと同じ、黒い線と右下の硬い影。画面の端からの余白はそろえる
inline constexpr float HudMargin = 20;
inline constexpr Engine::Vector4 Cream{.99f, .97f, .925f, 1};
inline void Plate(Canvas& ui, Rect b, Engine::Vector4 fill, float line = 3, float drop = 5) {
	ui.Fill({b.x - line + drop, b.y - line + drop, b.w + 2 * line, b.h + 2 * line}, Black);
	ui.Fill({b.x - line, b.y - line, b.w + 2 * line, b.h + 2 * line}, Black);
	ui.Fill(b, fill);
}
// ---- 操作の案内 (ゲーム全体で同じ見た目) ----
// キーやボタンは、いつも「黒い台の上の絵」で出す。キーボードとマウスの絵、パッドの絵を、使っている機器で出し分ける。
// key はキーボード・マウスの絵の名前 (',' で区切ると 1 つの台に並べる。WASD など)、pad はパッドの絵の名前
struct InputKey {
	std::string key, pad;
};
inline const InputKey KeyMorph{"mouse_left", "xbox_rt"}, KeyAbsorb{"mouse_right", "xbox_lt"},
    KeyBack{"keyboard_r", "xbox_button_b"}, KeyJump{"keyboard_space", "xbox_button_a"},
    KeyMove{"keyboard_w,keyboard_a,keyboard_s,keyboard_d", "xbox_stick_l"}, KeyLook{"mouse_move", "xbox_stick_r"},
    KeyNext{"mouse_left", "xbox_button_a"}, KeyForms{"keyboard_1,keyboard_4", "xbox_dpad"};
// 台に並べる 1 つ分: キーの絵の名前と、絵の代わりに書く文字 (空なら絵)
struct KeyPart {
	std::string name, word;
};
// 絵の中の文字が小さくて、縮めると読めないキーは、白いキーに文字を書いて出す
inline std::string KeyWord(const std::string& name) {
	if (name == "keyboard_enter")
		return "Enter";
	if (name == "keyboard_backspace")
		return "Back";
	if (name == "keyboard_space")
		return "Space";
	return {};
}
inline std::vector<KeyPart> KeyParts(const InputKey& k, bool pad) {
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
inline std::string KeyArtPath(const std::string& name, bool pad) {
	return std::string("Resources/Textures/UI/kenney_input-prompts_1.5/") +
	       (pad ? "Xbox Series/Default/" : "Keyboard & Mouse/Default/") + name + ".png";
}
// 文字のキーの字の大きさ (台の高さに対して。小さい台でも 12 は下回らない)
inline float KeyWordSize(float size) {
	return (std::max)(12.f, size * .46f);
}
// 1 つ分の幅: 絵は台の高さの 0.78、文字のキーは字の幅に左右の余白
inline float KeyPartWidth(Canvas& ui, const KeyPart& part, float size) {
	return part.word.empty() ? size * .78f : ui.Width(part.word, KeyWordSize(size), Jp) + size * .34f;
}
// 台の幅 (size は台の高さ)。絵 1 つだけなら正方形
inline float KeyChipWidth(Canvas& ui, const InputKey& k, float size, bool pad) {
	const auto parts = KeyParts(k, pad);
	if (parts.size() <= 1 && (parts.empty() || parts[0].word.empty()))
		return size;
	float w = size * .22f;
	for (size_t i = 0; i < parts.size(); ++i)
		w += KeyPartWidth(ui, parts[i], size) + (i ? size * .08f : 0.f);
	return w;
}
// 黒い台とキーの絵 (文字のキーは白いキーに黒い字) を描き、台の右端の X を返す。alpha が低いと押せない操作 (薄く出す)
inline float KeyChip(Canvas& ui, const InputKey& k, float x, float y, float size, bool pad, float alpha = 1) {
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
			ui.Text(
			    part.word, ax + (pw - ui.Width(part.word, ws, Jp)) * .5f, y + (size - ws) * .5f - ws * .12f, ws,
			    WithAlpha(Black, alpha), Jp);
		}
		ax += KeyPartWidth(ui, part, size);
	}
	return x + w;
}
// 1 つの操作: キー・押し方 (長押し・離す。赤い小さな字)・操作の名前。locked なら薄く出して note (例: 8.0 cm から) を添える
struct Prompt {
	InputKey key;
	std::string what, how, note;
	bool locked = false;
};
inline float PromptWidth(Canvas& ui, const Prompt& p, float size, bool pad) {
	float w = KeyChipWidth(ui, p.key, size * 1.55f, pad) + 8 + ui.Width(p.what, size, Jp);
	if (!p.how.empty())
		w += ui.Width(p.how, size * .72f, Jp) + 6;
	if (!p.note.empty())
		w += ui.Width(p.note, size * .72f, Jp) + 8;
	return w;
}
inline float DrawPrompt(Canvas& ui, const Prompt& p, float x, float y, float size, bool pad) {
	const float chip = size * 1.55f, alpha = p.locked ? .4f : 1.f;
	x = KeyChip(ui, p.key, x, y, chip, pad, alpha) + 8;
	const float text = y + (chip - size) * .5f;
	if (!p.how.empty()) {
		ui.Text(p.how, x, text + size * .22f, size * .72f, WithAlpha(Red, alpha), Jp);
		x += ui.Width(p.how, size * .72f, Jp) + 6;
	}
	ui.Text(p.what, x, text, size, p.locked ? Engine::Vector4{.45f, .45f, .45f, 1} : Black, Jp);
	x += ui.Width(p.what, size, Jp);
	if (!p.note.empty()) {
		x += 8;
		ui.Text(p.note, x, text + size * .22f, size * .72f, Red, Jp);
		x += ui.Width(p.note, size * .72f, Jp);
	}
	return x;
}
// 操作の並び: クリーム色の札 1 枚に、操作を区切り線で並べる (cx を中央に)
inline void PromptBar(Canvas& ui, const std::vector<Prompt>& prompts, float cx, float y, float size = 20) {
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
// その場で押せる操作 (ギミックなど): 体の上に吹き出しで大きく出す。(cx, bottom) が吹き出しの先
inline void PromptBubble(Canvas& ui, const Prompt& p, float cx, float bottom, float pulse = 0) {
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
// メニューの操作の案内: 黒い台にキーの絵と文字。文字の後ろの X を返す。
// ロード用のスレッドは入力を読めないので、pad に使用中の機器を渡す (-1 なら入力から調べる)
inline float Hint(
    Canvas& ui, const char* key, const char* pad, const std::string& label, float x, float y,
    Engine::Vector4 color = Black, float size = 20, int padMode = -1) {
	const float chip = size * 1.7f;
	const bool usePad = padMode < 0 ? UsingPad() : padMode > 0;
	x = KeyChip(ui, {key, pad}, x, y, chip, usePad) + 10;
	ui.Text(label, x, y + (chip - size) * .5f + size * .1f, size, color, Jp);
	return x + ui.Width(label, size, Jp);
}
// 右向きの三角 (メニューの選択の印)
inline void Arrow(Canvas& ui, float x, float y, float size, Engine::Vector4 color = Red) {
	const int rows = int(size);
	for (int i = 0; i < rows; ++i) {
		const float f = 1 - std::abs(float(i) / float(rows - 1) * 2 - 1);
		ui.Fill({x, y + float(i), size * .8f * f, 1.2f}, color);
	}
}

// 保存した記録: %LOCALAPPDATA%/LiquidTime/slime-lab-v1.json (ChronoSystem が書く)
inline std::filesystem::path LabPath() {
	wchar_t buffer[32768]{};
	const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buffer, 32768);
	return n > 0 && n < 32768 ? std::filesystem::path(buffer) / L"LiquidTime" / L"slime-lab-v1.json"
	                          : std::filesystem::path{};
}
// 1 ステージの表示用の情報
struct StageView {
	std::string name;
	float startCm = 0, goalCm = 0, lastCm = 0, bestCm = 0, time = 0;
	std::string rank;
	bool played = false, unlocked = true;
};
// ステージの一覧と保存した記録を読む。前のステージをクリアすると次が開く
inline std::vector<StageView> LoadStages(int* lastStage = nullptr) {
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
// 選んだステージを保存する。本編は開始時にこの値を読む
inline void SaveStage(int stage) {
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

// 操作音より重い「飲む」音
inline void PlayGulp(bool big) {
	auto* audio = Engine::Audio::GetInstance();
	if (!audio)
		return;
	static const uint32_t light = audio->Load("Resources/Sound/Devour/gulp-small-0.wav"),
	                      heavy = audio->Load("Resources/Sound/Devour/gulp-big.wav");
	audio->Play(big ? heavy : light, false, .7f * audio->GetMasterSEVolume());
}

// ポーズ: 止まったゲームの左に黄色の面を出し、巻尺に今の大きさとランクの目標を出す
struct PauseView {
	std::string stage;
	float cm = 0, timeLeft = 0;
	std::vector<std::pair<std::string, float>> goals;
};
inline PauseView MakePauseView(const Chrono::DevourStage& stage, float mass, float timeLeft) {
	PauseView view;
	view.stage = stage.name;
	view.cm = Chrono::DevourSizeCm(stage, mass);
	view.timeLeft = timeLeft;
	for (size_t i = 0; i < stage.goals.size(); ++i)
		view.goals.push_back({Chrono::DevourRankName(stage, int(i) + 1), stage.goals[i]});
	return view;
}
// ポーズメニューの項目 (UpdatePause の戻り値)
enum PauseChoice : int {
	kPauseNone = -1,    // 何も選ばれていない
	kPauseResume = 0,   // 再開
	kPauseGraphics = 1, // 映像設定
	kPauseTitle = 2,    // タイトルへ
	kPauseItemCount = 3,
};
inline constexpr Rect PauseMenu[kPauseItemCount] = {{48, 196, 390, 70}, {48, 278, 300, 44}, {48, 326, 300, 44}};
// メニューの操作。選んだ項目 (PauseChoice) を返し、無ければ kPauseNone
inline int UpdatePause(Canvas& ui, int& menu) {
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
inline void Pause(Canvas& ui, const PauseView& view, int menu, float age) {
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

// 結果画面のボタン
// ゲーム中の表示。読む物は黄色や黒の面に載せ、景色の明るさに左右されないようにする
inline constexpr float HudTapeTop = 662, HudTapeHeight = 58, HudReadX = 250, HudZoom = 700;
// 巻尺の上の旗: 目標は赤、壁と最高記録は黒
struct HudFlag {
	float cm;
	std::string label;
	bool red = false;
};
// ランクが上がった知らせを出す秒数と、その間ほかの知らせ (Notice) を下げる高さ (知らせの札の下)
inline constexpr float RankFlashSeconds = 3, RankBannerTop = 134, RankNoticeY = 290;
struct HudView {
	// flash はランクの知らせの残り (1 で出た瞬間 → 0 で消える)。flashNote は知らせの下に添える次の目標
	std::string stage, rank, next, gate, itemIcon, itemName, itemState, flashNote;
	float cm = 0, shownCm = 0, time = 0, pulse = 0, flash = 0, age = 9, comboKick = 0;
	int combo = 0, items = 0, percent = 0;
	bool bestBroken = false, item = false, itemLit = false, itemKey = false, hideTime = false;
	std::vector<HudFlag> flags;
};
// 文字を札に載せて中央に置く
inline void Notice(
    Canvas& ui, const std::string& text, float cx, float y, float size = 26, Engine::Vector4 ink = Black,
    float alpha = 1) {
	const float w = ui.Width(text, size, Jp) + 36;
	(void)alpha;
	Plate(ui, {cx - w * .5f, y, w, size * 1.7f}, Cream);
	ui.Text(text, cx - w * .5f + 18, y + size * .2f, size, ink, Jp);
}
// 巻尺の目盛りの文字: 小数は必要なときだけ付ける
inline std::string HudTick(float cm) {
	char text[16];
	if (cm >= 100)
		snprintf(text, sizeof(text), "%gm", std::round(cm) / 100);
	else
		snprintf(text, sizeof(text), "%gcm", std::round(cm * 10) / 10);
	return text;
}
// 今の大きさが読み取りの線に来るように流れる巻尺。大きくなるほど左へ流れる
inline float HudTapeX(float cm, float now) {
	return HudReadX + HudZoom * std::log(cm / now);
}
inline void HudTape(Canvas& ui, float now, float reveal) {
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
// ゲーム中の表示全体
inline void Hud(Canvas& ui, const HudView& view) {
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
			const auto color = flag->red ? Red : Black;
			if (at == x)
				ui.Fill({x - 1.5f, y, 3, HudTapeHeight + 40}, color);
			Plate(ui, {at, y, w, 34}, color, 2, 3);
			ui.Text(flag->label, at + 11, y + (flag->red ? -1.f : 1.f), size, flag->red ? White : Yellow, font);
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
		const std::string value = SizeText(view.cm);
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
		ui.Text(count, HudMargin + 14, y - 2 - (size - 58) * .5f, size, Black, Num);
		ui.Text(Str("scale.hudCombo"), HudMargin + 24 + w, y + 18, 26, Black, Jp);
	}
	// 左上: ステージ名とランク、次の目標を 1 枚の札にまとめる
	{
		const float x = HudMargin - 440 * dx, top = HudMargin, stageW = ui.Width(view.stage, 30, Jp),
		            rankW = view.rank.empty() ? 0.f : 48.f,
		            nextW = view.next.empty() ? 0.f : ui.Width(view.next, 24, Jp);
		const float w = (std::max)(stageW + rankW, nextW) + 32, h = view.next.empty() ? 50.f : 90.f;
		Plate(ui, {x, top, w, h}, Yellow);
		ui.Text(view.stage, x + 16, top + 4, 30, Black, Jp);
		if (!view.rank.empty()) {
			const float cx = x + w - 30, cy = top + 25;
			ui.Dot(cx, cy, 20, Black);
			ui.Dot(cx, cy, 17, Red);
			const float rw = ui.Width(view.rank, 28, Num);
			ui.Text(view.rank, cx - rw * .5f, top + 7, 28, White, Num);
		}
		if (!view.next.empty()) {
			ui.Fill({x, top + 50, w, 3}, Black);
			ui.Text(view.next, x + 16, top + 55, 24, Black, Jp);
		}
		if (!view.gate.empty()) {
			const float gw = ui.Width(view.gate, 20, Jp) + 28;
			Plate(ui, {x, top + h + 14, gw, 34}, Cream);
			ui.Text(view.gate, x + 14, top + h + 17, 20, Black, Jp);
		}
	}
	// 右上: 残り時間 (残り 30 秒で赤く脈打つ)
	if (!view.hideTime) {
		const bool hurry = view.time <= 30;
		const float beat = hurry ? .5f + .5f * std::sin(view.age * 10) : 0, size = 64 * (1 + .06f * beat);
		const std::string clock = Clock(view.time), &label = Str("scale.left");
		const float clockW = ui.Width(clock, 64, Num), labelW = ui.Width(label, 22, Jp), w = clockW + labelW + 46,
		            x = 1280 - HudMargin - w + 340 * dx;
		const auto ink = hurry ? White : Black;
		Plate(ui, {x, HudMargin, w, 70}, hurry ? Red : Yellow);
		ui.Text(label, x + 16, HudMargin + 22, 22, ink, Jp);
		ui.Text(clock, x + labelW + 28, HudMargin + 35 - .56f * size, size, ink, Num);
	}
	// 右下: このステージの変形アイテム
	if (view.item) {
		const float w = 232, x = 1280 - HudMargin - w + 300 * dx, top = 562;
		Plate(ui, {x, top, w, 84}, view.itemLit ? Yellow : Cream);
		ui.Image(std::string("Resources/Textures/UI/HUD/") + view.itemIcon + ".png", {x + 12, top + 12, 60, 60}, Black);
		ui.Text(view.itemName, x + 82, top + 8, 26, Black, Jp);
		// 使えるときは、押すキーを他の操作の案内と同じ黒い台で出す
		if (view.itemKey) {
			const float kx = KeyChip(ui, KeyMorph, x + 82, top + 44, 30, UsingPad()) + 6;
			ui.Text(view.itemState, kx, top + 48, 18, Black, Jp);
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
			ui.Text(text, 640 - w * .5f + 30, top + 8 * pop, 48 * pop, White, Jp);
			if (!view.flashNote.empty()) {
				const float size = 24, nw = ui.Width(view.flashNote, size, Jp) + 36, ny = top + h + 12;
				Plate(ui, {640 - nw * .5f, ny, nw, size * 1.7f}, Cream);
				ui.Text(view.flashNote, 640 - nw * .5f + 18, ny + size * .2f, size, Black, Jp);
			}
		}
	}
}

inline constexpr Rect ResultChallenge{468, 650, 250, 50}, ResultNext{48, 574, 410, 50}, ResultRetry{48, 650, 196, 50},
    ResultTitle{254, 650, 204, 50}, ResultRetryOnly{48, 650, 196, 50}, ResultTitleOnly{254, 650, 204, 50};
// 結果画面に出す内容。live ならゲームの本物のスライムの上に重ね、体の左右と上の端 (UI 座標) を測る
struct ResultView {
	std::string stage;
	float cm = 0, goalCm = 0, timeLeft = 0;
	std::string rank;
	bool won = false, newBest = false, hasNext = false;
	int items = 0, percent = 0;
	bool live = false;
	float bodyLeft = 520, bodyRight = 1240, bodyTop = 330;
	float inside = 0;
};
// 比べる物: 文字の名前と長さの基準 (cm)
struct Reference {
	const char* key;
	float length;
};
inline const Reference* PickReference(float cm) {
	static const Reference items[] = {{"Block", 4}, {"Bear", 15}, {"Box", 50}, {"Vending", 183}, {"Car", 346}};
	const Reference* pick = &items[0];
	for (const auto& item : items)
		if (cm / item.length >= 2)
			pick = &item;
	return pick;
}
// 結果画面の 1 つのボタン
inline void ResultButton(Canvas& ui, Rect b, const char* key, const char* pad, const std::string& label, bool primary) {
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
	ui.Text(label, b.x + 54, b.y + 13 - lift, 24, White, Jp);
}
// 結果画面: 巻尺が流れ込み、本物のスライムの体の端に寸法線を合わせて測り、記録の面が左から入る
inline void Result(Canvas& ui, const ResultView& view, float age) {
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
			ui.Text(label, 462 - w + dx, 285, 28, White, Jp);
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
			ui.Text(label, 58 + dx, 166, 20, Yellow, Jp);
		}
		if (!view.won && view.goalCm > view.cm) {
			const std::string text = Str("scale.goalLeft") + SizeText(view.goalCm - view.cm);
			const float w = ui.Width(text, 20, Jp) + 20;
			const float x = view.newBest ? 230.f : 48.f;
			ui.Fill({x + dx, 164, w, 30}, Red);
			ui.Text(text, x + 10 + dx, 166, 20, White, Jp);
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
// ---- 積み木クラッシャーの結果: こわした積み木の山 (チリも積もれば山となる) ----
// 山そのものはゲームの 3D の世界に積む (ChallengeBlocks.cpp の BlocksPile。こわした積み木が積み木の街の広場に降って山になり、
// カメラはてっぺんと一緒に上空へ上る)。ここは、その上に重ねる結果の札: 大きさの結果と同じ部品 (終了の合図・記録の札・ランクの判・
// 比べる物の写真・ボタン) で、山の高さ (段の数 x 4cm) と、こわした数・金・スコアを出す。積み終わると「チリも積もれば山となる」。
// 演出の途中は決定の操作で最後まで飛ばせる (PileEnd)。山の形とランクは Chrono/ChallengeRules.h
struct PileView {
	std::string stage;
	int count = 0, golds = 0, score = 0;
	bool newBest = false, hasNext = false, canRetryChallenge = false;
};
// こわした数 count のうち、始めの山 (1 個 1 m) に積む数 (残りは山を包む殻: Chrono::ChallengePilePlan)
inline int PileCore(int count) {
	return Chrono::ChallengePilePlan(count).core;
}
// 始めの山の積み木が降り続ける秒 (多いほど長いが、長すぎないように)・降り始める時刻・1 個が落ちる秒
inline constexpr float PileStart = 1.1f, PileDrop = .45f;
inline float PileFallTime(int count) {
	return std::clamp(1.4f + float(PileCore(count)) * .006f, 2.2f, 5.f);
}
// 始めの山の i 番目の積み木が着く時刻 (始めはゆっくり、だんだん速く積もる)。count はこわした数
inline float PileLand(int i, int count) {
	return PileStart + PileFallTime(count) * std::pow((float(i) + 1) / float((std::max)(PileCore(count), 1)), .8f);
}
// 比べる物とランクが出る時刻
inline float PileCompareAt(int count) {
	return PileStart + PileFallTime(count) + .3f;
}
// 宇宙まで積もる (Chrono::ChallengePileShells): 本当の山のあと、同じ積み木で山をひと回りずつ包む殻。
// k 番目の殻を積む秒 (始めはゆっくり、だんだん速く)・始まる時刻 (前の殻が 7 割積めたら次へ)・i 番目の積み木が着く時刻・
// 着いた数・演出の終わり (ボタンが出る。飛ばすとここへ行く)
inline const std::vector<Chrono::PileShell>& PileShells(int count) {
	static int lastCount = -1;
	static std::vector<Chrono::PileShell> shells;
	if (lastCount != count) {
		shells = Chrono::ChallengePileShells(count);
		lastCount = count;
	}
	return shells;
}
inline int PileRows(int count) {
	static int lastCount = -1, rows = 0;
	if (lastCount != count) {
		rows = Chrono::ChallengePileRows(Chrono::ChallengePileLayout(PileCore(count)));
		lastCount = count;
	}
	return rows;
}
inline float PileShellTime(int k) {
	return (std::max)(.2f, 1.f * std::pow(.9f, float(k)));
}
inline float PileShellAt(int count, int k) {
	float at = PileCompareAt(count) + 1.2f;
	for (int j = 0; j < k; ++j)
		at += PileShellTime(j) * .7f;
	return at;
}
inline float PileShellLand(float shellAt, int k, int i, int blocks) {
	return shellAt + PileShellTime(k) * std::pow((float(i) + 1) / float((std::max)(blocks, 1)), .9f);
}
inline int PileShellLanded(float shellAt, int k, int blocks, float age) {
	const float f = Clamp01((age - shellAt) / PileShellTime(k));
	return (std::min)(blocks, int(float(blocks) * std::pow(f, 1 / .9f) + 1e-3f));
}
inline float PileEnd(int count) {
	const auto& shells = PileShells(count);
	if (shells.empty())
		return PileCompareAt(count) + 1.3f;
	const int last = int(shells.size()) - 1;
	return PileShellAt(count, last) + PileShellTime(last) + .3f;
}
// 積もった山の高さ (m): 本当の山と、着いた殻の積み木のてっぺん
inline float PileEchoMeters(int count, float age) {
	float top = float(PileRows(count));
	const auto& shells = PileShells(count);
	float at = PileShellAt(count, 0);
	for (int k = 0; k < int(shells.size()) && age >= at; ++k) {
		top = (std::max)(
		    top,
		    Chrono::ChallengePileShellTop(shells[size_t(k)], PileShellLanded(at, k, shells[size_t(k)].blocks, age)));
		at += PileShellTime(k) * .7f;
	}
	return top * Chrono::ChallengePileBlockCm / 100;
}
// 着いた数 (始めの山と殻を合わせて) と、始めの山の着いた段の数
inline void PileLanded(int count, float age, int& landed, int& rows) {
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
}
// 比べる物 (低い順)。身近な物はタイトルのならびの写真 (高さはその写真の tall cm)、大きな物は名前だけ (高さ m)
struct PileReference {
	const Sprite* sprite;
	const char* name;
	float meters = 0;
	float Meters() const {
		return sprite ? sprite->tall / 100 : meters;
	}
};
// 山の高さ (m) を越えた一番高い物
inline const PileReference* PilePick(float m) {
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
	                                      {nullptr, "pile.refIss", 400000},      {nullptr, "pile.refEarth", 1000000}};
	const PileReference* pick = nullptr;
	for (const auto& item : items)
		if (m > item.Meters())
			pick = &item;
	return pick;
}
// 山の高さの文字 (1m より低ければ cm、1000m からは km)
inline std::string PileHeightText(float m) {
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
// 黒い帯の大きな文字 (終了の合図と同じ見た目)。in は出てくる割合、alpha は消える割合
inline void PileBand(Canvas& ui, const std::string& label, float cx, float y, float size, float in, float alpha) {
	const float w = ui.BigWidth(label, size, JpBig, JpBigBase) + size * .85f;
	ui.Fill({cx - w * .5f * in, y, w * in, size * 1.4f}, WithAlpha(Black, alpha));
	if (in > .9f)
		ui.Big(label, cx - w * .5f + size * .42f, y + size * .12f, size, WithAlpha(Yellow, alpha), JpBig, JpBigBase);
}
inline void PileResult(Canvas& ui, const PileView& view, float age) {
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
	// 記録の札 (左): ステージ・山の高さ (積もるにつれて増える)・こわした数と金・スコア・比べる物・ランクの判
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
		stat(
		    Str("pile.score"),
		    std::to_string(int(float(view.score) * Clamp01(float(landed) / float((std::max)(1, count))))), "", 46 + dx);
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
			ui.Text(label, 433 - w + dx, 188, 18, Yellow, Jp);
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
		const char* key = m < 300       ? "pile.reachHill"
		                  : m < 1000    ? "pile.reachSky"
		                  : m < 10000   ? "pile.reachCloud"
		                  : m < 100000  ? "pile.reachEdge"
		                  : m < 1000000 ? "pile.reachSpace"
		                                : "pile.reachEarth";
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
		ui.Text(skip, b.x + 42, b.y + 7, 20, White, Jp);
	}
	lastAge = age;
}
} // namespace Game::UI::Scale
