// DevourTutorial.cpp
// 吸収モードのチュートリアル (ChronoSystem の一部)。文は Resources/Data/ui_text.json の tutorial、見た目は UI/CoachUI.h。
// 部屋のステージの最初 (ベッドの下) は文字を出さず、置き方 (RoomStageSets.cpp) と手応えで進ませる。
// ここまでは制限時間を進めず、時計も出さない。迷ったときだけ印を出す (赤い三角・キラッと光る印・キーの絵)。
//   0. 振り向く: 出口に背を向けて始め、後ろで物の音を鳴らす。6 秒振り向かなければ画面の端に三角を出す。
//      振り向いた目の前の 1 つ目のビー玉を 8 秒飲まなければ、その真上に三角を出す。一度出した三角は飲むまで消さない
//   2. 育つ: 物の道の先に、まだ飲めない積み木 (ぶつかると弾かれるだけで縮まない)。印は出さない。
//      10 秒何も飲まない・小さいまま収納ケースの前に 5 秒いると、近くの飲める物をキラッと光らせる。
//      小さいまま収納ケースへ押すと、巻尺の段差の旗が揺れる (あの旗まで育てば出られる)
//   3. 出る: 8cm になったらすぐ、収納ケースの上に三角を出す (越えるまで消さない)。
//      ケースの前で 8 秒越えられなければ、移動のキーの絵を出す
// ベッドの下を出たら、操作を止めて
//   目標の発表: このあとのチャレンジと、壊しやすいおすすめの能力の物 (クリック / A で次へ)
//   ステージの紹介: 子ども部屋・奥の和室・スタートの収納ケースをカメラで見せる (クリック / A でとばせる)
// その後、収納ケースの上から「スタート！」で時間が動き出す。しばらく自由に吸収させてから (目標の大きさに届いたか、30 秒たったら)
//   時間のヒント (フェーズの札の説明): スタートの少し後にゲームを止め、上の真ん中の今のフェーズの札だけを明るくして伝える (一度だけ)
// 坂の町はベッドの下の課題が無いので、最初から目標の発表・ステージの紹介・カウントダウン・時間のヒントを出す。
// 一度だけ出す説明 (時間のヒント・武器づくり・強化・積み木クラッシャー) は、見たら保存して次からは出さない
// (--tutorial-hints で、見たものも毎回出す)。操作のキーはキーボードとパッドで出し分ける。規則 (ベッドの下の範囲) は RoomRules.h。
#include "SlimeDevourShared.h"
#include "../Chrono/RoomRules.h"
#include "../Chrono/SlopeTownRules.h"
#include "../Data/Collection.h"
#include "../UI/CoachUI.h"
#include "../UI/ScaleUI.h"

namespace Game {
namespace {
// ベッドの下で迷ったときの印を出すまでの秒: 何も飲まない・小さいまま壁や収納ケースの前にいる・8cm でケースの前にいて越えない
// (曲がり角の目印は、壁が開いたらすぐ出す)
constexpr float kHintEat = 10, kHintCaseSmall = 5, kHintCaseReady = 8;
// 曲がった先の 1 つ目の方を向いたとみなす角度の cos
constexpr float kFacingCos = .82f;
// 段の切り替えの間 (ベッドの下は印も文字も無いので短い)・最後の「スタート」を出す時間
constexpr float kTutorialClear = .3f, kTutorialStart = 1.8f;
// 説明のページを進められるまでの秒 (次へ進む操作が出る時間と同じ)
constexpr float kTutorialPageMin = UI::Coach::NextDelay;
// 時間のヒント (フェーズの札の説明) のページの数
constexpr int kTimeHintPages = 1;
// チュートリアルの後の段の番号: 目標の発表・ステージの紹介・カウントダウン (3・2・1)・スタートの知らせ・自由に吸収・時間のヒント
constexpr int kStepBriefing = 4, kStepTour = 5, kStepCountdown = 6, kStepStart = 7, kStepFree = 8, kStepTimeHint = 9;
// フェーズの札の説明を出す時: スタートして自由に吸収し始めてから kTimeHintAfter 秒
constexpr float kTimeHintAfter = 3;
// カウントダウンの数字の数 (1 つ 1 秒)
constexpr int kCountdownFrom = 3;
// 目標の発表: 押さなくても進む時間 (tests の --slime-life-room-intro はこの秒で撮る時刻を決めている)
constexpr float kBriefingAuto = 8;
// 門が開いたときのカメラのカットの長さ
constexpr float kGateCutLength = 2.4f;
// ステージの紹介のカット (始まりの時刻)・全体の長さ・カットの切り替えの暗転・とばせるまでの時間
constexpr float kTourCuts[] = {0, 2.9f, 5.6f}, kTourEnd = 8.4f, kTourFade = .35f, kTourSkipMin = .5f;
constexpr const char* kTourNames[] = {"子ども部屋", "奥の和室", "ここからスタート"};
constexpr const char* kTownTourNames[] = {"線路の谷と商店街", "神社の山", "ここからスタート"};
// 坂の町の紹介のカメラ (メートル): 地面からの高さの最小と、スタートの体へ寄るカットの前の距離・高さ (始め → 終わり)
constexpr float kTownShotClear = 2, kTownStartFront[] = {11, 7}, kTownStartRise[] = {3.4f, 2.2f},
                kTownStartSide[] = {2.5f, 0};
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
	// 確認用 (--tutorial-step=N): その段から始める (2 育つ・3 出る・9 時間のヒントなど。--tutorial-page= でページも)
	if (const wchar_t* at = wcsstr(GetCommandLineW(), L"--tutorial-step=")) {
		devourTutorial_.step = std::clamp(_wtoi(at + 16), 0, kStepTimeHint);
		// (1 は使わない段なので、育つ段から始める)
		if (devourTutorial_.step == 1)
			devourTutorial_.step = 2;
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
	// 曲がり角の壁: チュートリアルの最初の段でなければ開ける。開いたら少しずつ薄くして消す
	if (!roomGateOpen_ && (t.step != 0 || finished_))
		OpenRoomGate(r);
	if (roomGateOpen_ && roomGateFade_ > 0) {
		roomGateFade_ = std::max(0.f, roomGateFade_ - dt * 1.5f);
		if (r.valid(roomGate_)) {
			if (roomGateFade_ > 0)
				r.get<ColorComponent>(roomGate_).color.w = -.5f * roomGateFade_;
			else {
				r.destroy(roomGate_);
				roomGate_ = entt::null;
			}
		}
	}
	if (t.step < 0 || finished_)
		return;
	const auto& body = life_.bodies[0];
	if (!t.started) {
		t.started = true;
		if (t.placeOnStart) {
			t.placeOnStart = false;
			PlaceOnStartCase(r);
		}
		// ベッドの下は、左の通路の奥 (突き当たり) を向いて始める。目の前に物の道がまっすぐ続く
		if (t.step == 0) {
			V ahead = Chrono::RoomTutorialCorner - body.at;
			ahead.y = 0;
			if (Length(ahead) > .01f) {
				ahead = Unit(ahead);
				life_.bodies[0].forward = life_.bodies[0].liquidForward = ahead;
				yaw_ = std::atan2(ahead.x, ahead.z);
				pitch_ = .2f;
				cameraReady_ = false;
				cameraLift_ = 0;
			}
		}
		t.last = body.at;
		t.eaten = life_.absorbed;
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
		t.atCase = 0;
		// (1 は使わない: 0 振り向く → 2 育つ → 3 出る)
		t.step = t.step == 0 ? 2 : t.step + 1;
		return;
	}
	if (t.step >= 0 && t.step <= 3)
		TickUnderBedTutorial(r, dt);
	switch (t.step) {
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
	// 自由に吸収: 少したったら、上の真ん中のフェーズの札の説明を出す
	case kStepFree: {
		if (t.age >= kTimeHintAfter) {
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
}
// ベッドの下 (段 0・2・3): 文字を出さずに進ませる。迷っているかを測って印を出し、収納ケースの手応えを返す
// 曲がり角の壁を開ける: 当たり判定の敷地を部屋の外へ移し、見た目は TickDevourTutorial で薄くして消す
void ChronoSystem::OpenRoomGate(entt::registry&) {
	roomGateOpen_ = true;
	if (roomGateLot_ < stageLots_.size())
		stageLots_[roomGateLot_].foot = {-9000, -9000, -8999, -8999};
}
void ChronoSystem::TickUnderBedTutorial(entt::registry& r, float dt) {
	auto& t = devourTutorial_;
	auto& body = life_.bodies[0];
	const auto& stage = CurrentDevourStage();
	const float mass = body.mass, cm = DevourSizeCm(stage, mass), goal = DevourTutorialGoal(),
	            radius = DevourBodyRadius(mass);
	const bool tooSmall = cm + 1e-3f < goal;
	// 飲んだか
	t.sinceEat += dt;
	if (life_.absorbed > t.eaten) {
		t.eaten = life_.absorbed;
		t.sinceEat = 0;
	}
	// ベッドの下の飲める物のうち、point に一番近い物 (無ければ false)。within より遠い物は選ばない
	auto nearest = [&](V point, float within, V& found) {
		float best = within;
		bool any = false;
		for (const auto& prop : life_.props) {
			if (!prop.active || prop.sealed || prop.orb || prop.visual == 0xffffffffu ||
			    !Chrono::RoomUnderBed(prop.at + V{0, 1, 0}) || !DevourCanCover(mass, prop.radius))
				continue;
			const float d = LifeDistance(V{prop.at.x, 0, prop.at.z}, V{point.x, 0, point.z});
			if (d < best) {
				best = d;
				found = prop.at + V{0, prop.radius * .8f + 1, 0};
				any = true;
			}
		}
		return any;
	};
	auto flatDistance = [](V a, V b) { return LifeDistance(V{a.x, 0, a.z}, V{b.x, 0, b.z}); };
	t.arrow.want = t.sparkle.want = t.key.want = false;
	// 収納ケースの前 (ベッドの下の側)。押して止まっているか (段差ジャンプの押し続けが数えられている)
	const bool atCase =
	    Chrono::RoomUnderBed(body.at) && body.at.x > Chrono::RoomExitX0 - radius * 2 && body.at.z > -192 - radius * 3;
	const bool pushing = atCase && devourStepPush_ > 0;
	t.atCase = atCase ? t.atCase + dt : 0;
	if (t.step == 0 && !roomGateOpen_) {
		// 曲がり角の壁が閉じている間: 通路の物 (仕切りの左) が残っているか
		int left = 0;
		V food{};
		float best = 1e9f;
		for (const auto& prop : life_.props) {
			// (吸い込まれている途中の物 sealed も、飲み終わるまでは残りに数える)
			if (!prop.active || prop.orb || prop.visual == 0xffffffffu || prop.at.x > Chrono::RoomTutorialPartitionX0 ||
			    !Chrono::RoomUnderBed(prop.at + V{0, 1, 0}))
				continue;
			++left;
			const float d = flatDistance(prop.at, body.at);
			if (d < best) {
				best = d;
				food = prop.at + V{0, prop.radius * .8f + 1, 0};
			}
		}
		// 全部飲んだ: 消化の溜めを足し引きして、ちょうど RoomTutorialCornerCm になるようにそろえる (置き方でほぼ届いている端数だけ)
		if (left == 0 && !t.corridorDone) {
			t.corridorDone = true;
			const float want = DevourGoalMass(stage, Chrono::RoomTutorialCornerCm);
			t.cornerFix = want - (body.mass + devourDigest_);
			devourDigest_ += t.cornerFix;
			if (devourDigest_ < 0) {
				body.mass += devourDigest_;
				devourDigest_ = 0;
			}
		}
		// そろったら壁を開ける (開く音)
		if (t.corridorDone && devourDigest_ <= 0 && cm >= Chrono::RoomTutorialCornerCm - 5e-4f) {
			OpenRoomGate(r);
			PlayDevourSound(devourSounds_.rankUp, .55f, 1.3f);
		}
		// 壁の前で止まっている・しばらく何も飲まない → 残っている通路の物を光らせる
		const auto& g = Chrono::RoomTutorialGate;
		const bool atGate = body.at.z < g.z1 + radius * 2 && body.at.x > g.x0 - radius * 3;
		t.atGate = atGate ? t.atGate + dt : 0;
		if (left > 0 && (t.sinceEat >= kHintEat || t.atGate >= kHintCaseSmall) &&
		    flatDistance(food, body.at) > radius * 1.5f) {
			t.sparkle.at = food;
			t.sparkle.want = true;
		}
	} else if (t.step == 0) {
		// 曲がった先の 1 つ目のビー玉を飲んだら (無くなったら) 次へ。仕切りの右へ出たときも曲がれたことにする
		V first{};
		const bool there = nearest(Chrono::RoomTutorialTurnBite, 8, first);
		if (!there || body.at.x > Chrono::RoomTutorialPartitionX0 + 20) {
			t.clear = 0;
			return;
		}
		// 曲がり角の目印: 通路の奥へ来たら (迷っていればしばらくして) 突き当たりに右向きの三角を出し、飲むまで消さない。
		// 突き当たりへ出て 1 つ目の方を向いたら、三角は 1 つ目の真上の下向きに変える
		V to = first - body.at;
		to.y = 0;
		const bool facing = Length(to) > .01f && Dot(Unit(to), V{std::sin(yaw_), 0, std::cos(yaw_)}) > kFacingCos;
		const bool turned = body.at.z < Chrono::RoomTutorialPartitionZ0 && facing;
		// (右向きの三角は仕切りの端の少し手前に置き、先で曲がる所を指す)
		t.arrow.at = turned ? first : V{Chrono::RoomTutorialPartitionX0 + 4, 5, Chrono::RoomTutorialCorner.z};
		t.arrow.dir = turned ? V{} : V{1, 0, 0};
		t.arrow.want = true;
	} else if (t.step == 2) {
		// 小さいまま収納ケースへ押すと、巻尺の段差の旗が揺れる (ぶつかった音と体の弾み)
		if (tooSmall && pushing && t.flagKick < .2f) {
			t.flagKick = 1;
			body.aspectVelocity -= 4;
			PlayDevourSound(devourSounds_.bounce, .45f, 1.1f);
		}
		// 迷っている: しばらく何も飲まない・小さいまま収納ケースの前にいる → 近くの飲める物を光らせる
		V food{};
		if ((t.sinceEat >= kHintEat || t.atCase >= kHintCaseSmall) && nearest(body.at, 80, food) &&
		    flatDistance(food, body.at) > radius * 1.5f) {
			t.sparkle.at = food;
			t.sparkle.want = true;
		}
		if (!tooSmall) {
			t.clear = 0;
			PlayDevourSound(devourSounds_.rankUp, .55f, 1.15f);
		}
	} else if (t.step == 3) {
		// 8cm になったら、すぐ収納ケースの上に三角を出し、越えるまで消さない。前で越えられなければキーの絵
		const V top = V{(Chrono::RoomExitX0 - 60) * .5f, Chrono::RoomCaseHeight + 3, -186};
		t.arrow.at = t.key.at = top;
		t.arrow.dir = V{};
		t.arrow.want = true;
		t.key.want = t.atCase >= kHintCaseReady;
	}
	t.flagKick = std::max(0.f, t.flagKick - dt * 2.5f);
	for (auto* mark : {&t.arrow, &t.sparkle, &t.key}) {
		mark->alpha = std::clamp(mark->alpha + (mark->want ? 4.f : -5.f) * dt, 0.f, 1.f);
		mark->age = mark->alpha > 0 ? mark->age + dt : 0;
	}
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
// 門が開いたときのカメラのカット: 一番近い門を、部屋のまん中の側 (くぐってくる向き) の正面の少し上から写し、ゆっくり寄る。
// その間は時間も体も止め、門の開く動き (白い積み木が崩れて飛ぶ・光の柱・門の上のハンマーの丸) だけを進める
bool ChronoSystem::TickExitGateCut(entt::registry& r, GameContext& ctx, float dt) {
	if (exitCut_ < 0)
		return false;
	exitCut_ += dt;
	if (exitCut_ >= kGateCutLength || exitGates_.empty()) {
		exitCut_ = -1;
		return false;
	}
	TickExitGates(r, dt);
	const auto& g = exitGates_[std::min(exitCutGate_, exitGates_.size() - 1)];
	const V center{0, 0, -100};
	const V through = Dot(center - g.at, g.through) < 0 ? g.through * -1.f : g.through;
	const float u = ShotEase(exitCut_ / kGateCutLength, 0, 1);
	const auto pose = Chrono::AimShot(
	    g.at + through * (105 - 25 * u) + V{0, 34 - 6 * u, 0}, g.at + V{0, Chrono::RoomExitGateHeight * .6f, 0}, .9f);
	ctx.camera->StopShake();
	ctx.camera->SetHandheld(0);
	ctx.camera->SetPosition(Write(pose.at));
	ctx.camera->SetRotation(Write(pose.rotation));
	ctx.camera->SetProjection(pose.fov, ctx.viewportSize.x / std::max(1.f, ctx.viewportSize.y), LifeCameraNear, 2000);
	return true;
}
// 時間のヒントの間はゲーム全体を止める。止めているフレームは true
bool ChronoSystem::TickDevourTutorialPause(float dt) {
	auto& t = devourTutorial_;
	if (t.step != kStepTimeHint)
		return false;
	t.age += dt;
	t.pageAge += dt;
	t.total += dt;
	const bool held = TutorialAdvanceHeld(), pressed = held && !t.previousAdvance;
	t.previousAdvance = held;
	if (pressed && t.pageAge >= kTutorialPageMin) {
		t.age = 0;
		t.pageAge = 0;
		if (++t.page >= kTimeHintPages) {
			// 時間のヒントは一度だけ。閉じた Enter の押し続けで武器づくりへ移らないようにする
			t.step = -1;
			MarkTutorialHint(HintTime);
			challengeHoldBlocked_ = true;
			PlayDevourSound(devourSounds_.rankUp, .35f, 1.3f);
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
// ベッドの下の印と、ベッドを出た後の発表・紹介・カウントダウン・スタート・時間のヒント
void ChronoSystem::DrawDevourTutorial(GameContext& ctx) {
	const auto& t = devourTutorial_;
	if (t.step < 0 || t.step == kStepFree || finished_)
		return;
	if (t.step <= 3) {
		DrawUnderBedMarks(ctx);
		return;
	}
	UI::Coach::OnTop top(ctx.renderer);
	UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
	namespace S = UI::Scale;
	namespace C = UI::Coach;
	const bool pad = UI::UsingPad();
	const auto& stage = CurrentDevourStage();
	const Engine::Vector4 black = S::Black, yellow = S::Yellow, red = S::Red, white = S::White;
	const auto& info = ChallengeOf(challenge_);
	if (t.step == kStepBriefing) {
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
	} else if (t.step == kStepTimeHint) {
		// フェーズの札の説明: 上の真ん中の今のフェーズの札だけを明るく残して、ひと言で伝える
		C::Card card;
		card.head = Tx("phaseHead");
		card.page = t.page;
		card.count = kTimeHintPages;
		card.body = Tx("phaseBody");
		card.subs = {Tx("phaseSub")};
		card.next = Tx("close");
		C::Page page;
		page.focused = true;
		page.to = C::Grow(DrawPhaseBar(ui, 0, false), 10);
		page.from = C::Screen;
		page.age = t.pageAge;
		page.total = t.total;
		page.first = t.page == 0;
		C::Present(ui, card, page, pad);
	}
}
// ベッドの下の印: 赤い三角 (目標の真上で上下に揺れる。画面の外なら画面の端で目標の方を向く)・キラッと光る印・
// 移動のキーの絵。どれも文字は出さない
void ChronoSystem::DrawUnderBedMarks(GameContext& ctx) {
	const auto& t = devourTutorial_;
	const bool gateSign = t.step == 0 && roomGateLot_ != SIZE_MAX && (!roomGateOpen_ || roomGateFade_ > 0);
	if (t.arrow.alpha <= 0 && t.sparkle.alpha <= 0 && t.key.alpha <= 0 && !gateSign)
		return;
	namespace S = UI::Scale;
	namespace C = UI::Coach;
	UI::Coach::OnTop top(ctx.renderer);
	// 曲がり角の壁の札: 壁のまん中の上に「5.50 cm から」。届いて壁が開くと壁といっしょに薄くなる
	if (gateSign) {
		const auto& g = Chrono::RoomTutorialGate;
		float x = 0, y = 0;
		if (DevourScreen(ctx, V{(g.x0 + g.x1) * .5f, 20, (g.z0 + g.z1) * .5f}, x, y) && x > -200 && x < 1480 &&
		    y < 820) {
			// 壁のすぐ前では札が画面の上へはみ出すので、画面の上の端の少し下に留める
			y = std::max(y, 120.f);
			UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
			ui.MultiplyAlpha(roomGateOpen_ ? roomGateFade_ : 1.f);
			char number[16];
			snprintf(number, sizeof(number), "%.2f", Chrono::RoomTutorialCornerCm);
			const std::string unit = " cm から";
			const float big = 40, little = 24, w = ui.Width(number, big, S::Num) + ui.Width(unit, little, S::Jp) + 28;
			S::Plate(ui, {x - w * .5f, y - 30, w, 60}, S::Black);
			ui.TextMid(number, x - w * .5f + 14, y, big, S::Yellow, S::Num);
			ui.TextMid(unit, x - w * .5f + 14 + ui.Width(number, big, S::Num), y + 4, little, S::Yellow, S::Jp);
		}
	}
	// 画面の中に見えているか (端から margin の内側)
	auto onScreen = [&](V at, float margin, float& x, float& y) {
		return DevourScreen(ctx, at, x, y) && x > margin && x < 1280 - margin && y > margin && y < 720 - margin;
	};
	// 縁取りの付いた三角 (白い縁で、赤い物の上でも見える)
	auto pointer = [&](UI::Canvas& ui, float x, float y, float dx, float dy, float size) {
		C::Pointer(ui, x + dx * 5, y + dy * 5, dx, dy, size + 12, S::White);
		C::Pointer(ui, x, y, dx, dy, size, S::Red);
	};
	if (t.arrow.alpha > 0) {
		UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
		ui.MultiplyAlpha(S::EaseOut(t.arrow.alpha));
		const float bob = std::abs(std::sin(t.arrow.age * 5.f)) * 12;
		float x = 0, y = 0;
		float ax = 0, ay = 0;
		if (Length(t.arrow.dir) > .01f && onScreen(t.arrow.at, 70, x, y) &&
		    DevourScreen(ctx, t.arrow.at + t.arrow.dir * 10, ax, ay) && std::hypot(ax - x, ay - y) > 1) {
			// 曲がり角の目印: 曲がる向き (画面の上で見た向き) を指して、その向きへぽよぽよ揺れる
			const float length = std::hypot(ax - x, ay - y), dx = (ax - x) / length, dy = (ay - y) / length;
			pointer(ui, x + dx * bob, y + dy * bob, dx, dy, 40);
		} else if (Length(t.arrow.dir) <= .01f && onScreen(t.arrow.at, 70, x, y)) {
			// 目標の真上: 下を向いて、ぽよぽよ上下に揺れる
			pointer(ui, x, y - 14 - bob, 0, 1, 34);
		} else {
			// 画面の外: カメラから見た向き (後ろなら左右のどちらか) を画面の端に出す
			using namespace DirectX;
			XMFLOAT3 view;
			XMStoreFloat3(
			    &view,
			    XMVector3TransformCoord(XMVectorSet(t.arrow.at.x, t.arrow.at.y, t.arrow.at.z, 1), ctx.camera->View()));
			// (後ろの物は、上下ではなく左右のどちらへ振り向けばいいかだけを、左右の端の中ほどで見せる)
			float dx = view.x, dy = view.z < 0 ? 0.f : -view.y * .5f;
			if (view.z < 0 && std::abs(dx) < .001f)
				dx = 1;
			const float length = std::sqrt(dx * dx + dy * dy);
			if (length > .0001f) {
				dx /= length;
				dy /= length;
				// 画面の端の内側。下は巻尺と大きさの札にかからない所まで
				const float margin = 64, upper = 150, lower = 560, push = bob * .8f,
				            reach = std::min(
				                (640 - margin) / std::max(std::abs(dx), .001f),
				                (dy < 0 ? 360 - upper : lower - 360) / std::max(std::abs(dy), .001f));
				pointer(ui, 640 + dx * (reach + push), 360 + dy * (reach + push), dx, dy, 40);
			}
		}
	}
	if (t.sparkle.alpha > 0) {
		float x = 0, y = 0;
		if (onScreen(t.sparkle.at, 20, x, y)) {
			// キラッ: 縦横の長い光と斜めの短い光が、ふくらんではしぼむ
			UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
			ui.MultiplyAlpha(t.sparkle.alpha);
			const float beat = .5f + .5f * std::sin(t.sparkle.age * 7.f), size = 10 + 12 * beat;
			const Engine::Vector4 glow{1, .97f, .7f, .9f}, core{1, 1, 1, 1};
			ui.Line(x - size, y, x + size, y, 3 + 2 * beat, glow);
			ui.Line(x, y - size * 1.3f, x, y + size * 1.3f, 3 + 2 * beat, glow);
			ui.Line(x - size * .45f, y - size * .45f, x + size * .45f, y + size * .45f, 2, core);
			ui.Line(x - size * .45f, y + size * .45f, x + size * .45f, y - size * .45f, 2, core);
		}
	}
	if (t.key.alpha > 0) {
		float x = 0, y = 0;
		if (onScreen(t.key.at, 60, x, y)) {
			// 最後の手段: 収納ケースの上に移動のキーの絵だけを出す (三角の少し上)
			UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
			ui.MultiplyAlpha(t.key.alpha);
			const bool pad = UI::UsingPad();
			const float size = 44, w = S::KeyChipWidth(ui, S::KeyMove, size, pad);
			S::KeyChip(ui, S::KeyMove, x - w * .5f, y - 120, size, pad);
		}
	}
}
} // namespace Game
