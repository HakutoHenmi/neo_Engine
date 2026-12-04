// ComponentValidationScene.h
// コンポーネントの追加・編集・削除と、スクリプトの差し替え・後片付けが正しく動くかを確かめる自動テストのシーン。
// --component-smoke で起動し、結果を tests/out/component-validation.txt に書く。
#pragma once
// ゲームシーン・エディタ・スクリプトの登録と変更
#include "../Game/Scenes/GameScene.h"
#include "../Game/Editor/EditorUI.h"
#include "../Game/Scripts/ScriptEngine.h"
#include "../Game/Scripts/ScriptEdits.h"
// 画面の保存 (DirectXTex)
#include "../externals/DirectXTex/DirectXTex.h"
#include <filesystem>
#include <fstream>
#include <functional>

// 診断は一時的なシーンで行い、Resources には保存しない
class ComponentValidationScene final : public Game::GameScene {
	// 開始と後片付けの回数を数えるだけのテスト用スクリプト
	class CleanupProbe final : public Game::IScript {
	public:
		// 開始・後片付けの回数 (シーン側の変数を参照する)
		int& starts;
		int& stops;
		// 後片付けのときに追加で行う処理 (テストごとに設定する)
		std::function<void(entt::entity, Game::GameScene*)> cleanup;
		CleanupProbe(int& startCount, int& stopCount) : starts(startCount), stops(stopCount) {}
		// 開始で回数を増やす
		void Start(entt::entity, Game::GameScene*) override {
			++starts;
		}
		void OnDestroy(entt::entity entity, Game::GameScene* scene) override;
	};
	// エディタで開いたままにするか (true なら終了しない)
	bool interactive_;
	// すべて成功したか・経過フレーム数・開始と後片付けの回数・ウィンドウ・結果のファイル
	bool passed_ = true;
	unsigned frames_ = 0;
	int starts_ = 0, stops_ = 0;
	Engine::WindowDX* window_ = nullptr;
	std::ofstream report_;

	// 結果を 1 行書き、失敗があれば全体を失敗にする
	void Check(bool condition, const char* name);
	// テスト用スクリプトを付けて 1 フレーム実行する (Start が呼ばれる)
	std::shared_ptr<CleanupProbe> Attach(entt::entity entity, const char* name);

public:
	// interactive なら結果を出しても終了しない
	explicit ComponentValidationScene(bool interactive = false) : interactive_(interactive) {}
	~ComponentValidationScene() override {
		// コールバックが参照する回数の変数が残っているうちに、テスト用スクリプトを片付ける
		ClearScene();
	}
	// 初期化: 一時的なシーンを作り、各テストを順に行う
	void Initialize(Engine::WindowDX* window, const Engine::SceneParameters& params) override;
	void Update() override;
};
