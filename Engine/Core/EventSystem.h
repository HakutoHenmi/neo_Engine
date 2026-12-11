#pragma once
// ===============================
//  EventSystem : スクリプト間通信用メッセージバス
//  - シングルトン/static不使用。GameScene が所有する。
//  - Subscribe(name, callback) でイベント購読
//  - Emit(name, value) でイベント発火
//  - Clear() でシーン切り替え時にリセット
// ===============================
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>
#include <any>

namespace Engine {

// 名前つきのイベントを発行し、登録した関数へ値を届ける仕組み (Observer パターン)
class EventSystem {
public:
	// === float 値イベント ===
	using FloatCallback = std::function<void(float)>;

	void Subscribe(const std::string& eventName, FloatCallback callback) {
		floatListeners_[eventName].push_back(std::move(callback));
	}

	void Emit(const std::string& eventName, float value = 0.0f);

	// === 文字列値イベント ===
	using StringCallback = std::function<void(const std::string&)>;

	void SubscribeString(const std::string& eventName, StringCallback callback) {
		stringListeners_[eventName].push_back(std::move(callback));
	}

	void EmitString(const std::string& eventName, const std::string& value = "");

	// === 引数なしイベント（トリガー用） ===
	using VoidCallback = std::function<void()>;

	void SubscribeVoid(const std::string& eventName, VoidCallback callback) {
		voidListeners_[eventName].push_back(std::move(callback));
	}

	void EmitVoid(const std::string& eventName);

	// === 全リスナー解除（シーン切り替え時） ===
	void Clear();

	// === 特定イベントのリスナー解除 ===
	void Unsubscribe(const std::string& eventName);

private:
	std::unordered_map<std::string, std::vector<FloatCallback>> floatListeners_;
	std::unordered_map<std::string, std::vector<StringCallback>> stringListeners_;
	std::unordered_map<std::string, std::vector<VoidCallback>> voidListeners_;
};

} // namespace Engine
