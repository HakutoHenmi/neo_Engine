#pragma once

namespace Engine {

// フレームの経過時間と時間の速さ (スロー・一時停止) を管理するシングルトン
class TimeManager {
public:
	static TimeManager& GetInstance();

	void Update(float dt);

	float GetDeltaTime() const {
		return scaledDt_;
	}
	float GetUnscaledDeltaTime() const {
		return unscaledDt_;
	}

	void SetTimeScale(float scale) {
		timeScale_ = scale;
	}
	float GetTimeScale() const {
		return timeScale_;
	}

	// ヒットストップ: duration 秒だけ止める
	void SetHitstop(float duration) {
		hitStopTimer_ = duration;
	}

private:
	TimeManager() = default;
	float unscaledDt_ = 0.0f;
	float scaledDt_ = 0.0f;
	float timeScale_ = 1.0f;
	float hitStopTimer_ = 0.0f;
};

} // namespace Engine
