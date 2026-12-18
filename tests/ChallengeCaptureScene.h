// ChallengeCaptureScene.h
// 変形チャレンジの画面の確認 (--challenge-capture)。本編のシーンをそのまま動かし、決まった秒数で画面を tests/out/challenge-*.png に撮る。
// 例: --challenge-capture --devour-no-tutorial --devour-time=36 --devour-battle-auto --devour-battle-time=10 --challenge=blocks
//  (36 秒から始めると 6 秒で自動でチャレンジへ移る。撮るのは成長中の札・チャレンジの始まり・チャレンジ中・結果画面)
//  --challenge-capture-burst を足すと、9 秒 (=秒 で変えられる) から 0.1 秒おきに 8 枚 (challenge-burst-0〜7.png) も撮る (しぶきが広がる動きの確認)
#pragma once
#include "../Game/Scenes/GameScene.h"
#include "../externals/DirectXTex/DirectXTex.h"
#include <chrono>
#include <filesystem>
#include <fstream>
// チャレンジの場面を自動で進めて、決まった時刻にスクリーンショットを撮るテスト用シーン
class ChallengeCaptureScene final : public Game::GameScene {
	Engine::WindowDX* window_ = nullptr;
	std::chrono::steady_clock::time_point start_;
	int next_ = 0, burst_ = 0;
	// (--challenge-capture-frames で、1 秒ごとのフレームの平均と一番長い時間 (ms) を tests/out/challenge-frames.txt に書く)
	std::chrono::steady_clock::time_point lastFrame_{};
	int frameSecond_ = -1, frameCount_ = 0;
	float frameSum_ = 0, frameMax_ = 0;
	std::string frameLog_;
	// (--challenge-capture-floor で、0.5 秒ごとに体の床の高さと流体の粒子の低い所の高さを tests/out/challenge-floor.txt に書く。
	//  形の粒子が体と一緒にくぼみへ下りるかの確認)
	int floorTick_ = -1;
	std::string floorLog_;
	void Capture(const wchar_t* path);

public:
	void Initialize(Engine::WindowDX* window, const Engine::SceneParameters&) override;
	void Update() override;
};
