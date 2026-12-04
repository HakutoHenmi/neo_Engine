// SlimeTuning.cpp
// スライムの調整値の JSON の読み書き・検証と、ファイルの変更の自動読み直し。
#include "SlimeTuning.h"

namespace Game::Data {

void ValidateTuningNumber(float value, float min, float max, const std::string& key) {
	if (!std::isfinite(value) || value < min || value > max)
		throw std::runtime_error(
		    std::string(SlimeTuningFile) + ": " + key + " must be in [" + std::to_string(min) + ", " +
		    std::to_string(max) + "]");
}

void ValidateSlimeTuning(const SlimeTuning& settings) {
	for (const auto& spec : SlimeScalars)
		ValidateTuningNumber(settings.*spec.field, spec.min, spec.max, spec.key);
	for (size_t i = 0; i < settings.recipe.size(); ++i) {
		const auto& curve = settings.recipe[i];
		const auto& spec = RecipeParameters[i];
		ValidateTuningNumber(curve.base, spec.min, spec.max, std::string(spec.key) + ".base");
		for (float coefficient : curve.materials) {
			ValidateTuningNumber(coefficient, -10000, 10000, spec.key);
			ValidateTuningNumber(curve.base + coefficient, spec.min, spec.max, spec.key);
		}
	}
	for (size_t i = 0; i < settings.weapons.size(); ++i) {
		const auto& weapon = settings.weapons[i];
		const std::string key = std::string("weapons.") + WeaponKeys[i];
		ValidateTuningNumber(weapon.duration, .01f, 30, key + ".duration");
		ValidateTuningNumber(weapon.damage, 0, 10000, key + ".damage");
		ValidateTuningNumber(weapon.hitBegin, 0, weapon.duration, key + ".hitBegin");
		ValidateTuningNumber(weapon.hitEnd, weapon.hitBegin, weapon.duration, key + ".hitEnd");
	}
}

SlimeTuning ParseSlimeTuning(const nlohmann::json& json) {
	SlimeTuning out;
	try {
		if (json.at("version").get<int>() != 1)
			throw std::runtime_error("unsupported version");
		for (const auto& spec : SlimeScalars)
			out.*spec.field = json.at("scalars").at(spec.key).get<float>();
		for (size_t i = 0; i < out.recipe.size(); ++i) {
			const auto& curve = json.at("recipe").at(RecipeParameters[i].key);
			out.recipe[i].base = curve.at("base").get<float>();
			out.recipe[i].materials = ReadArray<float, 4>(curve.at("materials"), RecipeParameters[i].key);
		}
		for (size_t i = 0; i < out.weapons.size(); ++i) {
			const auto& weapon = json.at("weapons").at(WeaponKeys[i]);
			out.weapons[i] = {
			    weapon.at("duration").get<float>(), weapon.at("damage").get<float>(),
			    weapon.at("hitBegin").get<float>(), weapon.at("hitEnd").get<float>()};
		}
		ValidateSlimeTuning(out);
	} catch (const std::exception& e) {
		throw std::runtime_error(std::string(SlimeTuningFile) + ": " + e.what());
	}
	return out;
}

void WriteSlimeTuning(nlohmann::json& json, const SlimeTuning& settings) {
	ValidateSlimeTuning(settings);
	for (const auto& spec : SlimeScalars)
		json["scalars"][spec.key] = settings.*spec.field;
	for (size_t i = 0; i < settings.recipe.size(); ++i) {
		auto& curve = json["recipe"][RecipeParameters[i].key];
		curve["base"] = settings.recipe[i].base;
		curve["materials"] = settings.recipe[i].materials;
	}
	for (size_t i = 0; i < settings.weapons.size(); ++i) {
		const auto& weapon = settings.weapons[i];
		json["weapons"][WeaponKeys[i]].update(
		    {{"duration", weapon.duration},
		     {"damage", weapon.damage},
		     {"hitBegin", weapon.hitBegin},
		     {"hitEnd", weapon.hitEnd}});
	}
}

SlimeTuningStore::SlimeTuningStore(std::string path) : path_(std::move(path)) {
	if (!Reload())
		throw std::runtime_error(error_);
}

auto SlimeTuningStore::Snapshot() const -> std::shared_ptr<const SlimeTuning> {
	std::lock_guard<std::mutex> lock(snapshotMutex_);
	return current_;
}

bool SlimeTuningStore::Apply(const SlimeTuning& settings) {
	try {
		ValidateSlimeTuning(settings);
		Publish(settings);
		dirty_ = true;
		error_.clear();
		return true;
	} catch (const std::exception& e) {
		error_ = e.what();
		return false;
	}
}

bool SlimeTuningStore::Reload() {
	try {
		auto json = ReadFile();
		auto settings = ParseSlimeTuning(json);
		const auto stamp = Stamp();
		Publish(settings);
		document_ = std::move(json);
		stamp_ = stamp;
		dirty_ = false;
		error_.clear();
		return true;
	} catch (const std::exception& e) {
		error_ = e.what();
		return false;
	}
}

bool SlimeTuningStore::Save() {
	const auto temporary = std::filesystem::path(path_.wstring() + L".tmp");
	try {
		auto json = document_;
		WriteSlimeTuning(json, *Snapshot());
		{ // 最後まで書けてから元のファイルを置き換える。
			std::ofstream file(temporary, std::ios::trunc);
			file.exceptions(std::ios::failbit | std::ios::badbit);
			file << json.dump(2) << '\n';
			file.close();
		}
		std::filesystem::rename(temporary, path_);
		document_ = std::move(json);
		stamp_ = Stamp();
		dirty_ = false;
		error_.clear();
		return true;
	} catch (const std::exception& e) {
		std::error_code ignored;
		std::filesystem::remove(temporary, ignored);
		error_ = std::string(SlimeTuningFile) + ": save failed: " + e.what();
		return false;
	}
}

void SlimeTuningStore::Poll(std::chrono::steady_clock::time_point now) {
	if (now < nextPoll_)
		return;
	nextPoll_ = now + PollInterval;
	try {
		const auto stamp = Stamp();
		if (stamp == stamp_)
			return;
		if (dirty_) {
			error_ = "外部ファイルも変更されています。保存で上書き、再読み込みでファイルの値を採用します。";
			return;
		}
		// 不正なファイルは次の変更まで再試行せず、有効なスナップショットを保つ。
		if (!Reload())
			stamp_ = stamp;
	} catch (const std::exception& e) {
		error_ = std::string(SlimeTuningFile) + ": " + e.what();
	}
}

auto SlimeTuningStore::ReadFile() const -> nlohmann::json {
	std::ifstream file(path_);
	if (!file)
		throw std::runtime_error("Game data file not found: " + path_.string());
	nlohmann::json json;
	try {
		file >> json;
	} catch (const std::exception& e) {
		throw std::runtime_error(path_.string() + ": " + e.what());
	}
	return json;
}

void SlimeTuningStore::Publish(const SlimeTuning& settings) {
	std::shared_ptr<const SlimeTuning> next = std::make_shared<SlimeTuning>(settings);
	{
		std::lock_guard<std::mutex> lock(snapshotMutex_);
		current_ = std::move(next);
	}
	revision_.fetch_add(1, std::memory_order_release);
}

SlimeTuningStore& SlimeTuningData() {
	static SlimeTuningStore store;
	return store;
}

std::shared_ptr<const SlimeTuning> SlimeSettings() {
	auto& store = SlimeTuningData();
	// 頂点の姿勢計算などから何度も呼ぶので、変更のないフレームでは
	// スナップショット取得の排他処理を繰り返さない。
	thread_local uint64_t revision = 0;
	thread_local std::shared_ptr<const SlimeTuning> settings;
	const auto currentRevision = store.Revision();
	if (revision != currentRevision) {
		settings = store.Snapshot();
		revision = currentRevision;
	}
	return settings;
}

} // namespace Game::Data
