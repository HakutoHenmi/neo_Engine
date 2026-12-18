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
#include "../../Engine/ThirdParty/nlohmann/json.hpp"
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
std::string Clock(float seconds);

// 動きの曲線: 0〜1 を受け取る
inline float Clamp01(float t) {
	return std::clamp(t, 0.f, 1.f);
}
float EaseOut(float t);
float EaseIn(float t);
// 少し行き過ぎて戻る
float Overshoot(float t);
// 上から落ちて弾む高さ (1 → 0)
float Drop(float t);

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
void Tape(Canvas& ui, const std::vector<Mark>& marks, float top = TapeTop, float reveal = 1, float height = 80);
// 縮んでいく巻尺: pxPerCm は 1cm の長さ。小さくなるほど目盛りが左へ詰まり、右から新しい目盛りが現れる。
// 目盛りが細かくなりすぎたら 10 倍の単位へ移る。移る前後で線の高さと文字がつながるようにしている
void ZoomTape(Canvas& ui, float pxPerCm, float textAlpha = 1, float top = TapeTop, float height = 80);
// 物を床の上に置く: cx は中央、base は床の高さ、height は高さ。squash は着地のつぶれ (1 で変形なし)
void Prop(
    Canvas& ui, const Sprite& sprite, float cx, float base, float height, float alpha = 1, float lift = 0,
    float squash = 1);
// 形だけの物 (未解放のステージ)
void PropShape(
    Canvas& ui, const Sprite& sprite, float cx, float base, float height, Engine::Vector4 color = Silhouette);
// スライム: ゲームの GPU 流体を撮影した連番 (Docs/UIDesign/chiritsumo/matte_slime.py)。透明度があるので後ろの物が透ける
inline constexpr int IdleFrames = 12, RollFrames = 10;
inline constexpr float IdleAspect = 2.241f, RollAspect = 2.159f;
std::string SlimeFrame(bool rolling, int index);
// 再生の途中で読み込みが起きないよう、先に全部のコマを読む
void PreloadSlime(Engine::Renderer* renderer);
// 床に座るスライムを描く。cx は中央、width は体の幅。待機は往復、転がるときは繰り返しで再生する
void Slime(Canvas& ui, float cx, float base, float width, bool rolling = false);
// ロゴの 1 文字: 100 の升の左上と大きさ。画像には周りに 8 の余白がある
void LogoGlyph(Canvas& ui, int index, float x, float y, float size, Engine::Vector4 color = Black, float rotation = 0);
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
float LogoX(int index);
// ゲームパッドでフォーカスされた矩形の周りの赤い枠
void Focus(Canvas& ui, Rect b);
// ゲーム中の札: 吹き出しと同じ、黒い線と右下の硬い影。画面の端からの余白はそろえる
inline constexpr float HudMargin = 20;
// 積み木を壊す間の「こわした数」の札の一番狭い幅 (数が大きくなると広がる)
inline constexpr float BlocksCountPlateWidth = 240;
inline constexpr Engine::Vector4 Cream{.99f, .97f, .925f, 1};
void Plate(Canvas& ui, Rect b, Engine::Vector4 fill, float line = 3, float drop = 5);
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
std::string KeyWord(const std::string& name);
std::vector<KeyPart> KeyParts(const InputKey& k, bool pad);
std::string KeyArtPath(const std::string& name, bool pad);
// 文字のキーの字の大きさ (台の高さに対して。小さい台でも 12 は下回らない)
inline float KeyWordSize(float size) {
	return (std::max)(12.f, size * .46f);
}
// 1 つ分の幅: 絵は台の高さの 0.78、文字のキーは字の幅に左右の余白
inline float KeyPartWidth(Canvas& ui, const KeyPart& part, float size) {
	return part.word.empty() ? size * .78f : ui.Width(part.word, KeyWordSize(size), Jp) + size * .34f;
}
// 台の幅 (size は台の高さ)。絵 1 つだけなら正方形
float KeyChipWidth(Canvas& ui, const InputKey& k, float size, bool pad);
// 黒い台とキーの絵 (文字のキーは白いキーに黒い字) を描き、台の右端の X を返す。alpha が低いと押せない操作 (薄く出す)
float KeyChip(Canvas& ui, const InputKey& k, float x, float y, float size, bool pad, float alpha = 1);
// 1 つの操作: キー・押し方 (長押し・離す。赤い小さな字)・操作の名前。locked なら薄く出して note (例: 8.0 cm から) を添える
struct Prompt {
	InputKey key;
	std::string what, how, note;
	bool locked = false;
	// 押した直後の光 (1 で押した瞬間、0 で消える)。キーの台が光って少し沈み、押したことが見て分かる
	float flash = 0;
};
// 同じキーか (キーボードとパッドの両方が同じ)
inline bool SameKey(const InputKey& a, const InputKey& b) {
	return a.key == b.key && a.pad == b.pad;
}
float PromptWidth(Canvas& ui, const Prompt& p, float size, bool pad);
float DrawPrompt(Canvas& ui, const Prompt& p, float x, float y, float size, bool pad);
// 操作の並び: クリーム色の札 1 枚に、操作を区切り線で並べる (cx を中央に)
void PromptBar(Canvas& ui, const std::vector<Prompt>& prompts, float cx, float y, float size = 20);
// その場で押せる操作 (ギミックなど): 体の上に吹き出しで大きく出す。(cx, bottom) が吹き出しの先
void PromptBubble(Canvas& ui, const Prompt& p, float cx, float bottom, float pulse = 0);
// メニューの操作の案内: 黒い台にキーの絵と文字。文字の後ろの X を返す。
// ロード用のスレッドは入力を読めないので、pad に使用中の機器を渡す (-1 なら入力から調べる)
float Hint(
    Canvas& ui, const char* key, const char* pad, const std::string& label, float x, float y,
    Engine::Vector4 color = Black, float size = 20, int padMode = -1);
// 右向きの三角 (メニューの選択の印)
void Arrow(Canvas& ui, float x, float y, float size, Engine::Vector4 color = Red);

// 保存した記録: %LOCALAPPDATA%/LiquidTime/slime-lab-v1.json (ChronoSystem が書く)
std::filesystem::path LabPath();
// 1 ステージの表示用の情報
struct StageView {
	std::string name;
	float startCm = 0, goalCm = 0, lastCm = 0, bestCm = 0, time = 0;
	std::string rank;
	bool played = false, unlocked = true;
};
// ステージの一覧と保存した記録を読む。前のステージをクリアすると次が開く
std::vector<StageView> LoadStages(int* lastStage = nullptr);
// 選んだステージを保存する。本編は開始時にこの値を読む
void SaveStage(int stage);

// 操作音より重い「飲む」音
void PlayGulp(bool big);

// ポーズ: 止まったゲームの左に黄色の面を出し、巻尺に今の大きさとランクの目標を出す
struct PauseView {
	std::string stage;
	float cm = 0, timeLeft = 0;
	std::vector<std::pair<std::string, float>> goals;
};
PauseView MakePauseView(const Chrono::DevourStage& stage, float mass, float timeLeft);
// ポーズメニューの項目 (UpdatePause の戻り値)
enum PauseChoice : int {
	kPauseNone = -1,   // 何も選ばれていない
	kPauseResume = 0,  // 再開
	kPauseOptions = 1, // 設定
	kPauseTitle = 2,   // タイトルへ
	kPauseItemCount = 3,
};
inline constexpr Rect PauseMenu[kPauseItemCount] = {{48, 196, 390, 70}, {48, 278, 300, 44}, {48, 326, 300, 44}};
// メニューの操作。選んだ項目 (PauseChoice) を返し、無ければ kPauseNone
int UpdatePause(Canvas& ui, int& menu);
void Pause(Canvas& ui, const PauseView& view, int menu, float age);

// 結果画面のボタン
// ゲーム中の表示。読む物は黄色や黒の面に載せ、景色の明るさに左右されないようにする
inline constexpr float HudTapeTop = 662, HudTapeHeight = 58, HudReadX = 250, HudZoom = 700;
// 巻尺の上の旗: 目標は赤、壁と最高記録は黒
struct HudFlag {
	float cm;
	std::string label;
	bool red = false;
	// 揺れ (0〜1): ベッドの下で小さいまま収納ケースにぶつかったとき、段差の旗を跳ねさせて「ここまで育つ」と見せる
	float kick = 0;
};
// ランクが上がった知らせを出す秒数と、その間ほかの知らせ (Notice) を下げる高さ (知らせの札の下)
inline constexpr float RankFlashSeconds = 3, RankBannerTop = 134, RankNoticeY = 290;
// プレイ中の HUD に出す値をまとめたもの (ステージ名・大きさ・ランク・残り時間・アイテム)
struct HudView {
	// flash はランクの知らせの残り (1 で出た瞬間 → 0 で消える)。flashNote は知らせの下に添える次の目標
	std::string stage, rank, next, gate, itemIcon, itemName, itemState, flashNote;
	// timeTotal は時間の全体 (円ゲージの割合に使う)。timeZone は輪の終わりの別の色にする秒 (TimeDial の zone)
	float cm = 0, shownCm = 0, time = 0, timeTotal = 0, timeZone = 0, pulse = 0, flash = 0, age = 9, comboKick = 0;
	int combo = 0, items = 0, percent = 0;
	// pouring: 武器づくりへの門で時間が流れ込んでいる間 (時計の知らせ・赤・震えを出さない)
	bool bestBroken = false, item = false, itemLit = false, itemKey = false, hideTime = false, pouring = false;
	std::vector<HudFlag> flags;
};
// 残り時間の円ゲージ: 輪の半径と太さ・赤くなる残りの秒・知らせで大きくなる割合と秒・震えの大きさと秒・
// 汗の 1 滴が見える秒と垂らす間隔
inline constexpr float TimeDialRadius = 54, TimeDialWidth = 14, TimeDialHurry = 10, TimeDialPop = .35f,
                       TimeDialPopTime = .45f, TimeDialShake = 6, TimeDialShakeTime = 1.2f, TimeDialSweatLife = .8f,
                       TimeDialSweatEvery = 2.5f;
// 残り 1 分の知らせ: 知らせる残りの秒と「のこり1分！」の札を出す秒
inline constexpr float TimeDialMinute = 60, TimeDialMinuteNote = 2.2f;
// 中心から外の縁までの長さ (画面の端からの置き場所に使う)
inline constexpr float TimeDialOuter = TimeDialRadius + TimeDialWidth * .5f + 4;
// 画面の右上に置くときの中心 (育てるフェーズ・チャレンジ・チュートリアルの案内で同じ場所)
inline constexpr float TimeDialCornerX = 1280 - HudMargin - 4 - TimeDialOuter,
                       TimeDialCornerY = HudMargin + 4 + TimeDialOuter;
// 残り時間の円ゲージ。弧は 12 時から時計回りに減り、残りの割合で緑→黄→橙→赤になる。
// 残り 1 分と 10 秒で一瞬大きくなって震え、10 秒からは汗を飛ばして赤くなる (alerts が false なら知らせない)
// zone: 終わりの何秒を別の色にするか (成長の間は、残り 30 秒で武器づくりへ自動で進むので、その 30 秒を赤くする)
void TimeDial(Canvas& ui, float cx, float cy, float left, float total, float age, bool alerts = true, float zone = 0);
// ポーズできることの印: 時計の左に、縦棒 2 本の丸いアイコンと押すキー (ESC / メニューボタン) の絵を並べる (文字は書かない)
// timer が false (時計が無い場面) なら、空いた右上の角まで寄せる
void PauseMark(Canvas& ui, bool timer = true);
// 文字を札に載せて中央に置く
void Notice(
    Canvas& ui, const std::string& text, float cx, float y, float size = 26, Engine::Vector4 ink = Black,
    float alpha = 1);
// 巻尺の目盛りの文字: 小数は必要なときだけ付ける
std::string HudTick(float cm);
// 今の大きさが読み取りの線に来るように流れる巻尺。大きくなるほど左へ流れる
inline float HudTapeX(float cm, float now) {
	return HudReadX + HudZoom * std::log(cm / now);
}
void HudTape(Canvas& ui, float now, float reveal);
// ゲーム中の表示全体
void Hud(Canvas& ui, const HudView& view);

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
const Reference* PickReference(float cm);
// 結果画面の 1 つのボタン
void ResultButton(Canvas& ui, Rect b, const char* key, const char* pad, const std::string& label, bool primary);
// 結果画面: 巻尺が流れ込み、本物のスライムの体の端に寸法線を合わせて測り、記録の面が左から入る
void Result(Canvas& ui, const ResultView& view, float age);
// ---- 積み木クラッシャーの結果: こわした積み木の山 (チリも積もれば山となる) ----
// 山そのものはゲームの 3D の世界に積む (ChallengeBlocksPile.cpp の BlocksPile。こわした積み木が積み木の街の広場に降って山になり、
// カメラはてっぺんと一緒に上空へ上る)。ここは、その上に重ねる結果の札: 大きさの結果と同じ部品 (終了の合図・記録の札・ランクの判・
// 比べる物の写真・ボタン) で、山の高さ (段の数 x 4cm) と、こわした数・金・自己ベストを出す。積み終わると「チリも積もれば山となる」。
// 演出の途中は決定の操作で最後まで飛ばせる (PileEnd)。山の形とランクは Chrono/ChallengeRules.h
struct PileView {
	std::string stage;
	int count = 0, golds = 0, best = 0;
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
const std::vector<Chrono::PileShell>& PileShells(int count);
int PileRows(int count);
inline float PileShellTime(int k) {
	return (std::max)(.2f, 1.f * std::pow(.9f, float(k)));
}
float PileShellAt(int count, int k);
inline float PileShellLand(float shellAt, int k, int i, int blocks) {
	return shellAt + PileShellTime(k) * std::pow((float(i) + 1) / float((std::max)(blocks, 1)), .9f);
}
int PileShellLanded(float shellAt, int k, int blocks, float age);
// 月へ伸びる塔 (Chrono::PileSpire): 殻を全部積み終えてから、だんだん速く積む (月にとどく数なら PileSpireLong 秒。少ないほど短い)。
// 月にとどく数なら、最後の PileSpireTailBlocks の割合の積み木は PileSpireTail 秒かけて、ゆっくりになりながら積む (月が近づいてくる)
inline constexpr float PileSpireShort = 2.5f, PileSpireLong = 7.f, PileSpireTail = 2.2f, PileSpireTailBlocks = .15f;
const Chrono::PileSpire& PileSpireOf(int count);
float PileSpireAt(int count);
// (月にとどく数なら PileSpireTail を含む)
float PileSpireTime(int count);
int PileSpireLanded(int count, float age);
// 着いた積み木の数 (端数も含めた、なめらかな数)
float PileSpireLandedSmooth(int count, float age);
// 積む時間の割合 f (0〜1) で着いた積み木の割合。tail は最後のゆっくりの時間の割合 (0 なら無し)
inline float PileSpireCurve(float f, float tail) {
	const float s = 1 - tail, head = tail > 0 ? 1 - PileSpireTailBlocks : 1;
	if (f <= s)
		return head * std::pow(f / s, 1.6f);
	const float u = (f - s) / tail;
	return head + (1 - head) * (1 - (1 - u) * (1 - u));
}
// PileSpireCurve の逆: 積み木の割合 q が着く時間の割合
inline float PileSpireCurveTime(float q, float tail) {
	const float s = 1 - tail, head = tail > 0 ? 1 - PileSpireTailBlocks : 1;
	if (q <= head)
		return s * std::pow(q / head, 1 / 1.6f);
	return s + tail * (1 - std::sqrt((std::max)(0.f, 1 - (q - head) / (1 - head))));
}
inline float PileSpireLand(float at, float time, int i, int blocks, bool moon) {
	return at +
	       time * PileSpireCurveTime((float(i) + 1) / float((std::max)(blocks, 1)), moon ? PileSpireTail / time : 0);
}
float PileEnd(int count);
// 積もった山の高さ (m): 本当の山と、着いた殻の積み木のてっぺん
float PileEchoMeters(int count, float age);
// 着いた数 (始めの山と殻を合わせて) と、始めの山の着いた段の数
void PileLanded(int count, float age, int& landed, int& rows);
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
const PileReference* PilePick(float m);
// 山の高さの文字 (1m より低ければ cm、1000m からは km)
std::string PileHeightText(float m);
// 黒い帯の大きな文字 (終了の合図と同じ見た目)。in は出てくる割合、alpha は消える割合
void PileBand(Canvas& ui, const std::string& label, float cx, float y, float size, float in, float alpha);
void PileResult(Canvas& ui, const PileView& view, float age);
} // namespace Game::UI::Scale
