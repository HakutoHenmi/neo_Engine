#pragma once
#include "../Game/Scenes/GameScene.h"
#include "../Engine/Scene/SceneManager.h"
#include "../Game/Systems/ChronoSystem.h"
#include "../Game/Chrono/SlimeTentacleRules.h"
#include "../Game/Chrono/DevourMorphRules.h"
#include "../Game/Chrono/RoomRules.h"
#include <chrono>
#include <fstream>
// スライムのゲームを自動で操作し、結果とスクリーンショットを書き出すテスト用シーン
class SlimeLifeValidationScene final : public Game::GameScene {
	Engine::WindowDX* window_ = nullptr;
	std::chrono::steady_clock::time_point start_;
	float elapsed_ = 0;
	int frames_ = 0;
	std::ofstream trace_;
	int devourPhase_ = 0, devourMaxCombo_ = 0, devourTarget_ = -1;
	float devourClock_ = 0, devourMass_ = 0, devourLeft_ = 0, devourBaseY_ = 0, devourLift_ = 0;
	int devourAbsorbed_ = 0;
	int devourLagStage_ = -1;
	std::array<float, 3> devourLag_{};
	float devourLagWorst_ = 0;
	// 家を飲む確認 (phase 5) で一時的に片付けた物 (確認のあとに戻す)
	std::vector<size_t> devourCleared_;
	int devourGrounded_ = 0, devourFrames_ = 0;
	bool devourValid_ = true, devourBounced_ = false, devourFresh_ = true;
	std::array<bool, 5> devourImages_{};
	std::string devourNotes_;
	// 部屋のステージ: 時間と開始の大きさ、アイテムを拾って使うと一時的に変形し、最初の目標でクリア
	int roomPhase_ = 0;
	float roomClock_ = 0;
	bool roomValid_ = true, roomMouthPlaced_ = false, roomMouthSeen_ = false;
	std::string roomNotes_;
	// 部屋のカメラの確認 (--slime-life-room-camera): 家具の脚・壁際・部屋の角・間の壁など、カメラが遮られやすい所に体を置き、
	// 体を後ろから見るカメラを撮る。カメラと体の距離と、薄くなった物の数を記録する
	int cameraShot_ = 0;
	float cameraClock_ = 0;
	std::string cameraNotes_;
	void UpdateRoomCamera();
	// 坂の町の確認 (--slime-life-slope-tour): 道・石段・境内・家の並びを、体の大きさを変えながら撮る (tests/out/slope-tour-*.png)。
	// 体の高さと地面の高さ・置いた物の数を slope-tour.txt に書く
	int slopeShot_ = 0;
	float slopeClock_ = 0;
	std::string slopeNotes_;
	void UpdateSlopeTour();
	// 坂の町の乗り物の確認 (--slime-life-slope-ride): 電柱を登って電線を走る・こいのぼりで滑空する・電柱が飲まれると電線が消える。
	// 結果は tests/out/slope-ride.txt、途中の画面は tests/out/slope-ride-*.png
	int rideStep_ = 0;
	float rideClock_ = 0, rideLift_ = 0, rideDist_ = 0, rideAir_ = 0;
	std::string rideNotes_;
	Game::Chrono::Vec rideStart_{};
	bool rideSeen_ = false, rideFresh_ = true;
	void UpdateSlopeRide();
	// おみこしとこまの確認 (--slime-life-slope-festival): 3m の体でおみこしを担いで歩き、子分が物を持ってきて飲むか。
	// 2m の体でこまを回し、跳ね返りながら飲むか。結果は tests/out/slope-festival.txt、画面は slope-festival-*.png
	int festStep_ = 0;
	float festClock_ = 0;
	bool festFresh_ = true, festSeen_ = false;
	int festAte_ = 0;
	size_t festHelpers_ = 0;
	float festDist_ = 0;
	Game::Chrono::Vec festLast_{};
	std::string festNotes_;
	void UpdateSlopeFestival();
	size_t festWashMax_ = 0, festMistMax_ = 0;
	float festRainbowMax_ = 0;
	// 電線で折り返すときの重さ (--slime-life-slope-wire-perf): 電柱を登って隣の電柱へ走り、2.5 秒ごとにスティックを逆へ倒して折り返す。
	// コマごとの時間 (ミリ秒)・体の向きが前のコマからどれだけ回ったか・体の速さを tests/out/slope-wire-perf.csv に書き、
	// 折り返した直後 (向きが 90 度以上回ったコマから 0.4 秒) とそれ以外の平均と最大を slope-wire-perf.txt に書く
	float wirePerfClock_ = 0;
	std::string wirePerfCsv_;
	std::chrono::steady_clock::time_point wirePerfLast_;
	Game::Chrono::Vec wirePerfForward_{0, 0, 1}, wirePerfToward_{0, 0, 1};
	float wirePerfFlip_ = -1, wirePerfSum_[2] = {}, wirePerfMax_[2] = {}, wirePerfCamMax_[2] = {};
	int wirePerfCount_[2] = {}, wirePerfFlips_ = 0, wirePerfStalls_ = 0;
	Game::Chrono::Vec wirePerfEye_{};
	void UpdateWirePerf();
	// 坂の町の重さとカメラの確認 (--slime-life-slope-perf): 決まった場所に体を置き、決まった入力で数秒動かして、
	// 1 コマの時間 (平均と最大)・カメラの揺れ (コマごとの位置の 2 階差分の平均)・カメラと地面の高さの差の最小を slope-perf.txt に書く
	int perfShot_ = 0;
	float perfClock_ = 0;
	std::string perfNotes_;
	std::chrono::steady_clock::time_point perfLast_;
	double perfSum_ = 0, perfMax_ = 0;
	int perfFrames_ = 0;
	std::vector<Game::Chrono::Vec> perfCamera_, perfBody_;
	float perfLow_ = 1e9f;
	// 重さの内訳: ゲームの更新 (CPU) の時間と、GPU の段ごとの時間 (流体のプロファイラ) の合計
	double perfUpdate_ = 0, perfUpdateMax_ = 0, perfGpuMax_ = 0, perfGpuTotal_ = 0, perfSubsteps_ = 0;
	std::array<double, Engine::Renderer::kFluidProfileStageCount> perfGpu_{};
	int perfGpuFrames_ = 0;
	void UpdateSlopePerf();
	// 消火栓の放水の重さ (--slime-life-slope-hose-perf): 消火栓の輪で、乗る前・近くへ撃つ・遠くへ撃つ・撃ち終わって水が残る間の
	// 4 つの区間で、1 コマの時間 (平均と最大)・GPU の流体の各段の時間・放水の CPU の時間・流体を描く升の大きさを
	// tests/out/slope-hose-perf.txt に書き、区間ごとの画面を slope-hose-perf-*.png に撮る
	int hosePerfPhase_ = -1;
	float hosePerfClock_ = 0;
	std::string hosePerfNotes_;
	std::chrono::steady_clock::time_point hosePerfLast_;
	double hosePerfCpu_ = 0;
	// 放水の性能の計測の合計 (処理時間・GPU の各段階・粒子の数)
	struct HosePerfSum {
		double wall = 0, wallMax = 0, hose = 0, cell = 0, substeps = 0;
		size_t boxes = 0, spheres = 0;
		std::array<double, Engine::Renderer::kFluidProfileStageCount> gpu{};
		int frames = 0, gpuFrames = 0;
		uint32_t particles = 0;
	};
	HosePerfSum hosePerfSum_{};
	bool hosePerfLook_ = false;
	void UpdateHosePerf();
	// 大きい物の手前で開く口の確認 (--slime-life-room-mouth): 10cm の体を、覆える中で大きい物の手前に置いて進ませ、
	// 口を開けている間の何コマかを撮る。口の幕に穴が開いていないかを画像で見る
	int mouthTarget_ = -1, mouthCase_ = 0, mouthShot_ = 0;
	float mouthClock_ = 0;
	std::string mouthNotes_;
	std::vector<int> mouthTargets_;
	void UpdateRoomMouth();
	// ベッドの確認 (--slime-life-room-bed): 本の階段のいちばん上からベッドの奥へ進み、ベッドの上に乗れるか (18cm と 10cm)。
	// ベッドの上に置いた物が掛け布団と枕の面より下に埋もれていないかも調べる
	int bedCase_ = 0;
	float bedClock_ = 0;
	std::string bedNotes_;
	bool bedValid_ = true;
	void UpdateRoomBed();
	// 部屋の乗れる面の高さの確認 (--slime-life-room-surfaces): 高さの規則 (RoomSurfaces) の面ごとに数点で、
	// 実際に置いた家具と床の板のメッシュへ真上から線を下ろし、一番上の面の高さと規則の高さを比べる。
	// 規則より見た目が高いと、その面に乗った体が見た目の面に埋まる (飲める小物は面の上に置いた物なので除く)
	void UpdateRoomSurfaces();
	// 部屋のチュートリアルの後の流れの確認 (--slime-life-room-intro): ベッドの下から出たら目標の発表 → ステージの紹介 →
	// 収納ケースの上からスタート。それぞれを撮り、スタートの位置と時間の進み方を記録する
	float introClock_ = 0;
	int introShot_ = 0;
	std::string introNotes_;
	bool introOut_ = false;
	void UpdateRoomIntro();
	// 坂の町の最初の流れの確認 (--slime-life-slope-intro --devour-stage=1): 目標の発表 → ステージの紹介 (3 カット) → カウントダウン → スタート。
	// それぞれを撮り、発表と紹介の間は時間が止まり、スタートの後は体がスタートの位置のまま時間が進むことを slope-intro.txt に書く
	void UpdateSlopeIntro();
	bool introHeldBroken_ = false;
	// 坂の上の作動範囲の膜 (--slime-life-slope-rings --devour-stage=1): 縁の地面の高さの差が一番大きい輪を 2 つ選び、
	// 横の低い所から撮る (膜の下の端が地面に沿っているかを見る)。高さの差を slope-rings.txt に書く
	int ringShot_ = -1;
	float ringClock_ = 0;
	std::vector<Game::Chrono::Vec> ringAt_;
	std::string ringNotes_;
	void UpdateSlopeRings();
	void UpdateSlopeGates();
	// ベッドの下のチュートリアル (--slime-life-under-bed): 文字なしで抜けられるかを、初めての人のように遊んで確かめる。
	// 左の通路をまっすぐ進んで閉じた壁を見る・通路の物を全部飲む (5.50cm で壁が開く)・曲がって 1 つ目を飲む・近い飲める物から飲む・
	// 小さいまま収納ケースへ押す (旗の揺れ)・8cm になったら (ケースの上の三角) ケースを越える。
	// 場面ごとに tests/out/under-bed-*.png を撮り、かかった秒と印の濃さを tests/out/under-bed.txt に書く
	struct UnderBed {
		float clock = 0, pushAt = -1, kickMax = 0, at6 = -1, at8 = -1, outAt = -1, targetAge = 0;
		int shot = 0;
		bool pushed = false;
		Game::Chrono::Vec target{};
		std::vector<Game::Chrono::Vec> skipped;
		std::string notes;
	} underBed_;
	void UpdateUnderBed();
	// 武器づくりへの門 (--slime-life-exit-gate --room-start-skip): 閉じた門を見る・材料を 3 つ飲む (門が開く)・
	// 門の台に乗って流れ込ませる・途中で出て戻るのを確かめる・乗り直して武器づくりへ進む。tests/out/exit-gate*.png と .txt
	struct ExitGateRun {
		float clock = 0, openAt = -1, pourMax = 0, targetAge = 0, movedAt = 0;
		int shot = 0, phase = 0, leg = 0;
		bool cancelled = false, approached = false, stayed = false, arrowShot = false, medalShot = false;
		Game::Chrono::Vec target{};
		std::vector<Game::Chrono::Vec> skipped;
		std::string notes;
	} exitGate_;
	void UpdateExitGate();
	void UpdateRoomVacuum();
	void UpdateRoomSizes();
	void UpdateTutorialShot();
	static float CurrentStageTime(Game::ChronoSystem* chrono) {
		return Game::Chrono::DevourStages()[size_t(chrono->DevourStageIndex())].time;
	}
	void UpdateRoom();
	void UpdateDevour();
	// 物差しの UI のスライムの撮影: 本物の GPU 流体を、同じ瞬間に黄と青の背景で 2 回撮る。
	// 差から透明度を取り出す (Docs/UIDesign/chiritsumo/matte_slime.py)。idle は待機、roll は右へ転がる
	int spriteFrame_ = 0, spritePose_ = 0, spriteStep_ = 0;
	bool spriteHidden_ = false;
	uint32_t spriteCube_ = 0, spriteWhite_ = 0;
	Engine::Vector4 spriteBack_{.96f, .77f, 0, 1};
	static constexpr int SpriteIdle = 12, SpriteRoll = 10;
	void UpdateSpriteCapture();
	// 終了の演出の撮影: 物を実際に飲ませて育ててから時間切れにして、巻尺で測るまでを連続で撮る
	float resultPlay_ = 0;
	bool hudShot_ = false;
	int resultShot_ = 0;
	std::chrono::steady_clock::time_point resultFinished_{};
	void UpdateResultCapture();
	void Capture(const wchar_t* path);

public:
	void Initialize(Engine::WindowDX* window, const Engine::SceneParameters&) override;
	void Update() override;
	void Draw() override;
};
