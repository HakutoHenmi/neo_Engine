// TimeManager.cpp
// 経過時間の上限・ヒットストップ・時間の速さを反映して、毎フレームの時間を決める。
#include "TimeManager.h"

namespace Engine {

auto TimeManager::GetInstance() -> TimeManager& {
	static TimeManager instance;
	return instance;
}

void TimeManager::Update(float dt) {
	unscaledDt_ = dt;
	if (unscaledDt_ > 0.1f)
		unscaledDt_ = 0.1f; // 大きな飛びを避けるため dt に上限を設ける

	// ヒットストップの処理
	if (hitStopTimer_ > 0.0f) {
		hitStopTimer_ -= unscaledDt_;
		scaledDt_ = 0.0f; // 時間を止める
	} else {
		scaledDt_ = unscaledDt_ * timeScale_;
	}
}

} // namespace Engine
