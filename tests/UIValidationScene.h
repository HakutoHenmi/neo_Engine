// UIValidationScene.h
// UI と描画の自動テスト用シーンをまとめたファイル (--ui-smoke などのコマンドライン引数で起動する)。
// 影・グラフィック設定・結果画面・各メニューの表示を確かめ、
// 結果を tests/out/ui-smoke.txt と画像に書き出す。
#pragma once
// テストで表示するシーン
#include "../Game/Scenes/TitleScene.h"
#include "../Game/UI/CollectionUI.h"
#include "../Game/Scenes/SelectScene.h"
// プレイヤー向けの UI (共通部品・グラフィック設定・BGM・クレジット)
#include "../Game/UI/GameUI.h"
#include "../Game/UI/GraphicsUI.h"
#include "../Game/UI/SceneMusic.h"
#include "../Game/UI/CreditsUI.h"
// 画面の保存 (DirectXTex)
#include "../externals/DirectXTex/DirectXTex.h"
#include <filesystem>
#include <fstream>
// ゲームシーンとスライム本編の定義
#include "../Game/Scenes/GameScene.h"
#include "../Game/Chrono/ChronoComponents.h"
#include "../Game/Chrono/InkRules.h"

// ゲームを止め、同じカメラからそれぞれの表示を比べる
class ShadowValidationScene final : public Game::GameScene {
	// ウィンドウ・経過フレーム・成功したか
	Engine::WindowDX* window_ = nullptr;
	int frame_ = 0;
	bool passed_ = true;
	// 元のグラフィック設定 (最後に戻す)
	Engine::Renderer::GraphicsSettings original_{};
	// 今の画面を PNG に保存する
	void Capture(const wchar_t* path);

public:
	// 本編のシーンを読み込み、AO・RT の影・被写界深度・モーションブラーを切る
	void Initialize(Engine::WindowDX* dx, const Engine::SceneParameters&) override;
	void Update() override;
	void Draw() override;
	void DrawEditor() override {}
};

// グラフィック設定画面のテスト: テクスチャのミップマップと、ボタンの判定が画面の大きさに合うか
class GraphicsValidationScene final : public Game::GameScene {
	Engine::WindowDX* window_ = nullptr;
	int frame_ = 0;
	bool passed_ = true;
	Engine::Renderer::GraphicsSettings original_{};
	// 今の画面を PNG に保存する
	void Capture(const wchar_t* path);

public:
	void Initialize(Engine::WindowDX* dx, const Engine::SceneParameters&) override;
	void Update() override;
	// 35 フレーム目以降はグラフィック設定画面を描く
	void Draw() override;
	void DrawEditor() override {}
};

// 負けた状態から始め、実際のマウスとキーボードで結果画面を操作するためのシーン。
// その後の入力・カーソル・シーンの切り替えは、すべて本番のコードで動く
class UIResultValidationScene final : public Game::GameScene {
public:
	void Initialize(Engine::WindowDX* dx, const Engine::SceneParameters&) override;
};

// 本番のメニューを GPU で画像に保存する (OS への入力は送らない)
class UIValidationScene final : public Engine::IScene {
	// ウィンドウ・表示中のシーン・経過フレーム・ページ・成功したか
	Engine::WindowDX* window_ = nullptr;
	std::unique_ptr<Engine::IScene> scene_;
	int frame_ = 0, page_ = 0;
	bool passed_ = true;
	// ずかんのページ (クレジットの後): 見本の数で開く
	Game::UI::CollectionState collection_;
	int CollectionPage() const {
		return 5 + Game::UI::CreditsPageCount();
	}
	// ページに合わせてシーンを用意し、BGM が合っているかを確かめる
	void Load();

public:
	void Initialize(Engine::WindowDX* dx, const Engine::SceneParameters&) override;
	void Update() override;
	void Draw() override;
};
