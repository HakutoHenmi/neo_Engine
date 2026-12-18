// SelectScene.cpp
// ステージ選択画面の初期化・入力処理・描画。
#include "../UI/SceneMusic.h"
#include "SelectScene.h"
// 共通の UI 描画と、入力・シーン管理 (エンジン側)
#include "../UI/GameUI.h"
#include "../UI/CoachUI.h"
#include "../Data/GameConfig.h"
#include "../Chrono/DebugLab.h"
#include "../../Engine/Core/Input.h"
#include "../../Engine/Scene/SceneManager.h"
#include <Windows.h>
#include <cmath>

// ゲーム側のコードはすべて Game 名前空間に置く
namespace Game {
namespace {
namespace S = UI::Scale;
// 物が立つ高さ・ステージの帯の高さ・操作の案内の当たり判定・出発の長さ
constexpr float kBarTop = 564, kBarHeight = 43, kLeaveTime = .45f;
constexpr UI::Rect kDeploy{822, 40, 122, 36}, kBack{1112, 40, 128, 36};
// ステージごとに並べる物
// (実際にそのステージにある物を、巻尺の実寸の位置に置く。後ろの物から描く)
const std::vector<S::LineupProp>& PropsOf(int stage) {
	static const std::vector<S::LineupProp> room = {
	    S::Place(S::Tsumiki), S::Place(S::Mikan), S::Place(S::Nuigurumi), S::Place(S::Kago)};
	static const std::vector<S::LineupProp> town = {S::Place(S::MyHouse), S::Place(S::KeiCar), S::Place(S::Jitensha)};
	return stage == 0 ? room : town;
}
// ステージの帯の場所
UI::Rect BarOf(const S::StageView& stage) {
	const float x = S::TapeX(stage.startCm);
	return {x, kBarTop, S::TapeX(stage.lastCm) - x, kBarHeight};
}
// マウスが指しているステージ (帯か、その上に並べた物の写真。どちらでもなければ -1)。重なる所は、上に描く後ろの番号の物を先に見る
int StageAt(const UI::Canvas& ui, const std::vector<S::StageView>& stages) {
	for (int i = int(stages.size()) - 1; i >= 0; --i) {
		if (ui.Hover(BarOf(stages[size_t(i)])))
			return i;
		for (const auto& prop : PropsOf(i)) {
			const float w = prop.height * prop.sprite->aspect;
			if (ui.Hover({prop.cx - w * .5f, kBarTop - prop.height, w, prop.height}))
				return i;
		}
	}
	return -1;
}
// 部屋の始め方の札 (0 チュートリアルあり・1 なし) の場所と、開いてから入力を受けるまでの秒
UI::Rect StartCard(int i) {
	return {640 - 440 + float(i) * 460, 262, 420, 262};
}
constexpr float kStartInputDelay = .2f;
// 部屋のステージか (始め方を選んでから出発する)
bool RoomStage(int stage) {
	const auto& stages = Chrono::DevourStages();
	return stage >= 0 && stage < int(stages.size()) && stages[size_t(stage)].map == "room";
}
// "a,b,c" を区切る
std::vector<std::string> SplitList(const std::string& text) {
	std::vector<std::string> out;
	size_t start = 0;
	while (start <= text.size()) {
		const size_t end = text.find(',', start);
		out.push_back(text.substr(start, end == std::string::npos ? std::string::npos : end - start));
		if (end == std::string::npos)
			break;
		start = end + 1;
	}
	return out;
}
// スライムが座る大きさ (記録が無ければ開始の大きさ)。ステージの帯の中に収めるので、選んだステージへ必ず移動する
float SlimeCm(const S::StageView& stage) {
	return std::clamp(stage.played ? stage.bestCm : stage.startCm, stage.startCm, stage.lastCm);
}
} // namespace

// 破棄: 特に後片付けは無い
SelectScene::~SelectScene() {}

// 初期化: BGM・ポストエフェクト・保存した記録
void SelectScene::Initialize(Engine::WindowDX* dx, const Engine::SceneParameters& params) {
	(void)params;
	dx_ = dx;
	Music::Play(Music::Select);
	renderer_ = Engine::Renderer::GetInstance();
	if (renderer_) {
		// 前のシーンで使ったポストエフェクトの効果を全部切る
		auto pp = renderer_->GetPostProcessParams();
		pp.noiseStrength = 0.0f;
		pp.distortion = 0.0f;
		pp.chromaShift = 0.0f;
		pp.vignette = 0.0f;
		pp.scanline = 0.0f;
		pp.san = 0.0f;
		renderer_->SetPostProcessParams(pp);
		renderer_->SetPostEffect("Default");
	}
	// 前回のステージから始める。未解放のステージは選ばない
	stages_ = S::LoadStages(&selected_);
	if (!stages_[size_t(selected_)].unlocked)
		selected_ = 0;
	PreloadStageMusic(selected_);
	slimeX_ = (std::max)(36.f, S::TapeX(SlimeCm(stages_[size_t(selected_)])));
	slimeWidth_ = selected_ ? 260.f : 140.f;
	S::PreloadSlime(renderer_);
	age_ = S::SkipIntro() ? 9.f : 0.f;
	lastTime_ = std::chrono::steady_clock::now();
	// マウスで操作するのでカーソルを表示する
	Engine::WindowDX::SetCursorVisible(true);
	// 確認用 (--select-start-choice): 部屋を選んで、始め方の札を開いた画面から始める (--ui-smoke の撮影と一緒に使う)
	if (wcsstr(GetCommandLineW(), L"--select-start-choice") && RoomStage(0)) {
		selected_ = 0;
		Confirm();
		startAge_ = age_;
		startLift_[size_t(startChoice_)] = 1;
	}
}

// 選んだステージの曲を裏で展開しておく (ステージの読み込み中に MP3 の展開を待たない)
void SelectScene::PreloadStageMusic(int stage) {
	const auto& stages = Chrono::DevourStages();
	if (stage >= 0 && stage < int(stages.size()))
		Music::Preload(Music::TrackFromName(stages[size_t(stage)].music));
}

// 選んでいるステージへ出発する。本編は保存したステージ番号を読んで始まる
void SelectScene::Confirm() {
	if (!stages_[size_t(selected_)].unlocked) {
		shake_ = .4f;
		UI::PlayUISound(UI::UISound::Back);
		return;
	}
	// 部屋は、始め方 (チュートリアルあり / なし) を選ぶ札を出してから出発する。
	// 最初に選んでいる札: まだ部屋を遊んでいなければ「あり」。遊んだことがあれば、この起動で前に選んだ方 (初めてなら「なし」)
	// (デバッグ実験室へ行くときは、チュートリアルを使わないので選ばない)
	if (RoomStage(selected_) && startChoice_ < 0 && !Chrono::DebugLab().active) {
		static bool chosenBefore = false;
		const bool played = stages_[size_t(selected_)].played;
		startChoice_ = !played ? 0 : chosenBefore && Chrono::ChosenRoomStart() == Chrono::RoomStart::Full ? 0 : 1;
		chosenBefore = true;
		startAge_ = 0;
		startLift_ = {};
		choiceShown_ = -1;
		startChosen_ = false;
		UI::PlayUISound(UI::UISound::Confirm);
		Engine::Input::GetInstance()->LatchPad();
		return;
	}
	Leave();
}

void SelectScene::Select(int stage) {
	if (stage == selected_)
		return;
	selected_ = stage;
	UI::PlayUISound(UI::UISound::Move);
}

void SelectScene::TrackMouse(const UI::Canvas& ui) {
	const auto pointer = ui.Pointer();
	mouseMoved_ =
	    !UI::UsingPad() && mouseX_ >= 0 && std::abs(pointer[0] - mouseX_) + std::abs(pointer[1] - mouseY_) > .5f;
	mouseX_ = pointer[0];
	mouseY_ = pointer[1];
}

void SelectScene::Leave() {
	UI::PlayUISound(UI::UISound::Confirm);
	Engine::Input::GetInstance()->LatchPad();
	S::SaveStage(selected_);
	PreloadStageMusic(selected_);
	leaving_ = 0;
}

// 部屋の始め方の札: ←→ (↑↓) で選ぶ・Enter / A で決める・Esc / B でステージ選びへ戻る。マウスは乗せて選び、押して決める
void SelectScene::UpdateStartChoice() {
	if (startAge_ < kStartInputDelay)
		return;
	UI::Canvas ui(renderer_);
	if (UI::BackPressed() || ui.MouseClick(startBack_)) {
		startChoice_ = -1;
		Engine::Input::GetInstance()->LatchPad();
		return;
	}
	const bool move = UI::Pressed(DIK_RIGHT) || UI::Pressed(DIK_LEFT) || UI::Pressed(DIK_A) || UI::Pressed(DIK_D) ||
	                  UI::Pressed(DIK_UP) || UI::Pressed(DIK_DOWN) ||
	                  UI::PadPressed(
	                      XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_DPAD_RIGHT | XINPUT_GAMEPAD_DPAD_UP |
	                      XINPUT_GAMEPAD_DPAD_DOWN | Engine::Input::kPadLsLeft | Engine::Input::kPadLsRight);
	if (move) {
		startChoice_ = 1 - startChoice_;
		UI::PlayUISound(UI::UISound::Move);
	}
	auto choose = [&](int i) {
		startChoice_ = i;
		startChosen_ = true;
		Chrono::ChosenRoomStart() = i == 0 ? Chrono::RoomStart::Full : Chrono::RoomStart::Skip;
		Leave();
	};
	for (int i = 0; i < 2; ++i) {
		if (mouseMoved_ && ui.Hover(StartCard(i)) && startChoice_ != i) {
			startChoice_ = i;
			UI::PlayUISound(UI::UISound::Move);
		}
		if (ui.MouseClick(StartCard(i))) {
			choose(i);
			return;
		}
	}
	if (UI::Pressed(DIK_RETURN) || UI::Pressed(DIK_SPACE) || UI::PadPressed(XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_START))
		choose(startChoice_);
}

// 更新: ステージの選択・出発・タイトルへ戻る
void SelectScene::Update() {
	Engine::WindowDX::SetCursorVisible(true);
	const auto now = std::chrono::steady_clock::now();
	const float dt = (std::min)(.1f, std::chrono::duration<float>(now - lastTime_).count());
	lastTime_ = now;
	age_ += dt;
	shake_ = (std::max)(0.f, shake_ - dt);
	// スライムは選んだステージの記録の位置へ滑っていく
	const float follow = 1 - std::exp(-dt * 9);
	slimeX_ += ((std::max)(36.f, S::TapeX(SlimeCm(stages_[size_t(selected_)]))) - slimeX_) * follow;
	slimeWidth_ += ((selected_ ? 260.f : 140.f) - slimeWidth_) * follow;
	// 始め方の札: 選んでいる札は持ち上がり、選んでいない札は下がる
	if (startChoice_ >= 0) {
		startAge_ += dt;
		if (startChoice_ != choiceShown_) {
			choiceShown_ = startChoice_;
			choiceAge_ = 0;
		} else
			choiceAge_ += dt;
		const float spring = 1 - std::exp(-dt * 14);
		for (int i = 0; i < 2; ++i)
			startLift_[size_t(i)] += ((i == startChoice_ ? 1.f : 0.f) - startLift_[size_t(i)]) * spring;
	}
	if (leaving_ >= 0) {
		leaving_ += dt;
		if (leaving_ >= kLeaveTime) {
			Engine::SceneParameters params;
			params.stagePath = Data::MainStagePath();
			Engine::SceneManager::GetInstance()->RequestChange("Game", params);
		}
		return;
	}
#ifndef NDEBUG
	// F1 で評価課題のデモ (Assignment) へ移動する (ステージを増やさずにデモを残すため)
	if (Engine::Input::GetInstance()->Trigger(0x3B)) {
		Engine::SceneManager::GetInstance()->RequestChange("Assignment");
		return;
	}
#endif
	UI::Canvas ui(renderer_);
	TrackMouse(ui);
	if (startChoice_ >= 0) {
		UpdateStartChoice();
		return;
	}
	if (UI::BackPressed() || ui.MouseClick(kBack)) {
		Engine::SceneManager::GetInstance()->RequestInstantChange("Title");
		return;
	}
	// 左右でステージを選ぶ
	const int count = int(stages_.size());
	int step = (UI::Pressed(DIK_RIGHT) || UI::Pressed(DIK_D) ||
	                    UI::PadPressed(XINPUT_GAMEPAD_DPAD_RIGHT | Engine::Input::kPadLsRight)
	                ? 1
	                : 0) -
	           (UI::Pressed(DIK_LEFT) || UI::Pressed(DIK_A) ||
	                    UI::PadPressed(XINPUT_GAMEPAD_DPAD_LEFT | Engine::Input::kPadLsLeft)
	                ? 1
	                : 0);
	if (step)
		Select((selected_ + step + count) % count);
	// マウス: ステージの帯か物に乗せて選び、押して決める (始め方の札・タイトル・設定と同じ)
	const int pointed = StageAt(ui, stages_);
	if (pointed >= 0) {
		const bool click = ui.MouseClick({0, 0, 1280, 720});
		if (mouseMoved_ || click)
			Select(pointed);
		if (click) {
			Confirm();
			return;
		}
	}
	if (UI::Pressed(DIK_RETURN) || UI::PadPressed(XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_A) || ui.MouseClick(kDeploy))
		Confirm();
}

// 描画: メニュー画面を描く
void SelectScene::Draw() {
	DrawMenu();
}

// ImGui 用 (この画面では使わない)
void SelectScene::DrawUI() {}

// メニュー画面の描画 (ステージ名と記録・巻尺の上の範囲と物・スライム)
void SelectScene::DrawMenu() {
	if (!renderer_ || stages_.empty())
		return;
	UI::Canvas ui(renderer_);
	S::Backdrop(ui);
	const auto& stage = stages_[size_t(selected_)];
	const float shift = shake_ > 0 ? std::sin(shake_ * 60) * 8 * shake_ / .4f : 0;
	const float enter = S::EaseOut(age_ / .35f), out = leaving_ >= 0 ? 1 - S::EaseIn(leaving_ / kLeaveTime) : 1;
	// ステージ名と記録
	const auto ink = UI::WithAlpha(S::Black, enter);
	ui.Text(UI::Str("select.stage") + " " + std::to_string(selected_ + 1), 48, 22, 30, ink, S::Num);
	ui.Big(stage.name, 48 + shift, 62, 86, ink, S::JpBig, S::JpBigBase);
	const std::string values[4] = {
	    S::TickText(stage.goalCm), stage.played ? S::SizeText(stage.bestCm) : "-", stage.played ? stage.rank : "-",
	    S::Clock(stage.time)};
	const char* labels[4] = {"select.goal", "select.best", "select.rank", "select.time"};
	float x = 48;
	for (int i = 0; i < 4; ++i) {
		ui.Text(UI::Str(labels[i]), x, 172, 18, ink, S::Jp);
		ui.Text(values[i], x, 192, 46, i == 1 ? UI::WithAlpha(S::Red, enter) : ink, S::Num);
		x += (std::max)(ui.Width(values[i], 46, S::Num), ui.Width(UI::Str(labels[i]), 18, S::Jp)) + 34;
	}
	// 操作の案内
	S::Hint(ui, "keyboard_enter", "xbox_button_a", UI::Str("select.deploy"), 822, 40);
	S::Hint(ui, "keyboard_arrows_horizontal", "xbox_dpad", UI::Str("select.choose"), 958, 40);
	S::Hint(ui, "keyboard_escape", "xbox_button_b", UI::Str("select.back"), 1112, 40);
	// ステージごとの物: 選んでいれば本物、未解放なら形だけ、それ以外は薄く
	for (int i = 0; i < int(stages_.size()); ++i) {
		const bool chosen = i == selected_, open = stages_[size_t(i)].unlocked;
		for (const auto& prop : PropsOf(i)) {
			const float land = S::EaseOut((age_ - .1f - prop.cx * .0002f) / .3f), base = kBarTop - (1 - land) * -40;
			if (open)
				S::Prop(ui, *prop.sprite, prop.cx, base, prop.height, (chosen ? 1 : .55f) * land);
			else
				S::PropShape(ui, *prop.sprite, prop.cx, base, prop.height, UI::WithAlpha(S::Silhouette, land));
		}
	}
	// スライム: 記録の目盛りの上に座る
	S::Slime(
	    ui, slimeX_, kBarTop - (leaving_ >= 0 ? std::sin(S::Clamp01(leaving_ / kLeaveTime) * 3.14159f) * 90 : 0),
	    slimeWidth_, leaving_ >= 0);
	// ステージの帯: 左から伸びる
	for (int i = 0; i < int(stages_.size()); ++i) {
		const auto& item = stages_[size_t(i)];
		const bool chosen = i == selected_;
		UI::Rect bar = BarOf(item);
		bar.w *= S::EaseOut((age_ - .1f) / .4f);
		if (chosen)
			bar.x += shift;
		ui.Fill(bar, chosen ? S::Black : UI::WithAlpha(S::Black, .14f));
		std::string label = std::to_string(i + 1) + " " + item.name;
		if (!item.unlocked)
			label += "  " + stages_[size_t(i - 1)].name + UI::Str("select.unlockMiddle") +
			         S::TickText(stages_[size_t(i - 1)].goalCm) + UI::Str("select.unlockTail");
		if (age_ > .4f)
			ui.TextMid(label, bar.x + 12, bar.y + bar.h * .5f, 22, chosen ? S::Yellow : S::Black, S::Jp);
	}
	// 巻尺: 選んだステージの目標を赤くする。未解放を決定すると解放の目標が点滅する
	const float locked = selected_ > 0 && !stage.unlocked ? stages_[size_t(selected_ - 1)].goalCm : stage.goalCm;
	const bool flash = shake_ <= 0 || std::fmod(shake_, .12f) > .06f;
	S::Tape(ui, {{5}, {locked, flash}, {30}, {100}, {500}, {2200}}, S::TapeTop, out);
	// タイトルでスライムが画面を埋めた続きから、緑が引いて始まる
	if (age_ < .25f)
		ui.Clear(UI::WithAlpha(S::SlimeFill, 1 - age_ / .25f));
	// (出発の終わりにはもう描かない: 重ねる列は画面の切り替えの幕より上に描かれるので、残すと幕に透けて見える)
	if (startChoice_ >= 0 && (leaving_ < 0 || leaving_ < kLeaveTime))
		DrawStartChoice(ui);
}

// 部屋の始め方の札: 画面を暗くし、2 枚の札が下から弾んで出る。選んでいる札は黄色で持ち上がり、上にスライムが乗って跳ねる。
// 流れの札は左から順に光る。決めると、もう 1 枚は下へ落ち、札も文字も全部が出発の間に薄くなって消える
void SelectScene::DrawStartChoice(UI::Canvas&) {
	// (ステージ選びの文字の上に重ねる)
	UI::Coach::OnTop top(renderer_);
	const float t = startAge_, fade = S::Clamp01(t / .2f);
	const float leave = leaving_ >= 0 ? S::Clamp01(leaving_ / kLeaveTime) : 0.f;
	// 出発の間は、暗い幕・札・文字を同じ割合で薄くする (文字だけ残らないよう、全部をこの描き先で描く)
	UI::Canvas ui(renderer_, Engine::WindowDX::kW, Engine::WindowDX::kH, 1 - S::EaseOut(leave / .8f));
	ui.Fill({-400, -400, 2080, 1520}, {0, 0, 0, .58f * fade});
	// 見出し: ステージの名前と問い
	{
		const std::string head = stages_[size_t(selected_)].name + "   " + UI::Str("select.startHead");
		const float drop = 1 - S::Overshoot(t / .3f), w = ui.Width(head, 40, S::Jp) + 56;
		S::Plate(ui, {640 - w * .5f, 118 - 30 * drop, w, 64}, S::Yellow, 3, 6);
		ui.TextMid(head, 640 - w * .5f + 28, 150 - 30 * drop, 40, S::Black, S::Jp);
	}
	// ステージ選択の選択肢 1 つの文 (ui_text.json のキー)
	struct Option {
		const char *title, *where, *text1, *text2, *steps;
	};
	static constexpr Option options[2] = {
	    {"select.fullTitle", "select.fullWhere", "select.fullText1", "select.fullText2", "select.fullSteps"},
	    {"select.skipTitle", "select.skipWhere", "select.skipText1", "select.skipText2", "select.skipSteps"}};
	for (int i = 0; i < 2; ++i) {
		const auto& o = options[i];
		const bool chosen = i == startChoice_;
		const float pop = S::Overshoot((t - .08f - .09f * float(i)) / .32f), lift = startLift_[size_t(i)];
		if (pop <= 0)
			continue;
		UI::Rect r = StartCard(i);
		// 下から弾んで出る・選ぶと持ち上がる・決めたら選ばなかった札は落ちる
		r.y += 80 * (1 - pop) - 16 * lift + (chosen ? 0.f : 300 * S::EaseIn(leave));
		const Engine::Vector4 fill = chosen ? S::Yellow : S::Cream;
		S::Plate(ui, r, fill, chosen ? 4.f : 3.f, 6 + 6 * lift);
		const Engine::Vector4 ink = chosen ? S::Black : UI::WithAlpha(S::Black, .55f);
		// 見出しの帯
		ui.Fill({r.x, r.y, r.w, 48}, chosen ? S::Black : UI::WithAlpha(S::Black, .7f));
		ui.TextMid(UI::Str(o.title), r.x + 20, r.y + 24, 28, chosen ? S::Yellow : S::White, S::Jp);
		// どこから始めるか (大きく) と説明
		ui.Text(UI::Str(o.where), r.x + 22, r.y + 66, 34, chosen ? S::Red : ink, S::Jp);
		ui.Text(UI::Str(o.text1), r.x + 22, r.y + 122, 18, ink, S::Jp);
		ui.Text(UI::Str(o.text2), r.x + 22, r.y + 148, 18, ink, S::Jp);
		// 流れの札 (チュートリアルありは説明の順、なしはカウントダウンからスタート)。選んでいる札では左から順に光る
		{
			float cx = r.x + 22;
			const float cy = r.y + 210;
			const auto steps = SplitList(UI::Str(o.steps));
			for (size_t k = 0; k < steps.size(); ++k) {
				if (k) {
					ui.Line(cx + 4, cy + 15, cx + 14, cy + 15, 2.5f, ink);
					ui.Line(cx + 10, cy + 10, cx + 15, cy + 15, 2.5f, ink);
					ui.Line(cx + 10, cy + 20, cx + 15, cy + 15, 2.5f, ink);
					cx += 20;
				}
				const float w = ui.Width(steps[k], 16, S::Jp) + 18;
				const bool lit = chosen && std::fmod(choiceAge_ * 1.6f, float(steps.size()) + 1.5f) >= float(k);
				ui.Rounded({cx, cy, w, 30}, lit ? S::Black : UI::WithAlpha(S::Black, .12f), 8);
				ui.TextMid(steps[k], cx + 9, cy + 15, 16, lit ? S::Yellow : ink, S::Jp);
				cx += w;
			}
		}
		// はじめての人におすすめ (チュートリアルありの札。まだ部屋を遊んでいないときだけ)
		if (i == 0 && !stages_[size_t(selected_)].played) {
			const std::string tag = UI::Str("select.firstTime");
			const float tw = ui.Width(tag, 17, S::Jp) + 24, bob = 2 * std::sin(UI::Seconds() * 5);
			S::Plate(ui, {r.x + 16, r.y - 18 + bob, tw, 32}, S::Red, 2, 3);
			ui.TextMid(tag, r.x + 28, r.y - 2 + bob, 17, S::White, S::Jp);
		}
		// 選んでいる札の上の端 (右寄り) にスライムが乗って跳ねる (決めたら大きく跳ぶ)
		if (chosen) {
			const float hop =
			    std::abs(std::sin(UI::Seconds() * 4)) * 10 + (leaving_ >= 0 ? std::sin(leave * 3.14159f) * 70 : 0.f);
			S::Slime(ui, r.x + r.w - 76, r.y + 4 - hop, 104, leaving_ >= 0);
		}
	}
	// 操作の案内
	if (t > .3f && leaving_ < 0) {
		float x = 640 - 270;
		x = S::Hint(ui, "keyboard_enter", "xbox_button_a", UI::Str("select.startGo"), x, 590, S::White) + 40;
		x = S::Hint(ui, "keyboard_arrows_horizontal", "xbox_dpad", UI::Str("select.startPick"), x, 590, S::White) + 40;
		const float end =
		    S::Hint(ui, "keyboard_escape", "xbox_button_b", UI::Str("select.startBack"), x, 590, S::White);
		startBack_ = {x, 586, end - x, 40};
	}
}
// エディタ用 (この画面では追加の項目なし)
void SelectScene::DrawEditor() {}

} // namespace Game
