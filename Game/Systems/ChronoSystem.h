// ChronoSystem.h
// 現在のゲーム (スライム) の中心になるシステムの宣言。
// 本体は ChronoSystem.cpp と、機能ごとに分けた .inl (SlimeLife・CityStage・HomingDomains など) にある。
#pragma once
#include "ISystem.h"
#include "../Chrono/ChronoComponents.h"
#include "../Chrono/InkRules.h"
#include "../Chrono/LiquidTrail.h"
#include "../Chrono/DomainHighlight.h"
#include "../Chrono/CinematicRules.h"
#include "../Chrono/SlimeWeaponRules.h"
#include "../Chrono/SlimeHydrantRules.h"
#include "../Chrono/SlimeSignalRules.h"
#include "../Chrono/CityStageRules.h"
#include "../Chrono/DevourRules.h"
#include "../Chrono/SlopeTownRules.h"
#include "../Chrono/DevourStageRules.h"
#include "../Chrono/DevourBattleRules.h"
#include "../Chrono/ChallengeRules.h"
#include "../Chrono/WeaponCraftRules.h"
#include "../Chrono/MotifRules.h"
#include "../Chrono/DevourGimmickRules.h"
#include "../Chrono/DevourSpillRules.h"
#include "../Chrono/DebugLab.h"
#include <filesystem>
#include <functional>
#include <array>
#include <fstream>
#include <map>
#include <unordered_map>
#include <vector>
#include "ChronoSystemTypes.h"
namespace Game {
namespace UI {
class Canvas;
struct Rect;
namespace Scale {
struct Prompt;
}
} // namespace UI
namespace CityParts {
struct CityBuilder;
}
// シーン全体のまとめ役。キャラクターの残る状態はすべて ECS のコンポーネントにある
class ChronoSystem final : public ISystem {
	friend class SlimeDevTools;    // エディタ専用の開発ツール (Game/Editor/SlimeDevTools.cpp) から中を触れるようにする
	friend class DevourAnimEditor; // 吸収アニメーションのエディタ (Game/Editor/DevourAnimEditor.cpp)
public:
	// クリア後も更新を続けるシステムとして作る
	explicit ChronoSystem(GameScene* scene) : ISystem(true), scene_(scene) {}
	// PLAY 開始時の初期化 / 毎フレームの更新 / 3D の描画 / UI の描画
	void Reset(entt::registry&) override;
	void Update(entt::registry&, GameContext&) override;
	void Draw(entt::registry&, GameContext&) override;
	void DrawUI(entt::registry&, GameContext&) override;
	// ゲームが終わったか / ムービー中か / スライムの研究所を開いているか
	bool Finished() const {
		return finished_;
	}
	// 吸収モードの結果: カメラが寄る間に顔を向け、測り始めたら体を止める
	float DevourResultFace() const {
		return devour_ && finished_ ? std::min(1.f, resultCameraAge_ / .8f) : 0.f;
	}
	bool DevourResultFrozen() const {
		return devour_ && finished_ && resultCameraAge_ >= kResultFreezeAge;
	}
	// 検証の撮影用: 結果の「おなかの中」の升の数と、升を 1 つ大きく見せる
	size_t ShelfCellCountForTest() const {
		return shelf_.cells.size();
	}
	// 確認用: ステージの物を種類ごとに 1 つずつ飲みこんだことにする (結果の升に全部の種類を並べて見え方を確かめる)
	void RecordAllKindsForTest(const entt::registry& r);
	void OpenShelfDetailForTest(int cell);
	// 鳴り続ける音を止める (シーンを抜けるとき)
	void StopLoopSounds();
	// スライムの状態・敵・街の門・消火栓の狙いを外 (エディタやテスト) から読むための関数
	// 確認用 (tests の --slime-life-under-bed): ベッドの下のチュートリアルの段と印
	// 武器づくりへの門 (確認用): 開いたか・体が乗っている門・流れ込んだ割合・門の数と場所
	bool ExitGatesOpen() const {
		return exitGatesOpen_;
	}
	int ExitGateIn() const {
		return exitGateIn_;
	}
	float ExitFadeForCheck() const {
		return exitFade_ >= 0 ? exitFade_ : -exitFadeIn_;
	}
	// 確認用: 確認の窓「合成フェーズに移行していいですか？」(-1 は出ていない。出てからの秒) と、選ぶボタン (0 まだ集める・1 合成に進む)
	float ExitAskForCheck() const {
		return exitAsk_;
	}
	bool ExitDeclinedForCheck() const {
		return exitDeclined_;
	}
	void PickExitAskForCheck(int pick) {
		exitAskForced_ = pick;
	}
	float ExitPour() const {
		return exitPour_;
	}
	const std::vector<ExitGate>& ExitGates() const {
		return exitGates_;
	}
	int MaterialCountForCheck() const {
		return ChallengeMaterialCount(gateEatenFrom_);
	}
	// 確認用: 門が開いたときのカメラのカット (-1 は出していない)
	float ExitGateCutForCheck() const {
		return exitCut_;
	}
	bool TutorialHoldingForCheck() const {
		return DevourTutorialHolding();
	}
	// ポーズ画面に出す残り時間 (武器を作る間と積み木の間はチャレンジの時計、それ以外は吸収の時計)
	float DevourPauseTimeLeft() const;
	bool BattleActiveForCheck() const {
		return BattleActive();
	}
	bool RoomGateOpen() const {
		return roomGateOpen_;
	}
	const DevourTutorial& DevourTutorialState() const {
		return devourTutorial_;
	}
	const Chrono::SlimeLife& LifeState() const {
		return life_;
	}
	std::vector<TownGimmickView> TownGimmicks() const;
	// 確認用: 設置型の掃除機の台座の場所 (無ければ false)
	bool VacuumStationAt(Chrono::Vec& at) const {
		at = vacuumStation_.at;
		return vacuumStation_.active;
	}
	// 確認用: こまが跳ね返った回数・おみこしの子分の数 (取りに行く・持ち帰る)
	int GimmickRideBounces() const {
		return gimmickRide_.bounces;
	}
	size_t MikoshiHelperCount() const {
		return mikoshiHelpers_.size();
	}
	size_t HoseWashCount() const {
		return hose_.washes.size();
	}
	size_t HoseMistCount() const {
		return hose_.mist.size();
	}
	float HoseRainbow() const {
		return hose_.rainbow;
	}
	Chrono::Vec HoseImpact() const {
		return hose_.impact;
	}
	Chrono::Vec HoseNozzle() const {
		return hose_.nozzle;
	}
	bool HoseLob() const {
		return hose_.lob;
	}
	size_t HoseWaterCells() const {
		return hose_.water.size();
	}
	double HoseCpuMs() const {
		return hoseCpuMs_;
	}
	int TownWireEdges(bool aliveOnly) const;
	// 確認用: 体を遠くへ動かしたあと、液体の粒子を体の所に置き直す
	void RequestFluidReseed() {
		lifeReseed_ = true;
	}
	bool GimmickRidingNow() const {
		return gimmickRide_.index >= 0;
	}
	int GimmickRideShape() const {
		return gimmickRide_.shape;
	}
	// その物が道や輪をたどって動くか (確認用。visual は物の見た目のエンティティ)
	bool DevourRouteMover(uint32_t visual) const;
	// 動く物の数 (道を往復する物・その場で動く物。確認用)
	std::pair<size_t, size_t> DevourMoverCounts() const;
	// 移動を街の通れる範囲に収めた位置 (テストで通れるかを確かめる)
	Chrono::Vec MoveWithinCity(Chrono::Vec from, Chrono::Vec to, float radius) const {
		return ConstrainLifeMovement(from, to, radius);
	}
	const std::vector<Chrono::SwarmEnemy>& LifeEnemies() const {
		return swarm_;
	}
	// 吸収モードか・制限時間と大きさの段階 (テストから読み書きする)
	bool DevourMode() const {
		return devour_;
	}
	// 自動テスト用: このステージの変形アイテムを form にして、拾った状態にする (本編と同じく 1 つの形へ変形できる)
	void DevourTestForm(Chrono::LifeAction form);
	const std::filesystem::path& DevourLogPath() const {
		return devourLog_.path;
	}
	float DevourBiteAge() const {
		return devourBiteAge_;
	}
	int DevourRank() const {
		return devourRank_;
	}
	int DevourStageIndex() const {
		return devourStage_;
	}
	const Chrono::DevourStage& DevourStageInfo() const {
		return CurrentDevourStage();
	}
	bool DevourItemReady() const {
		return devourItemReady_;
	}
	void DevourSetMorphLeft(float seconds) {
		devourMorphLeft_ = seconds;
	}
	Chrono::DevourClock& DevourClockState() {
		return devourClock_;
	}
	// スライムの研究所の画面を描く
	// 次の Update で作り直す (シーンを空にしたときも同じ)
	void Invalidate() {
		initialized_ = false;
	}
	void Clear(entt::registry&) override {
		Invalidate();
	}

private:
	// スライムのカメラの対象 (体の中心や大きさ)
	Chrono::LifeCameraSubject GetLifeCameraSubject() const;
	// 保存を読み込み済みか・デモのシーンか
	bool lifeLoaded_ = false, slimePlayerDemo_ = false;
	// 吸収モード (DevourRules.h): 敵なしで、制限時間内に全身で飛びかかって物を飲み込み、街を飲み込む。
	// デモ (スライム試験場) 以外は常にこのモード
	bool devour_ = false;
	Chrono::DevourClock devourClock_{};
	// ギミックの形になっている割合 (0 普段の体〜1 形)。体の中の物の皮を消し、物を小さく形の芯へ集める
	float devourMealMorph_ = 0;
	bool DevourMealsMorphed() const {
		return DevourToolShape() > 0;
	}
	// 形の中の物の位置と縮める倍率 (extent は倍率 1 のときの物の半分の幅)
	Chrono::Vec GimmickMealAt(const DevourMeal&) const;
	float GimmickMealFit(const DevourMeal&, float extent) const;
	std::vector<DevourMeal> devourMeals_;
	// 飲み込んで、まだ体へ移していない量
	float devourDigest_ = 0;
	DevourGulp devourGulp_;
	// 自己ベストの量 (保存する)・今回で更新したか・最後の段階に届いたか
	bool devourNewBest_ = false;
	std::vector<DevourSuck> devourSucks_;
	float devourSuckClock_ = 0;
	bool devourSucking_ = false;
	void DevourPull(entt::registry&, size_t index, float flight, bool toBody);
	void DevourOpenMouth(const Chrono::LifeCollectible&, bool turn);
	// 触れて飲むときの大口: 飛びかかりの形の時間 (負なら開けていない) と大きさの倍率
	float devourBiteAge_ = -1, devourBiteScale_ = 1;
	Chrono::Vec DevourMealAt(const DevourMeal&) const;
	Chrono::Vec DevourSuckAt(const DevourSuck&) const;
	// 大きい物を飲み込んでいる間の、足が重くなる残り時間と、大きさの文字が弾む残り
	float devourChew_ = 0, devourSizePulse_ = 0;
	// ステージが始まってから、まだ操作していないか (その間、体はドーム型で待つ)
	bool devourWaiting_ = false;
	// 弾かれて動けない残り時間・次に弾かれるまでの時間・大物を飲んで遅い残り時間
	float devourStun_ = 0, devourBumpCool_ = 0, devourHeavy_ = 0, devourBumpMemory_ = 0;
	std::vector<DevourMover> devourMovers_;
	void AddRoute(entt::entity e, std::vector<Chrono::Vec> points, float speed, float phase, bool frontZ = false);
	void AddDance(entt::registry& r, entt::entity e, float speed, float sway, float hop);
	void TickDevourMovers(entt::registry&, float dt);
	// 描き文字の種類 (0 跳ねる・1 集中線つき・2 大きな衝撃) ごとの表示時間のテーブル
	static float DevourPopLife(int kind);
	std::vector<DevourFly> devourFlies_;
	Chrono::Vec devourEatAt_{};
	std::vector<DevourPop> devourPops_;
	void DevourMealSkin(std::vector<Engine::Renderer::FluidTendril>&) const;
	std::vector<DevourGimmick> gimmicks_;
	// 坂の町の地面に合わせた膜 (ギミックの番号ごとに 1 つ。作り直しでも捨てずに中身だけ書き換える)
	std::vector<uint32_t> gimmickCurtains_;
	GimmickRide gimmickRide_;
	int gimmickNear_ = -1;
	// 押した操作の光 (変形キー・吸収キー。押すと 1 になり 0 へ減る): 下の操作の札と吹き出しのキーを光らせる
	float morphKeyFlash_ = 0, absorbKeyFlash_ = 0;
	// ギミックを動かした直後に、押した吹き出しを光らせて少し残す (名前と、押してから経った秒)
	std::string gimmickPressName_;
	float gimmickPressAge_ = 1e9f;
	// 変形アイテム・設置型の掃除機で変形した直後: 下の操作の札に、押した「変形」を光らせて少し残す (押してから経った秒)
	float morphPressAge_ = 1e9f;
	// 作動範囲の縁から立つ光の膜 (半径 1・高さ 1 の円筒の側面)
	uint32_t gimmickCurtain_ = 0;
	void DrawGimmickCurtains(GameContext&);
	uint32_t GimmickCurtainMesh(size_t index);
	// 光の膜の縁の分け数・地面に合わせた膜の頂点・設置型の掃除機の膜
	static constexpr int CurtainSegments = 48;
	bool CurtainVertices(Chrono::Vec at, float radius, std::vector<Engine::VertexData>& vertices);
	void DrawVacuumCurtain(GameContext& ctx);
	uint32_t vacuumCurtain_ = 0;
	Chrono::Vec vacuumCurtainAt_{};
	bool GimmickCameraSubject(Chrono::LifeCameraSubject&) const;
	DevourTutorial devourTutorial_;
	// ベッドの下の曲がり角をふさぐ半透明の壁: 敷地の番号 (無ければ SIZE_MAX)・見た目・開いたか・開いてからの薄さ (1 から 0 へ)
	size_t roomGateLot_ = SIZE_MAX;
	entt::entity roomGate_ = entt::null;
	bool roomGateOpen_ = true;
	float roomGateFade_ = 0;
	void OpenRoomGate(entt::registry&);
	// ベッドの下を出た後: 4 目標の発表 (このあとのチャレンジとおすすめの能力)・5 ステージの紹介のカメラ・6 カウントダウン (3・2・1)
	// (ここまで時間と操作を止める)・7 収納ケースの上からスタート・8 自由に吸収 (時間のヒントを待つ)・9 時間のヒント (ゲームを止める)
	bool DevourTutorialHolding() const {
		return devourTutorial_.step >= 0 && devourTutorial_.step < 7;
	}
	// 知らせ (ランクが上がった・ギミックの案内) を普段どおり出してよいか (チュートリアルが無いか、自由に吸収している間)
	bool DevourTutorialQuiet() const {
		return devourTutorial_.step < 0 || devourTutorial_.step == 8;
	}
	// ゲーム全体を止めて説明を読ませている間 (時間のヒント)
	bool DevourTutorialPaused() const {
		return devourTutorial_.step == 9;
	}
	// ベッドの下の収納ケースにぶつかったときの、巻尺の旗の揺れ (0〜1)
	float DevourTutorialFlagKick() const {
		return DevourTutorialGrowing() ? devourTutorial_.flagKick : 0.f;
	}
	int tutorialSeen_ = 0;
	// このプレイ (ステージを始めてから) で出した説明。チュートリアルありでは見た説明も出すので、
	// これが無いと閉じた直後にまた開いてしまう。チャレンジのやり直しでも出さない
	int tutorialShownRun_ = 0;
	CoachState coach_;
	// 説明を閉じたあと、押していた Enter / Y を離すまでチャレンジへ移る長押しを数えない
	bool challengeHoldBlocked_ = false;
	bool TutorialHintWanted(int hint) const;
	void MarkTutorialHint(int hint);
	void OpenCoach(int hint);
	// 説明を進める (押したら次のページ。最後のページなら閉じる)。閉じたら true
	bool TickCoach(float dt, int pages, bool pressed);
	void DrawBlocksCoach(GameContext&) const;
	bool DevourTutorialGrowing() const {
		return devourTutorial_.step >= 0 && devourTutorial_.step < 4;
	}
	bool DevourTutorialCutscene() const {
		return devourTutorial_.step >= 4 && devourTutorial_.step <= 6;
	}
	// cinematics が false (スクリプトの確認) なら、目標の発表と紹介を飛ばしてそのままスタートする
	void StartDevourTutorial();
	void TickDevourTutorial(entt::registry&, float dt, bool cinematics);
	void TickUnderBedTutorial(entt::registry&, float dt);
	void DrawUnderBedMarks(GameContext&);
	bool TickDevourTutorialPause(float dt);
	void DrawDevourTutorial(GameContext&);
	float DevourTutorialGoal() const;
	void PlaceOnStartCase(entt::registry&);
	void DevourTourCamera(GameContext&);
	void ClearGimmickAreas(entt::registry&);
	int GimmickAreaAt(Chrono::Vec at, float margin) const;
	std::vector<GimmickJet> gimmickJets_;
	// 絵の具で塗った体の色 (w が 0 なら塗っていない) と、塗った瞬間の光
	Engine::Vector4 devourPaint_{0, 0, 0, 0};
	float devourPaintFlash_ = 0, gimmickMatchCool_ = 0;
	int AddGimmick(
	    entt::registry&, Chrono::GimmickKind kind, const std::string& name, Chrono::Vec at, float radius, float minCm,
	    float signYaw, Chrono::Vec signAt);
	void ResetDevourGimmicks(entt::registry&);
	void HoldGimmickProp(DevourGimmick&, size_t part, bool hold);
	void BurstGimmick(entt::registry&, GameContext&, DevourGimmick&, Chrono::Vec from, float spread);
	bool TickGimmickInput(entt::registry&, Chrono::Player&, GameContext&, bool pressed, bool cancel);
	Chrono::Vec GimmickStep(entt::registry&, Chrono::Player&, GameContext&, float dt, Chrono::Vec wish);
	void TickDevourGimmicks(entt::registry&, GameContext&, float dt);
	void EndGimmickRide(bool burst);
	bool GimmickRiding() const {
		return gimmickRide_.index >= 0;
	}
	// ギミックの種類ごとの動き (Strategy Pattern、DevourGimmickBehaviors.h / DevourGimmick.cpp)。
	// 乗り始め・乗っている間の動きと入力・仕掛けの動き・操作の札・構図・照準・物を置かない範囲を種類ごとのクラスに分ける
	struct GimmickRideStep;
	class GimmickBehavior;
	class ShootGimmick;
	class DominoGimmick;
	class BowlingGimmick;
	class PaintGimmick;
	class PathGimmick;
	class GlideGimmick;
	class WireGimmick;
	class MikoshiGimmick;
	class KomaGimmick;
	class HoseGimmick;
	static const GimmickBehavior& GimmickBehaviorFor(Chrono::GimmickKind kind);
	static const GimmickBehavior& GlideBehavior();
	static const GimmickBehavior& WireBehavior();
	static const GimmickBehavior& MikoshiBehavior();
	static const GimmickBehavior& KomaBehavior();
	static const GimmickBehavior& HoseBehavior();
	std::vector<WireNode> wireNodes_;
	std::vector<WireEdge> wireEdges_;
	std::vector<TownSolid> townSolids_;
	void BuildTownGimmicks(entt::registry&, const std::vector<TownPole>& poles, const std::vector<TownGlider>& gliders);
	// おみこし (神社・お寺の前) とこま (町の広場) の輪を置く。場所は slope_town.json の rides
	void BuildTownRides(
	    entt::registry&, const std::vector<Chrono::Vec>& mikoshi, const std::vector<Chrono::Vec>& koma,
	    const std::vector<Chrono::Vec>& hydrants);
	HoseState hose_;
	uint32_t rainbowMesh_ = 0;
	// 放水の CPU の時間の合計 (ミリ秒。重さの確認用)
	double hoseCpuMs_ = 0;
	// 乗っている間の放水 (狙い・水・物への効果)、毎フレームの流れ落ちる物と霧、描く
	void HoseSpray(entt::registry&, GameContext&, GimmickRide&, float dt);
	void TickHose(entt::registry&, float dt);
	void DrawHose(GameContext&);
	void ResetHose();
	void BuildHoseTerrain(Chrono::Vec center, bool force);
	// 消火栓の照準の先 (カメラの真ん中の視線が当たる地面か建物)
	Chrono::Vec HoseSight(GameContext& ctx, Chrono::Vec fallback);
	std::vector<MikoshiHelper> mikoshiHelpers_;
	float mikoshiSend_ = 0, mikoshiTalk_ = 0;
	void TickMikoshiHelpers(entt::registry&, Chrono::Vec home, float dt);
	void DrawMikoshiHelpers(GameContext&);
	// 町の乗り物の当たり: from から to へ進むと町の端・高い段差・飲めない物にぶつかるか。ぶつかるなら跳ね返る面の向き (水平) を normal に書く
	bool TownRideHit(Chrono::Vec from, Chrono::Vec to, float radius, Chrono::Vec& normal) const;
	// 乗っているギミックの種類 (乗っていなければ -1)
	int GimmickRidingKind() const {
		return gimmickRide_.index >= 0 ? int(gimmicks_[size_t(gimmickRide_.index)].kind) : -1;
	}
	// 毎フレーム: 飲まれた電柱・こいのぼりのギミックを止め、その電線を消す
	void TickTownGimmicks(entt::registry&);
	DevourHeli devourHeli_;
	std::vector<DevourSpillFlow> devourSpills_;
	void AddDevourSpill(
	    Chrono::SpillKind, Engine::Vector4 color, Chrono::Vec source, Chrono::Vec edge, Chrono::Vec foot,
	    Chrono::Vec pool);
	void TickDevourSpills(GameContext&, float dt);
	void DrawDevourSpills(GameContext&);
	GrowSplash devourGrow_;
	uint32_t growQuad_ = 0;
	void DevourGrowBurst(float size);
	void TickDevourGrowth(float dt);
	void DrawDevourGrowth(GameContext&);
	std::vector<WetMark> wetMarks_;
	Chrono::Vec wetLast_{};
	bool wetHasLast_ = false;
	void TickDevourTrail(const Chrono::Player&, float dt);
	void DrawDevourTrail(GameContext&);
	void TickDevourHeli(Chrono::Player&, float dt, Chrono::Vec wish, bool blocked);
	// チャレンジの形 (変形武器・技の形) を見せるか: チャレンジの間と、積み木の山の結果の間 (結果でも変形したままでいる)
	bool BattleShapeShown() const {
		return devour_ && (battle_.phase != BattleStep::None || BlocksPileResult());
	}
	// 体が道具の形になっている (ギミックに乗っている・ヘリコプター)。形の番号 (無ければ 0)・形になってからの時間・姿勢
	// (変形武器を使っている間は、武器の形 (材料 3 つを組み合わせた形)。動き (姿勢) は今の技の形のものを使う: DevourPoseShape)
	int DevourToolShape() const;
	// (変形武器の形でいる間は、その形になってからの秒。技の形の秒が 0 のままだと形へ寄せる強さが 0 で、形にならない)
	float DevourToolAge() const;
	// (変形武器の形の間は、武器の形の動き (WeaponShapePose: 翼・羽根・足・反動・出てくるときの大きさ))
	int DevourPoseShape() const {
		return DevourToolShape();
	}
	const Chrono::GimmickPose& DevourToolPose(bool previous = false) const;
	void GimmickJets(std::vector<Engine::Renderer::FluidTendril>&) const;
	void DrawGimmickMarks(UI::Canvas&, GameContext&);
	// 乗っている間の操作 (下の操作の札) と、作動範囲の中で押せる操作 (体の上の吹き出し。無ければ false)
	void GimmickRidePrompts(std::vector<UI::Scale::Prompt>&) const;
	bool GimmickNearPrompt(UI::Scale::Prompt&) const;
	float GimmickFoodBonus(const Chrono::LifeCollectible&) const;
	Chrono::Vec DevourVacuumMouth() const;
	void TickDevourVacuum(entt::registry&, GameContext&, float dt, bool held);
	DevourHop devourHop_;
	float devourHopCooldown_ = 0, devourStepPush_ = 0;
	void TickDevourSpring(Chrono::Player&, float dt, bool held, Chrono::Vec wish);
	void StartDevourHop(float power, Chrono::Vec wish);
	DevourBattle battle_;
	// 吸収が終わって、次の更新で戦闘を始めるときのランク (-1 なら無し。FinishDevour には registry が無いので次の Update で始める)
	int battlePendingRank_ = -1;
	bool BattleActive() const {
		return devour_ && battle_.phase != BattleStep::None;
	}
	static bool BattleEnabled();
	void StartDevourBattle(entt::registry&, int rank);
	void BeginBattleFight(entt::registry&);
	void RetryDevourBattle(entt::registry&);
	void UpdateDevourBattle(entt::registry&, Chrono::Player&, GameContext&);
	void StartBattleAbility(GameContext&, Chrono::BattleAction, const BattleItem&);
	void TickBattleAbility(GameContext&, float dt);
	// デバッグ実験室 (DebugLab.cpp。状態は Chrono/DebugLab.h): 実験室で戦っている間・ギミックの場所にいる間か
	bool LabActive() const {
		return devour_ && Chrono::DebugLab().active && !Chrono::DebugLab().gimmicks;
	}
	bool LabGimmicks() const {
		return devour_ && Chrono::DebugLab().active && Chrono::DebugLab().gimmicks;
	}
	// 実験室の積み木 (列ごとに覚えて、壊れたら元に戻す)・入ったとき・毎フレーム・強化のレベルを武器に入れる・描く
	void BuildLabBlocks();
	void StartLabFight();
	bool TickLab(entt::registry&, GameContext&, float dt);
	void ApplyLabBoost(BattleWeapon&) const;
	void LabCraftFinished();
	void DrawLab(GameContext&);
	void DrawLabUI(GameContext&);
	// ギミックの場所: 入ったとき (時間を止め、変形を全部使えるようにして、選んだギミックの輪に立つ)・毎フレーム・HUD
	void StartLabGimmicks(entt::registry&);
	bool TickLabGimmicks(entt::registry&, GameContext&);
	void DrawLabGimmicksUI(GameContext&);
	void WarpToGimmick(entt::registry&, int index);
	// 実験室とギミックの場所の行き来 (Reset で作り直す)
	void SwitchLab(entt::registry&, bool gimmicks, int stage, int gimmickKind);
	std::vector<std::vector<size_t>> labColumns_;
	std::vector<float> labColumnDown_;
	int labGimmick_ = 0, labPortal_ = -1;
	std::string labNotice_;
	float labNoticeAge_ = 0;
	// 変形武器 (WeaponCraft.cpp・WeaponCraftScreen.cpp・WeaponShapeBuild.cpp・WeaponFusedShot.cpp): 作る画面を開く・進める・描く・おまかせで埋める・決めて武器にする・武器の形を作る・使う・進める
	bool WeaponsActive() const {
		return battle_.crafted;
	}
	void OpenWeaponCraft();
	void UpdateWeaponCraft(GameContext&, float dt);
	// 作る画面の形の見本: 実際のスライムを今の材料の形にし (TickCraftPreview)、カメラを見本の窓に映るように置く (CraftPreviewCamera)
	void TickCraftPreview(GameContext&, float dt);
	void CraftPreviewCamera(GameContext&);
	// 見本の窓の背景: スライムのまわりを無地の箱で囲んで、ステージを隠す
	void DrawCraftBackdrop(GameContext&);
	void DrawWeaponCraft(GameContext&);
	void DrawWeaponCraftInventory(UI::Canvas&, bool zoomOnly = false) const;
	// 左下の cm の巻尺と、変える演出でテープへ飛び込む物の絵
	void DrawWeaponCraftEnergy(UI::Canvas&) const;
	// cm の量 (材料にしなかった残りの物の点の合計。1 点 = 1cm)
	int CraftEnergy() const;
	void DrawWeaponCraftSelection(UI::Canvas&, int filled) const;
	void DrawWeaponCraftSockets(UI::Canvas&, const BattleWeapon&) const;
	void DrawWeaponCraftPreview(UI::Canvas&, const BattleWeapon&);
	void DrawWeaponCraftTraits(UI::Canvas&, const BattleWeapon&) const;
	void DrawWeaponCraftBoosts(UI::Canvas&, const BattleWeapon&) const;
	void DrawWeaponCraftFlights(UI::Canvas&, const BattleWeapon&) const;
	void DrawWeaponCraftButtons(UI::Canvas&, const BattleWeapon&) const;
	void AutoWeaponCraft(bool boosts);
	void FinishWeaponCraft();
	BattleWeapon CraftedWeapon() const;
	int BuildWeaponShape(const BattleWeapon&);
	// 3 つの物を当てはめた姿の型紙 (形・名前・作る画面の枠の名前で同じ物を使う)・その姿の名前 (型紙なしは空)
	static Chrono::MotifChoice WeaponMotif(const BattleWeapon& w);
	static std::string WeaponMotifName(const BattleWeapon& w, const Chrono::MotifChoice& c);
	// 作る画面: 集めた物 1 つずつを今の材料に足したときの姿の型紙と枠 (-1 は無し)。材料が変わったときだけ数え直す
	struct CraftFit {
		int motif = -1, slot = -1;
	};
	const std::vector<CraftFit>& CraftFits() const;
	mutable std::string craftFitKey_;
	mutable std::vector<CraftFit> craftFit_;

	// 形の確かめ (--craft-shape-sheet。WeaponShapeCheck.cpp)・物のプロフィールの確かめ (--item-profile-sheet。ItemProfileCheck.cpp)
	void WriteWeaponShapeSheet();
	void WriteItemProfileSheet();
	// 図鑑の物を全部プロフィールにする (ItemProfileCheck.cpp)・姿の型紙を読む・186 万通りの当てはめを数える (--motif-stats。MotifCheck.cpp)
	std::vector<Chrono::ItemProfile> BuildItemProfiles(std::vector<Chrono::ItemProfileDetail::Grid>* grids = nullptr);
	static std::vector<Chrono::Motif> LoadMotifs();
	// (H3) 物 1 つのプロフィール (初めて使うときに作って取っておく。図鑑に無い物は nullptr) と、読んだ型紙 (一度だけ読む)
	static const Chrono::ItemProfile* ItemProfileOf(const std::string& id);
	static const std::vector<Chrono::Motif>& Motifs();
	void WriteMotifStats();
	void WriteMotifShapeCheck();
	void WriteMotifBaseSheet();
	void UseBattleWeapon(GameContext&);
	// 完全版 消防車の放水 (WeaponFusedShot.cpp): 1 回分の当たり (水の弧に沿った線と、落ちた所のしぶき)・水の粒を進める・
	// ノズルの位置と水の出る速さ
	void SprayWater(GameContext&);
	void TickWater(float dt);
	void SprayNozzle(Chrono::Vec& at, Chrono::Vec& velocity) const;
	float WaterUnit() const;
	// 変形武器の弾を 1 つ作る (向き yaw へ。撃ち方ごとの置き方は UseBattleWeapon)・狙いの補正をした向き・体の特徴 (体当たり・塗り跡)
	BattleShot MakeFusedShot(float yaw) const;
	float FusedAimYaw() const;
	// 今の連射の間隔 (秒): 強化・撃ち方・性質 (雪だるまで遅い) に、勢い (コンボが続くほど速い) を掛けた物
	float FusedInterval() const;

	void TickWeaponBody(GameContext&, float dt);
	// 体の特徴の動く速さの倍率 (変形武器を使っていなければ 1)
	float WeaponMoveScale() const;
	void TickBattleWeapons(GameContext&, float dt);
	void DrawWeaponStickers(GameContext&);
	// 変形武器の弾を進める (性質ごとの動きと当たり)・終わるときの爆発・分裂・壁
	void TickFusedShot(GameContext&, BattleShot&, float dt);
	// 弾の下の地面の高さ (作る画面の見本では平らな床)
	float ShotGround(Chrono::Vec) const;
	void EndFusedShot(GameContext&, BattleShot&);
	void BurstFusedShot(GameContext&, BattleShot&, bool landed);
	// 積み木を 1 個こわしたことを見せる (コンボをつなぎ、at の位置に label と「+1」を浮かべる)
	void ShowBlockBroken(Chrono::Vec at, const std::string& label);
	// 衝撃を出す: 形に入った相手に効き目を与え、当たった数を返す (touched に当たった相手を足す。exclude の相手には当てない)
	int EmitBattleImpact(
	    GameContext&, const Chrono::BattleImpact&, std::vector<BattleTarget>* touched = nullptr,
	    const std::vector<uint32_t>* exclude = nullptr);
	// (相手の一覧はフレームごとに 1 回だけ作って使い回す。積み木の街には 9000 個ほどの積み木があり、衝撃のたびに作り直すと重い。
	//  同じフレームの中で壊れた積み木も一覧に残るが、当てるときに壊れていないかを調べる)
	const std::vector<BattleTarget>& CollectBattleTargets() const;
	void InvalidateBattleTargets() {
		targetCacheFrame_ = ~0ull;
	}
	mutable std::vector<BattleTarget> targetCache_;
	mutable uint64_t targetCacheFrame_ = ~0ull;
	// 相手の一覧の、横 (x・z) の升目 (衝撃の範囲の近くの相手だけを調べる)。升ごとの始まり (CSR) と相手の番号・升の原点と大きさ・一番大きい相手の半径
	mutable std::vector<int> targetCellStart_, targetCellItems_;
	mutable float targetGridX_ = 0, targetGridZ_ = 0, targetGridCell_ = 1, targetMaxRadius_ = 0;
	mutable int targetGridW_ = 0, targetGridH_ = 0;
	// x0..x1・z0..z1 の四角に掛かる升の相手の番号 (targetCache_ の番号。小さい順) を out に入れる
	void BattleTargetsNear(float x0, float z0, float x1, float z1, std::vector<int>& out) const;
	uint64_t battleFrame_ = 0;
	// from に一番近い相手 (exclude の相手と、maxDistance より遠い相手は除く)。いなければ false
	bool NearestBattleTarget(
	    Chrono::Vec from, float maxDistance, BattleTarget& out, const std::vector<uint32_t>* exclude = nullptr) const;
	// チャレンジの物 (ChallengeBlocks.cpp。結果の山は ChallengeBlocksPile.cpp): 作る・進める・描く・衝撃を受ける・HUD の状況の文字
	void BuildChallenge();
	void TickChallenge(GameContext&, float dt);
	void DrawChallenge(GameContext&);
	std::string ChallengeStatus() const;
	bool ApplyImpactToBlock(GameContext&, ChallengeBlock&, const Chrono::BattleImpact&);
	void DamageBlock(GameContext&, ChallengeBlock&, float amount, Chrono::Vec push, bool ignoreArmor);
	void BreakBlock(GameContext&, ChallengeBlock&, Chrono::Vec push, const char* how);
	// 積み木の音 (壊れた・かたい): 種類 (壊れた・硬い・金) をまとめて、続けて壊れたときに間を空けて鳴らす
	SoundGate blockSound_;
	void PlayBlockSound(uint32_t sound, float volume, float pitch, bool important = false);
	// チャレンジ中の全部の音: 同じ音ごと (連射の音・当たる音など) と、全体で立て続けに鳴るほど小さくする
	std::map<uint32_t, SoundGate> battleSoundGates_;
	SoundGate battleSoundAll_;
	void DropBlocksAbove(const ChallengeBlock&);
	// チャレンジの場の位置 (unit を単位にした、場の真ん中からの x,z と床からの高さ)
	Chrono::Vec ArenaPoint(float x, float z, float y = 0) const;
	// チャレンジの場を見せる (積み木の街か、平らな床か)
	void ShowChallengeStage(entt::registry&);
	// 積み木の街 (ChallengeBlocksLand.cpp。確認用の書き出しは ChallengeBlocksLandCheck.cpp): 見た目の物と、作ったときの unit と場の真ん中 (違えば作り直す)
	std::vector<entt::entity> blocksStage_;
	float blocksStageUnit_ = 0;
	// (作った積み木のステージの種類。Chrono::BlocksLandKind)
	int blocksStageKind_ = -1;
	Chrono::Vec blocksStageAt_{};
	// 積み木の街か・街を作る/見せる・崖と壁と低い橋で体を止める (from は前のフレームの位置)・
	// 体を乗せる傾いた面 (真ん中での高さと傾き)・動いた物が街の物に当たったか (弾)・確認用の書き出し (--blocks-land-check)
	bool BlocksStageActive() const;
	// 結果を「こわした積み木の山」で見せるか (積み木クラッシャーを遊んだあと)・こわした数・積む順の積み木の色と金か (金は最後)
	bool BlocksPileResult() const;
	int BlocksPileCount() const;
	void BlocksPileBlocks(std::vector<Engine::Vector4>& colors, std::vector<bool>& gold) const;
	BlocksPileState pile_;
	// 山の下に置く地球 (半球の形。真ん中から外へ距離の対数で輪を分けて、近くほど細かい。模様もその割合で描いた絵) と月
	uint32_t earthMesh_ = 0, earthTex_ = 0, moonTex_ = 0;
	// (スノードームの村の地球: 同じ絵の陸に雪を積もらせた物。そのステージを始めたときに作る) と、今のステージの地球の絵
	uint32_t earthSnowTex_ = 0;
	// 地球の裏側 (下の半球。月へ伸びる塔の結果で、地球の全体を映すときだけ作る): 形・絵・雪の絵
	uint32_t earthBackMesh_ = 0, earthBackTex_ = 0, earthBackSnowTex_ = 0;
	// 月へ伸びる塔の途中に見える惑星の絵 (火星・木星・土星・金星) と、土星の輪の形
	std::array<uint32_t, 4> planetTex_{};
	uint32_t ringMesh_ = 0, moonMesh_ = 0;
	uint32_t EarthTexture() const;
	// 景色を描く (地球・地面の物・雲・月)
	void DrawPileWorld(GameContext&);
	StageScenery stageScenery_;
	// 遠くの板の絵 (billboards.png)・升ごとの板の形・升ごとの物の幅と高さと家か (1)
	uint32_t boardTex_ = 0;
	std::vector<uint32_t> boardMeshes_;
	std::vector<std::array<float, 3>> boardShapes_;
	void BuildStageScenery();
	void DrawStageScenery(GameContext&, bool ground = true);
	void PreparePileWorld(bool wait);
	// 山を進める (積み木が降る・スライムをてっぺんに乗せる)・描く・カメラ (wanted と view を書きかえる)
	void TickBlocksPile(float dt);
	void DrawBlocksPile(GameContext&);
	void BlocksPileCamera(float dt, Chrono::Vec& wanted, Chrono::Vec& view);
	void ShowBlocksStage(entt::registry&, bool show);
	void BlockBlocksStageBody(Chrono::Vec& at, Chrono::Vec from, float radius) const;
	// 積み木の街で動けなくなった体を、近くの空いた所 (乗れる面の上で、何にも入らない所) へ移す。見つかれば true
	bool UnstickBlocksBody(Chrono::Vec& at, float radius) const;
	float BlocksFootprint(Chrono::Vec at, float fromY, float radius, Chrono::Vec& slope) const;
	// 積み木の街: 体の形の点 (体の右・上・前の座標、原点は体の真下の地面) を、乗っている面の傾きに合わせて回す (ほかの所ではそのまま)
	Chrono::Vec BodyTiltApply(Chrono::Vec local) const;
	float BlocksSettle(
	    Chrono::Vec at, Chrono::Vec from, float radius, float dt, float& fallSpeed, Chrono::Vec& slope) const;
	bool BlocksSweep(
	    Chrono::Vec from, Chrono::Vec to, float lift, Chrono::Vec& hit, Chrono::Vec& normal, bool& wall) const;
	void WriteBlocksLandCheck() const;
	// 実測 (ChallengeMatrix.cpp): 試しを始める・進める (input に歩く向きを入れる)・書き出す
	void StartMatrixTrial();
	void TickChallengeMatrix(GameContext&, float dt, Chrono::Vec& input);
	WeaponCheckState weaponCheck_;
	void TickWeaponCheck(GameContext&, float dt, Chrono::Vec& input);
	// 変形武器の性質の、積み木への効き目 (WeaponFusedShot.cpp): 揺らす (まわりの積み木にも当たる)・ひび (まわりにもひびを入れる)
	void ShakeAround(GameContext&, const BattleTarget& target, float damage, int level);
	void CrackAround(GameContext&, const BattleTarget& target, int level);
	void TickCrackRuns(GameContext&, float dt);
	void WriteChallengeMatrix() const;
	// どのチャレンジでも同じ、自分に効く能力 (回復・急須・リモコン・守る・だるま)
	void ApplyChallengeSelf(Chrono::BattleAction);
	// 今の威力 (体の大きさ x おやつパワー)
	float ChallengePowerNow() const;
	void WriteImpactCheck() const;
	void DrawDevourBattle(GameContext&);
	void DrawDevourBattleUI(GameContext&);
	void DrawDevourBattleRecord(GameContext&);
	void PrepareBattleForTest(entt::registry&);
	void TickBattlePlaced(GameContext&, float dt);
	void DrawBattleProp(GameContext&, uint32_t visual, Chrono::Vec at, float shrink, float yaw, float tilt);
	void BuildBattleArena(entt::registry&);
	entt::entity battleArenaEntity_ = entt::null;
	// ステージの番号・読み込んだか・届いた目標の数・ステージごとの自己ベストの量
	int devourStage_ = 0, devourRank_ = 0;
	bool devourStageLoaded_ = false;
	std::array<float, 8> devourBests_{};
	// 変形チャレンジ: このステージで挑むチャレンジ (ステージを始めるときに決める)・チャレンジへ移る長押しの秒・自分で移ったか・
	// チャレンジごとの自己ベスト (こわした積み木の数。キーは ChallengeBestKey)
	Chrono::ChallengeKind challenge_ = Chrono::ChallengeKind::Blocks;
	float challengeHold_ = 0;
	bool challengeMoved_ = false;
	// 武器づくりへの門: 門・開いたか・開いてからの秒・体が乗っている門 (無ければ -1)・残り時間が流れ込んだ割合 (0〜1。1 で移る)
	std::vector<ExitGate> exitGates_;
	bool exitGatesOpen_ = false;
	float exitGatesAge_ = 0, exitPour_ = 0;
	// 流れ切った後の暗転 (0→1。-1 は暗転していない) と、武器づくりへ移った後の明け (1→0)
	float exitFade_ = -1, exitFadeIn_ = 0;
	void TickExitFade(float dt);
	void DrawExitFade(GameContext&);
	// 流れ切った後の確認の窓「合成フェーズに移行していいですか？」(-1 は出していない。出してからの秒)・選んでいるボタン
	// (0 まだ集める・1 合成に進む)・「まだ集める」を選んだ後、門から出て離すまで流れ込みを戻し続けるか
	// (exitArrowQuiet_: 門の矢印を出さない残りの秒。exitAskForced_: 確認用に検証のシーンが選ぶボタン)
	float exitAsk_ = -1, exitArrowQuiet_ = 0;
	int exitAskPick_ = 1, exitAskForced_ = -1;
	bool exitDeclined_ = false;
	// 確認の窓の間はゲーム全体を止めて窓だけを進める (止めているフレームは true)
	bool TickExitAsk(GameContext&, float dt);
	void DrawExitAsk(GameContext&);
	// 確認の窓 (門の「合成に進む？」と、武器づくりの「cm が残っている」で同じ見た目と操作): 出てからの秒と選んでいるボタン
	// (0 左・1 右)。Tick は決めたボタンを返す (まだなら -1)。左右・マウスで選び、クリック・Enter・Space・A で決め、
	// Backspace・B は左
	static int TickAskPanel(UI::Canvas&, float age, int& pick);
	static void DrawAskPanel(
	    UI::Canvas&, float age, int pick, const std::string& title, const std::string& note, const std::string& left,
	    const std::string& right);
	// 門の方向の矢印 (門が画面の外にあるとき、画面の端にハンマーの丸と矢印を出す)
	void DrawExitGateArrow(GameContext&);
	// 門が開いたときのカメラのカット (-1 は出していない。出してからの秒)・写す門。カットの間はゲーム全体を止める
	float exitCut_ = -1;
	size_t exitCutGate_ = 0;
	bool TickExitGateCut(entt::registry&, GameContext&, float dt);
	// 門を開ける材料の数え始め (ベッドの下のチュートリアルで飲んだ物は数えない: devourEaten_ の番号)
	size_t gateEatenFrom_ = 0;
	int exitGateIn_ = -1;
	// 開いた門の口を示す光の膜 (縁の長さ 2×2 の四角の側面。GimmickCurtain で描く)
	uint32_t exitCurtain_ = 0;
	// 武器づくりへの門を spots に建てる (size は部屋の門に対する大きさの倍率。坂の町は柱ごとに地面の高さから立てる)
	void BuildExitGates(entt::registry&, const std::vector<Chrono::RoomExitGateSpot>& spots, float size);
	void TickExitGates(entt::registry&, float dt);
	void DrawExitGateCurtains(GameContext&);
	void DrawExitGates(GameContext&);
	std::map<std::string, int> challengeBests_;
	void PickChallenge();
	// 成長の間: 長押しか残り時間でチャレンジへ移る (移ったら true)
	bool TickChallengeMove(Chrono::Player&, float dt, bool held);
	// 武器づくりの材料になる物の数 (袋に入る数: 建物を除き、小さい物は束で 1 つ) と、武器づくりへ進めるだけあるか
	// (from: devourEaten_ のこの番号から数える。門を開ける数はベッドの下のチュートリアルの後から: gateEatenFrom_)
	int ChallengeMaterialCount(size_t from = 0) const;
	bool ChallengeMaterialsReady() const;
	bool GateMaterialsReady() const;
	// 画面の上の真ん中の今のフェーズの札 (0 飲みこむ・1 武器づくり・2 こわす)。札の範囲を返す
	// ready は「次へ進める」ようになってからの秒 (-1 はまだ): 今のメダルにチェックを付け、次のメダルを跳ねさせて光らせる
	UI::Rect DrawPhaseBar(UI::Canvas&, int phase, bool draw, float cx = 640, float ready = -1) const;
	void DrawGrowthPhaseBar(GameContext&);
	// 変形アイテムを拾って使える状態か・変形の残り時間・テスト用に全部の形を使うか
	bool devourItemReady_ = false;
	// 設置型の掃除機: 部屋の台座のまわりの輪で変形キーを押すと掃除機になる。使うと休み時間 (rest 秒) は使えない
	struct VacuumStation {
		bool active = false, inside = false;
		Chrono::Vec at{};
		float rest = 0;
	};
	VacuumStation vacuumStation_;
	uint32_t vacuumStationVisual_ = 0xffffffffu;
	// 自動テストで決めた変形アイテムの形 (-1 ならステージの物)
	int devourTestForm_ = -1;
	float devourMorphLeft_ = 0;
	// 台座の上の変形アイテムの高さ
	float devourItemY_ = 0;
	const Chrono::DevourStage& CurrentDevourStage() const {
		return Chrono::DevourStages()[size_t(devourStage_)];
	}
	void LoadDevourStage();
	DevourPlayLog devourLog_;
	int devourEatBy_ = 0;
	std::filesystem::path DevourLogFolder() const;
	void StartDevourLog();
	void TickDevourLog(float dt, uint64_t frame);
	void DevourLogEvent(const std::string&);
	void DevourLogEat(const Chrono::LifeCollectible&, float gain);
	void SaveDevourLog(const char* result);
	// チャレンジ (吸収の後) の記録: 1 回を始める・毎フレーム・終わったら吸収の記録に足して書き直し、challenge.csv に 1 行足す
	void StartChallengeLog();
	void TickChallengeLog(float dt, uint64_t frame);
	void SaveChallengeLog(bool done);
	int DevourAreaAt(Chrono::Vec) const;
	Chrono::Vec DevourHopStep(float dt);
	void DevourSpringLand(entt::registry&, GameContext&);
	// 変形の並び (1 からのキーの順): 吸収モードはステージのアイテムの形だけ・試験場 (全部の形)・戦闘モード
	const std::vector<Chrono::LifeAction>& LifeForms() const;
	int LifeFormIndex() const;
	std::vector<DevourSplashArea> devourSplashes_;
	// エディタでの確認: 0 以上なら、ゲームのスライムをその時間の飛びかかりの形にして見せる (動かない)。
	// 距離は目標までの距離 (体の半径の何倍か)。エディタが毎フレーム hold を戻し、閉じれば止まる
	float devourPreviewTime_ = -1, devourPreviewDistance_ = 3;
	int devourPreviewHold_ = 0;
	bool devourWasPreview_ = false;
	// 前のフレームの飛びかかりの形 (体の半径を単位、進んだ分を含む) とその時間。点の速度をここからの差で求める
	std::vector<Chrono::Vec> devourPosePrevious_;
	float devourPoseAge_ = -1;
	void DevourSplash(Chrono::Vec at, float radius, int count, float strength);
	// 路地の塀・バリケードを吸収の対象にした小物の番号 (塀は CityWalls の順)
	std::vector<int> devourWallProps_;
	int devourBarricadeProp_ = -1;
	void TickDevourBody(entt::registry&, Chrono::Player&, GameContext&, float);
	void DevourTouch(entt::registry&, Chrono::Vec from);
	void TickDevourFlies(entt::registry&, float dt);
	// 飲めない物へぶつかる: 弾かれて体が縮み、飲んだ物が飛び出す
	void DevourBump(entt::registry&, Chrono::Player&, GameContext&, Chrono::Vec source, float impact);
	Chrono::Vec DevourPropBlock(
	    entt::registry&, Chrono::Player&, GameContext&, Chrono::Vec old, Chrono::Vec next, float topSpeed);
	float DevourEat(entt::registry&, size_t index);
	void DevourRemoveProp(entt::registry&, size_t index);
	void DevourShatter(entt::registry&, GameContext&, size_t index);
	void DevourHammerHits(entt::registry&, GameContext&, const Chrono::LifeBody&, int pulse);
	void DevourSmash(entt::registry&, GameContext&, float reach);
	void FinishDevour(Chrono::Player&);
	void DevourShedBody(Chrono::Player&, GameContext&, float damage, Chrono::Vec source);
	void DrawDevourMeals(GameContext&);
	void DrawDevourUI(GameContext&);
	std::vector<DevourEaten> devourEaten_;
	void DevourRecordEaten(const entt::registry&, uint32_t visual);
	void DevourForgetEaten(uint32_t visual);
	DevourShelf shelf_;
	static constexpr float kShelfDive = 2.5f, kShelfDiveTime = 1.f, kShelfPopStart = kShelfDive + kShelfDiveTime + .15f;
	void BuildDevourShelf(const std::vector<std::string>& fresh);
	// 体の中へ入る量 (カメラ 0〜1、流体の見え方 0〜1)
	float DevourShelfDive() const;
	float DevourShelfInterior() const;
	// 升の画面の矩形 (設計座標)
	UI::Rect DevourShelfRect(size_t cell) const;
	// 体の中のカメラの位置と向きを求める (結果のカメラの構図に重ねる)
	void DevourShelfCamera(GameContext&, Chrono::Vec& wanted, Chrono::Vec& view, float ground);
	// 演出を進め、升のクリックを受け取る。操作を使ったら true
	bool UpdateDevourShelf(GameContext&, UI::Canvas&);
	void DrawDevourShelf3D(GameContext&);
	void DrawDevourShelfUI(GameContext&, UI::Canvas&);
	float shelfDepth_ = 6;
	void BuildSlimePlayerDemo(entt::registry&);
	Chrono::Vec ConstrainLifeMovement(Chrono::Vec from, Chrono::Vec to, float radius) const;
	void UpdateSlimePlayerDemo(entt::registry&, Chrono::Player&, GameContext&);
	void DrawSlimePlayerDemoUI(GameContext&);
	// スライムの状態と、研究所のレシピ・素材・クリア数
	Chrono::SlimeLife life_;
	std::array<Chrono::SlimeRecipe, 3> lifeRecipes_{};
	int lifeRecipeSlot_ = 0, lifeMaterials_ = 3, lifeClears_ = 0;
	// 各体の前回の行動と粒子数 (音や演出の切り替えに使う)
	std::array<int, Chrono::LifeBodyCount> lifeLastAction_{};
	// 体ごとの足元の傾き (x 右向き・z 前向きの、1 単位進むごとの高さの変化)。斜面で体の形を傾けるのに使い、なめらかに変える
	std::array<Chrono::Vec, Chrono::LifeBodyCount> lifeSlope_{};
	// 体の形の傾き (lifeSlope_[0] を世界の x・z へ 1 進むごとの高さに直したもの)。積み木の街では流体の床と目の場所に渡し、体の形と合わせる
	Chrono::Vec lifeTiltWorld_{};
	std::array<uint32_t, Chrono::LifeBodyCount> lifeLastCounts_{};
	bool lifeWasLab_ = false, lifeReseed_ = true, lifePreviewEmitted_ = false;
	// 章の見出しを出した段階と、出し始めた時刻 (life_.age)
	int lifeTitleStep_ = -1;
	float lifeTitleStart_ = 0;
	std::vector<SignalWalk> signalWalks_;
	std::vector<SignalPulse> signalPulses_;
	int signalWalkCount_ = 0; // 横断歩道を敷く向きを交互にする
	Chrono::Vec signalItemAt_{};
	static constexpr float SignalItemScale = 1.4f;
	MorphShowcase showcase_;
	// ステージ開始のカメラ演出: 経過時間・スキップの長押しの時間・終わった後の暗転の残り
	// ヒットストップの残り時間 (この間はスライムの世界を止め、カメラの揺れだけを進める)
	float lifeHitStop_ = 0;
	// 武器の形から吸収ボタンで戻ったとき、戻りきったら吸収を始めるための受付の残り時間
	float lifeAbsorbBuffer_ = 0;
	LifeCameraBlend cameraBlend_;
	float cameraHydrant_ = 0;
	// スライムの生活 (SlimeLife.inl) の処理: 触手の描画・研究所・試練・作成・更新・描画・UI・吸収・被弾
	void DrawLifeTentacles(GameContext&, const Chrono::LifeBody&);
	// 分裂と飲み込みの音
	uint32_t lifeSplitSounds_[3]{0xffffffffu, 0xffffffffu, 0xffffffffu}, lifeEngulfSound_ = 0xffffffffu;
	DevourSounds devourSounds_;
	uint32_t devourGulpTurn_ = 0;
	size_t devourVacuumVoice_ = 0;
	float devourNoteAt_ = -1;
	void LoadDevourSounds();
	// 効果音の音量を掛けて鳴らす
	void PlayDevourSound(uint32_t sound, float volume, float pitch = 1);
	// 飲んだ音: 重さで音を選び、コンボの音階を重ねる
	void PlayDevourGulp(float weight, int combo);
	// 残り時間の知らせ (before は前のフレームの残り時間)
	void TickDevourTimeSounds(float before);
	void BuildSlimeLife(entt::registry&);
	void UpdateSlimeLife(entt::registry&, Chrono::Player&, GameContext&);
	bool HandleLifeFramePause(entt::registry&, Chrono::Player&, GameContext&, float dt);
	LifeUnlocks TickLifeFrameTimers(Chrono::Player&, GameContext&, float dt);
	int ReadLifeMorphHotkey(GameContext&, const Chrono::ControlFrame*);
	LifeFrameInput
	    ReadLifeActionInput(entt::registry&, Chrono::Player&, GameContext&, const Chrono::ControlFrame*, bool cutscene);
	void TickLifeTireCharge(GameContext&, Chrono::Vec wish, const LifeFrameInput&, float dt);
	LifeMovement IntegrateLifeMovement(
	    entt::registry&, Chrono::Player&, GameContext&, Chrono::Vec wish, float dt, float speed, bool pouncing,
	    bool jumped);
	LifeMovement UpdateLifeMovement(
	    entt::registry&, Chrono::Player&, GameContext&, const Chrono::ControlFrame*, const LifeFrameInput&,
	    bool cutscene, float dt);
	void UpdateLifeTireDashHits(entt::registry&, Chrono::Player&, GameContext&, Chrono::Vec previous);
	void CollectLifeContacts(entt::registry&, Chrono::Vec previous);
	void UpdateLifeAbsorptionInput(Chrono::Player&, GameContext&, bool absorb, float dt);
	void ApplyLifeLanding(entt::registry&, Chrono::Player&, GameContext&, bool wasGrounded);
	void SyncLifeTransform(entt::registry&, float groundHeight);
	void TickLifeBodyGrabs(entt::registry&, size_t index);
	void TickLifeBodyWeapon(
	    entt::registry&, Chrono::Player&, GameContext&, size_t index, const LifeFrameInput&, float dt);
	void TickLifeBodyRecovery(Chrono::LifeBody&);
	void TickLifeBodyActions(entt::registry&, Chrono::Player&, GameContext&, const LifeFrameInput&, float dt);
	void UpdateLifeContactDamage(entt::registry&, Chrono::Player&, GameContext&, Chrono::Vec previous, float dt);
	void NotifyLifeUnlocks(entt::registry&, GameContext&, const LifeUnlocks& previous);
	void FinishLifeFrame(
	    entt::registry&, Chrono::Player&, GameContext&, const Chrono::ControlFrame*, bool cutscene, float dt);
	void DrawSlimeLife(entt::registry&, GameContext&);
	void DrawSlimeLifeUI(entt::registry&, GameContext&);
	void SyncSlimeBodies(GameContext&);
	void MeasureDevourBody(GameContext&);
	void DamageSlimeLife(entt::registry&, Chrono::Player&, float, GameContext&, Chrono::Vec);
	void LifeHit(
	    entt::registry&, Chrono::Player&, GameContext&, uint32_t, float,
	    Chrono::LifeAction source = Chrono::LifeAction::Idle, Chrono::Vec from = {});
	bool StartLifeAbsorb(int);
	void CityTireDashHits(entt::registry&, GameContext&, const Chrono::LifeBody&, uint64_t);
	void TickLifeChild(entt::registry&, Chrono::Player&, GameContext&, size_t, float);
	void DrawLifeChildMarkers(GameContext&);
	void DrawLifeEnemyMarkers(GameContext&);
	void StartMorphShowcase(entt::registry&, GameContext&, Chrono::LifeAction);
	void UpdateMorphShowcase(entt::registry&, Chrono::Player&, GameContext&, float);
	void DrawMorphShowcase(GameContext&);
	// ステージ開始のカメラ演出 (SlimeIntro.cpp) の更新・描画
	// 手応え (ヒットストップ・カメラの揺れ・コントローラーの振動) を at で起こす。scale で揺れと振動の強さを変える
	void LifeImpact(
	    GameContext&, const LifeImpactSpec&, Chrono::Vec at, Chrono::Vec direction = {0, 1, 0}, float scale = 1);
	void FireSignal(entt::registry&, Chrono::Player&, GameContext&, Chrono::SignalColor);
	void UpdateSignalEffects(entt::registry&, Chrono::Player&, GameContext&, float);
	void DrawSignal(GameContext&);
	void DrawSignalUI(GameContext&);
	bool SaveSlimeLab();
	// 消火栓の水 (SlimeHydrant.inl): 水の発射と狙いの更新
	void UpdateHydrantWater(entt::registry&, Chrono::Player&, GameContext&, float, bool, bool);
	void UpdateHydrantAim(GameContext&);
	Chrono::HydrantAim hydrantAim_{};
	uint64_t hydrantWaterSerial_ = 0;
	// 吸収モードのステージを作る道具 (街のステージの材質と色の補正を借りる)
	struct StageTools {
		std::function<const CityModel&(int)> surface;
		std::function<DirectX::XMFLOAT4(int)> tint;
	};
	void BuildRoomGround(CityParts::CityBuilder&);
	void BuildRoomStage(entt::registry&, const StageTools&);
	void BuildRoomSets(entt::registry&);
	void BuildRoomGimmicks(entt::registry&);
	void BuildSlopeTown(entt::registry&, const StageTools&);
	bool GimmickClear(Chrono::Vec at, float margin) const;
	// lowFeet_: 置いた物を、地面に触れる部分だけで体を止める (坂の町)。BeginLowProps で戻る
	std::map<std::string, LowModel> lowModels_;
	uint32_t lowPalette_ = 0;
	std::vector<uint32_t> lowMaps_;
	float lowOcclude_ = 12;
	bool lowFeet_ = false;
	const LowModel& LowModelOf(const std::string& id);
	float LowScaleFor(const std::string& id, float width);
	void BeginLowProps(float occludeHeight);
	entt::entity LowProp(
	    entt::registry& r, const std::string& id, Chrono::Vec at, float scale, float yaw, float fill,
	    Engine::Vector4 tint = {1, 1, 1, 1}, float tilt = 0);
	// 置いた物の細い部分 (脚・頭の板など) を、カメラを遮る判定の parts に加える
	void AddThinOccluderParts(
	    entt::registry& r, entt::entity e, const std::string& id, Chrono::Vec at, float scale, float yaw);
	void BuildStageItem(entt::registry&, const StageTools&);
	// 建物の敷地と、敷地ごとの吸収の対象の番号 (life_.props の番号。建物は飲み込むまで通れない)
	std::vector<Chrono::StageLot> stageLots_;
	// 床に立つギミックの看板 (旗) の足元。土台はなだらかな丸い坂として乗り越え、柱だけは丸く押し出して横へ滑らせる
	std::vector<Chrono::Vec> gimmickSigns_;
	float GimmickSignGround(Chrono::Vec at) const;
	Chrono::Vec GimmickSignSlide(Chrono::Vec at, float bodyRadius) const;
	// 建物の残りの部位と当たり判定 (飲み込んだら隠し、当たり判定は消す)。キーは life_.props の番号
	std::unordered_map<size_t, std::vector<entt::entity>> devourBuildingParts_;
	// 吸収モードの地図の中で、半径 margin の体が歩けるか
	bool DevourWalkable(Chrono::Vec p, float margin) const;
	std::vector<CityGlow> cityGlows_;
	// 小物の見た目・小物・バリケード・弾・破片・衝撃の一覧
	std::map<uint32_t, CityPropVisual> cityVisuals_;
	std::vector<CityPropSeed> cityProps_;
	std::vector<CityPlank> cityBarricade_;
	std::vector<CityWallState> cityWalls_;
	std::vector<CityFire> cityFires_;
	std::vector<CityShot> cityShots_;
	std::vector<CityDebris> cityDebris_;
	std::vector<CityStomp> cityStomps_;
	// 街の敵とバリケード・門のモデル
	CityModel cityRat_, cityCannon_, cityWood_, cityStoneSkin_, cityIron_, cityArmor_, cityBlock_;
	uint32_t cityCube_ = 0;
	// 門のエンティティと門の状態・体力・揺れ・ヒントの時間
	entt::entity cityGateEntity_ = entt::null;
	Chrono::CityGates cityGates_{};
	float cityBarricadeHealth_ = 0, cityGateHealth_ = 0, cityBarricadeShake_ = 0, cityGateShake_ = 0,
	      cityHintClock_ = 0;
	uint64_t cityBarricadeHit_ = 0, cityGateHit_ = 0;
	int cityGateProp_ = -1, cityAnnounced_ = -1;
	bool cityGateUnlocked_ = false, cityHammerAnnounced_ = false;
	// 街のステージの作成・敵の出現・門の破壊・武器の当たり・更新・描画
	void BuildCityStage(entt::registry&);
	void BreakCityGate(entt::registry&, bool barricade, bool absorbed);
	void BreakCityWall(size_t, bool absorbed = false);
	void ResetCityHazards();
	void CityWeaponHits(entt::registry&, GameContext&, const Chrono::LifeBody&, int pulse, uint64_t hitKey);
	void UpdateCityStage(entt::registry&, Chrono::Player&, GameContext&, float);
	void DrawCityStage(GameContext&);
	bool DrawCityPropInTentacle(GameContext&, uint32_t visual, Chrono::Vec at, float shrink);
	// 群れの敵 (HordeCombat.inl / SwarmStates.inl) とその演出・メッシュ・出現の時間
	std::vector<Chrono::SwarmEnemy> swarm_;
	std::vector<SwarmEffect> swarmEffects_;
	std::array<SwarmMesh, 3> swarmMeshes_{};
	uint32_t swarmQuad_ = 0, swarmNextId_ = 1;
	float swarmSpawnClock_ = 0, swarmSoundClock_ = 0, swarmAttackClock_ = 0;
	int swarmAttackBurst_ = 0;
	size_t swarmAttackCursor_ = 0;
	bool swarmRestPending_ = false;
	Chrono::Vec swarmEmergenceAt_{};
	// 群れの作成・描画
	void BuildSwarm(entt::registry&);
	void DrawSwarm(entt::registry&, GameContext&);
	// インク (ChronoInk.cpp): カメラが潜らないための地面の面・作成・カメラ
	// こぼれた液体の管のメッシュ
	uint32_t slimeBeamMesh_ = 0;
	std::vector<Chrono::InkSurface> inkSurfaces_;
	void BuildInk(entt::registry&);
	void InkCamera(entt::registry&, Chrono::Player&, GameContext&);
	// インクの地面の高さ
	float InkGround(Chrono::Vec, int* = nullptr) const;
	using V = Chrono::Vec;
	// シーン・プレイヤー
	GameScene* scene_;
	entt::entity player_ = entt::null;
	// 当たり判定に使う箱 (地形)
	std::vector<Chrono::Bounds> solids_;
	// カメラの追従・構図・ポスト効果の強さ・音・テクスチャ
	V cameraFollow_{};
	bool cameraReady_ = false;
	// 街のカメラ: 後ろが塞がれたときに持ち上げる量と、届く距離の割合 (なめらかに戻す)
	float cameraLift_ = 0, cameraReach_ = 1;
	// 坂の町で、地形のせいでカメラを動かしている量 (持ち上げ・体へ寄せる。段の縁を越えるたびに跳ねないよう、時間をかけて変える)
	Chrono::Vec slopeCameraShift_{};
	// カメラの注視点の体の中心からのずれ (坂の町ではなめらかに追わせる)
	Chrono::Vec cameraSubjectOffset_{};
	float postStrength_ = 0;
	// 大きい物を飲んで育つ演出: 遅くなる時間の最初の長さ (物の大きさ)・飲んだ瞬間から 1→0 に減る画面の縁の光
	float devourHeavyPeak_ = 0, devourHeavyKick_ = 0;
	uint32_t hitSound_ = 0xffffffff, coreSound_ = 0xffffffff;
	uint32_t white_ = 0, sphere_ = 0, plane_ = 0, cube_ = 0, disc_ = 0;
	// 状態 (初期化済み・終了・勝利・前フレームの入力)
	bool initialized_ = false, finished_ = false, won_ = false, prevSpace_ = false;
	bool diagnostic_ = false;
	// カメラ (向き・距離・肩越し・視野角・補助・揺れの設定)
	float yaw_ = 0, pitch_ = 0.16f, finishAge_ = 0;
	float devourHudCm_ = 0, resultCameraAge_ = 0, resultLo_ = 0, resultHi_ = 0, resultNear_ = 0, resultFar_ = 0,
	      resultTopY_ = 0;
	static constexpr float kResultFreezeAge = .95f, kResultSettledAge = 1.3f;
	float resultLeft_ = 0, resultRight_ = 0, resultTop_ = 0;
	bool resultScreenSet_ = false;
	bool resultMeasured_ = false;
	Chrono::Vec resultOrigin_{};
	std::vector<entt::entity> resultHidden_;
	float fov_ = 1.0472f;
	int shakeSetting_ = 2;
	bool prevShake_ = false;
	// 対象へ届くか / メッシュや箱の作成 / 当たり判定の箱の記録
	entt::entity Mesh(entt::registry&, const std::string&, const std::string&, V, V);
	void CacheSolids(entt::registry&);
	// 当たり判定 (移動の掃引・空いているか・壁に沿った移動・中心)
	bool Sweep(V, V, V, float&, V&) const;
	bool Clear(V, V, float = 0) const;
	V Move(V, V, V, bool&, V* = nullptr) const;
	// 攻撃の対象選び・射撃・命中・被弾・反応
	void Damage(entt::registry&, Chrono::Player&, float, GameContext&, V, float perfectWindow = .12f);
	// チェインの失敗・演出・プレイヤー・ワールド・ボス・カメラの更新と終了
	void Presentation(entt::registry&, Chrono::Player&, GameContext&);
	void Finish(Chrono::Player&, bool);
};
} // namespace Game
