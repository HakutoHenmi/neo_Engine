#pragma once
#include "../Engine/Graphics/Renderer.h"
#include "../Engine/Scene/SceneManager.h"
#include "../Engine/Core/LoadProfile.h"
#include "../externals/DirectXTex/DirectXTex.h"
#include <filesystem>
#include <fstream>

// Runs against the real startup scene and frame path, including the editor.
// Opt-in only: normal game launches never capture or drive scene transitions.
class StartupValidation {
	const bool startupSmoke = wcsstr(GetCommandLineW(), L"--startup-smoke") != nullptr;
	const bool startupTransitions = wcsstr(GetCommandLineW(), L"--startup-transition-smoke") != nullptr;
	bool startupRecorded = false, startupPassed = false;
	int startupPhase = 0, startupFrames = 0;
	// --load-profile-auto: キー入力を送らず Title -> Select -> Game (本編) と進め、各区間を load-profile.txt に残す
	const bool loadDrive = wcsstr(GetCommandLineW(), L"--load-profile-auto") != nullptr;
	int loadPhase = 0, loadFrames = 0;
	double loadQuitAt = 0;
	void DriveLoad(Engine::WindowDX& window, Engine::SceneManager& scenes, ID3D12Resource* presented);

public:
	void OnPresented(
	    Engine::WindowDX& window, Engine::Renderer& renderer, Engine::SceneManager& scenes, ID3D12Resource* presented);
};
