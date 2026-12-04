// EditorShell.cpp
// エディタの外枠: メインメニュー・ツールバー・ステータスバー・ショートカット・ドック配置・
// シーンランチャー (Scenes メニュー)・流体のプロファイラ・GameScene 以外のシーンを包む表示と、毎フレームの描画 (Show)。
// 画面構成: メインメニュー / ツールバー (ツール・Scene⇔Game・Play/Pause/Step) / ドックスペース / ステータスバー
#include "EditorShellShared.h"

namespace Game {

using namespace EditorInternal;

// ユーティリティとファイルダイアログ

// Windows の「開く」ダイアログ (選ばれたパスを UTF-8 で返す。キャンセル時は空)
static std::string OpenFileDialog(const char* filter) {
	// ダイアログの設定 (パスを入れるバッファ・絞り込み・存在するファイルだけ)
	OPENFILENAMEW ofn;
	WCHAR szFile[260] = {0};
	std::wstring wfilter = Engine::PathUtils::FromUTF8(filter);
	ZeroMemory(&ofn, sizeof(OPENFILENAMEW));
	ofn.lStructSize = sizeof(OPENFILENAMEW);
	ofn.hwndOwner = nullptr;
	ofn.lpstrFile = szFile;
	ofn.nMaxFile = sizeof(szFile) / sizeof(WCHAR);
	ofn.lpstrFilter = wfilter.c_str();
	ofn.nFilterIndex = 1;
	ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
	// 選ばれたら UTF-8 のパスで返す
	if (GetOpenFileNameW(&ofn) == TRUE)
		return Engine::PathUtils::ToUTF8(ofn.lpstrFile);
	return "";
}

// Windows の「名前を付けて保存」ダイアログ
static std::string SaveFileDialog(const char* filter, const char* defExt) {
	// ダイアログの設定 (パスを入れるバッファ・絞り込み・既定の拡張子・上書きの確認)
	OPENFILENAMEW ofn;
	WCHAR szFile[260] = {0};
	std::wstring wfilter = Engine::PathUtils::FromUTF8(filter);
	std::wstring wdefExt = Engine::PathUtils::FromUTF8(defExt);
	ZeroMemory(&ofn, sizeof(OPENFILENAMEW));
	ofn.lStructSize = sizeof(OPENFILENAMEW);
	ofn.hwndOwner = nullptr;
	ofn.lpstrFile = szFile;
	ofn.nMaxFile = sizeof(szFile) / sizeof(WCHAR);
	ofn.lpstrFilter = wfilter.c_str();
	ofn.nFilterIndex = 1;
	ofn.lpstrDefExt = wdefExt.c_str();
	ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;
	// 選ばれたら UTF-8 のパスで返す
	if (GetSaveFileNameW(&ofn) == TRUE)
		return Engine::PathUtils::ToUTF8(ofn.lpstrFile);
	return "";
}

// 初期化: Project ウィンドウのアイコンを読み込む
void EditorUI::Initialize(Engine::Renderer* renderer) {
	// 描画の窓口が無ければ何もしない
	if (!renderer)
		return;
	// エディタのアイコンは色が変わらないよう sRGB 変換をせずに読み込む
	s_icons.folder = renderer->LoadTexture2D("Resources/Editor/Icons/folder.png", false);
	s_icons.file = renderer->LoadTexture2D("Resources/Editor/Icons/file.png", false);
	s_icons.model = renderer->LoadTexture2D("Resources/Editor/Icons/model.png", false);
	s_icons.prefab = renderer->LoadTexture2D("Resources/Editor/Icons/prefab.png", false);
	s_icons.audio = renderer->LoadTexture2D("Resources/Editor/Icons/audio.png", false);
	s_icons.script = renderer->LoadTexture2D("Resources/Editor/Icons/script.png", false);
}

// ====== Scene launcher (Unity の Build Settings / シーン切り替えに相当) ======

// Console のログを種類ごとに数える
int EditorInternal::CountLogs(LogLevel level) {
	int count = 0;
	// 指定の種類のものを数える
	for (const auto& log : consoleLog)
		count += log.level == level ? 1 : 0;
	return count;
}

// Scene / Game タブを前面に出す (ウィンドウの Begin より前に呼ぶ)
void EditorInternal::RequestView(GameScene::EditorView view) {
	// 要求を覚えておく
	s_requestedView = view;
	s_viewRequested = true;
}

namespace {

// ツールバーのアイコンの種類 (再生・停止・一時停止・1 フレーム送り)
enum class ToolbarIcon { Play, Stop, Pause, Step };

// フォントに依存しないよう、記号は図形で描く
bool IconButton(const char* id, ToolbarIcon icon, bool active, const char* tooltip) {
	// ボタンの大きさと位置
	const float size = ImGui::GetFrameHeight();
	const ImVec2 pos = ImGui::GetCursorScreenPos();
	// 見えないボタンを置き、押されたか・乗っているかを調べる
	const bool pressed = ImGui::InvisibleButton(id, ImVec2(size * 1.5f, size));
	const bool hovered = ImGui::IsItemHovered();
	// 背景 (押されている・乗っている・通常で色を変える)
	ImDrawList* draw = ImGui::GetWindowDrawList();
	const ImU32 bg = ImGui::GetColorU32(
	    active    ? ImGuiCol_ButtonActive
	    : hovered ? ImGuiCol_ButtonHovered
	              : ImGuiCol_Button);
	draw->AddRectFilled(pos, ImVec2(pos.x + size * 1.5f, pos.y + size), bg, 3.0f);
	// 記号の色 (有効なら青)
	const ImU32 fg = active ? IM_COL32(120, 200, 255, 255) : IM_COL32(225, 225, 225, 255);
	// 記号の中心と大きさ
	const ImVec2 c(pos.x + size * 0.75f, pos.y + size * 0.5f);
	const float r = size * 0.28f;
	switch (icon) {
	case ToolbarIcon::Play:
		// 右向きの三角
		draw->AddTriangleFilled(
		    ImVec2(c.x - r * 0.8f, c.y - r), ImVec2(c.x - r * 0.8f, c.y + r), ImVec2(c.x + r, c.y), fg);
		break;
	case ToolbarIcon::Stop:
		// 四角
		draw->AddRectFilled(ImVec2(c.x - r * 0.85f, c.y - r * 0.85f), ImVec2(c.x + r * 0.85f, c.y + r * 0.85f), fg);
		break;
	case ToolbarIcon::Pause:
		// 縦の 2 本線
		draw->AddRectFilled(ImVec2(c.x - r * 0.8f, c.y - r), ImVec2(c.x - r * 0.25f, c.y + r), fg);
		draw->AddRectFilled(ImVec2(c.x + r * 0.25f, c.y - r), ImVec2(c.x + r * 0.8f, c.y + r), fg);
		break;
	case ToolbarIcon::Step:
		// 三角と縦線
		draw->AddTriangleFilled(ImVec2(c.x - r, c.y - r), ImVec2(c.x - r, c.y + r), ImVec2(c.x + r * 0.45f, c.y), fg);
		draw->AddRectFilled(ImVec2(c.x + r * 0.5f, c.y - r), ImVec2(c.x + r * 0.9f, c.y + r), fg);
		break;
	}
	if (hovered && tooltip)
		ImGui::SetTooltip("%s", tooltip);
	return pressed;
}

// 選択状態を持つテキストボタン (ツール切り替え・Scene/Game 切り替え用)
bool ToggleButton(const char* label, bool active, const char* tooltip = nullptr) {
	// 選択中は押された色にする
	if (active)
		ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
	const bool pressed = ImGui::Button(label);
	if (active)
		ImGui::PopStyleColor();
	if (tooltip && ImGui::IsItemHovered())
		ImGui::SetTooltip("%s", tooltip);
	return pressed;
}

// PLAY 中はエディタ全体を色付けして、編集が停止時に戻ることを分かりやすくする (Unity の Play Mode Tint)
int PushPlayModeTint(bool playing, bool paused) {
	if (!playing)
		return 0;
	// 一時停止中は黄色っぽく、再生中は赤っぽくする
	const ImVec4 tint = paused ? ImVec4(0.30f, 0.26f, 0.12f, 1.0f) : ImVec4(0.28f, 0.14f, 0.14f, 1.0f);
	// 色を変える部分 (背景・メニュー・タイトル・タブ)
	const ImGuiCol targets[] = {ImGuiCol_WindowBg,      ImGuiCol_MenuBarBg, ImGuiCol_TitleBg,
	                            ImGuiCol_TitleBgActive, ImGuiCol_Tab,       ImGuiCol_TabSelected};
	for (ImGuiCol col : targets) {
		ImVec4 c = ImGui::GetStyleColorVec4(col);
		// 元の色に 25% だけ混ぜる
		ImGui::PushStyleColor(
		    col, ImVec4(c.x * 0.75f + tint.x * 0.25f, c.y * 0.75f + tint.y * 0.25f, c.z * 0.75f + tint.z * 0.25f, c.w));
	}
	// 変えた色の数 (後で同じ数だけ戻す)
	return IM_ARRAYSIZE(targets);
}

} // namespace

// Scene ビューに切り替えて選択物を映す (Hierarchy のダブルクリック・F キー・Edit メニュー)
void EditorUI::FrameSelectedInScene() {
	// Scene タブを前面に出し、次のフレームでカメラを寄せる
	RequestView(GameScene::EditorView::Scene);
	s_frameSelectedRequest = true;
}

// メインメニュー (File / Edit / Scenes / GameObject / Window)
void EditorUI::DrawMainMenu(Engine::Renderer* renderer, GameScene* gameScene) {
	// ファイル選択の絞り込み (JSON とすべてのファイル)
	static const char* kSceneFilter = "JSON Files (*.json)\0*.json\0All Files (*.*)\0*.*\0";
	// PLAY 中か
	const bool playing = gameScene->GetIsPlaying();
	if (ImGui::BeginMenu("File")) {
		// PLAY 中は保存しない: ゲームが生成した一時オブジェクトまでシーンに書き込まれてしまうため
		ImGui::BeginDisabled(playing);
		// 新しいシーン: 空にして選択を外し、保存先を既定に戻す
		if (ImGui::MenuItem("New Scene", "Ctrl+N")) {
			gameScene->ClearScene();
			gameScene->SelectEntity(entt::null);
			currentScenePath = Data::MainStagePath();
		}
		ImGui::Separator();
		// シーンを開く / 追加で読み込む
		if (ImGui::MenuItem("Open Scene...", "Ctrl+O")) {
			std::string path = OpenFileDialog(kSceneFilter);
			if (!path.empty())
				LoadScene(gameScene, path);
		}
		if (ImGui::MenuItem("Append Scene...", "Ctrl+Shift+O")) {
			std::string path = OpenFileDialog(kSceneFilter);
			if (!path.empty())
				AddScene(gameScene, path);
		}
		// Resources/Scenes の JSON を一覧にして開く
		if (ImGui::BeginMenu("Scenes")) {
			std::string sceneDir = "Resources/Scenes";
			std::error_code ec;
			bool any = false;
			// 日本語名のファイルで path::string() が例外を投げるため、UTF-8 へ明示変換する
			for (const auto& entry :
			     fs::directory_iterator(Engine::PathUtils::FromUTF8(GetUnifiedProjectPath(sceneDir)), ec)) {
				// JSON 以外は飛ばす
				if (entry.path().extension() != L".json")
					continue;
				std::string fileName = Engine::PathUtils::ToUTF8(entry.path().filename().wstring());
				std::string fullPath = sceneDir + "/" + fileName;
				if (ImGui::MenuItem(fileName.c_str(), nullptr, currentScenePath == fullPath))
					LoadScene(gameScene, fullPath);
				any = true;
			}
			// 見つからなければその旨を出す
			if (!any)
				ImGui::TextDisabled("No scenes in %s", sceneDir.c_str());
			ImGui::EndMenu();
		}
		ImGui::Separator();
		// 上書き保存 / 名前を付けて保存
		if (ImGui::MenuItem("Save Scene", "Ctrl+S"))
			SaveScene(gameScene);
		if (ImGui::MenuItem("Save Scene As...", "Ctrl+Shift+S")) {
			std::string path = SaveFileDialog(kSceneFilter, "json");
			if (!path.empty())
				SaveScene(gameScene, path);
		}
		ImGui::EndDisabled();
		if (playing)
			ImGui::TextDisabled("Stop play mode to save or load scenes");
		ImGui::EndMenu();
	}
	// Edit: Undo・コピー/貼り付け・Frame Selected・Play/Pause/Step
	if (ImGui::BeginMenu("Edit")) {
		// Undo / Redo (PLAY 中は無効)
		// 次に取り消す / やり直す操作の名前を出す (履歴が無ければ押せない)
		const std::string undoLabel = history_.CanUndo() ? "Undo " + history_.NextUndoName() : std::string("Undo");
		const std::string redoLabel = history_.CanRedo() ? "Redo " + history_.NextRedoName() : std::string("Redo");
		if (ImGui::MenuItem(undoLabel.c_str(), "Ctrl+Z", false, !playing && history_.CanUndo()))
			Undo();
		if (ImGui::MenuItem(redoLabel.c_str(), "Ctrl+Y", false, !playing && history_.CanRedo()))
			Redo();
		ImGui::Separator();
		// コピー・貼り付け・複製
		if (ImGui::MenuItem("Copy", "Ctrl+C"))
			ExecuteCopy(gameScene);
		if (ImGui::MenuItem("Paste", "Ctrl+V", false, !s_clipboardJson.empty() && !playing))
			ExecutePaste(gameScene);
		if (ImGui::MenuItem("Duplicate", "Ctrl+D", false, !playing))
			ExecuteDuplicate(gameScene);
		ImGui::Separator();
		// 選択中の物へカメラを寄せる
		if (ImGui::MenuItem("Frame Selected", "F"))
			FrameSelectedInScene();
		ImGui::Separator();
		// Play / Stop・Pause・Step
		if (ImGui::MenuItem(playing ? "Stop" : "Play", "Ctrl+P"))
			gameScene->SetIsPlaying(!playing);
		if (ImGui::MenuItem("Pause", "Ctrl+Shift+P", gameScene->IsEditorPaused(), playing))
			gameScene->SetEditorPaused(!gameScene->IsEditorPaused());
		if (ImGui::MenuItem("Step", "Ctrl+Alt+P", false, playing)) {
			gameScene->SetEditorPaused(true);
			gameScene->StepEditorFrame();
		}
		ImGui::EndMenu();
	}
	DrawSceneLaunchMenu();
	// GameObject: 生成と Move To View (PLAY 中は無効)
	if (ImGui::BeginMenu("GameObject")) {
		ImGui::BeginDisabled(playing);
		DrawCreateEntityMenu(gameScene);
		ImGui::Separator();
		// 選択中の物が位置を持っていれば、カメラの前へ移せる
		const auto selected = gameScene->GetSelectedEntity();
		const bool hasTransform = selected != entt::null && gameScene->GetComponents().valid(selected) &&
		                          gameScene->GetComponents().all_of<TransformComponent>(selected);
		if (ImGui::MenuItem("Move To View", "Ctrl+Alt+F", false, hasTransform))
			MoveSelectedToView(gameScene);
		ImGui::EndDisabled();
		ImGui::EndMenu();
	}
	// Window: Scene/Game の切り替え、各ウィンドウの開閉、分析ツール、レイアウトのリセット
	if (ImGui::BeginMenu("Window")) {
		// Scene / Game タブの切り替え
		if (ImGui::MenuItem("Scene", "Ctrl+1"))
			RequestView(GameScene::EditorView::Scene);
		if (ImGui::MenuItem("Game", "Ctrl+2"))
			RequestView(GameScene::EditorView::Game);
		ImGui::Separator();
		// 各ウィンドウの開閉
		ImGui::MenuItem(kHierarchyWindow, nullptr, &s_windows.hierarchy);
		ImGui::MenuItem(kInspectorWindow, nullptr, &s_windows.inspector);
		ImGui::MenuItem(kProjectWindow, nullptr, &s_windows.project);
		ImGui::MenuItem(kConsoleWindow, nullptr, &s_windows.console);
		ImGui::MenuItem(kAnimationWindow, nullptr, &s_windows.animation);
		ImGui::MenuItem(kLightingWindow, nullptr, &s_windows.lighting);
		ImGui::MenuItem(kParticleWindow, nullptr, &s_windows.particleEditor);
		ImGui::MenuItem(kFluidSandboxWindow, nullptr, &s_windows.fluidSandbox);
		// 拡張のウィンドウがあれば、その開閉も並べる
		if (!Extensions().empty()) {
			ImGui::Separator();
			for (auto& ext : Extensions())
				ImGui::MenuItem(ext.windowName.c_str(), nullptr, &ext.open);
		}
		ImGui::Separator();
		// 分析ツール: 流体のプロファイラと、流体の表示モードの切り替え
		if (ImGui::BeginMenu("Analysis")) {
			ImGui::MenuItem("Fluid Profiler", nullptr, &s_windows.fluidProfiler);
			if (ImGui::BeginMenu("Fluid Debug View")) {
				if (renderer) {
					// 流体のボリュームが使えるか
					ImGui::TextDisabled(
					    "%s", renderer->IsFluidVolumeReady() ? "3D volume active" : "Fallback (volume init failed)");
					// 表示モード (材質・材質の段階・法線・厚さ・計算範囲)
					const char* modes[] = {
					    "Material", "Material phases", "3D normals", "Thickness", "Domain / ray steps"};
					for (uint32_t mode = 0; mode < 5; ++mode) {
						if (ImGui::MenuItem(modes[mode], nullptr, renderer->GetFluidVolumeDebugMode() == mode))
							renderer->SetFluidVolumeDebugMode(mode);
					}
				}
				ImGui::EndMenu();
			}
			ImGui::EndMenu();
		}
		ImGui::Separator();
		// レイアウトを既定に戻す
		if (ImGui::MenuItem("Reset Layout"))
			s_resetLayoutRequested = true;
		ImGui::EndMenu();
	}
}

// 画面上部のツールバー
void EditorUI::DrawToolbar(GameScene* gameScene, float height) {
	// メインのビューポートの上端に、スクロールしない帯として置く
	ImGuiViewport* viewport = ImGui::GetMainViewport();
	const ImGuiWindowFlags flags =
	    ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse;
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 4.0f));
	if (ImGui::BeginViewportSideBar("##MainToolbar", viewport, ImGuiDir_Up, height, flags)) {
		// PLAY 中か
		const bool playing = gameScene->GetIsPlaying();
		// 左: 変形ツール (W/E/R) と Scene / Game の切り替え
		if (ToggleButton("Move", gizmo_.Mode() == GizmoMode::Translate, "Move tool (W)"))
			gizmo_.SetMode(GizmoMode::Translate);
		ImGui::SameLine(0, 2);
		if (ToggleButton("Rotate", gizmo_.Mode() == GizmoMode::Rotate, "Rotate tool (E)"))
			gizmo_.SetMode(GizmoMode::Rotate);
		ImGui::SameLine(0, 2);
		if (ToggleButton("Scale", gizmo_.Mode() == GizmoMode::Scale, "Scale tool (R)"))
			gizmo_.SetMode(GizmoMode::Scale);
		ImGui::SameLine(0, 16);
		// Scene ビューを表示しているか
		const bool sceneActive = gameScene->GetEditorView() == GameScene::EditorView::Scene;
		if (ToggleButton("Scene", sceneActive, "Editor camera view (Ctrl+1)"))
			RequestView(GameScene::EditorView::Scene);
		ImGui::SameLine(0, 2);
		if (ToggleButton("Game", !sceneActive, "Player camera view (Ctrl+2)"))
			RequestView(GameScene::EditorView::Game);
		ImGui::SameLine(0, 16);
		// シーン切り替えのドロップダウン
		DrawSceneLaunchCombo();

		// 中央: Play / Pause / Step
		// ボタン 3 つ分の幅を求めて中央に置く
		const float buttonWidth = ImGui::GetFrameHeight() * 1.5f;
		const float groupWidth = buttonWidth * 3.0f + ImGui::GetStyle().ItemSpacing.x * 2.0f;
		ImGui::SameLine((std::max)(ImGui::GetCursorPosX() + 16.0f, (ImGui::GetWindowWidth() - groupWidth) * 0.5f));
		// 再生 / 停止
		if (IconButton(
		        "##Play", playing ? ToolbarIcon::Stop : ToolbarIcon::Play, playing,
		        playing ? "Stop (Ctrl+P)" : "Play (Ctrl+P)")) {
			gameScene->SetIsPlaying(!playing);
		}
		ImGui::SameLine();
		// 一時停止と 1 フレーム送りは PLAY 中だけ
		ImGui::BeginDisabled(!playing);
		if (IconButton("##Pause", ToolbarIcon::Pause, gameScene->IsEditorPaused(), "Pause (Ctrl+Shift+P)"))
			gameScene->SetEditorPaused(!gameScene->IsEditorPaused());
		ImGui::SameLine();
		if (IconButton("##Step", ToolbarIcon::Step, false, "Step one frame (Ctrl+Alt+P)")) {
			gameScene->SetEditorPaused(true);
			gameScene->StepEditorFrame();
		}
		ImGui::EndDisabled();

		// 右: Maximize On Play とレイアウト
		// 右端に置くための幅を求める
		const char* layoutLabel = "Reset Layout";
		const float rightWidth = ImGui::CalcTextSize("Maximize On Play").x + ImGui::CalcTextSize(layoutLabel).x +
		                         ImGui::GetFrameHeight() + 48.0f;
		ImGui::SameLine((std::max)(ImGui::GetCursorPosX() + 16.0f, ImGui::GetWindowWidth() - rightWidth));
		ImGui::Checkbox("Maximize On Play", &s_maximizeOnPlay);
		ImGui::SameLine();
		if (ImGui::Button(layoutLabel))
			s_resetLayoutRequested = true;
	}
	ImGui::End();
	ImGui::PopStyleVar();
}

// 画面下部のステータスバー
void EditorUI::DrawStatusBar(GameScene* gameScene, float height) {
	// メインのビューポートの下端に、スクロールしない帯として置く
	ImGuiViewport* viewport = ImGui::GetMainViewport();
	const ImGuiWindowFlags flags =
	    ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse;
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 2.0f));
	if (ImGui::BeginViewportSideBar("##StatusBar", viewport, ImGuiDir_Down, height, flags)) {
		// 左: 最新のログ (クリックで Console を開く)
		if (!consoleLog.empty()) {
			// 最新のログ (エラーは赤、警告は黄、それ以外は薄く)
			const auto& last = consoleLog.back();
			const ImVec4 color = last.level == LogLevel::Error     ? ImVec4(1.0f, 0.45f, 0.4f, 1.0f)
			                     : last.level == LogLevel::Warning ? ImVec4(1.0f, 0.8f, 0.35f, 1.0f)
			                                                       : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);
			ImGui::PushStyleColor(ImGuiCol_Text, color);
			if (ImGui::Selectable(last.message.c_str(), false, 0, ImVec2(ImGui::GetWindowWidth() * 0.55f, 0))) {
				s_windows.console = true;
				ImGui::SetWindowFocus(kConsoleWindow);
			}
			ImGui::PopStyleColor();
		}
		// 右: エラー/警告数・状態・FPS
		// 右側の文字 (エラー数・警告数・状態・物の数・FPS)
		char right[160];
		const char* state = !gameScene->GetIsPlaying() ? "Edit" : gameScene->IsEditorPaused() ? "Paused" : "Playing";
		snprintf(
		    right, sizeof(right), "%d errors  %d warnings   |   %s   |   %d objects   |   %.0f FPS",
		    CountLogs(LogLevel::Error), CountLogs(LogLevel::Warning), state,
		    static_cast<int>(gameScene->GetComponents().view<NameComponent>().size()), ImGui::GetIO().Framerate);
		// 右寄せで書く
		ImGui::SameLine(
		    (std::max)(ImGui::GetCursorPosX() + 16.0f, ImGui::GetWindowWidth() - ImGui::CalcTextSize(right).x - 12.0f));
		ImGui::TextDisabled("%s", right);
	}
	ImGui::End();
	ImGui::PopStyleVar();
}

// 選択中のエンティティを Scene カメラの前方 10 の位置へ移す (Undo 対応)
void EditorUI::MoveSelectedToView(GameScene* scene) {
	// 選択中の物 (無いか位置が無ければ何もしない)
	auto selected = scene->GetSelectedEntity();
	auto& reg = scene->GetComponents();
	if (selected == entt::null || !reg.valid(selected) || !reg.all_of<TransformComponent>(selected))
		return;
	// エディタのカメラのワールド行列 (ビュー行列の逆行列)
	const auto& camera = scene->GetEditorCamera();
	DirectX::XMMATRIX world = DirectX::XMMatrixInverse(nullptr, camera.View());
	// カメラの位置と前方向
	DirectX::XMFLOAT3 position, forward;
	DirectX::XMStoreFloat3(&position, world.r[3]);
	DirectX::XMStoreFloat3(&forward, DirectX::XMVector3Normalize(world.r[2]));
	// 移す前の位置と、移す先
	const TransformValues before = TransformValues::From(reg.get<TransformComponent>(selected));
	TransformValues after = before;
	after.translate = {position.x + forward.x * 10.0f, position.y + forward.y * 10.0f, position.z + forward.z * 10.0f};
	// 位置の変更をコマンドとして実行・記録する
	ExecuteCommand(
	    std::make_unique<TransformCommand>(scene, selected, "Move To View", TransformTranslate, before, after));
}

// キーボードショートカット (文字入力中は無効)
void EditorUI::HandleShortcuts(GameScene* gameScene) {
	ImGuiIO& io = ImGui::GetIO();
	// 文字入力中は何もしない
	if (io.WantTextInput)
		return;
	// ファイル選択の絞り込み
	static const char* kSceneFilter = "JSON Files (*.json)\0*.json\0All Files (*.*)\0*.*\0";
	// PLAY 中か
	const bool playing = gameScene->GetIsPlaying();
	// Play / Pause / Step は Unity と同じく Ctrl+P 系 (P 単体はゲームの操作キーと衝突するため廃止)
	if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_P, false)) {
		// Ctrl+Alt+P: 1 フレーム送り / Ctrl+Shift+P: 一時停止 / Ctrl+P: 再生と停止
		if (io.KeyAlt) {
			if (playing) {
				gameScene->SetEditorPaused(true);
				gameScene->StepEditorFrame();
			}
		} else if (io.KeyShift) {
			if (playing)
				gameScene->SetEditorPaused(!gameScene->IsEditorPaused());
		} else {
			gameScene->SetIsPlaying(!playing);
		}
		return;
	}
	// Ctrl+1 / Ctrl+2 で Scene / Game を切り替える
	if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_1, false))
		RequestView(GameScene::EditorView::Scene);
	if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_2, false))
		RequestView(GameScene::EditorView::Game);
	if (playing)
		return; // ここから下は編集操作 (PLAY 中はゲームの入力と衝突する)

	// 編集用 (PLAY 中は効かない): 保存・Undo・新規・開く・コピー/貼り付け/複製・Move To View、W/E/R のツール切り替え
	if (io.KeyCtrl) {
		// Ctrl+S: 上書き保存 (Shift 付きで名前を付けて保存)
		if (ImGui::IsKeyPressed(ImGuiKey_S, false)) {
			if (io.KeyShift) {
				std::string path = SaveFileDialog(kSceneFilter, "json");
				if (!path.empty())
					SaveScene(gameScene, path);
			} else {
				SaveScene(gameScene, currentScenePath);
			}
		}
		// Ctrl+Z / Ctrl+Y: 元に戻す / やり直す
		if (ImGui::IsKeyPressed(ImGuiKey_Z))
			Undo();
		if (ImGui::IsKeyPressed(ImGuiKey_Y))
			Redo();
		// Ctrl+N: 新しいシーン
		if (ImGui::IsKeyPressed(ImGuiKey_N, false)) {
			gameScene->ClearScene();
			gameScene->SelectEntity(entt::null);
			currentScenePath = Data::MainStagePath();
		}
		// Ctrl+O: 開く (Shift 付きで追加)
		if (ImGui::IsKeyPressed(ImGuiKey_O, false)) {
			std::string path = OpenFileDialog(kSceneFilter);
			if (!path.empty()) {
				if (io.KeyShift)
					AddScene(gameScene, path);
				else
					LoadScene(gameScene, path);
			}
		}
		// Ctrl+C / V / D: コピー・貼り付け・複製、Ctrl+Alt+F: カメラの前へ移す
		if (ImGui::IsKeyPressed(ImGuiKey_C, false))
			ExecuteCopy(gameScene);
		if (ImGui::IsKeyPressed(ImGuiKey_V, false))
			ExecutePaste(gameScene);
		if (ImGui::IsKeyPressed(ImGuiKey_D, false))
			ExecuteDuplicate(gameScene);
		if (io.KeyAlt && ImGui::IsKeyPressed(ImGuiKey_F, false))
			MoveSelectedToView(gameScene);
	} else if (!s_sceneCameraNavigating) {
		// W / E / R: 移動・回転・拡大のツール (Scene カメラの操作中は除く)
		if (ImGui::IsKeyPressed(ImGuiKey_W, false))
			gizmo_.SetMode(GizmoMode::Translate);
		if (ImGui::IsKeyPressed(ImGuiKey_E, false))
			gizmo_.SetMode(GizmoMode::Rotate);
		if (ImGui::IsKeyPressed(ImGuiKey_R, false))
			gizmo_.SetMode(GizmoMode::Scale);
	}
}

// 毎フレームのエディタ描画 (GameScene 用)
void EditorUI::Show(Engine::Renderer* renderer, GameScene* gameScene) {
	// エディタの経過時間を進める
	globalTime += ImGui::GetIO().DeltaTime;
	// PLAY 中か、PLAY 中ならエディタ全体を色付けする
	const bool playing = gameScene->GetIsPlaying();
	const int tintColors = PushPlayModeTint(playing, gameScene->IsEditorPaused());

	// PLAY 中 (Game ビュー表示時) は ImGui のカーソルを消す
	if (playing && !gameScene->IsPaused() && !gameScene->IsEditorPaused() && !gameScene->IsResultShowing() &&
	    gameScene->GetEditorView() == GameScene::EditorView::Game) {
		ImGui::SetMouseCursor(ImGuiMouseCursor_None);
	} else {
		ImGui::SetMouseCursor(ImGuiMouseCursor_Arrow);
	}

	// ショートカットキーの処理
	HandleShortcuts(gameScene);
	HandleSceneShortcuts();
	// GameScene は自前でマウス座標を Game ビューへ換算する (ctx の override) ため、Input の換算は使わない
	if (auto* input = Engine::Input::GetInstance())
		input->ClearPointerViewport();

	// メインメニュー・ツールバー・ステータスバー
	if (ImGui::BeginMainMenuBar()) {
		DrawMainMenu(renderer, gameScene);
		ImGui::EndMainMenuBar();
	}
	DrawToolbar(gameScene, ImGui::GetFrameHeight() + 8.0f);
	DrawStatusBar(gameScene, ImGui::GetFrameHeight() + 2.0f);

	// 作業領域いっぱいの、枠もタイトルも無い親ウィンドウを作る
	ImGuiViewport* viewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(viewport->WorkPos);
	ImGui::SetNextWindowSize(viewport->WorkSize);
	ImGui::SetNextWindowViewport(viewport->ID);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
	const ImGuiWindowFlags mainFlags = ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar |
	                                   ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
	                                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus |
	                                   ImGuiWindowFlags_NoNavFocus;
	ImGui::Begin("EditorMain", nullptr, mainFlags);
	ImGui::PopStyleVar(3);

	// ドックスペースの ID
	const ImGuiID dockspaceId = ImGui::GetID("MyDockSpace");
	// 初回 (新しいウィンドウ構成の設定がまだ無い) か、Reset Layout が押されたら既定のレイアウトを組む
	if (s_resetLayoutRequested || ImGui::FindWindowSettingsByID(ImHashStr(kInspectorWindow)) == nullptr) {
		// ウィンドウの表示状態を初期値に戻し、既定の配置を組む
		s_windows = EditorWindows{};
		for (auto& ext : Extensions())
			ext.open = true;
		BuildDefaultLayout(dockspaceId, viewport->WorkSize, Extensions());
		s_resetLayoutRequested = false;
	}
	// ドックスペースを置く
	ImGui::DockSpace(dockspaceId, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_None);
	// 前面に出す予約があり、ウィンドウができていれば前面に出す
	if (s_pendingFocusWindow && ImGui::FindWindowByName(s_pendingFocusWindow)) {
		ImGui::SetWindowFocus(s_pendingFocusWindow);
		s_pendingFocusWindow = nullptr;
	}

	// Maximize On Play: PLAY 中は Game ビューだけを作業領域いっぱいに表示する
	const bool maximized = playing && s_maximizeOnPlay;
	// 最大化していないときだけ各ウィンドウを描く
	if (!maximized) {
		// Hierarchy と Console
		if (s_windows.hierarchy)
			ShowHierarchy(gameScene);
		if (s_windows.console)
			ShowConsole();
		// Inspector (PLAY 中は、停止すると元に戻ることを知らせる)
		if (s_windows.inspector) {
			if (ImGui::Begin(kInspectorWindow, &s_windows.inspector)) {
				if (playing) {
					ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.35f, 1.0f), "Play mode: changes are reverted on Stop");
					ImGui::Separator();
				}
				ShowInspector(gameScene);
			}
			ImGui::End();
		}
		// Animation・Lighting・Particle Editor
		if (s_windows.animation) {
			if (ImGui::Begin(kAnimationWindow, &s_windows.animation))
				ShowAnimationWindow(renderer, gameScene);
			ImGui::End();
		}
		if (s_windows.lighting) {
			if (ImGui::Begin(kLightingWindow, &s_windows.lighting))
				ShowSceneSettings(renderer);
			ImGui::End();
		}
		if (s_windows.particleEditor) {
			if (ImGui::Begin(kParticleWindow, &s_windows.particleEditor))
				gameScene->GetParticleEditor().DrawUI();
			ImGui::End();
		}
		// Fluid Sandbox を開く要求があれば開いて前面に出す
		if (fluidSandboxOpen) {
			s_windows.fluidSandbox = true;
			ImGui::SetNextWindowFocus();
			fluidSandboxOpen = false;
		}
		if (s_windows.fluidSandbox) {
			if (ImGui::Begin(kFluidSandboxWindow, &s_windows.fluidSandbox))
				ShowFluidSandbox(renderer, gameScene);
			ImGui::End();
		}
		// プロジェクト
		if (s_windows.project)
			ShowProject(renderer, gameScene);
		// 拡張のウィンドウ
		for (auto& ext : Extensions()) {
			if (!ext.open || !ext.drawWindow)
				continue;
			if (ImGui::Begin(ext.windowName.c_str(), &ext.open))
				ext.drawWindow(gameScene);
			ImGui::End();
		}
	}
	// Scene / Game のビュー
	ShowViewports(renderer, gameScene, maximized);

	ImGui::End(); // EditorMain の終わり

	// 流体のプロファイラ (開いていて一時停止していなければ計測する)
	if (s_windows.fluidProfiler)
		ShowFluidProfiler(renderer);
	if (renderer)
		renderer->SetFluidProfilerEnabled(s_windows.fluidProfiler && !s_fluidProfilerPaused);
	// PLAY 中の色付けを戻す
	ImGui::PopStyleColor(tintColors);
}

} // namespace Game
