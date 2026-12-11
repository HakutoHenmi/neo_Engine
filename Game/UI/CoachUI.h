// CoachUI.h
// チュートリアルの説明の見た目 (DevourTutorial.cpp・WeaponCraftScreen.cpp・SelectScene.cpp で共通)。
// 参考にしたゲーム: 『Untitled Goose Game』のやることリスト。紙のメモに課題を書き、できた課題には線を引いて消す。
// このゲームの巻尺と文房具の見た目に合わせて、次のように目を向けさせる:
//   1. 画面を止める説明は、周りを暗くし、明るい窓を画面いっぱいから説明する所へ縮める。
//      ページを替えると、窓が前の所から次の所へ動く (目が窓を追うので、どこを見ればいいか迷わない)
//   2. 窓の縁には、目盛りの付いた黄色い巻尺の帯が一周して巻き付く
//   3. 札はマスキングテープで貼ったメモ。上から落ちて少し弾んで止まり、窓の方へ赤い三角が揺れながら向く
//   4. 本文の大事な言葉は *言葉* と書くと、赤い字に蛍光ペンの線を引く。次へ進む操作は、読む時間をおいてから出す
#pragma once
#include "ScaleUI.h"
#include <cmath>
#include <string>
#include <vector>

namespace Game::UI::Coach {
// 札の中の大きさ
inline constexpr float CardPad = 28, HeadHeight = 36, BodySize = 30, SubSize = 21, SubLine = 31, IconSize = 64,
                       IconStep = 104, KeySize = 20;
// 窓が縮む秒・巻尺が巻き付き始める秒と巻き付く秒・札が落ちてくる秒・次へ進む操作を出すまでの秒
inline constexpr float IrisTime = .38f, TapeDelay = .16f, TapeTime = .42f, DropTime = .34f, NextDelay = .45f;
// 窓の周りの暗さ
inline constexpr float DimAlpha = .66f;

// この間に描く物を、ほかの UI の文字も含めた全部の上に重ねる (レンダラーは普段、全部の絵の後に全部の文字を描くので、
// 暗くする幕や札が HUD の文字の下になってしまう)。ポーズ中は説明を描かないので、ポーズの画面とは重ならない
struct OnTop {
	Engine::Renderer* renderer;
	explicit OnTop(Engine::Renderer* r);
	~OnTop();
	OnTop(const OnTop&) = delete;
	OnTop& operator=(const OnTop&) = delete;
};
inline Rect Lerp(Rect a, Rect b, float t) {
	return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.w + (b.w - a.w) * t, a.h + (b.h - a.h) * t};
}
inline Rect Grow(Rect r, float by) {
	return {r.x - by, r.y - by, r.w + 2 * by, r.h + 2 * by};
}
// 画面いっぱいの窓 (最初のページは、ここから縮む)
inline constexpr Rect Screen{-30, -30, 1340, 780};

// ---- 強調つきの文: *で囲んだ所は赤い字に蛍光ペンの線 ----
std::string Plain(const std::string& text);
inline float RichWidth(Canvas& ui, const std::string& text, float size) {
	return ui.Width(Plain(text), size, Scale::Jp);
}
void Rich(
    Canvas& ui, const std::string& text, float x, float y, float size, Engine::Vector4 ink = Scale::Black,
    Engine::Vector4 accent = Scale::Red);
// 文の中の {key} を置き換える
std::string Put(std::string text, const std::string& key, const std::string& value);

// ---- 暗くする: hole の外を塗る ----
void Dim(Canvas& ui, Rect hole, float alpha);

// ---- 窓の縁に巻き付く巻尺: 上 (左→右)・右 (上→下)・下 (右→左)・左 (下→上) の順に伸びる ----
// reveal は伸びた割合 (0〜1)。帯は窓の外側に付け、目盛りは窓の側から外へ出す
void TapeFrame(Canvas& ui, Rect r, float reveal, float time);

// ---- 三角の印: 先 (x, y) を向き (dx, dy) へ向ける ----
void Pointer(Canvas& ui, float x, float y, float dx, float dy, float size, Engine::Vector4 color = Scale::Red);

// ---- 札 (メモ) ----
struct Icon {
	std::string image, name;
};
// 説明のカード 1 枚に出す文 (見出し・ページ・本文・小さい文)
struct Card {
	// 見出し・ページ (0 から。count が 0 ならページの印を出さない)
	std::string head;
	int page = 0, count = 0;
	// 本文の上の一言・本文 (*で強調)・小さい文 (行ごと)
	std::string lead, body;
	// 流れの札 (例: 飲み込む → 武器づくり → 積み木クラッシャー)。flowNow 番目に「いまここ」の印 (flowNowLabel) を付ける
	std::vector<std::string> flow;
	int flowNow = 0;
	std::string flowNowLabel;
	std::vector<std::string> subs;
	// 絵の並び (図鑑の絵と名前) の上の一言と、絵の間に置く記号 (「＋」など。空なら置かない)・絵の下の小さい文
	std::string iconTitle, iconJoin;
	std::vector<Icon> icons;
	std::vector<std::string> foot;
	// 操作の並び
	std::vector<Scale::Prompt> keys;
	// 次へ進む操作の文 (空なら出さない)
	std::string next;
	float bodySize = BodySize;
};
inline constexpr float LeadSize = 22, FlowSize = 22, FlowHeight = 42, FlowArrow = 40, FlowTag = 24;
float FlowWidth(Canvas& ui, const Card& c);
float IconsWidth(Canvas& ui, const Card& c);
float KeysWidth(Canvas& ui, const Card& c, bool pad);
Rect Measure(Canvas& ui, const Card& c, bool pad);
// 札を (x, y) に描く。age は出てからの秒 (落ちてくる動き)。drop は落ちてくる高さ (ページ替えは小さく)
void DrawCard(Canvas& ui, const Card& c, float x, float y, float age, bool pad, float drop = 40);

// 札を置く所: 窓の上か下 (入る方で広い方)、入らなければ左か右、どれも入らなければ画面の上の真ん中
float Overlap(Rect a, Rect b);
// 札を置く所: 窓の下・上・右・左 (画面に収める) のうち、窓 (と巻尺) に重ならない最初の所。
// どれも重なるなら、重なりが一番少ない所 (札が窓の中の物を隠す量を減らす)
Rect PlaceCard(Rect card, bool focused, Rect focus);

// ---- 説明 1 ページ: 暗くする・窓・巻尺・札・三角 ----
struct Page {
	// 窓 (focused が false なら窓なしで全体を少し暗くする)。from は前のページの窓 (最初は Screen)
	bool focused = false;
	Rect from = Screen, to{};
	// ページを出してからの秒・説明を開いてからの秒 (暗くなるのは開いたときだけ)
	float age = 0, total = 0;
	// 最初のページか (札が大きく落ちてくる)
	bool first = true;
};
void Present(Canvas& ui, const Card& card, const Page& p, bool pad);
} // namespace Game::UI::Coach
