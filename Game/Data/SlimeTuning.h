// スライムの調整値。JSON・検証・ImGui は同じ項目定義を使う。
// 読み手には変更されないスナップショットを渡し、ロード中のスレッドとも共有する。
#pragma once
#include "GameData.h"
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <memory>
#include <mutex>

namespace Game::Data {

inline constexpr const char* SlimeTuningFile = "slime_tuning.json";
// 最小・最大は各材料100%のときの結果にも適用する (混合はその間になる)。
#define SLIME_RECIPE_PARAMETERS(X)                                                                                     \
	X(Speed, "移動速度", .01f, 200.f)                                                                                  \
	X(Acceleration, "加速", .01f, 200.f)                                                                               \
	X(Braking, "減速", .01f, 200.f)                                                                                    \
	X(Gravity, "重力", .01f, 200.f)                                                                                    \
	X(Bounce, "ジャンプ初速", .01f, 200.f)                                                                             \
	X(Rebound, "反発初速", 0.f, 200.f)                                                                                 \
	X(AbsorbDuration, "取り込み時間 (秒)", .01f, 30.f)                                                                 \
	X(AbsorbRange, "取り込み距離", .01f, 200.f)                                                                        \
	X(AbsorbDot, "取り込み正面の内積", -1.f, 1.f)                                                                      \
	X(AbsorbHold, "取り込み保持時間 (秒)", .01f, 30.f)                                                                 \
	X(StompDamage, "踏みつけダメージ", 0.f, 10000.f)                                                                   \
	X(StompRadius, "踏みつけ範囲", .01f, 200.f)                                                                        \
	X(DamageMultiplier, "被ダメージ倍率", .01f, 100.f)                                                                 \
	X(SplitCap, "分裂量の上限", .01f, 10000.f)                                                                         \
	X(SplitRatio, "分裂割合", 0.f, 1.f)                                                                                \
	X(ChildSpeedMultiplier, "子の速度倍率", .01f, 100.f)                                                               \
	X(ChildCooldownDivisor, "子の攻撃頻度倍率", .01f, 100.f)                                                           \
	X(ChildDamage, "子のダメージ", 0.f, 10000.f)                                                                       \
	X(Spread, "広がり", .01f, 100.f)                                                                                   \
	X(Viscosity, "粘性", 0.f, 1000.f)                                                                                  \
	X(Damping, "減衰", 0.f, 1000.f)                                                                                    \
	X(Cohesion, "まとまり", 0.f, 1000.f)                                                                               \
	X(SurfaceTension, "表面張力", 0.f, 1000.f)                                                                         \
	X(Slosh, "揺れ", 0.f, 100.f)

enum class RecipeParameter {
#define SLIME_ENUM(name, label, low, high) name,
	SLIME_RECIPE_PARAMETERS(SLIME_ENUM)
#undef SLIME_ENUM
	    Count
};
// 調合で決まる値 1 つの JSON のキー・表示名・範囲
struct RecipeParameterSpec {
	const char* key;
	const char* label;
	float min, max;
};
inline constexpr RecipeParameterSpec RecipeParameters[] = {
#define SLIME_SPEC(name, label, low, high) {#name, label, low, high},
    SLIME_RECIPE_PARAMETERS(SLIME_SPEC)
#undef SLIME_SPEC
};
#undef SLIME_RECIPE_PARAMETERS

// 基本値 + 水・ホウ砂水・洗濯のり・泡の各割合 × 係数。
struct RecipeCurve {
	float base = 0;
	std::array<float, 4> materials{};
};

// スカラー項目を増やすときはここに1行とJSONの値を追加する。
#define SLIME_SCALAR_PARAMETERS(X)                                                                                     \
	X(speedScale, "調合", "移動速度の全体倍率", .01f, 10.f)                                                            \
	X(reboundThreshold, "調合", "反発に必要なホウ砂水の割合", 0.f, 1.f)                                                \
	X(styleThreshold, "調合", "型が変わる材料の割合", .5f, 1.f)                                                        \
	X(childCooldown, "調合", "子の基本攻撃間隔 (秒)", .01f, 30.f)                                                      \
	X(restoreSeconds, "武器", "通常の復元時間 (秒)", .01f, 10.f)                                                       \
	X(engulfRestoreSeconds, "武器", "取り込みからの復元時間 (秒)", .01f, 10.f)                                         \
	X(attackBufferSeconds, "武器", "攻撃の先行入力 (秒)", 0.f, 2.f)                                                    \
	X(turnResponse, "武器", "向きの追従速度", .01f, 100.f)                                                             \
	X(turnRadiansPerSecond, "武器", "旋回上限 (rad/秒)", .01f, 50.f)                                                   \
	X(tireSpeedScale, "タイヤ", "最高速度倍率", .01f, 20.f)                                                            \
	X(tireSizeSpeedMax, "タイヤ", "大きさによる速度倍率の加算上限", 0.f, 10.f)                                         \
	X(tireSizeSpeedRate, "タイヤ", "大きさによる速度倍率の加算率", 0.f, 10.f)                                          \
	X(tireAcceleration, "タイヤ", "加速", .01f, 100.f)                                                                 \
	X(tireBraking, "タイヤ", "減速", .01f, 100.f)                                                                      \
	X(tireAirControl, "タイヤ", "空中の操作倍率", 0.f, 1.f)                                                            \
	X(tireChargeSeconds, "タイヤ", "溜めきる時間 (秒)", .01f, 30.f)                                                    \
	X(tireMinCharge, "タイヤ", "突進に必要な溜め", .01f, 1.f)                                                          \
	X(tireSpinMax, "タイヤ", "最大回転速度", 0.f, 200.f)                                                               \
	X(tireDashSeconds, "タイヤ", "突進の基本時間 (秒)", .01f, 10.f)                                                    \
	X(tireDashChargeSeconds, "タイヤ", "溜めによる突進時間の加算", 0.f, 10.f)                                          \
	X(tireDashSpeed, "タイヤ", "突進速度の基本倍率", .01f, 20.f)                                                       \
	X(tireDashChargeSpeed, "タイヤ", "溜めによる速度倍率の加算", 0.f, 20.f)                                            \
	X(tireDashDamage, "タイヤ", "突進の基本ダメージ", 0.f, 10000.f)                                                    \
	X(tireDashChargeDamage, "タイヤ", "溜めによるダメージの加算", 0.f, 10000.f)                                        \
	X(tireGateDamage, "タイヤ", "門への基本ダメージ", 0.f, 10000.f)                                                    \
	X(tireGateChargeDamage, "タイヤ", "溜めによる門ダメージの加算", 0.f, 10000.f)                                      \
	X(cameraBlendSeconds, "カメラ", "構図の切り替え時間 (秒)", .01f, 10.f)                                             \
	X(cameraFrameFraction, "カメラ", "画面内に収める割合", .01f, 1.f)                                                  \
	X(cameraMinDistance, "カメラ", "最短距離", .01f, 1000.f)                                                           \
	X(cameraPadding, "カメラ", "対象の半径に足す余裕", 0.f, 100.f)

// 武器 1 つの調整値 (攻撃の長さ・ダメージ・当たりの始まりと終わり)
struct WeaponTuning {
	float duration = 0, damage = 0, hitBegin = 0, hitEnd = 0;
};
inline constexpr const char* WeaponKeys[] = {"Idle",    "Engulf",  "Hammer", "Sword",  "Plane", "Tire",
                                             "Hydrant", "Restore", "Signal", "Vacuum", "Spring"};
inline constexpr const char* WeaponLabels[] = {"通常",   "取り込み", "ハンマー", "剣",     "飛行機", "タイヤ",
                                               "消火栓", "復元",     "信号機",   "掃除機", "バネ"};
// slime_tuning.json のすべての調整値 (調合の式・武器・その他の値)
struct SlimeTuning {
	std::array<RecipeCurve, size_t(RecipeParameter::Count)> recipe{};
	std::array<WeaponTuning, std::size(WeaponKeys)> weapons{};
#define SLIME_FIELD(name, group, label, low, high) float name = 0;
	SLIME_SCALAR_PARAMETERS(SLIME_FIELD)
#undef SLIME_FIELD
};
// 調整値 1 つの JSON のキー・区分・表示名・範囲 (読み込み・保存・編集画面で共有する)
struct SlimeScalarSpec {
	const char* key;
	const char* group;
	const char* label;
	float SlimeTuning::* field;
	float min, max;
};
inline constexpr SlimeScalarSpec SlimeScalars[] = {
#define SLIME_SPEC(name, group, label, low, high) {#name, group, label, &SlimeTuning::name, low, high},
    SLIME_SCALAR_PARAMETERS(SLIME_SPEC)
#undef SLIME_SPEC
};
#undef SLIME_SCALAR_PARAMETERS

void ValidateTuningNumber(float value, float min, float max, const std::string& key);
void ValidateSlimeTuning(const SlimeTuning& settings);

SlimeTuning ParseSlimeTuning(const nlohmann::json& json);
// 既存JSONに値を重ねるので、説明や将来の項目も保存時に失わない。
void WriteSlimeTuning(nlohmann::json& json, const SlimeTuning& settings);

// Snapshotだけはロードスレッドからも呼べる。それ以外はメインスレッドから呼ぶ。
class SlimeTuningStore {
public:
	explicit SlimeTuningStore(std::string path = std::string(Folder) + SlimeTuningFile);
	std::shared_ptr<const SlimeTuning> Snapshot() const;
	bool Apply(const SlimeTuning& settings);
	bool Reload();
	bool Save();
	void Poll(std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
	bool Dirty() const {
		return dirty_;
	}
	const std::string& Error() const {
		return error_;
	}
	uint64_t Revision() const {
		return revision_.load(std::memory_order_acquire);
	}

private:
	static constexpr auto PollInterval = std::chrono::milliseconds(500);
	using FileStamp = std::pair<std::filesystem::file_time_type, uintmax_t>;
	FileStamp Stamp() const {
		return {std::filesystem::last_write_time(path_), std::filesystem::file_size(path_)};
	}
	nlohmann::json ReadFile() const;
	void Publish(const SlimeTuning& settings);
	std::filesystem::path path_;
	std::shared_ptr<const SlimeTuning> current_;
	mutable std::mutex snapshotMutex_;
	nlohmann::json document_;
	FileStamp stamp_{};
	bool dirty_ = false;
	std::string error_;
	std::atomic<uint64_t> revision_{0};
	std::chrono::steady_clock::time_point nextPoll_{};
};
SlimeTuningStore& SlimeTuningData();
std::shared_ptr<const SlimeTuning> SlimeSettings();

} // namespace Game::Data
