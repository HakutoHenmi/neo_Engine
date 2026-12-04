#pragma once
// ロード時間の内訳を調べるための計測 (--load-profile を付けたときだけ詳しく記録する)。
// 1 件ごとに「プロセス開始からの秒・区分・所要ミリ秒・名前」を load-profile.txt へ追記する。
// あわせて、引っかかり (ロード画面が止まった・ゲーム中に 1 フレームが長かった) だけは常に
// %LOCALAPPDATA%/LiquidTime/load-log.txt に残す。ほかの PC で遅いと言われたとき、このファイルを送ってもらえば原因の段階がわかる。
// ゲーム側のヘッダーでも使うため、min / max マクロを持ち込まない
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>

namespace Engine::LoadProfile {
bool Enabled();
double ProcessSeconds();
void Record(const char* category, const std::string& name, double ms);

// 常に残す短い記録 (%LOCALAPPDATA%/LiquidTime/load-log.txt、起動ごとに作り直す)。
// 引っかかりとロードの合計だけを書くので、普段のプレイではほとんど書かない
void Log(const char* category, const std::string& text, double ms);

// メインスレッドで今進めている段階の名前 (ロード画面のスレッドが、止まった理由を書くときに読む)。
// あわせて、直近で時間のかかった段階を覚えておき、ゲーム中の引っかかりの説明に使う
struct StepState {
	std::mutex mutex;
	std::thread::id main;
	std::string current;
	std::string slow; // 直近の遅い段階 (ms 付き、; 区切り)
};
StepState& Steps();
void SetMainThread();
inline bool OnMainThread() {
	return Steps().main == std::this_thread::get_id();
}
std::string CurrentStep();
// 直近の遅い段階を取り出して空にする
std::string TakeSlowSteps();

// スコープを抜けたときに所要時間を記録する
class Scope {
public:
	// recordAboveMs: 毎フレーム通る段階は、これより長いときだけ load-profile.txt に書く
	Scope(const char* category, std::string name, double recordAboveMs = 0);
	~Scope();
	Scope(const Scope&) = delete;
	Scope& operator=(const Scope&) = delete;

private:
	const char* category_;
	std::string name_;
	std::string previous_;
	double recordAboveMs_ = 0;
	bool tracked_ = false;
	std::chrono::steady_clock::time_point start_;
};
std::string Narrow(const std::wstring& text);
} // namespace Engine::LoadProfile
