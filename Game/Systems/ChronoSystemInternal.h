// ChronoSystemInternal.h
// ChronoSystem の実装ファイルどうしで共有する、内部向けの include と補助の関数。
// ChronoSystem の外のコードからは読み込まない (公開する機能は ChronoSystem.h にある)。
//
// ChronoSystem の実装は役割ごとにファイルを分けている:
//   ChronoSystem.cpp      共通の処理 (初期化・当たり判定・ダメージ・演出・終了・更新と描画の振り分け)
//   ChronoInk.cpp         ステージの作成とカメラ
//   HordeCombat.cpp       群れの敵の作成・描画
//   SlimeLife.cpp         スライムの生活モード (現在のゲームの本編)
//   SlimeLifeBodies.cpp・SlimeLifeMovement.cpp・SlimeLifeDraw.cpp  その体と流体・移動・描画
//   SlimeHydrant.cpp      消火栓に変形したスライムの水
//   CityStage.cpp         スライムの街のステージ
//   DevourBattle.cpp      吸収のあとの戦闘フェーズ
//   DevourBattleUpdate.cpp・DevourBattleDraw.cpp・BattleAbility.cpp  その更新・描画・能力
#pragma once
#include "../../Engine/Fluid/FluidMorphShape.h"
#include "../Chrono/DevourMorphRules.h"
#include "../../Engine/Core/LoadProfile.h"
#include "../Chrono/SlimeTentacleRules.h"
#include "../Chrono/QuickChallenge.h"
#include <map>
#include "../UI/SceneMusic.h"
#include "ChronoSystem.h"
#include "../Chrono/BlocksLandRules.h"
#include "DevourGimmickBehaviors.h"
#include "GameControls.h"
#include <set>
#include <unordered_map>
#include "../UI/GameUI.h"
#include "../UI/ScaleUI.h"
#include "../Scenes/GameScene.h"
#include "../../Engine/Scene/SceneManager.h"
#include "../../Engine/Graphics/Model.h"
#include "../../Engine/Core/Audio.h"
#include "../../Engine/ThirdParty/nlohmann/json.hpp"
#include <Windows.h>
#include <fstream>
#include <filesystem>
#include <limits>
#include <cstdio>

#include "GameRumble.h"

namespace Game {
// Chrono のゲームの規則の型 (Vec など) をそのまま使う
using namespace Chrono;

// ChronoSystem の実装ファイルで共有する補助の関数
namespace ChronoDetail {
// XMFLOAT3 と Vec の変換・前方向・キーが押されているか
inline Vec Read(const DirectX::XMFLOAT3& p) {
	return {p.x, p.y, p.z};
}
inline DirectX::XMFLOAT3 Write(Vec p) {
	return {p.x, p.y, p.z};
}
inline Engine::Vector3 EV(Vec p) {
	return {p.x, p.y, p.z};
}
inline Vec Forward(float yaw, float pitch) {
	return {std::sin(yaw) * std::cos(pitch), -std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
}
inline bool Down(int key) {
	return (GetAsyncKeyState(key) & 0x8000) != 0;
}
// コマンドラインの引数 (確認用の --xxx): 付いているか・続く数値・続く文字列
inline bool HasArg(const wchar_t* flag) {
	return wcsstr(GetCommandLineW(), flag) != nullptr;
}
inline float ArgFloat(const wchar_t* flag, float fallback) {
	const wchar_t* at = wcsstr(GetCommandLineW(), flag);
	return at ? float(_wtof(at + wcslen(flag))) : fallback;
}
inline std::string ArgText(const wchar_t* flag) {
	const wchar_t* at = wcsstr(GetCommandLineW(), flag);
	if (!at)
		return {};
	at += wcslen(flag);
	std::string out;
	while (*at && *at != L' ' && *at != L'"')
		out += char(*at++);
	return out;
}
// 共通で使うモデルのパス (草のブロック・球)
inline constexpr const char* grass =
    "Resources/Models/Quaternius/Modular Platforms/Single Cube/FBX/Cube_Grass_Single.fbx";
inline constexpr const char* ball = "Resources/Models/player_ball/ball.obj";
// 最高記録の保存先 (%LOCALAPPDATA%/LiquidTime/records-v1.json)
std::filesystem::path RecordPath();
// スライムの生活モードの手応え (ヒットストップ秒・揺れの秒・揺れの大きさ・揺れの速さ・振動の重い側・軽い側・振動の秒)。
// 自分の攻撃が当たった・倒した・被弾した・壊したなど、プレイヤーが起こした重い瞬間ほど止めて強く揺らす。
// 敵の攻撃や遠くの爆発は止めず、離れているほど弱める (ChronoSystem::LifeImpact)
inline constexpr LifeImpactSpec ImpactHammerHit{.075f, .14f, .18f, 18, .6f, .45f, .16f};
inline constexpr LifeImpactSpec ImpactBladeHit{.045f, .1f, .09f, 20, .25f, .4f, .09f};
inline constexpr LifeImpactSpec ImpactKill{.06f, .12f, .12f, 16, .45f, .35f, .14f};
inline constexpr LifeImpactSpec ImpactTireHit{.05f, .12f, .12f, 16, .55f, .4f, .14f};
inline constexpr LifeImpactSpec ImpactTireLaunch{0, .1f, .07f, 10, .35f, .1f, .18f};
inline constexpr LifeImpactSpec ImpactTireCrash{.04f, .12f, .1f, 14, .5f, .3f, .14f};
inline constexpr LifeImpactSpec ImpactStomp{.05f, .18f, .14f, 13, .7f, .3f, .2f};
inline constexpr LifeImpactSpec ImpactStompMiss{0, .14f, .08f, 13, .4f, .12f, .12f};
inline constexpr LifeImpactSpec ImpactPlayerHurt{.07f, .16f, .14f, 12, .75f, .6f, .22f};
inline constexpr LifeImpactSpec ImpactStructureHit{.06f, .12f, .16f, 16, .6f, .5f, .16f};
inline constexpr LifeImpactSpec ImpactStructureBreak{.1f, .28f, .26f, 10, 1, .7f, .4f};
inline constexpr LifeImpactSpec ImpactShellBlast{0, .12f, .1f, 14, .45f, .3f, .2f};
inline constexpr LifeImpactSpec ImpactGuardianStomp{0, .3f, .22f, 9, .85f, .4f, .35f};
inline constexpr LifeImpactSpec ImpactSignalPulse{0, .1f, .06f, 12, .2f, .25f, .1f};
// 吸収モード: 全身で覆いかぶさった瞬間・弾かれたとき・大きさの段階が上がったとき
// 覆いかぶさりは何度も続けて起きるので時間は止めない (手応えは体のつぶれと揺れで出す)。止めるのは段階が上がったときだけ
inline constexpr LifeImpactSpec ImpactDevour{0, .14f, .07f, 12, .45f, .3f, .12f};
inline constexpr LifeImpactSpec ImpactDevourBounce{0, .12f, .07f, 12, .4f, .2f, .1f};
inline constexpr LifeImpactSpec ImpactDevourTier{.12f, .32f, .2f, 9, .9f, .6f, .4f};
} // namespace ChronoDetail
using namespace ChronoDetail;
// 吸収モードの描き文字の言葉・乱数・ワールドの点の画面の位置 (SlimeDevour.cpp)
const std::string& GimmickWord(const char* set);
float GimmickSeed();
bool GimmickScreen(const GameContext& ctx, Chrono::Vec point, float& x, float& y);
} // namespace Game
