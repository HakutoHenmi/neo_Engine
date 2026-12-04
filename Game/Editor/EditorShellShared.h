// EditorShellShared.h
// エディタの外枠 (EditorShell.cpp・EditorSceneHost.cpp) の、シーンランチャーとショートカット・ドックの初期配置。
#pragma once
#include "EditorInternal.h"

namespace Game {
namespace EditorInternal {

// ランチャーの1項目 (グループ名・表示名・シーン名・シーンファイル・説明)。Resources/Data/editor.json の sceneLauncher から読む
struct SceneLaunch {
	std::string group;
	std::string label;
	std::string key;       // SceneManager に登録された名前
	std::string stagePath; // GameScene に読み込ませるシーンファイル (空なら本編のシーン)
	std::string note;
};
// editor.json の中身 (シーンランチャーの項目と、エディタで包んで表示するシーン)
struct EditorData {
	std::vector<SceneLaunch> launches;
	std::vector<std::string> hostedScenes;
};
inline const EditorData& EditorConfig() {
	static const EditorData data = [] {
		const auto& json = Data::Load("editor.json");
		EditorData out;
		for (const auto& item : Data::Require(json, "sceneLauncher", "editor.json")) {
			out.launches.push_back(
			    {item.at("group").get<std::string>(), item.at("label").get<std::string>(),
			     item.at("scene").get<std::string>(), item.at("stage").get<std::string>(),
			     item.at("note").get<std::string>()});
		}
		out.hostedScenes = Data::ReadStrings(Data::Require(json, "hostedScenes", "editor.json"));
		return out;
	}();
	return data;
}
// 今開いているシーンがこの項目か (同じシーン名で、シーンファイルも一致するか)
inline bool IsCurrentLaunch(const SceneLaunch& launch) {
	// シーン名が違えば違う
	auto* manager = Engine::SceneManager::GetInstance();
	if (!manager || manager->CurrentName() != launch.key)
		return false;
	// シーンファイルを比べる (空の項目は本編のステージ)
	const std::string& stage = manager->CurrentParameters().stagePath;
	if (launch.stagePath.empty())
		return Data::IsMainStage(stage);
	return stage.find(launch.stagePath) != std::string::npos;
}
// シーンを切り替える (切り替え中は受け付けない)
inline void LaunchScene(const std::string& key, const std::string& stagePath) {
	// 未登録のシーンや切り替え中は何もしない
	auto* manager = Engine::SceneManager::GetInstance();
	if (!manager || !manager->Has(key) || manager->InTransition())
		return;
	// シーンファイルを渡して切り替え、ログに残す
	Engine::SceneParameters params;
	params.stagePath = stagePath;
	manager->RequestChange(key, params);
	EditorUI::Log("Open scene: " + key + (stagePath.empty() ? "" : " (" + stagePath + ")"));
}
// ツールバーに表示する現在のシーン名
inline std::string CurrentSceneLabel() {
	// ランチャーの項目にあればその表示名
	for (const auto& launch : EditorConfig().launches) {
		if (IsCurrentLaunch(launch))
			return launch.label;
	}
	// 無ければシーン名と、シーンファイルの名前
	auto* manager = Engine::SceneManager::GetInstance();
	if (!manager)
		return "Scene";
	std::string label = manager->CurrentName();
	const std::string& stage = manager->CurrentParameters().stagePath;
	if (!stage.empty())
		label +=
		    " (" + Engine::PathUtils::ToUTF8(fs::path(Engine::PathUtils::FromUTF8(stage)).filename().wstring()) + ")";
	return label;
}
// メニューとツールバーのドロップダウンで共通の中身
inline void DrawSceneLaunchItems() {
	// 直前のグループ名 (変わったら見出しを出す)
	const char* group = nullptr;
	for (const auto& launch : EditorConfig().launches) {
		if (!group || std::string(group) != launch.group) {
			if (group)
				ImGui::Spacing();
			group = launch.group.c_str();
			ImGui::TextDisabled("%s", group);
		}
		// 選んだらそのシーンを開く
		if (ImGui::Selectable(launch.label.c_str(), IsCurrentLaunch(launch)))
			LaunchScene(launch.key, launch.stagePath);
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", launch.note.c_str());
	}
	// Resources/Scenes の JSON はゲームシーンとして開く
	ImGui::Spacing();
	ImGui::TextDisabled("Scene Files");
	// フォルダーが無くても例外を出さないためのエラーの受け取り先
	std::error_code ec;
	for (const auto& entry :
	     fs::directory_iterator(Engine::PathUtils::FromUTF8(EditorUI::GetUnifiedProjectPath("Resources/Scenes")), ec)) {
		// JSON 以外は飛ばす
		if (entry.path().extension() != L".json")
			continue;
		const std::string fileName = Engine::PathUtils::ToUTF8(entry.path().filename().wstring());
		const std::string path = "Resources/Scenes/" + fileName;
		auto* manager = Engine::SceneManager::GetInstance();
		// 今開いているシーンファイルか
		const bool current = manager && manager->CurrentName() == "Game" &&
		                     manager->CurrentParameters().stagePath.find(fileName) != std::string::npos;
		if (ImGui::Selectable(fileName.c_str(), current))
			LaunchScene("Game", path);
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("Open %s in the game scene", path.c_str());
	}
}
// メインメニューの「Scenes」
inline void DrawSceneLaunchMenu() {
	// メニューを開いていなければ何もしない
	if (!ImGui::BeginMenu("Scenes"))
		return;
	DrawSceneLaunchItems();
	ImGui::Separator();
	// 今のシーンを読み込み直す
	auto* manager = Engine::SceneManager::GetInstance();
	if (ImGui::MenuItem("Restart Current Scene", "Ctrl+R") && manager)
		LaunchScene(manager->CurrentName().c_str(), manager->CurrentParameters().stagePath);
	ImGui::EndMenu();
}
// ツールバーのシーン切り替えドロップダウン
inline void DrawSceneLaunchCombo() {
	ImGui::SetNextItemWidth(170.0f);
	// 今のシーン名を表示する
	const std::string label = CurrentSceneLabel();
	if (ImGui::BeginCombo("##SceneLauncher", label.c_str(), ImGuiComboFlags_HeightLarge)) {
		DrawSceneLaunchItems();
		ImGui::EndCombo();
	}
	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Open another scene (Scenes menu)");
}
// Ctrl+R: 今のシーンを読み込み直す
inline void HandleSceneShortcuts() {
	// 文字入力中・Ctrl が押されていない・R が押されていないなら何もしない
	ImGuiIO& io = ImGui::GetIO();
	if (io.WantTextInput || !io.KeyCtrl || !ImGui::IsKeyPressed(ImGuiKey_R, false))
		return;
	if (auto* manager = Engine::SceneManager::GetInstance())
		LaunchScene(manager->CurrentName().c_str(), manager->CurrentParameters().stagePath);
}
// GameScene 以外 (タイトル・セレクト・デモ) で編集できない欄に出す説明
inline void DrawCodeSceneNotice(const char* what) {
	// この欄はゲームシーンでのみ使えることを説明する
	ImGui::TextWrapped("%s is available in game scenes.", what);
	ImGui::Spacing();
	ImGui::TextDisabled("This scene is built in code (UI / demo). Use the Game view to try it, or open a game scene:");
	// 街のステージを開くボタン
	if (ImGui::Button("Open City Stage"))
		LaunchScene("Game", "");
}
// 既定のレイアウト: 左 Hierarchy / 中央 Scene・Game / 下 Project・Console / 右 Inspector など
inline void BuildDefaultLayout(ImGuiID dockspace, const ImVec2& size, const std::vector<EditorExtension>& extensions) {
	// 今の配置を消して作り直す
	ImGui::DockBuilderRemoveNode(dockspace);
	ImGui::DockBuilderAddNode(dockspace, ImGuiDockNodeFlags_DockSpace);
	ImGui::DockBuilderSetNodeSize(dockspace, size);
	// 右・左・下に分ける (残りが中央)
	ImGuiID center = dockspace;
	ImGuiID right = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.24f, nullptr, &center);
	ImGuiID left = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.20f, nullptr, &center);
	ImGuiID bottom = ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.28f, nullptr, &center);
	// 各ウィンドウを置く
	ImGui::DockBuilderDockWindow(kSceneWindow, center);
	ImGui::DockBuilderDockWindow(kGameWindow, center);
	ImGui::DockBuilderDockWindow(kHierarchyWindow, left);
	ImGui::DockBuilderDockWindow(kProjectWindow, bottom);
	ImGui::DockBuilderDockWindow(kConsoleWindow, bottom);
	ImGui::DockBuilderDockWindow(kAnimationWindow, bottom);
	ImGui::DockBuilderDockWindow(kInspectorWindow, right);
	ImGui::DockBuilderDockWindow(kLightingWindow, right);
	ImGui::DockBuilderDockWindow(kParticleWindow, right);
	ImGui::DockBuilderDockWindow(kFluidSandboxWindow, right);
	// 拡張のウィンドウも右側に置く
	for (const auto& ext : extensions)
		ImGui::DockBuilderDockWindow(ext.windowName.c_str(), right);
	// 配置を確定する
	ImGui::DockBuilderFinish(dockspace);
	// 右側は Inspector を前面にする (ウィンドウがまだ無いので次フレーム以降に適用)
	s_pendingFocusWindow = kInspectorWindow;
}

} // namespace EditorInternal
} // namespace Game
