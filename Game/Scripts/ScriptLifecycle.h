// ScriptLifecycle.h
// スクリプトへのライフサイクル通知と UI クリック通知。
#pragma once
#include "IScript.h"
#include "../ObjectTypes.h"
#include <utility>
#include <vector>

namespace Game {

// 実行中のスクリプトへ通知する。通知中のコンポーネント削除・差し替えを考慮する。
void NotifyScriptClick(entt::registry& registry, entt::entity entity, GameScene* scene, std::string callbackName);

// ユーザーのコードを呼ぶ前に切り離し、OnDestroy の中から再び停止されても二重に止めないようにする
void StopScript(ScriptEntry& entry, entt::entity entity, GameScene* scene);

// コンポーネント内の全スクリプトを停止する
void StopScripts(ScriptComponent& component, entt::entity entity, GameScene* scene);

// シーン内の全スクリプトを停止する (シーンを空にする前に呼ぶ)
void StopAllScripts(entt::registry& registry, GameScene* scene);

} // namespace Game
