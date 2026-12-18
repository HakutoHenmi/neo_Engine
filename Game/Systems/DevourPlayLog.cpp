// DevourPlayLog.cpp
// 吸収モードのプレイ記録 (ChronoSystem の一部)。バランスの調整に使う。
// 1 回のプレイごとに JSON を 1 つ書き (15 秒ごとに上書きするので、途中でやめても残る)、終わったら summary.csv に 1 行足す。
// 吸収の後のチャレンジ (武器づくり・積み木こわし) も、1 回終わるごとに同じ JSON の challenge に足し、challenge.csv に 1 行足す。
// 保存先は %LOCALAPPDATA%/LiquidTime/playlogs (自動テストでは tests/out/playlogs)
// (version 2 (2026-12-15): 本当のフレームの長さと引っかかり・時計が止まっていた秒・門の使い方・飲んだ物の種類・チャレンジの結果を足した)
#include "ChronoSystemInternal.h"
#include "../Chrono/DevourMorphRules.h"
#include "../Chrono/ChallengeRules.h"
#include <chrono>
#include <ctime>

namespace Game {
namespace {
// 区画の名前 (部屋と輪の町)
const char* const kRoomAreas[] = {"bed", "floor", "back", "high"};
// 飲み方の名前 (DevourEatBy の順)
// (mikoshi は 2026-11-15 に足した。一覧 (summary.csv) は列をそろえるため、前からの 6 つだけを書く)
const char* const kEatNames[] = {"touch", "vacuum", "spring", "hammer", "tire", "mikoshi"};
constexpr int kCsvEatColumns = 6;
// 記録の版 (JSON の version)
constexpr int kLogVersion = 3;
std::string DevourLogNumber(float value) {
	char text[32];
	snprintf(text, sizeof(text), "%.2f", value);
	return text;
}
std::string LogStamp(std::time_t when) {
	std::tm local{};
	localtime_s(&local, &when);
	char stamp[32];
	std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", &local);
	return stamp;
}
// 起動の番号: ゲームを起動した時刻 (同じ人が続けて遊んだ回をまとめて見るため)
const std::string kLogSession = LogStamp(std::time(nullptr));
// 山の高さ (m)。ChallengePileSpireFrom 個を越えた分は、月へ伸びる塔の高さ (数に合わせて対数で伸びる)
float LogPileMeters(int count) {
	if (count <= ChallengePileSpireFrom)
		return ChallengePileTargetMeters(count);
	const float from = ChallengePileTargetMeters(ChallengePileSpireFrom),
	            f = std::min(
	                1.f,
	                float(count - ChallengePileSpireFrom) / float(ChallengePileMoonCount - ChallengePileSpireFrom));
	return from * std::pow(ChallengePileMoonM / from, f);
}
double LogNow() {
	return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
// 本当のフレームの長さを測る。frame は入力のフレーム番号 (0 なら番号なしで毎回測る)。
// 前に測ったのが前のフレームでなければ (ポーズ・確認の窓で止まっていた)、空いた時間は数えずに測り直す
void TickLogFrames(DevourPlayLog::Frames& f, float t, uint64_t frame) {
	const double now = LogNow();
	const bool contiguous = f.last > 0 && (frame == 0 || frame == f.frame + 1);
	if (contiguous) {
		const float ms = float((now - f.last) * 1000);
		f.sum += ms;
		++f.count;
		f.worst = std::max(f.worst, ms);
		f.over50 += ms >= 50;
		f.over100 += ms >= 100;
		f.over250 += ms >= 250;
		if (ms >= DevourPlayLog::Frames::HitchMs && f.hitches.size() < DevourPlayLog::Frames::HitchKeep)
			f.hitches.push_back({t, ms});
	}
	f.last = now;
	f.frame = frame;
}
nlohmann::json LogFramesJson(const DevourPlayLog::Frames& f) {
	nlohmann::json hitches = nlohmann::json::array();
	for (const auto& h : f.hitches)
		hitches.push_back({{"t", h[0]}, {"ms", h[1]}});
	return {{"count", f.count},     {"avgMs", f.count > 0 ? f.sum / float(f.count) : 0.f},
	        {"worstMs", f.worst},   {"over50", f.over50},
	        {"over100", f.over100}, {"over250", f.over250},
	        {"hitches", hitches}};
}
float LogFps(const DevourPlayLog::Frames& f) {
	return f.sum > 0 ? float(f.count) * 1000 / f.sum : 0.f;
}
// 一覧の CSV を開く。見出しが今のものと違えば (列を足したとき)、前の一覧を名前を変えて残し、新しく作る。
// bom は Excel で日本語が化けないように付ける
std::ofstream OpenLogCsv(const std::filesystem::path& path, const std::string& header, bool bom) {
	if (std::filesystem::exists(path)) {
		std::ifstream old(path);
		std::string first;
		std::getline(old, first);
		if (first.size() >= 3 && first.compare(0, 3, "\xEF\xBB\xBF") == 0)
			first.erase(0, 3);
		if (!first.empty() && first.back() == '\r')
			first.pop_back();
		old.close();
		if (first != header) {
			auto moved = path;
			moved.replace_filename(path.stem().string() + "-old-" + LogStamp(std::time(nullptr)) + ".csv");
			std::error_code error;
			std::filesystem::rename(path, moved, error);
		}
	}
	const bool fresh = !std::filesystem::exists(path);
	std::ofstream file(path, std::ios::app | std::ios::binary);
	if (fresh)
		file << (bom ? "\xEF\xBB\xBF" : "") << header << '\n';
	return file;
}
// CSV の文字の欄 (カンマや " を含んでもよいように囲む)
std::string LogCsvText(const std::string& text) {
	std::string out = "\"";
	for (char c : text)
		out += c == '"' ? std::string("\"\"") : std::string(1, c);
	return out + "\"";
}
} // namespace
std::filesystem::path ChronoSystem::DevourLogFolder() const {
	// (自動テスト・撮影・チャレンジの確認用の起動は、人が遊んだ記録に混ぜない)
	const wchar_t* line = GetCommandLineW();
	if (wcsstr(line, L"--slime-life-smoke") || wcsstr(line, L"--devour-battle") || wcsstr(line, L"--challenge-capture"))
		return std::filesystem::path(L"tests/out/playlogs");
	return RecordPath().parent_path() / L"playlogs";
}
// プレイの記録を始める (小物を作った後に呼ぶ)
void ChronoSystem::StartDevourLog() {
	static int plays = 0;
	devourLog_ = {};
	if (!devour_)
		return;
	auto& log = devourLog_;
	const auto& stage = CurrentDevourStage();
	log.active = true;
	log.last = life_.bodies[0].at;
	log.stamp = LogStamp(std::time(nullptr));
	log.session = kLogSession;
	log.play = ++plays;
	log.goalTimes.assign(stage.goals.size(), -1);
	log.gateSizeTimes.assign(stage.gates.size(), -1);
	log.gateOpenTimes.assign(stage.gates.size(), -1);
	log.areaFirst.fill(-1);
	for (const auto& prop : life_.props)
		if (!prop.orb) {
			int area = DevourAreaAt(prop.at);
			++log.areaTotal[size_t(area)];
			log.areaMassTotal[size_t(area)] += prop.reward;
			++log.total;
		}
	log.areaFirst[size_t(DevourAreaAt(log.last))] = 0;
}
void ChronoSystem::DevourLogEvent(const std::string& name) {
	auto& log = devourLog_;
	if (log.active)
		log.events.push_back({log.elapsed, name, DevourSizeCm(CurrentDevourStage(), life_.bodies[0].mass)});
}
// 毎フレームの記録: 時間・移動・目標と壁の到達・区画・門・5 秒ごとの推移
void ChronoSystem::TickDevourLog(float dt, uint64_t frame) {
	auto& log = devourLog_;
	if (!log.active || finished_)
		return;
	const auto& stage = CurrentDevourStage();
	const auto& body = life_.bodies[0];
	float cm = DevourSizeCm(stage, body.mass);
	log.elapsed += dt;
	log.sinceEat += dt;
	log.longestIdle = std::max(log.longestIdle, log.sinceEat);
	log.frameSum += dt;
	log.worstFrame = std::max(log.worstFrame, dt);
	++log.frames;
	TickLogFrames(log.real, log.elapsed, frame);
	// 時計が止まっている間 (説明・案内・カット) の秒と、時計が動き出した時刻
	const float left = devourClock_.left;
	if (log.lastLeft >= 0) {
		if (left < log.lastLeft - 1e-6f) {
			if (log.clockStart < 0)
				log.clockStart = log.elapsed;
		} else if (left > 0)
			log.paused += dt;
	}
	log.lastLeft = left;
	V step = body.at - log.last;
	step.y = 0;
	log.moved += Length(step);
	log.last = body.at;
	log.maxCombo = std::max(log.maxCombo, devourClock_.combo);
	if (LifeWeaponForm(body.action))
		log.morphTime += dt;
	for (size_t i = 0; i < stage.goals.size(); ++i)
		if (log.goalTimes[i] < 0 && cm + 1e-3f >= stage.goals[i]) {
			log.goalTimes[i] = log.elapsed;
			DevourLogEvent("goal_" + DevourRankName(stage, int(i) + 1));
		}
	for (size_t i = 0; i < stage.gates.size(); ++i)
		if (log.gateSizeTimes[i] < 0 && cm + 1e-3f >= stage.gates[i]) {
			log.gateSizeTimes[i] = log.elapsed;
			DevourLogEvent("gate_size_" + std::to_string(i + 1));
		}
	int area = DevourAreaAt(body.at);
	if (log.areaFirst[size_t(area)] < 0) {
		log.areaFirst[size_t(area)] = log.elapsed;
		DevourLogEvent("enter_area_" + std::to_string(area));
	}
	// 門: 材料がそろった (門が開いた) 時刻 (飲んだ数が変わったときだけ数え直す)・門の台に乗った
	if (log.materialsReady < 0 && log.eaten != log.materialsLastEaten) {
		log.materialsLastEaten = log.eaten;
		if (GateMaterialsReady()) {
			log.materialsReady = log.elapsed;
			DevourLogEvent("materials_ready");
		}
	}
	if (exitGateIn_ != log.gateIn) {
		if (exitGateIn_ >= 0)
			DevourLogEvent("gate_enter_" + std::to_string(exitGateIn_ + 1));
		log.gateIn = exitGateIn_;
	}
	if (log.elapsed >= log.nextSample) {
		log.nextSample += 5;
		log.samples.push_back(
		    {log.elapsed, cm, body.mass, log.eaten, area, body.at.x, body.at.z, Length(step) / std::max(dt, 1e-4f),
		     devourClock_.combo, log.frames / std::max(log.frameSum, 1e-4f), body.at.y, left, int(body.action)});
	}
	if (log.elapsed >= log.nextSave) {
		log.nextSave += 15;
		SaveDevourLog("playing");
	}
}
// 物を飲んだときの記録
void ChronoSystem::DevourLogEat(const LifeCollectible& prop, float gain) {
	auto& log = devourLog_;
	if (!log.active)
		return;
	const auto& stage = CurrentDevourStage();
	auto& body = life_.bodies[0];
	int by = devourEatBy_ == 0 && body.action == LifeAction::Tire ? 5 : devourEatBy_, area = DevourAreaAt(prop.at);
	log.sinceEat = 0;
	if (!prop.orb) {
		++log.eaten;
		++log.areaEaten[size_t(area)];
	}
	++log.eatBy[size_t(by)];
	log.gainBy[size_t(by)] += gain;
	log.areaGain[size_t(area)] += gain;
	if (prop.radius > log.biggest) {
		log.biggest = prop.radius;
		log.biggestAt = log.elapsed;
	}
	// 積み木の壁を初めて飲んだ時刻
	for (size_t i = 0; i < stage.gates.size(); ++i)
		if (log.gateOpenTimes[i] < 0 &&
		    std::abs(prop.radius - DevourCoverRatio * DevourBodyRadius(DevourGoalMass(stage, stage.gates[i])) * .98f) <
		        .01f) {
			log.gateOpenTimes[i] = log.elapsed;
			DevourLogEvent("gate_open_" + std::to_string(i + 1));
		}
}
// 記録を書く。result は playing (途中)・time_up・challenge_move (門か長押し)・challenge_auto (残り時間で自動)・all_eaten
void ChronoSystem::SaveDevourLog(const char* result) {
	auto& log = devourLog_;
	if (!log.active)
		return;
	const auto& stage = CurrentDevourStage();
	const auto& body = life_.bodies[0];
	bool room = stage.map == "room";
	int areas = room ? 4 : int(SlopeData().areas.size());
	float cm = DevourSizeCm(stage, body.mass), fps = log.frames / std::max(log.frameSum, 1e-4f);
	int rank = DevourRankAt(stage, body.mass);
	bool done = std::string(result) != "playing";
	// 次の目標の大きさ (全部届いていれば -1)
	float nextGoal = -1;
	for (float goal : stage.goals)
		if (cm + 1e-3f < goal) {
			nextGoal = goal;
			break;
		}
	const int materials = ChallengeMaterialCount();
	using nlohmann::json;
	try {
		auto folder = DevourLogFolder();
		std::filesystem::create_directories(folder);
		json data{
		    {"version", kLogVersion},
		    {"build", __DATE__},
		    {"stamp", log.stamp},
		    {"session", log.session},
		    {"play", log.play},
		    {"stage", stage.id},
		    {"stageIndex", devourStage_},
		    {"result", result},
		    {"exitBy", log.exitBy},
		    {"rank", DevourRankName(stage, rank)},
		    {"clear", rank > 0},
		    {"finalCm", cm},
		    {"nextGoalCm", nextGoal},
		    {"finalMass", body.mass},
		    {"bestMassBefore", log.bestBefore},
		    {"timeLimit", stage.time},
		    {"played", log.elapsed},
		    {"paused", log.paused},
		    {"clockStart", log.clockStart},
		    {"left", devourClock_.left},
		    {"eaten", log.eaten},
		    {"total", log.total},
		    {"materials", materials},
		    {"materialsReady", log.materialsReady},
		    {"exitGates", exitGates_.size()},
		    {"gateAsks", log.asks},
		    {"gateStays", log.stays},
		    {"moved", log.moved},
		    {"longestIdle", log.longestIdle},
		    {"maxCombo", log.maxCombo},
		    {"bounces", log.bounces},
		    {"hops", log.hops},
		    {"biggestRadius", log.biggest},
		    {"biggestAt", log.biggestAt},
		    {"itemTaken", log.itemTaken},
		    {"morphs", log.morphs},
		    {"morphTime", log.morphTime},
		    {"avgFps", fps},
		    {"worstFrameMs", log.worstFrame * 1000},
		    {"frames", LogFramesJson(log.real)},
		    {"goals", stage.goals},
		    {"goalTimes", log.goalTimes},
		    {"gates", stage.gates},
		    {"gateSizeTimes", log.gateSizeTimes},
		    {"gateOpenTimes", log.gateOpenTimes}};
		data["tuning"] = {
		    {"growth", DevourGrowth},
		    {"coverRatio", DevourCoverRatio},
		    {"itemTime", stage.itemTime},
		    {"half", stage.half},
		    {"vacuumRange", DevourVacuumRange(LifeStartMass)}};
		for (int i = 0; i < int(std::size(kEatNames)); ++i)
			data["eatBy"][kEatNames[i]] = {{"count", log.eatBy[size_t(i)]}, {"mass", log.gainBy[size_t(i)]}};
		for (int i = 0; i < areas; ++i)
			data["areas"][room ? std::string(kRoomAreas[i]) : SlopeData().areas[size_t(i)].id] = {
			    {"firstEnter", log.areaFirst[size_t(i)]},
			    {"eaten", log.areaEaten[size_t(i)]},
			    {"total", log.areaTotal[size_t(i)]},
			    {"massEaten", log.areaGain[size_t(i)]},
			    {"massTotal", log.areaMassTotal[size_t(i)]}};
		// 飲んだ物の種類ごとの数と増えた量 (武器づくりの材料に何が多いか)
		{
			std::map<std::string, std::pair<int, float>> kinds;
			for (const auto& eaten : devourEaten_) {
				auto& kind = kinds[eaten.id];
				++kind.first;
				kind.second += eaten.gain;
			}
			data["eatenKinds"] = json::object();
			for (const auto& [id, kind] : kinds)
				data["eatenKinds"][id] = {{"count", kind.first}, {"mass", kind.second}};
		}
		data["events"] = json::array();
		for (const auto& event : log.events)
			data["events"].push_back({{"t", event.t}, {"name", event.name}, {"cm", event.cm}});
		data["samples"] = json::array();
		for (const auto& s : log.samples)
			data["samples"].push_back(
			    {{"t", s.t},
			     {"cm", s.cm},
			     {"mass", s.mass},
			     {"eaten", s.eaten},
			     {"area", s.area},
			     {"x", s.x},
			     {"y", s.y},
			     {"z", s.z},
			     {"speed", s.speed},
			     {"combo", s.combo},
			     {"fps", s.fps},
			     {"left", s.left},
			     {"form", s.form}});
		log.path = folder / (log.stamp + "_" + stage.id + ".json");
		log.doc = data.dump(1);
		{
			std::ofstream file(log.path);
			file << log.doc;
		}
		if (!done)
			return;
		// 一覧に 1 行足す (表計算で開ける。列が変わったら前の一覧は summary-old-日時.csv に残す)
		std::string header =
		    "stamp,session,play,stage,result,exit_by,rank,final_cm,next_goal_cm,time_limit,played_s,paused_s,left_s,"
		    "eaten,total,materials,materials_ready_s,gate_asks,gate_stays,goal1_s,goal2_s,goal3_s,goal4_s,gate1_size_s,"
		    "gate1_open_s,gate2_size_s,gate2_open_s,item_taken_s,morphs,morph_s,bounces,hops,max_combo,longest_idle_s,"
		    "moved";
		for (int i = 0; i < kCsvEatColumns; ++i)
			header += std::string(",mass_") + kEatNames[i];
		header += ",avg_fps,worst_frame_ms,frames_over_100ms,frames_over_250ms";
		auto file = OpenLogCsv(folder / L"summary.csv", header, false);
		auto at = [](const std::vector<float>& values, size_t i) {
			return i < values.size() ? DevourLogNumber(values[i]) : std::string("-1");
		};
		file << log.stamp << ',' << log.session << ',' << log.play << ',' << stage.id << ',' << result << ','
		     << (log.exitBy.empty() ? "-" : log.exitBy) << ',' << DevourRankName(stage, rank) << ','
		     << DevourLogNumber(cm) << ',' << DevourLogNumber(nextGoal) << ',' << DevourLogNumber(stage.time) << ','
		     << DevourLogNumber(log.elapsed) << ',' << DevourLogNumber(log.paused) << ','
		     << DevourLogNumber(devourClock_.left) << ',' << log.eaten << ',' << log.total << ',' << materials << ','
		     << DevourLogNumber(log.materialsReady) << ',' << log.asks << ',' << log.stays;
		for (size_t i = 0; i < 4; ++i)
			file << ',' << at(log.goalTimes, i);
		for (size_t i = 0; i < 2; ++i)
			file << ',' << at(log.gateSizeTimes, i) << ',' << at(log.gateOpenTimes, i);
		file << ',' << DevourLogNumber(log.itemTaken) << ',' << log.morphs << ',' << DevourLogNumber(log.morphTime)
		     << ',' << log.bounces << ',' << log.hops << ',' << log.maxCombo << ',' << DevourLogNumber(log.longestIdle)
		     << ',' << DevourLogNumber(log.moved);
		for (int i = 0; i < kCsvEatColumns; ++i)
			file << ',' << DevourLogNumber(log.gainBy[size_t(i)]);
		file << ',' << DevourLogNumber(LogFps(log.real) > 0 ? LogFps(log.real) : fps) << ','
		     << DevourLogNumber(log.real.worst) << ',' << log.real.over100 << ',' << log.real.over250 << '\n';
		log.active = false;
	} catch (...) {
		log.active = false;
	}
}

// ---- チャレンジ (吸収の後: 武器づくり・積み木こわしなど) ----

// 1 回を始める (BeginBattleFight。やり直しでも呼ぶ)
void ChronoSystem::StartChallengeLog() {
	auto& c = devourLog_.challenge;
	c = {};
	c.active = devour_ && !devourLog_.stamp.empty();
}
// 毎フレーム: 武器づくりの秒・5 秒ごとの推移・本当のフレームの長さ
void ChronoSystem::TickChallengeLog(float dt, uint64_t frame) {
	auto& c = devourLog_.challenge;
	const auto& b = battle_;
	if (!c.active)
		return;
	c.elapsed += dt;
	TickLogFrames(c.frames, c.elapsed, frame);
	if (b.phase == BattleStep::Craft)
		c.craft += dt;
	if (c.elapsed >= c.nextSave) {
		c.nextSave += 15;
		SaveChallengeLog(false);
	}
	if (b.phase != BattleStep::Fight)
		return;
	c.maxCombo = std::max(c.maxCombo, b.combo);
	if (b.clock >= c.nextSample) {
		c.nextSample += 5;
		const auto& body = life_.bodies[0];
		c.samples.push_back(
		    {b.clock, BlocksPileCount(), b.combo, body.at.x, body.at.z,
		     c.frames.count > 0 ? float(c.frames.count) * 1000 / std::max(c.frames.sum, 1e-3f) : 0.f});
	}
}
// 1 回の結果を、吸収の記録の JSON の challenge.tries に足して書き直し、challenge.csv に 1 行足す。
// done が false なら途中の記録 (15 秒ごと。やめても残るように JSON だけ書く。result は playing)
void ChronoSystem::SaveChallengeLog(bool done) {
	auto& log = devourLog_;
	auto& c = log.challenge;
	if (!c.active)
		return;
	if (done)
		c.active = false;
	const auto& b = battle_;
	const auto& stage = CurrentDevourStage();
	using nlohmann::json;
	try {
		const int count = BlocksPileCount();
		const bool blocks = b.challenge == ChallengeKind::Blocks;
		int itemsLeft = 0;
		for (const auto& bag : b.bag)
			itemsLeft += int(bag.items.size());
		const auto stored = challengeBests_.find(ChallengeBestKey(stage.id, b.challenge));
		const int bestBefore = stored == challengeBests_.end() ? 0 : stored->second;
		// 山のランク (積み木のチャレンジ): 次のランクまでの数・月までの数
		int nextRank = -1;
		for (int need : ChallengePileRankCount)
			if (blocks && count < need) {
				nextRank = need - count;
				break;
			}
		const float fps = LogFps(c.frames);
		json one{
		    {"try", b.tries},
		    {"result", done ? "finished" : "playing"},
		    {"phase", b.phase == BattleStep::Craft   ? "craft"
		              : b.phase == BattleStep::Intro ? "intro"
		                                             : "fight"},
		    {"kind", ChallengeKindId(b.challenge)},
		    {"startCm", DevourSizeCm(stage, b.startMass)},
		    {"startRank", DevourRankName(stage, b.rank)},
		    {"craftTime", c.craft},
		    {"played", c.elapsed},
		    {"timeLimit", b.challengeTime},
		    {"timeEnd", b.time},
		    {"timeBonus", b.timeBonus},
		    {"bestBefore", bestBefore},
		    {"newBest", count > bestBefore},
		    {"maxCombo", c.maxCombo},
		    {"spent", b.spent},
		    {"itemsLeft", itemsLeft},
		    {"avgFps", fps},
		    {"frames", LogFramesJson(c.frames)}};
		if (blocks)
			one["blocks"] = {
			    {"pattern", b.blockPattern},
			    {"total", b.blocks.size()},
			    {"broken", count},
			    {"normal", b.broken[0]},
			    {"hard", b.broken[1]},
			    {"gold", b.broken[2]},
			    {"pileRank", ChallengePileRank(count)},
			    {"pileHeightM", LogPileMeters(count)},
			    {"toNextRank", nextRank},
			    {"toMoon", std::max(0, ChallengePileMoonCount - count)},
			    {"spire", count > ChallengePileSpireFrom},
			    {"moon", count >= ChallengePileMoonCount}};
		if (b.crafted) {
			const auto& w = b.weapon;
			json ids = json::array(), points = json::array();
			for (const auto& id : w.ids)
				ids.push_back(id);
			for (int p : w.points)
				points.push_back(p);
			one["weapon"] = {
			    {"name", w.name},
			    {"parts", ids},
			    {"special", w.special},
			    {"pattern", FusePatternName(FusePatternOf(w.lv))},
			    {"points", points},
			    {"shots", FuseShotCount(FusePatternOf(w.lv), w.points[0], w.caps[0], w.special)},
			    {"power", CraftPower(w.points[1], w.caps[1], w.special)},
			    {"interval", CraftInterval(w.points[2], w.lv[size_t(Chrono::FuseTrait::Heavy)], w.caps[2], w.special)}};
		}
		one["samples"] = json::array();
		for (const auto& s : c.samples)
			one["samples"].push_back(
			    {{"t", s.t}, {"broken", s.broken}, {"combo", s.combo}, {"x", s.x}, {"z", s.z}, {"fps", s.fps}});
		// 吸収の記録に足して書き直す (吸収の記録が無ければ、チャレンジだけの記録を作る)
		json data = log.doc.empty() ? json{{"version", kLogVersion}, {"stamp", log.stamp}, {"stage", stage.id}}
		                            : json::parse(log.doc);
		data["challenge"]["tries"].push_back(one);
		auto folder = DevourLogFolder();
		std::filesystem::create_directories(folder);
		if (log.path.empty())
			log.path = folder / (log.stamp + "_" + stage.id + ".json");
		const std::string text = data.dump(1);
		{
			std::ofstream file(log.path);
			file << text;
		}
		if (!done)
			return;
		log.doc = text;
		// 一覧に 1 行足す (stamp で summary.csv の行とつなげられる)
		const std::string header =
		    "stamp,session,play,stage,try,kind,weapon,craft_s,time_limit,time_bonus,best_before,new_best,"
		    "max_combo,spent,items_left,broken,broken_normal,broken_hard,broken_gold,pile_rank,pile_height_m,"
		    "to_next_rank,to_moon,moon,avg_fps,worst_frame_ms,frames_over_100ms,frames_over_250ms";
		auto file = OpenLogCsv(folder / L"challenge.csv", header, true);
		file << log.stamp << ',' << log.session << ',' << log.play << ',' << stage.id << ',' << b.tries << ','
		     << ChallengeKindId(b.challenge) << ',' << LogCsvText(b.crafted ? b.weapon.name : std::string()) << ','
		     << DevourLogNumber(c.craft) << ',' << DevourLogNumber(b.challengeTime) << ','
		     << DevourLogNumber(b.timeBonus) << ',' << bestBefore << ',' << (count > bestBefore ? 1 : 0) << ','
		     << c.maxCombo << ',' << b.spent << ',' << itemsLeft << ',' << (blocks ? count : -1) << ',' << b.broken[0]
		     << ',' << b.broken[1] << ',' << b.broken[2] << ',' << (blocks ? ChallengePileRank(count) : "-") << ','
		     << DevourLogNumber(blocks ? LogPileMeters(count) : -1) << ',' << nextRank << ','
		     << (blocks ? std::max(0, ChallengePileMoonCount - count) : -1) << ','
		     << (blocks && count >= ChallengePileMoonCount ? 1 : 0) << ',' << DevourLogNumber(fps) << ','
		     << DevourLogNumber(c.frames.worst) << ',' << c.frames.over100 << ',' << c.frames.over250 << '\n';
	} catch (...) {
	}
}
} // namespace Game
