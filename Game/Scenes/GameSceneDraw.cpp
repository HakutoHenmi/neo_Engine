// GameSceneDraw.cpp
// GameScene の描画: 流体 (スライム・水) の設定、メッシュの描画、ポーズ画面、各システムの描画。
// Draw は手順ごとの関数 (GatherPlayerDrawState・UploadFluidColliders・UpdatePlayerSlimeFluid・DrawSceneMeshes など) を順に呼ぶ。
#include <cfloat>
// シーンの BGM
#include "../UI/SceneMusic.h"
// Windows のヘッダーの min / max マクロを止める
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "./GameScene.h"
#include "./GameSceneConstants.h"
// プレイヤー向けの UI (共通部品・グラフィック設定)
#include "../UI/GameUI.h"
#include "../UI/GraphicsUI.h"
#include "../UI/OptionsUI.h"
#include "../UI/CoachUI.h"
#include "../Chrono/WeaponCraftRules.h"
// 流体の放出と時間の管理 (エンジン側)
#include "../../Engine/Fluid/FluidEmission.h"
#include "../../Engine/Time/TimeManager.h"
#include "../ObjectTypes.h"
// 音・パス・シーン管理 (エンジン側)
#include "../../Engine/Core/Audio.h"
#include "../../Engine/Core/PathUtils.h"
#include "../../Engine/Scene/SceneManager.h"
// エディタとスクリプト
#include "../Editor/EditorUI.h"
#include "../Scripts/ScriptEngine.h"
#include "../Scripts/ScriptLifecycle.h"
// ゲームの処理を分担するシステム群
#include "../Systems/AudioSystem.h"
#include "../Systems/CleanupSystem.h"
#include "../../Engine/Core/Input.h" // キーボード・マウス入力

#include "../Systems/MotionSystem.h" // キーフレームのモーション
#include "../Systems/PhysicsSystem.h"
#include "../Systems/ChronoSystem.h"

#include "../Systems/ScriptSystem.h"
#include "../Systems/UISystem.h"
// Web プロファイラ (外部ツールから値を見たり変えたりする)
#include "../../Engine/Core/NetworkProfiler.h"
// JSON の読み書き
#include "../../Engine/ThirdParty/nlohmann/json.hpp"
#include "../../externals/imgui/imgui.h" // ImGui (エディタの画面)
#include <Windows.h>                     // デバッグ出力 (OutputDebugStringA) を使うため
#include <algorithm>
#include <cmath>
#include <filesystem> // 空のテクスチャ検索などのファイル操作

namespace Game {

using namespace GameSceneConstants;

namespace {
// Scene ビュー表示中は、描画の間だけ camera_ にエディタカメラを入れる。
// 描画処理 (ChronoSystem など) は ctx.camera = &camera_ を参照するため、全体がエディタ視点で描かれる。
// 描画中にカメラへ書き込まれても、終了時にゲームカメラを書き戻すので更新処理には影響しない
class ViewCameraScope {
public:
	ViewCameraScope(Engine::Camera& gameCamera, const Engine::Camera& editorCamera, bool active)
	    : camera_(gameCamera), active_(active) {
		// 有効なときだけ、ゲームのカメラを覚えてエディタのカメラに差し替える
		if (!active_)
			return;
		saved_ = gameCamera;
		gameCamera = editorCamera;
	}
	// 終わったらゲームのカメラに戻す
	~ViewCameraScope() {
		if (active_)
			camera_ = saved_;
	}
	// コピーはできない
	ViewCameraScope(const ViewCameraScope&) = delete;
	ViewCameraScope& operator=(const ViewCameraScope&) = delete;

private:
	// 差し替えたカメラ・元のカメラ・有効か
	Engine::Camera& camera_;
	Engine::Camera saved_;
	bool active_;
};
} // namespace

// 描画: 流体の設定・メッシュ・パーティクル・ギズモ・ゲーム内 UI
void GameScene::Draw() {
	// 描画の窓口が無ければ何もしない
	if (!renderer_)
		return;
	// Scene ビューなら描画の間だけエディタのカメラにする
	ViewCameraScope viewCamera(camera_, editorCamera_, editorView_ == EditorView::Scene);

	// プレイヤーの位置・大きさ・死亡の状態 (流体の描画に使う)
	PlayerDrawState player = GatherPlayerDrawState();

	// 流体がぶつかる箱 (壁と既定のタグ) を渡す
	UploadFluidColliders();

	// プレイヤーがいないときの流体の中心 (水のプレビュー用)
	UpdateFluidPreviewCore(player);

	// 流体エミッターから粒子を出す
	UpdateFluidEmitters(player);

	// プレイヤーのスライム (GPU 流体)
	UpdatePlayerSlimeFluid(player);

	// 描画に使うカメラを渡す
	renderer_->SetCamera(camera_);
#ifdef USE_IMGUI
	// ギズモは Unity と同様に Scene ビューだけに描く (Game ビューは実際のゲーム画面)
	if (editorView_ == EditorView::Scene) {
		DrawEditorGizmos();
	}
#endif

	// プレイヤーの位置をレンダラーへ渡す (タグのキャッシュで素早く探す)
	const auto& players = GetEntitiesByTag(TagType::Player);
	if (!players.empty()) {
		const entt::entity playerEntity = players[0];
		if (registry_.valid(playerEntity) && registry_.all_of<TransformComponent>(playerEntity)) {
			auto& tc = registry_.get<TransformComponent>(playerEntity);
			renderer_->SetPlayerPos(Engine::Vector3{tc.translate.x, tc.translate.y, tc.translate.z});
		}
	}

	// メッシュを描く (不透明な物の後に半透明の物)
	DrawSceneMeshes();

#if defined(USE_IMGUI) && !defined(NDEBUG)
	// Scene ビューのときだけ、選択中の強調とライトの印を描く
	if (editorView_ == EditorView::Scene) {
		DrawSelectionHighlight();
		DrawLightGizmos();
	}
#endif
	// パーティクルの描画
	auto peView = registry_.view<ParticleEmitterComponent>();
	peView.each([&](auto, ParticleEmitterComponent& pe) {
		// 有効なものだけ描く
		if (pe.enabled) {
			pe.emitter.Draw(camera_);
		}
	});

	// 旧: CPU 計算のスライム描画 (軽量なスライム用シェーダーに置き換えたので無効)
	renderer_->SetCustomDrawJob(nullptr);

	// Scene ビューは Unity と同様にゲーム内 UI (ポーズ画面・HUD) を重ねず、空間だけを見せる
	const bool sceneView = editorView_ == EditorView::Scene;
	// ポーズ中: グラフィック設定画面またはポーズメニューを描く
	if (isPlaying_ && isPaused_) {
		DrawPausedWorld(sceneView);
		// Scene ビューでは何も重ねない
		if (sceneView)
			return;
		// メニューは、後ろに残した画面の文字よりも上に重ねる
		UI::Coach::OnTop top(renderer_);
		// UI の描画先 (エディタの Game ビューならマウス座標を上書きする)
		UI::Canvas ui(renderer_, ctx_.viewportSize.x, ctx_.viewportSize.y);
		if (ctx_.useOverrideMouse)
			ui.SetPointer(ctx_.overrideMouseX, ctx_.overrideMouseY);
		// グラフィック設定画面 (保存に失敗したら注意を出す)
		if (graphicsOpen_) {
			UI::DrawGraphics(ui, *renderer_);
			if (graphicsSaveFailed_)
				ui.Text(
				    UI::Str("pause.saveFailed"), kSaveFailedTextX, kSaveFailedTextY, kSaveFailedTextSize,
				    UI::Scale::Red, UI::Scale::Jp);
			return;
		}
		if (optionsOpen_) {
			UI::DrawOptions(ui, optionsRow_, true, optionsSaveFailed_);
			return;
		}
		// 吸収モードのポーズ: 止まったゲームの上に物差しのメニューを出す
		if (chronoSystem_ && chronoSystem_->DevourMode()) {
			// 変形武器を作る画面は同じ黄色なので、暗くしてメニューと見分けられるようにする
			if (Chrono::CraftScreenOpen())
				ui.Fill({-200, -200, 1680, 1120}, {0, 0, 0, .55f});
			const auto view = UI::Scale::MakePauseView(
			    chronoSystem_->DevourStageInfo(), chronoSystem_->LifeState().bodies[0].mass,
			    chronoSystem_->DevourPauseTimeLeft());
			UI::Scale::Pause(ui, view, pauseMenu_, UI::Seconds() - pauseOpenedAt_);
			return;
		}
		// (吸収モードでないときの) ポーズメニュー
		ui.Pause();
		// 右上のグラフィック設定ボタン
		ui.Button(
		    UI::GraphicsButton, UI::Str(UI::UsingPad() ? "pause.graphics" : "pause.graphicsKey"), false,
		    "xbox_button_view");
		return;
	}
	// 各システムの描画
	for (auto& system : systems_) {
		system->Draw(registry_, ctx_);
		// スライム本編の HUD は Renderer::EndFrame でまとめて描かれる前に登録する
		if (chronoMode_ && isPlaying_ && !sceneView)
			system->DrawUI(registry_, ctx_);
	}
}

// ポーズ中の世界: 各システムの物 (体の中の物・積み木・作る画面の背景など) を、時間を進めずに描く。
// 描かないと、ポーズした瞬間にそれらだけが消えて見える
void GameScene::DrawPausedWorld(bool sceneView) {
	const float dt = ctx_.dt;
	ctx_.dt = 0;
	ctx_.paused = true;
	for (auto& system : systems_) {
		system->Draw(registry_, ctx_);
		// (画面いっぱいの設定画面を開いている間は、後ろの UI は要らない)
		if (chronoMode_ && !sceneView && !graphicsOpen_ && !optionsOpen_)
			system->DrawUI(registry_, ctx_);
	}
	ctx_.paused = false;
	ctx_.dt = dt;
}

// ゲーム内 UI の描画 (旧アクションゲームのシステムが使う)
void GameScene::DrawUI() {
	// 描画の窓口が無ければ何もしない
	if (!renderer_)
		return;

	// Scene ビューではゲームの HUD を描かない (Draw と同じ扱い)
	if (!isPlaying_ || editorView_ == EditorView::Scene)
		return;
	// 本編以外 (エディタで開いたシーン) では、各システムの UI を描く
	for (auto& sys : systems_) {
		if (!chronoMode_)
			sys->DrawUI(registry_, ctx_);
	}
}

// ステージクリアしたか (本編は ChronoSystem の終了判定)
bool GameScene::IsStageClear() const {
	return chronoSystem_ && chronoSystem_->Finished();
}

// プレイヤーを探し、流体の描画に使う位置・大きさ・死亡の状態をまとめて返す
GameScene::PlayerDrawState GameScene::GatherPlayerDrawState() {
	// プレイヤーの位置・大きさ (流体の描画に使う)
	DirectX::XMFLOAT3 corePos = PlayerFluid::kDefaultCore;
	DirectX::XMFLOAT3 blobRadii = PlayerFluid::kDefaultRadii;
	bool hasPlayerSlime = false;
	bool isPlayerDead = false;

	// プレイヤーを探し、位置・死亡の状態を読む
	const auto& playersForCore = GetEntitiesByTag(TagType::Player);
	// プレイヤーのエンティティ
	entt::entity playerEntity = entt::null;
	if (!playersForCore.empty() && registry_.valid(playersForCore[0])) {
		playerEntity = playersForCore[0];
		// 位置と大きさ
		if (registry_.all_of<TransformComponent>(playerEntity)) {
			auto& tc = registry_.get<TransformComponent>(playerEntity);
			corePos = {tc.translate.x, tc.translate.y, tc.translate.z};
			blobRadii = {tc.scale.x, tc.scale.y, tc.scale.z};
		}
		// 死んでいるか
		if (registry_.all_of<HealthComponent>(playerEntity)) {
			const auto& hc = registry_.get<HealthComponent>(playerEntity);
			isPlayerDead = hc.IsDead() || hc.Hp() <= 0.0f;
		}
	}
	return {corePos, blobRadii, hasPlayerSlime, isPlayerDead, playerEntity};
}

// 流体がぶつかる箱をレンダラーへ渡す
void GameScene::UploadFluidColliders() {
	// 流体エミッターは当たり判定用の箱が必要 (プレイヤーがいないプレビューも含む)。壁と既定タグの箱を AABB にして渡す
	std::vector<Engine::Renderer::FluidAABB> fluidAABBs;
	// 箱の当たり判定を持つエンティティを調べる
	auto aabbView = registry_.view<TransformComponent, BoxColliderComponent>();
	aabbView.each([&](entt::entity entity, TransformComponent&, BoxColliderComponent& bc) {
		// 無効なものとすり抜けるものは除く
		if (!bc.enabled || bc.isTrigger)
			return;
		// 壁と既定のタグだけ
		const auto* tag = registry_.try_get<TagComponent>(entity);
		if (!tag || (tag->tag != TagType::Wall && tag->tag != TagType::Default))
			return;
		// ワールド行列
		const auto matrix = GetWorldMatrix(static_cast<int>(entity));
		const auto world = DirectX::XMLoadFloat4x4(reinterpret_cast<const DirectX::XMFLOAT4X4*>(&matrix));
		// 最小・最大の点
		DirectX::XMVECTOR lo = DirectX::XMVectorReplicate(FLT_MAX);
		DirectX::XMVECTOR hi = DirectX::XMVectorReplicate(-FLT_MAX);
		// 箱の 8 つの角をワールド座標にして、最小・最大を広げる
		for (int corner = 0; corner < kBoxCornerCount; ++corner) {
			const auto local = DirectX::XMVectorSet(
			    bc.center.x + ((corner & 1) ? .5f : -.5f) * bc.size.x,
			    bc.center.y + ((corner & 2) ? .5f : -.5f) * bc.size.y,
			    bc.center.z + ((corner & 4) ? .5f : -.5f) * bc.size.z, 1);
			const auto point = DirectX::XMVector3TransformCoord(local, world);
			lo = DirectX::XMVectorMin(lo, point);
			hi = DirectX::XMVectorMax(hi, point);
		}
		// AABB にして一覧へ追加する
		Engine::Renderer::FluidAABB box{};
		DirectX::XMStoreFloat3(reinterpret_cast<DirectX::XMFLOAT3*>(&box.min), lo);
		DirectX::XMStoreFloat3(reinterpret_cast<DirectX::XMFLOAT3*>(&box.max), hi);
		fluidAABBs.push_back(box);
	});
	// レンダラーへ渡す
	renderer_->SetFluidAABBs(fluidAABBs);
}

// プレイヤーがいないとき (水のプレビューなど) の流体の中心を決める
void GameScene::UpdateFluidPreviewCore(PlayerDrawState& player) {
	auto& corePos = player.corePos;
	auto& playerEntity = player.playerEntity;
	// プレイヤーがいないとき (水のプレビューなど) は、最初の流体エミッター付近を高画質で描く
	if (!registry_.valid(playerEntity)) {
		// プレイヤーがいなくてもプレビューの周りは高画質で再構成する
		// 流体エミッターを探す
		auto sources = registry_.view<TransformComponent, FluidEmitterComponent>();
		if (sources.begin() != sources.end()) {
			// 最初のエミッターの少し下を中心にする
			const auto source = *sources.begin();
			const auto matrix = GetWorldMatrix(static_cast<int>(source));
			corePos = {matrix.m[3][0], matrix.m[3][1] - PlayerFluid::kPreviewCoreDrop, matrix.m[3][2]};
		}
		// 中心だけ渡し、引き寄せ・分身・糸は無効にする
		renderer_->SetGPUFluidCore({corePos.x, corePos.y, corePos.z}, 0);
		renderer_->SetGPUFluidDecoy({0, kHiddenDecoyY, 0}, 0, {1, 1, 1}, {0, 0, 1});
		renderer_->SetGPUFluidTether({}, false);
		renderer_->SetChronoFluidPresentation(1, 0, false);
	}
}

// エディタで置いた流体エミッターから粒子を出す (水の真下にいるプレイヤーは回復する)
void GameScene::UpdateFluidEmitters(const PlayerDrawState& player) {
	const auto& corePos = player.corePos;
	const auto playerEntity = player.playerEntity;
	// エディタで自由に置ける流体エミッターの処理 (プレイヤーの有無や表示に関係なく動かす)
	{
		// 流体エミッターごとに、毎フレームの粒子数 (端数と上限を考慮) を GPU 流体へ追加する
		auto emitterView = registry_.view<TransformComponent, FluidEmitterComponent>();
		emitterView.each([&](entt::entity e, TransformComponent&, FluidEmitterComponent& fec) {
			// 無効か、出す数が 0 なら何もしない
			if (!fec.enabled || fec.emitCountPerFrame <= 0)
				return;

			// ワールド座標での位置・初速・色
			const auto world = GetWorldMatrix(static_cast<int>(e));
			Engine::Vector3 pos = {world.m[3][0], world.m[3][1], world.m[3][2]};
			Engine::Vector3 vel = {fec.velocity.x, fec.velocity.y, fec.velocity.z};
			Engine::Vector4 col = {fec.color.x, fec.color.y, fec.color.z, fec.color.w};

			// 毎フレーム粒子を出す
			const int emitCount = Engine::LimitFluidEmission(
			    Engine::AccumulateFluidEmission(
			        fec.emitCountPerFrame, Engine::TimeManager::GetInstance().GetDeltaTime(), fec.emissionRemainder),
			    fec.particleLimit, fec.emittedParticles);
			// GPU 流体へ追加する
			renderer_->EmitGPUFluid(pos, vel, col, emitCount, fec.fluidType, fec.retainWater);

			// 水 (fluidType >= 0.5) の真下 (半径 1.5 以内) にプレイヤーがいれば HP を回復する
			if (isPlaying_ && !isPaused_ && fec.fluidType >= WaterHeal::kWaterTypeThreshold &&
			    registry_.valid(playerEntity)) {
				// エミッターとプレイヤーの水平の差
				float dx = corePos.x - pos.x;
				float dz = corePos.z - pos.z;
				if (dx * dx + dz * dz < WaterHeal::kRadius * WaterHeal::kRadius) {
					if (registry_.all_of<HealthComponent>(playerEntity)) {
						auto& hc = registry_.get<HealthComponent>(playerEntity);
						// 回復の間隔を数える (関数をまたいで覚えておく)
						static float healTimer = 0.0f;
						healTimer += ctx_.dt;
						if (healTimer > WaterHeal::kInterval) {
							healTimer = 0.0f;
							hc.RecoverHp(1);
						}
					}
				}
			}
		});
	}
}

// プレイヤーのスライム: 見た目を GPU 流体で描くための設定
void GameScene::UpdatePlayerSlimeFluid(PlayerDrawState& player) {
	auto& corePos = player.corePos;
	auto& blobRadii = player.blobRadii;
	auto& hasPlayerSlime = player.hasPlayerSlime;
	auto& isPlayerDead = player.isPlayerDead;
	auto& playerEntity = player.playerEntity;
	// プレイヤーのスライム: 見た目は GPU 流体で描き、元のメッシュは非表示にする
	if (registry_.valid(playerEntity) && registry_.all_of<MeshRendererComponent>(playerEntity)) {
		// プレイヤーの見た目
		auto& mr = registry_.get<MeshRendererComponent>(playerEntity);

		// 元のモデルが読めたら、GPU 流体のスライムで描く準備ができたとみなす
		if (!playerSlimeReady_)
			playerSlimeReady_ = renderer_->GetModel(mr.modelHandle) != nullptr;

		if (playerSlimeReady_ && registry_.all_of<TransformComponent>(playerEntity)) {
			// 元のメッシュは描かず、GPU 流体のスライムで描く
			mr.enabled = false;

			if (!gpuSlimeEmitted_) {
				// 最初の1回だけ、大量の GPU 流体粒子を体の中心に放出する
				// スライムの色 (変形の見本があればその色)
				Engine::Vector4 pColor = {Chrono::SlimeRed, Chrono::SlimeGreen, Chrono::SlimeBlue, 1.0f};
				if (!renderer_->fluidMorphTargets_.empty())
					pColor = renderer_->fluidMorphTargets_.front().color;
				// プレイヤーの粒子数だけ出す
				renderer_->EmitGPUFluid(
				    {corePos.x, corePos.y, corePos.z}, {0, -PlayerFluid::kSpawnFallSpeed, 0}, pColor,
				    Engine::Renderer::kPlayerFluidParticles);
				gpuSlimeEmitted_ = true;
			}

			// 状態で引き寄せる力を変える (死亡中は 0、通常は強く)
			float attraction = isPlayerDead ? 0.0f : PlayerFluid::kAttraction;

			// 流体の中心 (圧力の源) を体の少し上に置く
			Engine::Vector3 targetCore = {corePos.x, corePos.y + PlayerFluid::kCoreLift, corePos.z};
			// 向き (回転行列の Z 軸)
			auto& playerTc = registry_.get<TransformComponent>(playerEntity);
			Engine::Matrix4x4 mat = playerTc.GetTransform().ToMatrix();
			Engine::Vector3 forward = {mat.m[2][0], mat.m[2][1], mat.m[2][2]};
			// 大きさ
			Engine::Vector3 scaleVec = {blobRadii.x, blobRadii.y, blobRadii.z};
			// スライム本編: 地面の傾き・顔の向き・体の形 (伸び・空中・動き)・質量を流体へ渡す
			if (chronoMode_) {
				// 地面の傾き・高さを渡す
				if (auto* ink = registry_.try_get<Chrono::InkPlayer>(playerEntity)) {
					renderer_->SetSlimeGround(
					    {ink->groundSlope.x, ink->groundHeight, ink->groundSlope.z},
					    registry_.get<Chrono::Player>(playerEntity).grounded);
					renderer_->SetSlimeFaceCamera(chronoSystem_ ? chronoSystem_->DevourResultFace() : 0.f);
					scaleVec = {ink->fluidAspect, ink->airBlend, ink->fluidMotion};
					forward = {ink->fluidDirection.x, 0, ink->fluidDirection.z};
				}
				// 質量 (体力)。変形の見本があれば最大にする
				float mass = registry_.get<HealthComponent>(playerEntity).Hp();
				if (!renderer_->fluidMorphTargets_.empty())
					mass = Chrono::SlimeMaximumMass;
				if (auto* ink = registry_.try_get<Chrono::InkPlayer>(playerEntity);
				    ink && ink->perfectAge >= 0 && ink->perfectAge < PlayerFluid::kPerfectShrinkSeconds) {
					mass *= PlayerFluid::kPerfectShrinkScale; // 一瞬だけ見た目を縮める (ゲーム上の質量は変えない)
				}
				// 流体の大きさの基準 (100) に換算する
				if (registry_.all_of<Chrono::InkPlayer>(playerEntity)) {
					mass *= PlayerFluid::kMassScale / Chrono::SlimeMaximumMass;
				}
				// 中心・引き寄せ・大きさ・向き・状態を渡す
				const auto* inkPlayer = registry_.try_get<Chrono::InkPlayer>(playerEntity);
				float fluidMode = PlayerFluid::kModeDefault;
				if (inkPlayer) {
					fluidMode = inkPlayer->dodgeLiquid ? PlayerFluid::kModeDodgeLiquid : PlayerFluid::kModeInkPlayer;
				}
				renderer_->SetGPUFluidCore(targetCore, attraction, scaleVec, forward, fluidMode, mass);
				// 被弾時の点滅・不安定時の明滅、ヒットストップ中の停止、触手を伸ばしている間の糸
				if (auto* action = registry_.try_get<Chrono::Player>(playerEntity)) {
					// 被弾直後は激しく点滅する
					float flash = 0.0f;
					if (action->damageAge < PlayerFluid::kDamageFlashSeconds &&
					    std::sin(action->damageAge * PlayerFluid::kDamageFlashFrequency) > 0) {
						flash = PlayerFluid::kDamageFlashIntensity;
					}
					// 不安定さがしきい値を超えたらゆっくり明滅する
					if (action->instability > PlayerFluid::kUnstableThreshold) {
						const float wave =
						    0.5f + 0.5f * std::sin(action->stats.seconds * PlayerFluid::kUnstablePulseFrequency);
						flash = std::max(flash, PlayerFluid::kUnstablePulseIntensity * wave);
					}
					// カメラ用の透明度・点滅・止めるか (ポーズ中かヒットストップ中) を渡す
					renderer_->SetChronoFluidPresentation(
					    action->cameraOpacity, flash,
					    isPaused_ || action->hitStop > 0 || (chronoSystem_ && chronoSystem_->DevourResultFrozen()));
					// 触手を伸ばしている・引き寄せている間は手まで糸を張る
					bool tether = action->action == Chrono::Action::Extending ||
					              action->action == Chrono::Action::Pulling ||
					              action->action == Chrono::Action::Retracting;
					renderer_->SetGPUFluidTether({action->hand.x, action->hand.y, action->hand.z}, tether);
				}
				// 本編以外のシーン: 糸と点滅は無し
			} else {
				renderer_->SetGPUFluidTether({}, false);
				renderer_->SetChronoFluidPresentation(1, 0, false);
				renderer_->SetGPUFluidCore(targetCore, attraction, scaleVec, forward, 0.0f, 0.0f);
			}

			// 分身の流体は使わない (引き寄せる力を 0 にしておく)
			renderer_->SetGPUFluidDecoy({0, kHiddenDecoyY, 0}, 0.0f, {1, 1, 1}, {0, 0, 1});
		}
		// ----------------------------------------

		// プレイヤーがスライムのシェーダーで描かれているか
		hasPlayerSlime = mr.shaderName == "Slime";
	}
}

// メッシュの描画: 色の上書き・カメラを遮る物の透明化・アニメーション・シェーダーごとの描き分け、
// 最後に半透明の物 (スライムなど)
void GameScene::DrawSceneMeshes() {
	// メッシュの描画: 色の上書き・カメラを遮る物の透明化・アニメーション・シェーダーごとの描画方法
	auto renderView = registry_.view<TransformComponent>();
	for (auto entity : renderView) {
		// 色 (ColorComponent があればその色)
		Engine::Vector4 color = {1, 1, 1, 1};
		if (registry_.all_of<ColorComponent>(entity)) {
			const auto& cc = registry_.get<ColorComponent>(entity);
			color = {cc.color.x, cc.color.y, cc.color.z, cc.color.w};
		}

		// メッシュで描いたか
		// ほぼ透明になった物は描かない (網目が画面全体にかからないように)
		bool occludedAway = false;
		if (chronoMode_ && isPlaying_)
			if (auto* occluder = registry_.try_get<Chrono::CameraOccluder>(entity)) {
				if (occluder->opacity < .995f)
					color.w = -occluder->opacity; // カメラを遮る物は網目状に透かす (影と当たり判定はそのまま)
				if (occluder->opacity < .03f)
					occludedAway = true;
			}
		if (registry_.all_of<MeshRendererComponent>(entity)) {
			// 見た目を持ち、有効でモデルがあるものを描く
			const auto& mr = registry_.get<MeshRendererComponent>(entity);
			if (mr.enabled && mr.modelHandle != 0 && !occludedAway) {
				// アニメーションしているかと、骨の行列
				bool hasAnim = false;
				std::vector<Engine::Matrix4x4> bonePalette;

				// アニメーターがあれば骨の行列 (直前のクリップとのクロスフェード込み) を計算する
				if (registry_.all_of<AnimatorComponent>(entity)) {
					const auto& anim = registry_.get<AnimatorComponent>(entity);
					if (anim.enabled && !anim.currentAnimation.empty()) {
						auto* m = renderer_->GetModel(mr.modelHandle);
						if (m) {
							const auto& data = m->GetData();
							// 再生中のクリップを探す
							const Engine::Animation* currAnim = nullptr;
							for (const auto& a : data.animations) {
								if (a.name == anim.currentAnimation) {
									currAnim = &a;
									break;
								}
							}
							if (currAnim) {
								// 骨の数だけ単位行列で用意する
								bonePalette.resize(data.bones.size());
								for (auto& b : bonePalette)
									b = Engine::Matrix4x4::Identity();

								// クロスフェード中なら直前のクリップと、混ぜる割合 (0〜1) を求める
								const Engine::Animation* prevAnim = nullptr;
								float blendFactor = 0.0f;
								if (anim.crossfadeTimer > 0.0f && anim.crossfadeDuration > 0.0f) {
									for (const auto& a : data.animations) {
										if (a.name == anim.prevAnimation) {
											prevAnim = &a;
											break;
										}
									}
									blendFactor = 1.0f - (anim.crossfadeTimer / anim.crossfadeDuration);
								}

								// 骨の行列を計算する
								std::vector<Engine::Model::DebugBone> debugBones;
								m->UpdateSkeleton(
								    data.rootNode, Engine::Matrix4x4::Identity(), *currAnim, anim.time, prevAnim,
								    anim.prevTime, blendFactor, bonePalette, anim.drawSkeleton ? &debugBones : nullptr);
								hasAnim = true;

								// 骨の表示が有効なら、親の骨から各骨へ線を引く
								if (anim.drawSkeleton) {
									// このエンティティのワールド行列
									Engine::Matrix4x4 world = this->GetWorldMatrix(static_cast<int>(entity));
									DirectX::XMMATRIX w =
									    DirectX::XMLoadFloat4x4(reinterpret_cast<const DirectX::XMFLOAT4X4*>(&world));
									for (const auto& bone : debugBones) {
										// 親の骨の位置と、この骨の位置
										DirectX::XMVECTOR p1 = DirectX::XMVectorSet(
										    bone.parentPos.x, bone.parentPos.y, bone.parentPos.z, 1.0f);
										Engine::Vector3 bPos = {
										    bone.globalMatrix.m[3][0], bone.globalMatrix.m[3][1],
										    bone.globalMatrix.m[3][2]};
										DirectX::XMVECTOR p2 = DirectX::XMVectorSet(bPos.x, bPos.y, bPos.z, 1.0f);
										// ワールド座標へ変換する
										p1 = DirectX::XMVector3TransformCoord(p1, w);
										p2 = DirectX::XMVector3TransformCoord(p2, w);
										// Engine の型へ取り出す
										Engine::Vector3 wp1, wp2;
										DirectX::XMStoreFloat3(reinterpret_cast<DirectX::XMFLOAT3*>(&wp1), p1);
										DirectX::XMStoreFloat3(reinterpret_cast<DirectX::XMFLOAT3*>(&wp2), p2);
										renderer_->DrawLine3D(
										    wp1, wp2, {0.0f, 1.0f, 0.0f, 1.0f}, true); // 手前の物に隠れずに描く
									}
								}
							}
						}
					}
				}

				// このエンティティのワールド行列
				Engine::Matrix4x4 world = this->GetWorldMatrix(static_cast<int>(entity));
				// アニメーションありはスキニング描画、半透明は後回し、特殊シェーダーは個別描画、それ以外はインスタンシング描画
				if (hasAnim) {
					// 骨の行列を使って描く
					renderer_->DrawSkinnedMesh(
					    mr.modelHandle, mr.textureHandle, world, bonePalette,
					    {color.x * mr.color.x, color.y * mr.color.y, color.z * mr.color.z, color.w * mr.color.w});
				} else {
					// スライム系・ビームなどの半透明のシェーダー
					if (mr.shaderName == "Slime" || mr.shaderName == "SlimeNoFace" ||
					    mr.shaderName == "SlimeNoFaceNoDepth" || mr.shaderName == "EnergyBeam" ||
					    mr.shaderName == "EnergyCylinder") {
						// 半透明なので、不透明な物の後でまとめて描く
						continue;
					}
					// 特殊なシェーダーは 1 つずつ描く
					if (mr.shaderName == "Toon" || mr.shaderName == "ToonSkinning" || mr.shaderName == "Hologram" ||
					    mr.shaderName == "EmissiveGlow" || mr.shaderName == "ForceField" ||
					    mr.shaderName == "Dissolve" || mr.shaderName == "Distortion" || mr.shaderName == "Reflection" ||
					    mr.shaderName == "Glass") {
						renderer_->DrawMesh(
						    mr.modelHandle, mr.textureHandle, world,
						    {color.x * mr.color.x, color.y * mr.color.y, color.z * mr.color.z, color.w * mr.color.w},
						    mr.shaderName, mr.reflectivity, mr.useCubemap);
					} else {
						// それ以外は同じモデルをまとめて描く
						renderer_->DrawMeshInstanced(
						    mr.modelHandle, mr.textureHandle, world,
						    {color.x * mr.color.x, color.y * mr.color.y, color.z * mr.color.z, color.w * mr.color.w},
						    mr.shaderName, mr.extraTextureHandles, uint64_t(entt::to_integral(entity)) + 1);
					}
				}
			}
		}

		// 川の描画 (メッシュはワールド座標で作ってあるので単位行列で描く)
		// 川を持っていれば
		if (registry_.all_of<RiverComponent>(entity)) {
			const auto& rv = registry_.get<RiverComponent>(entity);
			if (rv.enabled && rv.meshHandle != 0) {
				// 川のテクスチャ
				auto tex = renderer_->LoadTexture2D(rv.texturePath);
				// 単位行列の代わりの、移動・回転なし・大きさ 1 のトランスフォーム
				Engine::Transform identity;
				identity.translate = {0, 0, 0};
				identity.rotate = {0, 0, 0};
				identity.scale = {1, 1, 1};
				// 流れの速さと UV の倍率を色の欄で渡して、川のシェーダーで描く
				renderer_->DrawMesh(rv.meshHandle, tex, identity, {rv.flowSpeed, rv.uvScale, 0.0f, 0.0f}, "River");
			}
		}
	}

	// 半透明の物 (スライムなど) を後から描く
	for (auto entity : renderView) {
		if (registry_.all_of<MeshRendererComponent>(entity)) {
			auto& mr = registry_.get<MeshRendererComponent>(entity);
			// 無効なら飛ばす
			if (!mr.enabled)
				continue;
			// 半透明のシェーダーのものだけ描く
			if (mr.shaderName == "Slime" || mr.shaderName == "SlimeNoFace" || mr.shaderName == "SlimeNoFaceNoDepth" ||
			    mr.shaderName == "EnergyBeam" || mr.shaderName == "EnergyCylinder") {
				Engine::Matrix4x4 world = this->GetWorldMatrix(static_cast<int>(entity));
				// 色 (ColorComponent があればその色)
				Engine::Vector4 color = {1.0f, 1.0f, 1.0f, 1.0f};
				if (registry_.all_of<ColorComponent>(entity)) {
					const auto& cc = registry_.get<ColorComponent>(entity);
					color = {cc.color.x, cc.color.y, cc.color.z, cc.color.w};
				}
				// 半透明として描く
				renderer_->DrawMesh(
				    mr.modelHandle, mr.textureHandle, world,
				    {color.x * mr.color.x, color.y * mr.color.y, color.z * mr.color.z, color.w * mr.color.w},
				    mr.shaderName, mr.reflectivity > 0 ? mr.reflectivity : 1.0f, true);
			}
		}
	}
}

} // namespace Game
