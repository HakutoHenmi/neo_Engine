// GameUI.h
// プレイヤーが目にする全画面 (タイトル・セレクト・ポーズ・結果・HUD) で共通の UI 部品。
// 1280x720 の設計座標で描き、実際の解像度へ拡大して表示する。ゲームパッドのフォーカス移動もここで扱う。
#pragma once
// Windows のヘッダーの min / max マクロを止める (std::min / std::max と衝突するため)
#ifndef NOMINMAX
#define NOMINMAX
#endif
// 描画・入力・ウィンドウの大きさ (エンジン側)
#include "../../Engine/Graphics/Renderer.h"
#include "../../Engine/Core/Input.h"
#include "../../Engine/Core/WindowDX.h"
#include "../Data/GameData.h"
#include "UISound.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <string>
#include <vector>
// エディタのビルドでは ImGui の入力も見る
#ifdef USE_IMGUI
#include "../../externals/imgui/imgui.h"
#endif

// プレイヤー向けの画面はすべて同じ 1280x720 の設計座標を使う。
// UI は Draw() の中で登録する (Renderer::EndFrame でスプライトと文字がまとめて描かれる前に)
namespace Game::UI {
// キーが押された瞬間か (DirectInput と ImGui の両方を見る。エディタの Game ビュー上でも反応させるため)
bool PressedRaw(BYTE key);
// キーが押された瞬間か。DirectInput と ImGui は同じ 1 回の押下を別のフレームで知らせることがあるので、
// 直後の別のフレームの知らせは捨てる (同じフレームなら何度調べても同じ答えを返す)
bool Pressed(BYTE key);
// ゲームパッド
bool UsingPad();
// ゲームパッドのボタンが押された瞬間か
bool PadPressed(uint32_t button);
// 戻る/キャンセル: キーボードは Esc (または指定のキー)、ゲームパッドは B
bool BackPressed(BYTE key = DIK_ESCAPE);

// UI のフォント (英字用・日本語用) とゲームのタイトル
inline constexpr const char* Font = "Resources/Fonts/Rajdhani/Rajdhani-SemiBold.ttf";
inline constexpr const char* JapaneseFont = "Resources/Fonts/MPLUSRounded1c/MPLUSRounded1c-ExtraBold.ttf";
// 画面に出す文字 (Resources/Data/ui_text.json の "区切り.項目")
inline const std::string& Str(const char* key) {
	return Data::Text("ui_text.json", key);
}
// 文字の中の {n} を数字に置き換える
std::string Format(const std::string& text, long long value);
// ゲームのタイトル
inline const std::string& GameTitle() {
	return Str("common.gameTitle");
}
// 配色: 苔むした夜・つやのあるライム色のスライム・毒々しい青緑・琥珀色の警告・クリーム色の文字
inline const Engine::Vector4 Night{.032f, .052f, .043f, 1}, Ink{.045f, .078f, .063f, 1}, Moss{.085f, .135f, .105f, 1},
    Paper{.94f, .96f, .86f, 1}, Muted{.56f, .67f, .58f, 1}, Lime{.74f, .95f, .33f, 1}, Teal{.3f, .94f, .78f, 1},
    Gold{1, .72f, .3f, 1}, Coral{1, .43f, .35f, 1};
// 色の不透明度を掛ける / 2色を混ぜる
Engine::Vector4 WithAlpha(Engine::Vector4 c, float a);
inline Engine::Vector4 Mix(Engine::Vector4 a, Engine::Vector4 b, float t) {
	return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t};
}
// 起動からの経過秒数 (UI のアニメーション用)
float Seconds();
// 決まった値から 0〜1 の疑似乱数を作る / 文字列から種の値を作る
float Noise(float i);
float SeedOf(const std::string& text);
// UI で使うテクスチャのパス
namespace Art {
// 白 1x1 (塗りつぶし用)・角丸の板・角丸の枠・筆の塗り・しぶき・粒状感・端のぼかし・円・光
inline constexpr const char* White = "Resources/Textures/white1x1.png";
inline constexpr const char* Round = "Resources/Textures/UI/ui_round.png";
inline constexpr const char* RoundRing = "Resources/Textures/UI/ui_round_ring.png";
inline constexpr const char* Brush = "Resources/Textures/UI/ui_brush.png";
inline constexpr const char* Splat = "Resources/Textures/UI/ui_splat.png";
inline constexpr const char* Grain = "Resources/Textures/UI/ui_grain.png";
inline constexpr const char* Fade = "Resources/Textures/UI/ui_fade.png";
inline constexpr const char* Circle = "Resources/Textures/UI/slime_circle.png";
inline constexpr const char* Glow = "Resources/Textures/UI/slime_glow.png";
} // namespace Art
// UI 座標の矩形 (左上・幅・高さ)
struct Rect {
	float x, y, w, h;
};
// 画面の共通レイアウト (各シーンのクリック判定でも使う)
// リトライ・ステージ選択・再開・タイトルへ・ステージ・タイトルのスタート
inline constexpr Rect Retry{96, 548, 320, 66}, Select{436, 556, 268, 50}, Resume{96, 420, 340, 66},
    Title{96, 502, 268, 50}, Stage{96, 486, 470, 76}, TitleStart{96, 470, 430, 74};

// 全 Canvas で共有するゲームパッドのフォーカス移動。
// そのフレームで Click()/Track() に渡した矩形が次のフレームのフォーカス対象になるので、
// 各画面が自前のメニュー状態を持たなくても十字キー / 左スティックで移動できる
struct Navigator {
	// フォーカス対象 (矩形と、最初にフォーカスする主ボタンか)
	struct Item {
		Rect rect;
		bool primary = false;
	};
	// 前フレームの入力番号 / 今フレームと前フレームの対象一覧
	uint64_t frame = ~0ull;
	std::vector<Item> current, previous;
	// フォーカス中の矩形と、A ボタンで決定されたか
	Rect focus{};
	bool hasFocus = false, activate = false;
	// 十字キーを押しっぱなしにしたときのリピート
	int heldDirection = -1;
	float repeat = 0;
	// 前回の時刻 (リピートの間隔を測る)
	std::chrono::steady_clock::time_point last = std::chrono::steady_clock::now();
	// 2つの矩形が同じか (誤差 0.5 まで)
	static bool Same(const Rect& a, const Rect& b);
	// 一覧から同じ矩形を探す
	static Item* Find(std::vector<Item>& items, const Rect& b);
	// このフレームのフォーカス対象として登録する
	void Register(const Rect& b, bool primary = false);
	// 指定方向で一番近い対象へフォーカスを移す (正面方向の距離と横ずれから点数を付ける)
	void Move(float dx, float dy);
	// 入力の1フレームにつき1回、そのフレームで最初に Canvas を使う前に実行する
	void Begin();
};
// 全 Canvas で共有するフォーカス移動の状態
Navigator& Nav();

// UI を描く道具。1280x720 の座標で受け取り、画面の大きさに合わせて拡大・中央寄せして描く
class Canvas {
	// 描画先・拡大率・左右上下の余白・全体の不透明度
	Engine::Renderer* r_;
	float s_, ox_, oy_, alpha_;
	// マウス座標の上書き (エディタの Game ビュー用)
	bool pointerOverride_ = false;
	float pointerX_ = 0, pointerY_ = 0;
	// 画像を1枚描く (UV と回転を指定できる)
	void Sprite(
	    const char* path, Rect b, Engine::Vector4 color, Engine::Vector4 uv = {1, 1, 0, 0}, float rotation = 0,
	    bool exact = false);
	// 3x3 分割: テクスチャの決まった角を、画面上の任意の角の丸さに割り当てて描く
	void Sliced(const char* path, Rect b, Engine::Vector4 color, float radius);

public:
	// 拡大率は 1280x720 が画面に収まる大きさにする
	Canvas(Engine::Renderer* r, float w = Engine::WindowDX::kW, float h = Engine::WindowDX::kH, float alpha = 1);
	// マウス座標は EditorUI が Game ビューから最終画像の座標へ換算済み。
	// スプライトと文字もその画像の座標で置くので、ImGui での拡大は1回だけになる
	void SetPointer(float x, float y);
	// マウスの位置を UI 座標で返す
	std::array<float, 2> Pointer() const;
	// 全体の不透明度を掛ける / さらに薄くする
	Engine::Vector4 Tint(Engine::Vector4 c) const;
	void MultiplyAlpha(float alpha) {
		alpha_ *= std::clamp(alpha, 0.f, 1.f);
	}
	// 画像・回転した画像・塗りつぶし・線
	void Image(const std::string& path, Rect b, Engine::Vector4 color = {1, 1, 1, 1}) {
		Sprite(path.c_str(), b, color);
	}
	// 1 枚の画像の一部を描く (uv は 大きさ x, y と 左上 x, y)
	void ImagePart(
	    const std::string& path, Rect b, Engine::Vector4 uv, float rotation = 0, Engine::Vector4 color = {1, 1, 1, 1}) {
		Sprite(path.c_str(), b, color, uv, rotation, true);
	}
	void ImageRot(const std::string& path, Rect b, float rotation, Engine::Vector4 color = {1, 1, 1, 1}) {
		Sprite(path.c_str(), b, color, {1, 1, 0, 0}, rotation);
	}
	// 写真のように色をそのまま見せたい画像 (sRGB の変換で暗くならない)
	void Photo(const std::string& path, Rect b, Engine::Vector4 color = {1, 1, 1, 1}, float rotation = 0) {
		Sprite(path.c_str(), b, color, {1, 1, 0, 0}, rotation, true);
	}
	void Fill(Rect b, Engine::Vector4 color) {
		Sprite(Art::White, b, color);
	}
	// 画面の余白まで含めて全体を塗る
	void Clear(Engine::Vector4 color) {
		Fill({-ox_ / s_, -oy_ / s_, 1280 + 2 * ox_ / s_, 720 + 2 * oy_ / s_}, color);
	}
	void Line(float x, float y, float tx, float ty, float width, Engine::Vector4 color);

	// 図形
	void Rounded(Rect b, Engine::Vector4 color, float radius = 14) {
		Sliced(Art::Round, b, color, radius);
	}
	void RoundedRing(Rect b, Engine::Vector4 color, float radius = 14) {
		Sliced(Art::RoundRing, b, color, radius);
	}
	void Dot(float x, float y, float r, Engine::Vector4 color) {
		Sprite(Art::Circle, {x - r, y - r, r * 2, r * 2}, color);
	}
	void Halo(float x, float y, float r, Engine::Vector4 color) {
		Sprite(Art::Glow, {x - r, y - r, r * 2, r * 2}, color);
	}
	// かすれた筆の塗り。少し傾けると手描きらしく見える
	void Brush(Rect b, Engine::Vector4 color, float rotation = 0, bool flip = false) {
		Sprite(Art::Brush, b, color, flip ? Engine::Vector4{-1, 1, 1, 0} : Engine::Vector4{1, 1, 0, 0}, rotation);
	}
	void Splat(float x, float y, float r, Engine::Vector4 color, float rotation = 0) {
		Sprite(Art::Splat, {x - r, y - r, r * 2, r * 2}, color, {1, 1, 0, 0}, rotation);
	}
	// 縁から垂れるスライムのしずく。ゆっくり伸び縮みさせて画面が止まって見えないようにする
	void Drips(float x, float y, float w, Engine::Vector4 color, float seed = 0, float scale = 1);
	// 画面全体に粒状感の画像を薄く重ねる (画面の大きさに合わせて繰り返す)
	void Grain(float amount = .05f);
	// 小さなスライムのマーク: つやのある体・2つの目・数秒ごとのまばたき (sleepy は寝ている顔)
	void SlimeMark(float x, float y, float r, float alpha = 1, bool sleepy = false);

	// 文字
	// 画面での実際の大きさ以上で一番近い解像度の字を選ぶ。小さい字を拡大すると滲み、大きい字を強く縮めるとギザギザになる
	float FontTier(float size) const;
	// "パス#解像度" の鍵を作る (64 は解像度を書かない鍵が既定)
	static std::string FontKey(const char* font, float tier);
	// 文字列を描く (左揃え / 中央揃え)
	void Text(
	    const std::string& label, float x, float y, float size = 24, Engine::Vector4 color = Paper,
	    const char* font = Font);
	void Center(
	    const std::string& label, float x, float y, float size = 24, Engine::Vector4 color = Paper,
	    const char* font = Font) {
		// 幅の半分だけ左へずらして書く
		Text(label, x - Width(label, size, font) * .5f, y, size, color, font);
	}
	// 見えている字の上下の真ん中が、渡した y から下へ大きさの何倍の所にあるか (書体と、日本語を含むかで決まる。
	// 書体の字の形から測った値: Anton .50・Zen Kaku の日本語 .54 / 英数字 .56・Rajdhani .48・M PLUS .51)
	static float GlyphMiddle(const std::string& label, const char* font);
	// 字の上下の真ん中を centerY に合わせて書く (札・丸・ボタンの中の文字はこれを使う。手で足した -3 などのずれが出ない)
	void
	    TextMid(const std::string& label, float x, float centerY, float size, Engine::Vector4 color, const char* font) {
		Text(label, x, centerY - GlyphMiddle(label, font) * size, size, color, font);
	}
	// 札の中の真ん中に書く (横も縦も)
	void TextIn(const std::string& label, Rect box, float size, Engine::Vector4 color, const char* font) {
		TextMid(label, box.x + (box.w - Width(label, size, font)) * .5f, box.y + box.h * .5f, size, color, font);
	}
	// 大きな文字: 解像度は Text と同じく大きさから選ぶ
	void
	    Big(const std::string& label, float x, float y, float size, Engine::Vector4 color, const char* font,
	        float /*base*/) {
		Text(label, x, y, size, color, font);
	}
	float BigWidth(const std::string& label, float size, const char* font, float /*base*/) const {
		return Width(label, size, font);
	}
	// 文字列の幅
	float Width(const std::string& label, float size = 24, const char* font = Font) const;
	// 字間を空けた小さな大文字: 各画面の「ラベル」の書体
	float SpacedWidth(const std::string& text, float size, float spacing) const;
	float Spaced(const std::string& text, float x, float y, float size, float spacing, Engine::Vector4 color);
	// 左揃え / 中央揃えのラベル
	void Label(
	    const std::string& text, float x, float y, float size = 14, Engine::Vector4 color = Muted,
	    float spacing = 2.4f) {
		Spaced(text, x, y, size, spacing, color);
	}
	void LabelCenter(
	    const std::string& text, float x, float y, float size = 14, Engine::Vector4 color = Muted,
	    float spacing = 2.4f) {
		Spaced(text, x - SpacedWidth(text, size, spacing) * .5f, y, size, spacing, color);
	}

	// 操作
	// ゲームパッドでフォーカスされているか (キーボード/マウスを使っている間は常に false)
	bool Focused(Rect b) const;
	// クリックはさせずにフォーカス対象としてだけ登録する (情報カードなど)
	void Track(Rect b, bool primary = false) const {
		Nav().Register(b, primary);
	}
	// マウスが乗っているか (ゲームパッドならフォーカス中か)
	bool Hover(Rect b) const;
	// クリックされたか (ゲームパッドならフォーカス中に A ボタン、マウスなら範囲内で左クリック)
	bool Click(Rect b) const;
	// 専用のパッド操作がある案内用。フォーカス対象には登録せずマウスだけで押す
	bool MouseClick(Rect b) const;
	// Kenney の入力アイコンパックの Xbox Series のボタン画像
	// リリースでは scripts/SlimeResources.json に書いたファイルだけがコピーされるので、新しいアイコンはそこにも追加する
	void PadGlyph(const char* pad, float x, float y, float size);
	// ボタン画像と文字を並べる。文字の後ろの X 座標を返すので、続けて並べられる
	float PadPrompt(
	    const char* pad, const std::string& label, float x, float y, float size = 26, float textSize = 18,
	    Engine::Vector4 color = Muted, const char* font = Font);
	// スライムのボタン: 主ボタンはしずくの垂れるつやのあるライム色、それ以外は青緑の縁の暗い楕円。
	// フォーカス・ホバーで少し浮き上がり、周りが光る。
	// ゲームパッド使用中はショートカットのボタン画像 (padGlyph) を、フォーカス中は A ボタンの画像を出す。
	// focusable=false ならパッドのフォーカス移動の対象にしない
	void Button(
	    Rect b, const std::string& label, bool primary = false, const char* padGlyph = nullptr, bool focusable = true);
	// キーボード/マウスの操作の案内 (アイコンと文字)
	void Prompt(const char* key, const std::string& label, float x, float y, float size = 32, float textSize = 22);
	// ゲームパッド使用中は Xbox のボタン画像と文字を出す。パッド用の画像が null なら何も出さない
	void Prompt(
	    const char* key, const std::string& label, const char* pad, const std::string& padLabel, float x, float y,
	    float size = 32, float textSize = 22);
	// パネルは角の丸い板。主パネルは上端につやを付ける
	void Panel(Rect b, Engine::Vector4 color = Moss, bool primary = false);
	// スライムの管のようなゲージ
	// ゲージ (棒)
	void Bar(Rect b, float ratio, Engine::Vector4 color = Lime);
	// 円形のゲージ (12時から時計回り)
	void Ring(float x, float y, float radius, float ratio, Engine::Vector4 color = Lime, float width = 5);

	// 画面
	// 背景: 苔むした夜に2つの柔らかい光・薄い筆の塗り・フィルムの粒状感、上部にロゴと区画名
	void Background(const char* section);
	// 結果画面 (成功/失敗の見出し・クリアタイム・リトライとステージ選択のボタン)
	void Result(bool won, const std::string& time, const std::string& detail);
	// 見出し・ひとこと・記録の名前を指定する結果画面
	void Result(
	    bool won, const std::string& heading, const std::string& message, const std::string& label,
	    const std::string& value, const std::string& detail);
	// ポーズ画面 (再開とタイトルへ戻るボタン)
	void Pause();
};
} // namespace Game::UI
