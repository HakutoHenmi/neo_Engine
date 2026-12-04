// EditorSceneHost.cpp
// エディタの流体の計測の窓と、シーンを映す窓。
#include "EditorShellShared.h"

namespace Game {

using namespace EditorInternal;

// 流体の GPU 処理時間を表示するプロファイラ
void EditorUI::ShowFluidProfiler(Engine::Renderer* renderer) {
	// 最初の大きさ
	ImGui::SetNextWindowSize(ImVec2(540, 420), ImGuiCond_FirstUseEver);
	if (ImGui::Begin("Fluid Profiler##Development", &s_windows.fluidProfiler)) {
		// 計測を止めるか
		ImGui::Checkbox("Pause capture", &s_fluidProfilerPaused);
		// 流体の計測結果
		const auto& profile = renderer->GetFluidProfileStats();
		if (s_fluidProfilerPaused)
			ImGui::TextColored(
			    ImVec4(1.0f, 0.72f, 0.32f, 1.0f), "Capture paused: the values below are from an earlier frame.");
		// 計測できない / まだ結果が無い / 結果の表示
		if (!profile.available) {
			ImGui::TextUnformatted("GPU timestamp queries are unavailable on this device.");
		} else if (!profile.valid) {
			ImGui::TextUnformatted("Waiting for a completed GPU frame...");
		} else {
			// 流体の合計時間
			ImGui::Text("Fluid GPU total: %.3f ms", profile.totalMs);
			ImGui::SameLine();
			ImGui::TextDisabled("(%u frames old)", profile.framesSinceSample);
			// ゲームの描画全体と、それ以外の時間
			if (profile.sampledStages[Engine::Renderer::SceneRender]) {
				const float sceneMs = profile.lastMs[Engine::Renderer::SceneRender];
				ImGui::Text(
				    "Game render GPU: %.3f ms   Other game passes: %.3f ms", sceneMs,
				    (std::max)(0.0f, sceneMs - profile.totalMs));
			}
			// 粒子数・分割数・時間刻み・格子の作り直しの回数・ボリュームの大きさ・FPS・CPU の時間
			ImGui::Text(
			    "Particles: %u   Simulation substeps: %u   Simulated dt: %.2f ms", profile.particleSlots,
			    profile.substeps, profile.simulatedDtMs);
			ImGui::Text("Spatial grid rebuilds: %u", profile.simulatedDtMs > 0.0f ? 1 + 4 * profile.substeps : 1);
			ImGui::Text("Volume: 176 x 64 x 176 at 0.56 units   LOD: 46.0 - 48.5 units");
			ImGui::Text("Frame rate: %.1f FPS (whole editor)", ImGui::GetIO().Framerate);
			ImGui::Text(
			    "CPU command recording: simulation %.3f ms, volume %.3f ms", profile.cpuSimulationMs,
			    profile.cpuVolumeMs);
			ImGui::Separator();
			// 処理ごとの直近・平均・最大の時間
			ImGui::TextUnformatted("GPU pass                                Last       Mean       Peak (ms)");
			static const char* names[Engine::Renderer::kFluidProfileStageCount] = {
			    "Particle simulation",
			    "Shape reconstruction",
			    "Density splat + resolve",
			    "Filtering + occupancy",
			    "Refraction + raymarch",
			    "Distant impostors",
			    "Fluid shadow",
			    "Whole game render",
			    "Scenery shadow",
			    "RT acceleration",
			    "RT lighting rays",
			    "RT radiance filter",
			    "DLSS depth + motion inputs",
			    "DLSS super resolution",
			    "RT HDR composite",
			    "Screen-space hose water"};
			// 計測していない処理は inactive と出す
			for (uint32_t i = 0; i < Engine::Renderer::kFluidProfileStageCount; ++i) {
				if (!profile.sampledStages[i]) {
					ImGui::Text("%-30s    (inactive)", names[i]);
					continue;
				}
				ImGui::Text(
				    "%-30s %8.3f   %8.3f   %8.3f", names[i], profile.lastMs[i], profile.averageMs[i],
				    profile.peakMs[i]);
			}
			ImGui::Separator();
			// 合計時間の折れ線グラフ
			ImGui::PlotLines(
			    "Fluid GPU total", profile.totalHistory.data(), static_cast<int>(profile.historyCount), 0, nullptr,
			    0.0f, FLT_MAX, ImVec2(0, 100));
			ImGui::TextDisabled(
			    "Mean / peak: last %u completed samples. GPU time excludes CPU waits and UI.", profile.historyCount);
			ImGui::TextDisabled(
			    "Game render includes fluid; Other game passes is the difference. Editor UI and Present are excluded.");
		}
	}
	ImGui::End();
}

// ====== エディタ内で表示するシーン (タイトル / セレクト / デモ) ======
// App から呼ばれる: シーンに応じて、エディタで包むか各シーンの DrawEditor をそのまま呼ぶかを決める
void EditorUI::PresentScene(Engine::IScene& scene, const std::string& sceneName) {
	// プレイヤーが通るシーンとデモだけをエディタで包む。検証用シーンは独自の処理をそのまま使う
	// 包む対象のシーンなら、エディタで包んで表示する
	for (const auto& hosted : EditorConfig().hostedScenes) {
		if (sceneName == hosted) {
			ShowSceneHost(scene, sceneName);
			return;
		}
	}
	// それ以外は入力の換算を外し、シーン自身のエディタ描画を呼ぶ
	if (auto* input = Engine::Input::GetInstance())
		input->ClearPointerViewport();
	scene.DrawEditor();
}

// GameScene 以外のシーン用のエディタ (メニュー・ツールバー・ステータスバー・Game ビュー)
void EditorUI::ShowSceneHost(Engine::IScene& scene, const std::string& sceneName) {
	// エディタの経過時間を進める
	globalTime += ImGui::GetIO().DeltaTime;
	// 描画の窓口
	auto* renderer = Engine::Renderer::GetInstance();
	// カーソルは常に矢印
	ImGui::SetMouseCursor(ImGuiMouseCursor_Arrow);
	// Ctrl+R で読み込み直す
	HandleSceneShortcuts();

	// メインメニュー: Scenes と Window (このシーンで使える欄だけ)
	if (ImGui::BeginMainMenuBar()) {
		DrawSceneLaunchMenu();
		if (ImGui::BeginMenu("Window")) {
			ImGui::MenuItem(kProjectWindow, nullptr, &s_windows.project);
			ImGui::MenuItem(kConsoleWindow, nullptr, &s_windows.console);
			ImGui::MenuItem(kLightingWindow, nullptr, &s_windows.lighting);
			ImGui::Separator();
			if (ImGui::MenuItem("Reset Layout"))
				s_resetLayoutRequested = true;
			ImGui::EndMenu();
		}
		ImGui::EndMainMenuBar();
	}

	// ツールバー: シーン切り替え・再読み込み・最大化
	ImGuiViewport* viewport = ImGui::GetMainViewport();
	// ツールバーの高さ
	const float toolbarHeight = ImGui::GetFrameHeight() + 8.0f;
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 4.0f));
	if (ImGui::BeginViewportSideBar(
	        "##MainToolbar", viewport, ImGuiDir_Up, toolbarHeight,
	        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings)) {
		DrawSceneLaunchCombo();
		ImGui::SameLine();
		// 今のシーンを読み込み直すボタン
		if (ImGui::Button("Restart"))
			LaunchScene(sceneName.c_str(), Engine::SceneManager::GetInstance()->CurrentParameters().stagePath);
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("Reload this scene (Ctrl+R)");
		ImGui::SameLine(0, 16);
		// 動いているシーン名
		ImGui::TextDisabled("Running: %s", sceneName.c_str());
		// 右端に Maximize のチェック
		const float rightWidth = ImGui::CalcTextSize("Maximize").x + ImGui::GetFrameHeight() + 24.0f;
		ImGui::SameLine((std::max)(ImGui::GetCursorPosX() + 16.0f, ImGui::GetWindowWidth() - rightWidth));
		ImGui::Checkbox("Maximize", &s_maximizeOnPlay);
	}
	ImGui::End();
	ImGui::PopStyleVar();

	// ステータスバー: 最新のログと、エラー数・警告数・シーン名・FPS
	const float statusHeight = ImGui::GetFrameHeight() + 2.0f;
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 2.0f));
	if (ImGui::BeginViewportSideBar(
	        "##StatusBar", viewport, ImGuiDir_Down, statusHeight,
	        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings)) {
		if (!consoleLog.empty())
			ImGui::TextDisabled("%s", consoleLog.back().message.c_str());
		char right[128];
		snprintf(
		    right, sizeof(right), "%d errors  %d warnings   |   %s   |   %.0f FPS", CountLogs(LogLevel::Error),
		    CountLogs(LogLevel::Warning), sceneName.c_str(), ImGui::GetIO().Framerate);
		ImGui::SameLine(
		    (std::max)(ImGui::GetCursorPosX() + 16.0f, ImGui::GetWindowWidth() - ImGui::CalcTextSize(right).x - 12.0f));
		ImGui::TextDisabled("%s", right);
	}
	ImGui::End();
	ImGui::PopStyleVar();

	// 作業領域いっぱいの、枠もタイトルも無い親ウィンドウを作る
	ImGui::SetNextWindowPos(viewport->WorkPos);
	ImGui::SetNextWindowSize(viewport->WorkSize);
	ImGui::SetNextWindowViewport(viewport->ID);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
	ImGui::Begin(
	    "EditorMain", nullptr,
	    ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
	        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus |
	        ImGuiWindowFlags_NoNavFocus);
	ImGui::PopStyleVar(3);
	// ドックスペース (初回か Reset Layout のときは既定の配置を組む)
	const ImGuiID dockspaceId = ImGui::GetID("MyDockSpace");
	if (s_resetLayoutRequested || ImGui::FindWindowSettingsByID(ImHashStr(kInspectorWindow)) == nullptr) {
		s_windows = EditorWindows{};
		for (auto& ext : Extensions())
			ext.open = true;
		BuildDefaultLayout(dockspaceId, viewport->WorkSize, Extensions());
		s_resetLayoutRequested = false;
	}
	ImGui::DockSpace(dockspaceId, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_None);

	// シーンが変わったら Game タブを前に出す (Scene ビューはゲームシーン専用)
	static std::string lastScene;
	static bool focusGame = false;
	if (lastScene != sceneName) {
		lastScene = sceneName;
		focusGame = true;
	}
	if (focusGame && ImGui::FindWindowByName(kGameWindow)) {
		ImGui::SetWindowFocus(kGameWindow);
		focusGame = false;
	}

	// 最大化していないときだけ各ウィンドウを出す
	if (!s_maximizeOnPlay) {
		// 既定レイアウトのドックが空にならないよう、ゲームシーン専用の欄も説明付きで出しておく
		if (ImGui::Begin(kSceneWindow))
			DrawCodeSceneNotice("The Scene view");
		ImGui::End();
		if (s_windows.hierarchy) {
			if (ImGui::Begin(kHierarchyWindow, &s_windows.hierarchy))
				DrawCodeSceneNotice("The Hierarchy");
			ImGui::End();
		}
		if (s_windows.inspector) {
			if (ImGui::Begin(kInspectorWindow, &s_windows.inspector))
				DrawCodeSceneNotice("The Inspector");
			ImGui::End();
		}
		if (s_windows.animation) {
			if (ImGui::Begin(kAnimationWindow, &s_windows.animation))
				DrawCodeSceneNotice("The Animation list");
			ImGui::End();
		}
		if (s_windows.lighting && renderer) {
			if (ImGui::Begin(kLightingWindow, &s_windows.lighting))
				ShowSceneSettings(renderer);
			ImGui::End();
		}
		// Console と Project (Project はシーン無しで使う)
		if (s_windows.console)
			ShowConsole();
		if (s_windows.project)
			ShowProject(renderer, nullptr);
		// 拡張のウィンドウ
		for (auto& ext : Extensions()) {
			if (!ext.open || !ext.drawWindow)
				continue;
			if (ImGui::Begin(ext.windowName.c_str(), &ext.open))
				ext.drawWindow(nullptr);
			ImGui::End();
		}
	}

	// Game ビュー: シーンの最終画像を表示し、マウスをその範囲で換算してゲーム UI を操作できるようにする
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
	bool gameVisible;
	// 最大化なら作業領域全体に、そうでなければ Game ウィンドウに出す
	if (s_maximizeOnPlay) {
		ImGui::SetNextWindowPos(viewport->WorkPos);
		ImGui::SetNextWindowSize(viewport->WorkSize);
		gameVisible = ImGui::Begin(
		    "##MaximizedHostGame", nullptr,
		    ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings |
		        ImGuiWindowFlags_NoMove);
	} else {
		gameVisible = ImGui::Begin(kGameWindow);
	}
	// 見えていれば、縦横比と Stats の切り替えを上に並べる
	if (gameVisible && renderer) {
		// Begin() はカーソルをタイトル / ドッキングのタブの下に置く。ウィンドウの枠からの
		// 位置ではなく、その中身の原点を基準にする。
		const ImVec2 contentStart = ImGui::GetCursorPos();
		ImGui::SetCursorPos(ImVec2(contentStart.x + 6.0f, contentStart.y + 4.0f));
		ImGui::SetNextItemWidth(90.0f);
		if (ImGui::BeginCombo("##HostAspect", aspects[currentAspect])) {
			for (int n = 0; n < IM_ARRAYSIZE(aspects); n++) {
				if (ImGui::Selectable(aspects[n], currentAspect == n))
					currentAspect = n;
			}
			ImGui::EndCombo();
		}
		ImGui::SameLine();
		ImGui::Checkbox("Stats", &s_showStats);
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 2.0f);

		// 使える領域
		const ImVec2 avail = ImGui::GetContentRegionAvail();
		const float availW = (std::max)(avail.x, 1.0f), availH = (std::max)(avail.y, 1.0f);
		// 縦横比 (既定は内部解像度の比)
		float aspect = (float)Engine::WindowDX::kW / (float)Engine::WindowDX::kH;
		if (currentAspect > 0 && aspectValues[currentAspect] > 0.0f)
			aspect = aspectValues[currentAspect];
		// 領域に収まる大きさ
		const float w = availW / availH > aspect ? availH * aspect : availW;
		const float h = availW / availH > aspect ? availH : availW / aspect;
		// 中央に置いて画像を表示する
		const ImVec2 cursor = ImGui::GetCursorPos();
		ImGui::SetCursorPos(ImVec2(cursor.x + (availW - w) * 0.5f, cursor.y + (availH - h) * 0.5f));
		ImGui::Image((ImTextureID)renderer->GetGameFinalSRV().ptr, ImVec2(w, h));
		// 画像の範囲を覚える
		gameImageMin = ImGui::GetItemRectMin();
		gameImageMax = ImGui::GetItemRectMax();
		renderer->SetEditorLoadingViewport(gameImageMin.x, gameImageMin.y, w, h);
		// ImGui の座標はクライアント座標なので、そのまま Input の換算範囲に使える
		if (auto* input = Engine::Input::GetInstance())
			input->SetPointerViewport(gameImageMin.x, gameImageMin.y, w, h);
		// Stats: FPS と表示の大きさを左上に重ねる
		if (s_showStats) {
			char stats[128];
			snprintf(
			    stats, sizeof(stats), "%.1f FPS (%.2f ms)\nView: %.0f x %.0f", ImGui::GetIO().Framerate,
			    1000.0f / (std::max)(ImGui::GetIO().Framerate, 1.0f), w, h);
			// 半透明の黒い板の上に文字を書く
			ImDrawList* draw = ImGui::GetWindowDrawList();
			const ImVec2 at(gameImageMin.x + 8.0f, gameImageMin.y + 8.0f), size = ImGui::CalcTextSize(stats);
			draw->AddRectFilled(at, ImVec2(at.x + size.x + 16.0f, at.y + size.y + 12.0f), IM_COL32(0, 0, 0, 170), 4.0f);
			draw->AddText(ImVec2(at.x + 8.0f, at.y + 6.0f), IM_COL32(230, 230, 230, 255), stats);
		}
	}
	// Game ウィンドウを閉じる
	ImGui::End();
	ImGui::PopStyleVar();

	ImGui::End(); // EditorMain の終わり

	// シーン固有のツール (Assignment の GPU Particle Editor など)
	scene.DrawEditor();
}

} // namespace Game
