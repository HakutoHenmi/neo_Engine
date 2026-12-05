// DevourTutorial.cpp
// 吸収モードのチュートリアル (ChronoSystem の一部)。文は Resources/Data/ui_text.json の tutorial、見た目は UI/CoachUI.h。
// 部屋のステージの最初 (ベッドの下) で課題を 1 つずつ出し、クリアしたら次を出す。ここまでは制限時間を進めず、時計も出さない。
//   1. 動かし方と視点: 上の中央のメモに操作を書き、できた課題には線を引いて消す
//   2. 巻尺の見方: ゲーム全体を止め、巻尺の所へ明るい窓を縮めて説明する (クリック / A で次へ)
//   3. 段差の大きさまで育つ: 目標の大きさと今の大きさを出す
//   4. 段差の上り方: 収納ケースへ進み続けると跳び越えられる
// ベッドの下を出たら、操作を止めて
//   目標の発表: このあとのチャレンジと、壊しやすいおすすめの能力の物 (クリック / A で次へ)
//   ステージの紹介: 子ども部屋・奥の和室・スタートの収納ケースをカメラで見せる (クリック / A でとばせる)
// その後、収納ケースの上から「スタート！」で時間が動き出す。しばらく自由に吸収させてから (目標の大きさに届いたか、30 秒たったら)
//   時間のヒント: ゲームを止めて「吸収と積み木を壊す時間は同じ時計」「長押しで武器づくりへ進める」を伝える (一度だけ)
// 坂の町はベッドの下の課題が無いので、最初から目標の発表・ステージの紹介・カウントダウン・時間のヒントを出す。
// 一度だけ出す説明 (時間のヒント・武器づくり・強化・積み木クラッシャー) は、見たら保存して次からは出さない
// (--tutorial-hints で、見たものも毎回出す)。操作のキーはキーボードとパッドで出し分ける。規則 (ベッドの下の範囲) は RoomRules.h。
#include "ChronoSystemInternal.h"
#include "../Chrono/RoomRules.h"
#include "../Chrono/SlopeTownRules.h"
#include "../Data/Collection.h"
#include "../UI/CoachUI.h"
#include "../UI/ScaleUI.h"

namespace Game {
namespace {
// 1 つ目の課題: 動かす距離と、視点を回す量 (ラジアン)
constexpr float kTutorialMove = 25, kTutorialLook = 1.5f;
// 課題をクリアしてから次を出すまでの時間・最後の「スタート」を出す時間
constexpr float kTutorialClear = 1.1f, kTutorialStart = 1.8f;
// 説明のページを進められるまでの秒 (次へ進む操作が出る時間と同じ)
constexpr float kTutorialPageMin = UI::Coach::NextDelay;
// 巻尺の見方のページの数・時間のヒントのページの数
constexpr int kTutorialPages = 2, kTimeHintPages = 2;
// チュートリアルの後の段の番号: 目標の発表・ステージの紹介・カウントダウン (3・2・1)・スタートの知らせ・自由に吸収・時間のヒント
constexpr int kStepBriefing = 4, kStepTour = 5, kStepCountdown = 6, kStepStart = 7, kStepFree = 8, kStepTimeHint = 9;
// 時間のヒントを出す時: 目標の大きさに届いて、ランクの知らせが消えたら。届かなくても、自由に吸収して kTimeHintAfter 秒か、
// 自動で移るまで kTimeHintLate 秒になったら
constexpr float kTimeHintAfter = 30, kTimeHintLate = 35;
// カウントダウンの数字の数 (1 つ 1 秒)
constexpr int kCountdownFrom = 3;
// 目標の発表: 押さなくても進む時間 (tests の --slime-life-room-intro はこの秒で撮る時刻を決めている)
constexpr float kBriefingAuto = 8;
// ステージの紹介のカット (始まりの時刻)・全体の長さ・カットの切り替えの暗転・とばせるまでの時間
constexpr float kTourCuts[] = {0, 2.9f, 5.6f}, kTourEnd = 8.4f, kTourFade = .35f, kTourSkipMin = .5f;
constexpr const char* kTourNames[] = {"子ども部屋", "奥の和室", "ここからスタート"};
constexpr const char* kTownTourNames[] = {"線路の谷と商店街", "神社の山", "ここからスタート"};
// 坂の町の紹介のカメラ (メートル): 地面からの高さの最小と、スタートの体へ寄るカットの前の距離・高さ (始め → 終わり)
constexpr float kTownShotClear = 2, kTownStartFront[] = {11, 7}, kTownStartRise[] = {3.4f, 2.2f},
                kTownStartSide[] = {2.5f, 0};
// 武器づくりへ移る長押しのキー (成長の HUD の札と同じ)
const UI::Scale::InputKey kKeyChallenge{"keyboard_enter", "xbox_button_y"};
// 文 (ui_text.json の tutorial)
const std::string& Tx(const char* key) {
	return Data::Text("ui_text.json", std::string("tutorial.") + key);
}
// 説明を進める入力 (クリック・A・Enter・Space)
bool TutorialAdvanceHeld() {
	return Controls::Key(VK_LBUTTON) || Controls::Key(VK_RETURN) || Controls::Key(VK_SPACE) ||
	       Controls::Pad(XINPUT_GAMEPAD_A);
}
// 今のカットの番号と、カットの中での進み (0〜1)
int TourShot(float age) {
	int shot = 0;
	for (int i = 1; i < 3; ++i)
		if (age >= kTourCuts[i])
			shot = i;
	return shot;
}
float TourProgress(float age, int shot) {
	const float end = shot < 2 ? kTourCuts[shot + 1] : kTourEnd;
	return std::clamp((age - kTourCuts[shot]) / (end - kTourCuts[shot]), 0.f, 1.f);
}
// カットの切り替えと終わりの暗転の濃さ
float TourBlack(float age) {
	float black = 0;
	for (float cut : {kTourCuts[1], kTourCuts[2], kTourEnd})
		black = std::max(black, 1 - std::abs(age - cut) / kTourFade);
	return std::clamp(black, 0.f, 1.f);
}
// 収納ケースの上の、スタートの位置 (ケースの真ん中の上)
Vec StartCaseTop() {
	return {(Chrono::RoomExitX0 - 60) * .5f, Chrono::RoomCaseHeight, -186};
}
// 坂の町のステージか (チュートリアルを飛ばして、目標の発表から始める)
bool TownStage(const Chrono::DevourStage& stage) {
	return stage.map == "slope";
}
// 確認用 (--tutorial-page=N): 説明を N ページ目から開く (画面を撮って見た目を確かめる)
int DebugTutorialPage() {
	const wchar_t* at = wcsstr(GetCommandLineW(), L"--tutorial-page=");
	return at ? std::max(0, _wtoi(at + 16)) : 0;
}
// おすすめの能力の物の絵: 能力ごとに、その能力を持つ図鑑の最初の物 (部屋の物が先に並んでいる)
std::vector<UI::Coach::Icon> RecommendIcons(const Chrono::ChallengeInfo& info) {
	std::vector<UI::Coach::Icon> out;
	for (const auto& key : info.recommend) {
		const BattleAction want = BattleActionOf(key, "");
		for (const auto& entry : Collection::Entries())
			if (BattleActionOf(entry.action, entry.battle) == want) {
				out.push_back({Collection::ImagePath(entry), BattleActionName(want)});
				break;
			}
	}
	return out;
}
} // namespace

// ---- 一度だけ出す説明 ----
bool ChronoSystem::TutorialHintWanted(int hint) const {
	// (--tutorial-hints は、見たものも、自動で遊ぶ確認 (--devour-battle-auto) の中でも出す)
	static const bool force = wcsstr(GetCommandLineW(), L"--tutorial-hints") != nullptr,
	                  off = !force && (wcsstr(GetCommandLineW(), L"--devour-no-tutorial") != nullptr ||
	                                   wcsstr(GetCommandLineW(), L"--devour-battle-auto") != nullptr ||
	                                   wcsstr(GetCommandLineW(), L"--slime-life-smoke") != nullptr);
	if (off || slimePlayerDemo_ || (diagnostic_ && !force) || Chrono::DebugLab().active)
		return false;
	// このプレイで一度出した説明は、もう出さない
	if ((tutorialShownRun_ & hint) != 0)
		return false;
	// 部屋はステージ選択で選んだ始め方で決める: チュートリアルありなら前に見た説明も全部出し、なしなら出さない
	if (!force && CurrentDevourStage().map == "room")
		return Chrono::ChosenRoomStart() == Chrono::RoomStart::Full;
	return force || (tutorialSeen_ & hint) == 0;
}
void ChronoSystem::MarkTutorialHint(int hint) {
	if ((tutorialSeen_ & hint) != 0)
		return;
	tutorialSeen_ |= hint;
	SaveSlimeLab();
}
void ChronoSystem::OpenCoach(int hint) {
	coach_ = {};
	coach_.hint = hint;
	tutorialShownRun_ |= hint;
	coach_.page = DebugTutorialPage();
	PlayDevourSound(devourSounds_.note, .4f, 1.1f);
}
bool ChronoSystem::TickCoach(float dt, int pages, bool pressed) {
	auto& c = coach_;
	c.age += dt;
	c.total += dt;
	if (!pressed || c.age < kTutorialPageMin)
		return false;
	c.age = 0;
	if (++c.page < pages) {
		PlayDevourSound(devourSounds_.note, .3f, 1.2f);
		return false;
	}
	MarkTutorialHint(c.hint);
	c = {};
	PlayDevourSound(devourSounds_.rankUp, .35f, 1.3f);
	return true;
}

// 積み木クラッシャーの最初の説明: 上の真ん中のスコアへ窓を縮め、遊び方と撃ち方を札で伝える
void ChronoSystem::DrawBlocksCoach(GameContext& ctx) const {
	namespace S = UI::Scale;
	namespace C = UI::Coach;
	if (coach_.hint != HintBlocks)
		return;
	UI::Coach::OnTop top(ctx.renderer);
	UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
	const auto& b = battle_;
	C::Card card;
	card.head = ChallengeOf(b.challenge).name;
	card.body = Tx("blocks");
	card.subs = {Tx("blocksCombo"), Tx("blocksGold"), Tx("blocksFall")};
	card.keys = {{S::KeyMorph, Tx("blocksFire")}};
	card.foot = {C::Put(Tx("blocksTime"), "time", "*" + S::Clock(std::max(0.f, b.time - b.clock)) + "*")};
	card.next = Tx("begin");
	C::Page page;
	page.focused = true;
	// (スコアの札とその下の自己ベスト: DrawDevourBattleUI と同じ所。スコアが 0 の間は一番狭い幅)
	page.to = {640 - 110, 24, 220, 122};
	page.age = coach_.age;
	page.total = coach_.total;
	C::Present(ui, card, page, UI::UsingPad());
}

// 部屋のステージをベッドの下から始めたときだけ、チュートリアルを始める
void ChronoSystem::StartDevourTutorial() {
	devourTutorial_ = {};
	tutorialShownRun_ = 0;
	const auto& stage = CurrentDevourStage();
	// 確認用: --devour-no-tutorial ではチュートリアルも始まりの演出もしない (すぐ時間が進む)
	if (wcsstr(GetCommandLineW(), L"--devour-no-tutorial") || Chrono::DebugLab().active)
		return;
	// 確認用: --devour-tutorial-from-brief ではベッドの下の課題を飛ばし、目標の発表から始める (坂の町と同じ)
	if (devour_ && (TownStage(stage) || wcsstr(GetCommandLineW(), L"--devour-tutorial-from-brief"))) {
		devourTutorial_.step = kStepBriefing;
		devourTutorial_.started = false;
		return;
	}
	if (!devour_ || stage.map != "room" || stage.gates.empty() || !Chrono::RoomUnderBed(stage.spawn + V{0, 1, 0}))
		return;
	// 確認用 (--room-start-skip): ステージ選択を通らずに「チュートリアルなし」で始める
	if (wcsstr(GetCommandLineW(), L"--room-start-skip"))
		Chrono::ChosenRoomStart() = Chrono::RoomStart::Skip;
	// チュートリアルなしを選んだら、ベッドの下・目標の発表・ステージの紹介を飛ばし、収納ケースの上でカウントダウンから始める
	if (Chrono::ChosenRoomStart() == Chrono::RoomStart::Skip && !wcsstr(GetCommandLineW(), L"--tutorial-step=")) {
		devourTutorial_.step = kStepCountdown;
		devourTutorial_.started = false;
		devourTutorial_.placeOnStart = true;
		return;
	}
	devourTutorial_.step = 0;
	devourTutorial_.started = false;
	// 確認用 (--tutorial-step=N): その段から始める (1 巻尺の見方・9 時間のヒントなど。--tutorial-page= でページも)
	if (const wchar_t* at = wcsstr(GetCommandLineW(), L"--tutorial-step=")) {
		devourTutorial_.step = std::clamp(_wtoi(at + 16), 0, kStepTimeHint);
		devourTutorial_.page = DebugTutorialPage();
	}
}
// 段差の大きさ (チュートリアルの目標)
float ChronoSystem::DevourTutorialGoal() const {
	const auto& stage = CurrentDevourStage();
	return stage.gates.empty() ? 0.f : stage.gates.front();
}
// 体を収納ケースの上に置き、部屋の中を向かせる (カメラはその後ろ)
void ChronoSystem::PlaceOnStartCase(entt::registry& r) {
	auto& body = life_.bodies[0];
	const V top = StartCaseTop();
	body.at = {top.x, top.y + 1.25f, top.z};
	body.forward = body.liquidForward = {0, 0, 1};
	yaw_ = 0;
	pitch_ = .3f;
	if (auto* p = r.try_get<Player>(player_))
		p->velocity = {};
	if (auto* t = r.try_get<TransformComponent>(player_))
		t->translate = Write(body.at);
	// カメラの追従と持ち上げは新しい位置からやり直す
	cameraReady_ = false;
	cameraLift_ = 0;
}
// 課題を進める (止めていない間、毎フレーム)。cinematics が false なら目標の発表と紹介を飛ばす
void ChronoSystem::TickDevourTutorial(entt::registry& r, float dt, bool cinematics) {
	auto& t = devourTutorial_;
	if (t.step < 0 || finished_)
		return;
	const auto& body = life_.bodies[0];
	if (!t.started) {
		t.started = true;
		if (t.placeOnStart) {
			t.placeOnStart = false;
			PlaceOnStartCase(r);
		}
		t.last = body.at;
		t.yaw = yaw_;
		t.pitch = pitch_;
	}
	t.age += dt;
	// 坂の町をスクリプトで確認するとき (演出なし) は、発表と紹介を飛ばしてすぐ遊べるようにする
	if (!cinematics && TownStage(CurrentDevourStage()) && t.step >= kStepBriefing && t.step < kStepStart) {
		t.step = -1;
		return;
	}
	// 進める入力 (押した瞬間だけ)。スクリプトの確認 (ControlFrame がある) では実際のマウスとキーを読まない
	// (読むと、確認の実行中に PC を操作したクリックで段が進んでしまう)
	const bool scripted = r.try_get<ControlFrame>(player_) != nullptr;
	const bool held = !scripted && TutorialAdvanceHeld(), pressed = held && !t.previousAdvance;
	t.previousAdvance = held;
	// 押していた入力で、操作が戻った瞬間に変形や吸収が始まらないようにする
	auto consumeInput = [&] {
		life_.previousFire = true;
		life_.previousAbsorb = true;
		life_.chargeLocked = true;
	};
	// ベッドの下を出たら (段差の課題の途中でも) 課題を終え、目標の発表へ
	if (t.step != 1 && t.step < kStepBriefing && !Chrono::RoomUnderBed(body.at)) {
		t.clear = -1;
		PlayDevourSound(devourSounds_.rankTop, .6f);
		if (cinematics) {
			t.step = kStepBriefing;
			t.age = 0;
			t.previousAdvance = held;
		} else {
			t.step = kStepStart;
			t.age = 0;
		}
		return;
	}
	// クリアした課題は少し見せてから次へ
	if (t.clear >= 0) {
		t.clear += dt;
		if (t.clear < kTutorialClear)
			return;
		t.clear = -1;
		t.age = 0;
		++t.step;
		if (t.step == 1) {
			t.page = 0;
			t.pageAge = t.total = 0;
			t.previousAdvance = TutorialAdvanceHeld();
		}
		return;
	}
	switch (t.step) {
	case 0: {
		V d = body.at - t.last;
		d.y = 0;
		t.moved += std::min(3.f, Length(d));
		t.looked += std::abs(std::remainder(yaw_ - t.yaw, 6.2831853f)) + std::abs(pitch_ - t.pitch);
		// (課題ごとに、できた時刻を覚える: メモの線を引く)
		if (t.moveDone < 0 && t.moved >= kTutorialMove) {
			t.moveDone = t.age;
			PlayDevourSound(devourSounds_.note, .35f, 1.25f);
		}
		if (t.lookDone < 0 && t.looked >= kTutorialLook) {
			t.lookDone = t.age;
			PlayDevourSound(devourSounds_.note, .35f, 1.35f);
		}
		if (t.moveDone >= 0 && t.lookDone >= 0) {
			t.clear = 0;
			PlayDevourSound(devourSounds_.rankUp, .45f, 1.3f);
		}
		break;
	}
	case 2:
		if (DevourSizeCm(CurrentDevourStage(), body.mass) + 1e-3f >= DevourTutorialGoal()) {
			t.clear = 0;
			PlayDevourSound(devourSounds_.rankUp, .55f, 1.15f);
		}
		break;
	// 目標の発表を読んだら、体を収納ケースの上へ移してステージの紹介へ (カメラは紹介の構図なので、移すところは見えない)
	case kStepBriefing:
		if ((pressed && t.age >= kTutorialPageMin) || t.age >= kBriefingAuto) {
			t.step = kStepTour;
			t.age = 0;
			if (!TownStage(CurrentDevourStage()))
				PlaceOnStartCase(r);
			PlayDevourSound(devourSounds_.note, .35f, 1.1f);
		}
		break;
	// 紹介が終わるか、とばしたら、暗転から収納ケースの上のいつものカメラへ戻してカウントダウン
	case kStepTour:
		if (t.age >= kTourEnd || (pressed && t.age >= kTourSkipMin)) {
			t.step = kStepCountdown;
			t.age = 0;
			// 坂の町は体を動かさないので、紹介で上書きしたカメラだけ体の後ろからやり直す
			if (TownStage(CurrentDevourStage())) {
				cameraReady_ = false;
				cameraLift_ = 0;
			}
		}
		break;
	// 3・2・1 (数字が変わるたびに音を鳴らす)。終わったら「スタート！」で時間と操作が動き出す
	case kStepCountdown: {
		const float before = t.age - dt - kTourFade, now = t.age - kTourFade;
		if (now >= 0 && (before < 0 || std::floor(before) != std::floor(now)) && now < float(kCountdownFrom))
			PlayDevourSound(devourSounds_.note, .5f, 1.f + .08f * std::floor(now));
		if (now >= float(kCountdownFrom)) {
			t.step = kStepStart;
			t.age = 0;
			consumeInput();
			PlayDevourSound(devourSounds_.rankUp, .6f, 1.25f);
		}
		break;
	}
	// 「スタート！」を出したら自由に吸収させる。時間のヒントをもう見ていれば、チュートリアルはここで終わり
	case kStepStart:
		if (t.age >= kTutorialStart) {
			const bool hint = cinematics && !scripted && BattleEnabled() && TutorialHintWanted(HintTime);
			t.step = hint ? kStepFree : -1;
			t.age = 0;
		}
		t.clear = -1;
		break;
	// 自由に吸収: 目標の大きさに届いたら (ランクの知らせが消えてから)、または時間がたったら時間のヒントを出す
	case kStepFree: {
		const auto& stage = CurrentDevourStage();
		const bool reached = !stage.goals.empty() && DevourSizeCm(stage, body.mass) >= stage.goals.front();
		if ((reached && devourClock_.flash <= 0) || t.age >= kTimeHintAfter ||
		    devourClock_.left <= ChallengeAutoAt + kTimeHintLate) {
			t.step = kStepTimeHint;
			tutorialShownRun_ |= HintTime;
			t.page = 0;
			t.pageAge = t.total = 0;
			t.previousAdvance = TutorialAdvanceHeld();
			PlayDevourSound(devourSounds_.note, .45f, 1.05f);
		}
		break;
	}
	}
	t.last = body.at;
	t.yaw = yaw_;
	t.pitch = pitch_;
}
// ステージの紹介のカメラ: いつものカメラ (InkCamera) を計算した後に、紹介の構図で上書きする
void ChronoSystem::DevourTourCamera(GameContext& ctx) {
	const auto& t = devourTutorial_;
	if (t.step != kStepTour || finished_)
		return;
	const int shot = TourShot(t.age);
	const float u = ShotEase(TourProgress(t.age, shot), 0, 1);
	const V start = StartCaseTop();
	Chrono::CinematicPose pose;
	if (TownStage(CurrentDevourStage())) {
		const float m = Chrono::SlopeData().unit;
		// 地面の上の点 (メートル)。カメラは地面や段にめり込まないよう持ち上げる
		auto ground = [&](float x, float z, float rise) {
			V p{x * m, 0, z * m};
			p.y = Chrono::SlopeGround(p) + rise * m;
			return p;
		};
		auto clear = [&](V p) {
			p.y = std::max(p.y, Chrono::SlopeCameraFloor(p) + kTownShotClear * m);
			return p;
		};
		if (shot == 0) {
			// 線路の谷: 電車の線路の上から、商店街の坂を見上げながら横へ流す
			pose = Chrono::AimShot(clear(ground(55 - 45 * u, -128, 26 - 4 * u)), ground(-5, -60, 0), 1.f);
		} else if (shot == 1) {
			// 神社の山: 坂の住宅街の上から、鳥居と本殿のある山の上を見上げる
			pose = Chrono::AimShot(clear(ground(-30 - 12 * u, 52 + 8 * u, 20 - 4 * u)), ground(-78, 100, 4), .95f);
		} else {
			// スタートの体: 体の前の低い所から寄る
			const auto& body = life_.bodies[0];
			V forward = body.forward;
			forward.y = 0;
			forward = Length(forward) > .01f ? Unit(forward) : V{0, 0, 1};
			const V side{forward.z, 0, -forward.x};
			const auto mix = [&](const float(&v)[2]) { return (v[0] + (v[1] - v[0]) * u) * m; };
			const V at = clear(
			    body.at + forward * mix(kTownStartFront) + side * mix(kTownStartSide) + V{0, mix(kTownStartRise), 0});
			pose = Chrono::AimShot(at, body.at + V{0, .3f * m, 0}, .8f);
		}
	} else if (shot == 0) {
		// 子ども部屋: 本棚の側の高い所から、ベッドと机の方を見渡しながら横へ流す
		pose = Chrono::AimShot(V{250 - 70 * u, 215 - 25 * u, 10 - 30 * u}, V{-40, 0, -150}, 1.05f);
	} else if (shot == 1) {
		// 奥の和室: 和室の奥の角から、畳と入口の方を見渡す
		pose = Chrono::AimShot(V{-255 + 55 * u, 170 - 20 * u, 280}, V{60, 0, 140}, 1.f);
	} else {
		// スタートの収納ケース: 部屋の側の低い所から、ケースの上の体へ寄る (ベッドの板の下を通して見る)
		pose = Chrono::AimShot(V{start.x + 14 - 14 * u, 20 - 5 * u, start.z + 62 - 24 * u}, start + V{0, 2, 0}, .8f);
	}
	ctx.camera->StopShake();
	ctx.camera->SetHandheld(0);
	ctx.camera->SetPosition(Write(pose.at));
	ctx.camera->SetRotation(Write(pose.rotation));
	ctx.camera->SetProjection(pose.fov, ctx.viewportSize.x / std::max(1.f, ctx.viewportSize.y), LifeCameraNear, 2000);
}
// 巻尺の見方と時間のヒントの間はゲーム全体を止める。止めているフレームは true
bool ChronoSystem::TickDevourTutorialPause(float dt) {
	auto& t = devourTutorial_;
	if (!((t.step == 1 && t.clear < 0) || t.step == kStepTimeHint))
		return false;
	t.age += dt;
	t.pageAge += dt;
	t.total += dt;
	const bool held = TutorialAdvanceHeld(), pressed = held && !t.previousAdvance;
	t.previousAdvance = held;
	const int pages = t.step == 1 ? kTutorialPages : kTimeHintPages;
	if (pressed && t.pageAge >= kTutorialPageMin) {
		t.age = 0;
		t.pageAge = 0;
		if (++t.page >= pages) {
			if (t.step == 1) {
				t.step = 2;
				t.page = 0;
			} else {
				// 時間のヒントは一度だけ。閉じた Enter の押し続けで武器づくりへ移らないようにする
				t.step = -1;
				MarkTutorialHint(HintTime);
				challengeHoldBlocked_ = true;
				PlayDevourSound(devourSounds_.rankUp, .35f, 1.3f);
			}
			// 進めたクリックで変形や吸収が始まらないようにする
			life_.previousFire = true;
			life_.previousAbsorb = true;
			life_.chargeLocked = true;
			return false;
		}
		PlayDevourSound(devourSounds_.note, .3f, 1.2f);
	}
	return true;
}
// 上の中央の課題のメモと、止めて読ませる説明
void ChronoSystem::DrawDevourTutorial(GameContext& ctx) {
	const auto& t = devourTutorial_;
	if (t.step < 0 || t.step == kStepFree || finished_)
		return;
	UI::Coach::OnTop top(ctx.renderer);
	UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
	namespace S = UI::Scale;
	namespace C = UI::Coach;
	const bool pad = UI::UsingPad();
	const auto& stage = CurrentDevourStage();
	const float cm = DevourSizeCm(stage, life_.bodies[0].mass), goal = DevourTutorialGoal();
	const Engine::Vector4 black = S::Black, cream = S::Cream, yellow = S::Yellow, red = S::Red, white = S::White;
	const std::string goalText = DevourSizeText(goal);
	const auto& info = ChallengeOf(challenge_);
	// 印 (✓): 書体に頼らず線で描く
	auto check = [&](float x, float y, float s, Engine::Vector4 c) {
		ui.Line(x, y + s * .5f, x + s * .38f, y + s * .88f, s * .2f, c);
		ui.Line(x + s * .38f, y + s * .88f, x + s, y + s * .1f, s * .2f, c);
	};
	// マスキングテープ (メモの上の端に斜めに貼る)
	auto tape = [&](UI::Rect b) {
		const Engine::Vector4 c = UI::WithAlpha(Engine::Vector4{.98f, .9f, .55f, 1}, .82f);
		ui.Line(b.x - 14, b.y + 10, b.x + 34, b.y - 12, 18, c);
		ui.Line(b.x + b.w - 34, b.y - 12, b.x + b.w + 14, b.y + 10, 18, c);
	};
	// やることのメモ: 見出し (やってみよう n/3) と本文、その下に操作の行。clear はできたときの弾み
	auto memo = [&](const std::string& head, const std::string& text, float rows, float clear) {
		const float w = std::max(470.f, C::RichWidth(ui, text, 28) + 56), h = 94 + rows * 50, x = 640 - w * .5f,
		            y = S::HudMargin + 8 + (clear > 0 ? -6 * std::sin(std::min(1.f, clear * 4) * 3.1415927f) : 0.f);
		S::Plate(ui, {x, y, w, h}, clear > 0 ? yellow : cream);
		ui.Fill({x, y, w, 34}, black);
		tape({x, y, w, h});
		ui.TextMid(head, x + 16, y + 17, 22, yellow, S::Jp);
		C::Rich(ui, text, x + 20, y + 44, 28);
		if (clear > 0)
			check(x + w - 40 - 18, y + 44, 40, red);
		return UI::Rect{x, y, w, h};
	};
	// メモの 1 行: キーの絵と操作の名前。できたら、名前の上に赤ペンの線を左から引いて消す (少し斜め・2 回なぞる)
	auto row = [&](UI::Rect box, float y, const S::InputKey& art, const std::string& what, float doneAt) {
		const float x = S::KeyChip(ui, art, box.x + 24, y, 40, pad) + 12;
		ui.TextMid(what, x, y + 20, 26, doneAt >= 0 ? UI::WithAlpha(black, .45f) : black, S::Jp);
		if (doneAt < 0)
			return;
		const float w = ui.Width(what, 26, S::Jp) + 12, u = S::EaseOut((t.age - doneAt) / .28f);
		ui.Line(x - 6, y + 22, x - 6 + w * u, y + 18, 4, red);
		if (u > .6f)
			ui.Line(x - 2, y + 25, x - 2 + w * (u - .6f) / .4f * .96f, y + 23, 3, red);
		if (u >= 1)
			check(x + w + 8, y + 6, 26, red);
	};
	if (t.step == 0) {
		const auto box = memo(Tx("moveHead"), Tx("moveBody"), 2, t.clear >= 0 ? 1.f : 0.f);
		row(box, box.y + 88, S::KeyMove, Tx("move"), t.moveDone);
		row(box, box.y + 138, S::KeyLook, Tx("look"), t.lookDone);
	} else if (t.step == 2) {
		// 育つ間はずっと出ているので、上の中央に細い札 1 本だけにする (視界を広く残す)
		const float w = 430, h = 50, x = 640 - w * .5f, y = S::HudMargin + 8, clear = t.clear >= 0 ? 1.f : 0.f;
		const std::string head = Tx("growHead"),
		                  text = C::Plain(C::Put(Tx(clear > 0 ? "grown" : "grow"), "size", goalText)),
		                  now = DevourSizeText(std::min(cm, goal));
		S::Plate(ui, {x, y, w, h}, clear > 0 ? yellow : cream, 3, 4);
		ui.Fill({x, y, 48, h}, black);
		ui.TextMid(head, x + 9, y + h * .5f, 20, yellow, S::Jp);
		ui.TextMid(text, x + 62, y + h * .5f, 24, black, S::Jp);
		if (clear > 0)
			check(x + w - 40, y + h * .5f - 14, 28, red);
		else
			ui.TextMid(now, x + w - 14 - ui.Width(now, 22, S::Jp), y + h * .5f, 22, black, S::Jp);
		const float start = stage.start, u = std::clamp((cm - start) / std::max(.01f, goal - start), 0.f, 1.f),
		            bx = x + 62, bw = w - 76;
		ui.Fill({bx, y + h - 11, bw, 6}, {0, 0, 0, .18f});
		ui.Fill({bx, y + h - 11, bw * u, 6}, clear > 0 ? red : Engine::Vector4{.45f, .72f, .1f, 1});
	} else if (t.step == 3) {
		const auto box = memo(Tx("stepHead"), Tx("step"), 1, t.clear >= 0 ? 1.f : 0.f);
		const float x = S::KeyChip(ui, S::KeyMove, box.x + 24, box.y + 88, 40, pad) + 12;
		ui.Text(Tx("stepKey"), x, box.y + 95, 26, black, S::Jp);
	} else if (t.step == kStepBriefing) {
		// 目標の発表: このあとのチャレンジと遊び方、壊しやすいおすすめの能力の物を、中央の札で伝える
		C::Card card;
		card.head = "ステージ  " + stage.name;
		card.lead = Tx(TownStage(stage) ? "briefLeadTown" : "briefLeadRoom");
		// (「このあと」だけだと、すぐチャレンジが始まると読めるので、今は飲み込む段だと流れの札で見せる)
		card.body = Tx("briefMain");
		card.bodySize = 38;
		card.flow = {Tx("flowEat"), Tx("flowCraft"), info.name};
		card.flowNow = 0;
		card.flowNowLabel = Tx("flowNow");
		card.subs = {C::Put(C::Put(Tx("briefLast"), "name", "*" + info.name + "*"), "goal", info.goal)};
		card.iconTitle = Tx("briefRecommend");
		card.icons = RecommendIcons(info);
		card.foot = {Tx("briefNote")};
		card.next = Tx("next");
		C::Page page;
		page.age = page.total = t.age;
		C::Present(ui, card, page, pad);
	} else if (t.step == kStepTour) {
		// ステージの紹介: 上下の黒帯・場所の名前・とばす操作。カットの切り替えは暗転でつなぐ
		const float bars = ShotEase(t.age, 0, .4f), shot = float(TourShot(t.age)),
		            local = t.age - kTourCuts[size_t(shot)];
		ui.Fill({-400, -400, 2080, 400 + 70 * bars}, {.01f, .02f, .02f, 1});
		ui.Fill({-400, 720 - 70 * bars, 2080, 800}, {.01f, .02f, .02f, 1});
		const std::string name = (TownStage(stage) ? kTownTourNames : kTourNames)[size_t(shot)];
		const float appear = ShotEase(local, .25f, .6f);
		{
			UI::Canvas label(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
			label.MultiplyAlpha(appear);
			S::Plate(label, {60, 560, label.Width(name, 34, S::Jp) + 48, 56}, yellow);
			label.TextMid(name, 84, 588, 34, black, S::Jp);
		}
		// このあとのチャレンジはずっと右上に出しておく
		const std::string next = C::Plain(C::Put(Tx("briefTour"), "name", info.name));
		ui.Text(next, 1240 - ui.Width(next, 24, S::Jp), 20, 24, yellow, S::Jp);
		if (t.age >= kTourSkipMin) {
			const std::string& skip = Tx("skip");
			const float sx = 1240 - ui.Width(skip, 20, S::Jp);
			S::KeyChip(ui, S::KeyNext, sx - 42, 668, 30, pad);
			ui.Text(skip, sx, 672, 20, white, S::Jp);
		}
		const float dark = TourBlack(t.age);
		if (dark > 0)
			ui.Fill({-400, -400, 2080, 1520}, {0, 0, 0, dark});
	} else if (t.step == kStepCountdown) {
		// 紹介の終わりの暗転から戻し、画面の中央に 3・2・1 を大きく出す (数字ごとにぽんと出て、次の数字の前に縮んで消える)
		const float dark = 1 - std::clamp(t.age / kTourFade, 0.f, 1.f);
		if (dark > 0)
			ui.Fill({-400, -400, 2080, 1520}, {0, 0, 0, dark});
		const float age = t.age - kTourFade;
		if (age < 0)
			return;
		const int number = kCountdownFrom - int(std::floor(age));
		if (number < 1)
			return;
		const float local = age - std::floor(age);
		const float pop = 1 + .35f * (1 - ShotEase(local, 0, .18f)), fade = 1 - ShotEase(local, .75f, 1);
		const float size = 230 * pop;
		// 数字は HUD の大きさの数字と同じ書体 (大きな文字用の解像度)
		const std::string text = std::to_string(number);
		const float w = ui.Width(text, size, S::NumBig);
		ui.MultiplyAlpha(fade);
		// 黒い縁取り (少しずらして重ねる) の上に黄色の数字
		for (int k = 0; k < 8; ++k) {
			const float a = float(k) * .785f;
			ui.Text(text, 640 - w * .5f + std::cos(a) * 8, 250 - size * .5f + std::sin(a) * 8, size, black, S::NumBig);
		}
		ui.Text(text, 640 - w * .5f, 250 - size * .5f, size, yellow, S::NumBig);
	} else if (t.step == kStepStart) {
		// カウントダウンの後、「スタート！」
		const float age = t.age;
		const float pop = std::min(1.f, age * 5), fade = std::clamp((kTutorialStart - age) / .4f, 0.f, 1.f);
		const std::string& text = Tx(TownStage(stage) ? "startTown" : "startRoom");
		const float size = 40 * (.8f + .2f * pop), w = ui.Width(text, size, S::Jp) + 60;
		ui.MultiplyAlpha(fade);
		S::Plate(ui, {640 - w * .5f, 150, w, size * 1.6f}, red);
		ui.TextMid(text, 640 - w * .5f + 30, 150 + size * .8f, size, white, S::Jp);
	} else if (t.step == 1 && t.clear < 0) {
		// 巻尺の見方: ゲームを止めて、説明する所へ窓を縮める (2 ページ目は、大きさの札から目標の旗へ窓が動く)
		auto focus = [&](int page) -> UI::Rect {
			if (page == 0)
				return {8, 604, S::HudReadX - 4, 110};
			const float x = S::HudTapeX(goal, devourHudCm_ > 0 ? devourHudCm_ : cm);
			return {std::clamp(x - 24, S::HudReadX, 1000.f), S::HudTapeTop - 48, 200, S::HudTapeHeight + 44};
		};
		C::Card card;
		card.head = Tx("tapeHead") + "   " + Tx("tapeStep");
		card.page = t.page;
		card.count = kTutorialPages;
		card.body = Tx(t.page == 0 ? "tape1" : "tape2");
		card.subs = {C::Put(Tx(t.page == 0 ? "tape1Sub" : "tape2Sub"), "size", goalText)};
		card.next = Tx(t.page + 1 < kTutorialPages ? "next" : "close");
		C::Page page;
		page.focused = true;
		page.to = focus(t.page);
		page.from = t.page == 0 ? C::Screen : focus(t.page - 1);
		page.age = t.pageAge;
		page.total = t.total;
		page.first = t.page == 0;
		C::Present(ui, card, page, pad);
	} else if (t.step == kStepTimeHint) {
		// 時間のヒント: 1 ページ目は右上の時計、2 ページ目は左上のチャレンジの札 (長押しで移る行) へ窓を動かす
		auto focus = [&](int page) -> UI::Rect {
			if (page == 0) {
				const std::string clock = S::Clock(devourClock_.left), &label = UI::Str("scale.left");
				const float w = ui.Width(clock, 64, S::Num) + ui.Width(label, 22, S::Jp) + 46;
				return {1280 - S::HudMargin - w, S::HudMargin, w, 70};
			}
			// (札の幅は DrawChallengeCard と同じ求め方)
			std::string recommend;
			for (const auto& key : info.recommend)
				recommend += (recommend.empty() ? "" : "・") + std::string(BattleActionName(BattleActionOf(key, "")));
			const std::string tag = "チャレンジ", note = "おすすめ  " + recommend;
			const float w = std::max(
			                    {ui.Width(info.name, 26, S::Jp) + ui.Width(tag, 16, S::Jp) + 44,
			                     ui.Width(info.goal, 18, S::Jp), ui.Width(note, 16, S::Jp), 300.f}) +
			                32;
			return {S::HudMargin, S::HudMargin + 90 + 24, w, 144};
		};
		C::Card card;
		card.head = Tx("timeHead");
		card.page = t.page;
		card.count = kTimeHintPages;
		if (t.page == 0) {
			card.body = Tx("time1");
			card.subs = {Tx("time1Sub")};
			card.next = Tx("next");
		} else {
			card.body = Tx("time2");
			card.subs = {Tx("time2Sub")};
			card.keys = {{kKeyChallenge, "武器づくりへ", Tx("time2Key")}};
			card.next = Tx("close");
		}
		C::Page page;
		page.focused = true;
		page.to = focus(t.page);
		page.from = t.page == 0 ? C::Screen : focus(t.page - 1);
		page.age = t.pageAge;
		page.total = t.total;
		page.first = t.page == 0;
		C::Present(ui, card, page, pad);
	}
}
} // namespace Game
