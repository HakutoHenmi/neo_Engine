// SlimeDevour.cpp
// 吸収モード (ChronoSystem の一部)。敵はおらず、制限時間内に物を飲み込んで大きくなり、街を飲み込む。
// 吸収ボタンで全身ごと飛びかかり (溜め → 跳ぶ → 覆う → 満足)、広げた体の下の物をまとめて取り込む。
// ずっと小さい物は触れるだけで沈み込む。規則は DevourRules.h。
#include "SlimeDevourShared.h"

namespace Game {
// 飛びかかりの体の形のアニメーション (Resources/Data/devour_animation.json)
namespace {
const char* kDevourAnimPath = "Resources/Data/devour_animation.json";
// JSON から読む (壊れていれば理由を返す)
bool ReadDevourAnim(Chrono::DevourAnimation& out, std::string& message) {
	std::ifstream file(kDevourAnimPath);
	if (!file) {
		message = std::string("ファイルがありません: ") + kDevourAnimPath;
		return false;
	}
	try {
		nlohmann::json json;
		file >> json;
		Chrono::DevourAnimation a;
		for (const auto& name : json.at("blobs"))
			a.names.push_back(name.get<std::string>());
		auto vec = [](const nlohmann::json& v) {
			auto f = Data::ReadArray<float, 3>(v, "devour_animation.json");
			return Chrono::Vec{f[0], f[1], f[2]};
		};
		for (const auto& key : json.at("keys")) {
			Chrono::DevourKey k;
			k.time = key.at("time").get<float>();
			for (const auto& blob : key.at("blobs")) {
				Chrono::DevourBlob b;
				b.at = vec(blob.at("at"));
				b.size = vec(blob.at("size"));
				// 口の値は無ければ初めの値 (古いファイルも読める)
				b.kind = Chrono::DevourBlobKindFromName(blob.value("kind", std::string("lump")));
				b.thickness = blob.value("thickness", b.thickness);
				b.reach = blob.value("reach", b.reach);
				b.curl = blob.value("curl", b.curl);
				b.wave = blob.value("wave", b.wave);
				b.tentacles = blob.value("tentacles", b.tentacles);
				b.twist = blob.value("twist", b.twist);
				k.blobs.push_back(b);
			}
			if (k.blobs.size() != a.names.size())
				throw std::runtime_error("キーの塊の数が名前の数と違います");
			a.keys.push_back(std::move(k));
		}
		if (a.keys.empty())
			throw std::runtime_error("キーがありません");
		Chrono::DevourSortKeys(a, -1);
		out = std::move(a);
		message = std::string("読み込みました: ") + kDevourAnimPath;
		return true;
	} catch (const std::exception& e) {
		message = std::string("読み込めません: ") + e.what();
		return false;
	}
}
} // namespace
Chrono::DevourAnimation& DevourAnim() {
	static Chrono::DevourAnimation anim = [] {
		Chrono::DevourAnimation a;
		std::string message;
		if (!ReadDevourAnim(a, message))
			a = Chrono::DevourDefaultAnimation();
		return a;
	}();
	return anim;
}
bool SaveDevourAnim(std::string& message) {
	const auto& a = DevourAnim();
	nlohmann::json json;
	json["blobs"] = a.names;
	json["keys"] = nlohmann::json::array();
	for (const auto& key : a.keys) {
		nlohmann::json k;
		k["time"] = key.time;
		k["blobs"] = nlohmann::json::array();
		for (const auto& blob : key.blobs) {
			nlohmann::json b;
			b["kind"] = Chrono::DevourBlobKindName(blob.kind);
			b["at"] = {blob.at.x, blob.at.y, blob.at.z};
			b["size"] = {blob.size.x, blob.size.y, blob.size.z};
			if (blob.kind != Chrono::DevourBlobKind::Lump) {
				b["thickness"] = blob.thickness;
				b["reach"] = blob.reach;
				b["curl"] = blob.curl;
				b["wave"] = blob.wave;
				b["tentacles"] = blob.tentacles;
				b["twist"] = blob.twist;
			}
			k["blobs"].push_back(b);
		}
		json["keys"].push_back(k);
	}
	std::ofstream file(kDevourAnimPath);
	if (!file) {
		message = std::string("保存できません: ") + kDevourAnimPath;
		return false;
	}
	file << json.dump(2);
	message = std::string("保存しました: ") + kDevourAnimPath;
	return true;
}
bool ReloadDevourAnim(std::string& message) {
	return ReadDevourAnim(DevourAnim(), message);
}
namespace {
// 体の中に残して見せる数 (超えたら一番小さい物から溶かす) と、これより相対的に小さくなったら溶ける大きさ
constexpr size_t kMealLimit = 100;
} // namespace
// ギミック (DevourGimmick.cpp) からも描き文字・乱数・画面の位置を使う
const std::string& GimmickWord(const char* set) {
	return DevourWord(set);
}
float GimmickSeed() {
	return DevourSeed();
}
bool GimmickScreen(const GameContext& ctx, Chrono::Vec point, float& x, float& y) {
	return DevourScreen(ctx, point, x, y);
}
// 小物を 1 つ飲み込む: 隠して成長し、体の中に見せる。塀・バリケード・シャッターなら道を開ける。増えた量を返す
float ChronoSystem::DevourEat(entt::registry& r, size_t index) {
	if (index >= life_.props.size() || !life_.props[index].active)
		return 0;
	auto& prop = life_.props[index];
	auto& body = life_.bodies[0];
	devourEatAt_ = prop.at + V{0, prop.radius, 0};
	DevourRecordEaten(r, prop.visual);
	DevourRemoveProp(r, index);
	// 限界に近い物は重くて遅くなる。画面では「大きくなった」と見せる (飲んだ瞬間に膨らんで光の輪、遅い間は金色に脈打つ)
	// 遅くなるのは序盤だけ。大きくなるほど遅い時間を縮め、代わりに水を大きく飛び散らせる
	{
		const float heavy = DevourHeavyTime(body.mass, prop.radius),
		            share = DevourHeavyShare(DevourSizeCm(CurrentDevourStage(), body.mass));
		if (heavy > 0) {
			devourHeavyKick_ = 1;
			if (heavy >= devourHeavy_)
				devourHeavyPeak_ = heavy;
			DevourGrowBurst(std::clamp(heavy - .5f + .5f * (1 - share), 0.f, 1.f));
			if (share < 1) {
				const float late = 1 - share, R = LifeRadii(body, life_.recipe).x;
				DevourSplash(
				    body.at, R * .9f, int(10 + 14 * late), std::sqrt(LifeScale(body.mass)) * (.7f + .4f * late));
			}
		}
		devourHeavy_ = std::max(devourHeavy_, heavy * share);
	}
	// 絵の具で塗った色と同じ色の物は多く増える
	const float paint = GimmickFoodBonus(prop);
	if (paint > 1 && gimmickMatchCool_ <= 0) {
		gimmickMatchCool_ = .5f;
		devourPops_.push_back({prop.at + V{0, prop.radius + 2, 0}, DevourWord("paintMatch"), 0, .3f, 0, DevourSeed()});
	}
	float gain = DevourSwallow(
	    body.mass, devourDigest_,
	    prop.reward * paint * DevourFoodValue(body.mass, prop.radius, CurrentDevourStage().smallFood));
	// 戦闘で使ったときに縮む量として、増えた量と大きさを覚えておく
	if (!devourEaten_.empty() && devourEaten_.back().visual == prop.visual) {
		devourEaten_.back().gain = gain;
		devourEaten_.back().radius = prop.radius;
	}
	DevourLogEat(prop, gain);
	++life_.absorbed;
	LifeUnlockMorphItem(life_, 0x80000000u | uint32_t(index));
	// 体の中に残して見せる (モデルか光る球。塀のようにモデルの無い物は見せない)。大きすぎる物は体に収まる大きさにする
	if (prop.visual != 0xffffffffu || prop.orb) {
		float bodyRadius = DevourBodyRadius(body.mass);
		auto uniform = [](float low, float high) {
			return std::uniform_real_distribution<float>(low, high)(DevourRandom());
		};
		if (devourMeals_.size() >= kMealLimit)
			devourMeals_.erase(std::min_element(
			    devourMeals_.begin(), devourMeals_.end(),
			    [](const DevourMeal& a, const DevourMeal& b) { return a.radius * a.fit < b.radius * b.fit; }));
		// 飲んだ方向にくっつく。重なって見えなくならないよう、その近くで他の物と一番離れた向きを選ぶ
		V side = prop.at - body.at;
		side.y = 0;
		side = Length(side) > .01f ? Unit(side) : body.forward;
		V dir{};
		float widest = -1;
		for (int k = 0; k < 24; ++k) {
			V candidate = Unit(side + V{uniform(-1.1f, 1.1f), uniform(.6f, 2.4f), uniform(-1.1f, 1.1f)});
			float nearest = 4;
			for (const auto& other : devourMeals_) {
				V d = candidate - other.dir;
				nearest = std::min(nearest, Dot(d, d));
			}
			if (nearest > widest) {
				widest = nearest;
				dir = candidate;
			}
		}
		DevourMeal meal;
		meal.visual = prop.visual;
		meal.orb = prop.orb;
		meal.dir = dir;
		meal.radius = prop.radius;
		meal.tint = LifeOrbColor(prop.reward);
		meal.fit = std::min(1.f, bodyRadius * .55f / std::max(.1f, prop.radius));
		// 塊のように積む: 前に飲んだ物に重ならない所まで外へ出す (新しい物がいつも一番外に見える)
		float size = meal.radius * meal.fit;
		for (; meal.lift < 2.4f; meal.lift += .1f) {
			V at = DevourMealAt(meal);
			bool hit = false;
			for (const auto& other : devourMeals_) {
				float gap = (other.radius * other.fit + size) * .8f;
				V d = at - DevourMealAt(other);
				hit |= Dot(d, d) < gap * gap;
			}
			if (!hit)
				break;
		}
		devourMeals_.push_back(meal);
	}
	return gain;
}
// 物を街から消す: 隠して、塀・バリケード・シャッターなら道を開ける
void ChronoSystem::DevourRemoveProp(entt::registry& r, size_t index) {
	auto& prop = life_.props[index];
	prop.active = false;
	if (prop.visual != 0xffffffffu) {
		auto e = entt::entity(prop.visual);
		if (r.valid(e) && r.all_of<MeshRendererComponent>(e))
			r.get<MeshRendererComponent>(e).enabled = false;
	}
	// 建物なら残りの部位を隠し、当たり判定を消して通れるようにする
	if (auto parts = devourBuildingParts_.find(index); parts != devourBuildingParts_.end()) {
		for (auto e : parts->second) {
			if (!r.valid(e))
				continue;
			if (r.all_of<MeshRendererComponent>(e))
				r.get<MeshRendererComponent>(e).enabled = false;
			else
				r.destroy(e);
		}
		devourBuildingParts_.erase(parts);
	}
	// 道をふさぐ物なら開ける
	for (size_t i = 0; i < devourWallProps_.size(); ++i)
		if (devourWallProps_[i] == int(index))
			BreakCityWall(i, true);
	if (int(index) == devourBarricadeProp_)
		BreakCityGate(r, true, true);
	if (int(index) == cityGateProp_)
		BreakCityGate(r, false, true);
}
// 大きすぎる物を砕く: 物を消し、飲める大きさの欠片 (光る球) を周りへ飛ばす
void ChronoSystem::DevourShatter(entt::registry& r, GameContext& ctx, size_t index) {
	// 欠片を足すと配列が動くので写しを使う
	const LifeCollectible prop = life_.props[index];
	DevourRemoveProp(r, index);
	float spread = prop.radius * .5f + prop.reach;
	V top = prop.at + V{0, prop.radius * .5f, 0};
	for (int k = 0; k < DevourShardCount; ++k) {
		float a = float(k) * 2.399963f, d = spread * std::sqrt((float(k) + .5f) / float(DevourShardCount));
		LifeCollectible shard;
		shard.at = prop.at + V{std::cos(a) * d, 0, std::sin(a) * d};
		shard.at.y = InkGround(shard.at) + 1;
		shard.required = 1;
		shard.reward = prop.reward * DevourShardShare / float(DevourShardCount);
		shard.orb = true;
		shard.radius = prop.radius * .35f;
		shard.shard = shard.radius * .6f;
		shard.shardFrom = top;
		shard.shardStart = life_.age;
		life_.props.push_back(shard);
	}
	if (swarmEffects_.size() < 128)
		swarmEffects_.push_back({prop.at, 0, prop.radius, 2});
	LifeImpact(ctx, ImpactHammerHit, prop.at);
	PlayDevourSound(devourSounds_.shatter, .75f);
	life_.message = "ドカン！ 砕けた欠片を飲み込め";
	life_.messageAge = 1.4f;
}
// ハンマーの当たり: 覆える物はそのまま飲み込み、大きすぎる物は砕く。もっと大きい物は必要な量を知らせる
void ChronoSystem::DevourHammerHits(entt::registry& r, GameContext& ctx, const LifeBody& b, int pulse) {
	float from, to;
	if (!LifeWeaponHitInterval(b, pulse, from, to))
		return;
	float mass = b.mass, range = 14 * LifeScale(mass), gained = 0;
	int eaten = 0;
	// 砕いて増えた欠片は同じ一撃の対象にしない
	size_t count = life_.props.size();
	for (size_t i = 0; i < count; ++i) {
		const auto& prop = life_.props[i];
		if (!prop.active || prop.sealed)
			continue;
		float radius = prop.radius * .5f + prop.reach;
		if (LifeDistance(prop.at, b.at) > range + radius || !LifeWeaponTouches(b, prop.at, radius, pulse))
			continue;
		if (DevourCanCover(mass, prop.radius)) {
			devourEatBy_ = 3;
			gained += DevourEat(r, i);
			++eaten;
		} else if (prop.morphItem == LifeMorphItem::None && DevourCanShatter(mass, prop.radius))
			DevourShatter(r, ctx, i);
		else if (life_.messageAge <= 0) {
			life_.message = "硬い！ 本体 " + std::to_string(int(DevourMassToShatter(prop.radius))) + " で砕ける";
			life_.messageAge = 1.4f;
			LifeImpact(ctx, ImpactDevourBounce, prop.at);
			PlayDevourSound(devourSounds_.hit, .5f);
		}
	}
	if (eaten) {
		float weight = DevourGulpWeight(eaten, gained, mass);
		PlayDevourGulp(weight, devourClock_.combo);
		LifeImpact(ctx, ImpactDevour, b.at, {0, 1, 0}, .8f + .7f * weight);
	}
}
// タイヤの溜め突進: 砕ける大きさの物にぶつかると砕く
void ChronoSystem::DevourSmash(entt::registry& r, GameContext& ctx, float reach) {
	const auto& body = life_.bodies[0];
	size_t count = life_.props.size();
	for (size_t i = 0; i < count; ++i) {
		const auto& prop = life_.props[i];
		if (!prop.active || prop.sealed || prop.morphItem != LifeMorphItem::None ||
		    !DevourCanShatter(body.mass, prop.radius))
			continue;
		if (LifeDistance(prop.at, body.at) <= reach + prop.radius * .5f + prop.reach)
			DevourShatter(r, ctx, i);
	}
}
// 吸収モードの音を読む
void ChronoSystem::LoadDevourSounds() {
	StopLoopSounds();
	auto* audio = Engine::Audio::GetInstance();
	if (devourSounds_.note != DevourSounds::None)
		return;
	auto load = [&](const std::string& name) { return audio->Load("Resources/Sound/Devour/" + name + ".wav"); };
	auto& s = devourSounds_;
	for (int i = 0; i < 4; ++i)
		s.gulpSmall[i] = load("gulp-small-" + std::to_string(i));
	for (int i = 0; i < 2; ++i)
		s.gulpMid[i] = load("gulp-mid-" + std::to_string(i));
	s.gulpBig = load("gulp-big");
	s.note = load("note");
	s.splat = load("splat");
	s.pounce = load("pounce");
	s.bounce = load("bounce");
	s.hit = load("hit");
	s.shatter = load("shatter");
	s.vacuumLoop = load("vacuum-loop");
	s.rankUp = load("rank-up");
	s.rankTop = load("rank-top");
	s.gateOpen = load("gate-open");
	s.tick = load("tick");
	s.hurry = load("hurry");
	s.timeUp = load("time-up");
	s.morph = load("morph");
}
void ChronoSystem::StopLoopSounds() {
	if (devourVacuumVoice_) {
		Engine::Audio::GetInstance()->Stop(devourVacuumVoice_);
		devourVacuumVoice_ = 0;
	}
}
void ChronoSystem::PlayDevourSound(uint32_t sound, float volume, float pitch) {
	auto* audio = Engine::Audio::GetInstance();
	// チャレンジ中: 連射や弾の数が増えても重なりすぎないよう、同じ音は 0.09 秒に 1 回まで。
	// 同じ音が続くほど、また全体で立て続けに鳴るほど小さくする (どちらも下限あり)
	if (BattleActive() && !finished_ && battle_.phase == BattleStep::Fight) {
		const float now = life_.age;
		const float same = battleSoundGates_[sound].Pass(now, .09f, .4f, .35f, .3f);
		if (same <= 0)
			return;
		const float all = battleSoundAll_.Pass(now, 0, .5f, .08f, .45f);
		volume *= same * all;
	}
	audio->Play(sound, false, volume * audio->GetMasterSEVolume(), pitch);
}
// 同じ音が続かないよう順に使い、少しだけ高さを揺らす。音階は短い間に重ならないよう間を空ける (掃除機は続けて飲むため)
void ChronoSystem::PlayDevourGulp(float weight, int combo) {
	uint32_t turn = devourGulpTurn_++;
	float sway = 1 + .03f * (float(turn % 3) - 1);
	const auto& s = devourSounds_;
	if (weight >= .6f)
		PlayDevourSound(s.gulpBig, .8f + .2f * weight, sway);
	else if (weight >= .3f)
		PlayDevourSound(s.gulpMid[turn % 2], .6f + .4f * weight, sway);
	else
		PlayDevourSound(s.gulpSmall[turn % 4], .5f + .5f * weight, sway);
	if (life_.age - devourNoteAt_ < .06f)
		return;
	devourNoteAt_ = life_.age;
	PlayDevourSound(s.note, .2f + .12f * weight, DevourComboPitch(combo));
}
// 残り 30 秒で知らせて BGM を速くし、残り 10 秒から秒読みする
void ChronoSystem::TickDevourTimeSounds(float before) {
	float left = devourClock_.left;
	if (before > DevourHurryTime && left <= DevourHurryTime) {
		PlayDevourSound(devourSounds_.hurry, .7f);
		Engine::Audio::GetInstance()->SetBGMPitch(DevourHurryMusicPitch);
	}
	if (left > 0 && left <= DevourCountdownTime && std::ceil(before) != std::ceil(left))
		PlayDevourSound(devourSounds_.tick, .6f, 1 + .05f * (DevourCountdownTime - std::ceil(left)));
	if (before > 0 && left <= 0)
		PlayDevourSound(devourSounds_.timeUp, .8f);
}
// 結果で測る本物の体の外形を求める: GPU 流体の粒子と、飲んだ物を包む皮の両方を、カメラの横方向と高さで調べる
void ChronoSystem::MeasureDevourBody(GameContext& ctx) {
	const auto& body = life_.bodies[0];
	const V side{std::cos(yaw_), 0, -std::sin(yaw_)};
	const float reach = DevourBodyRadius(body.mass);
	float lo = -reach, hi = reach, nearest = -reach, farthest = reach, top = body.at.y + reach * .6f;
	const V flat{std::sin(yaw_), 0, std::cos(yaw_)};
	const auto& fluid = ctx.renderer->GetFluidBodySnapshot();
	if (fluid.offsets.size() > 64) {
		std::vector<float> across, depth, height;
		const size_t step = std::max<size_t>(1, fluid.offsets.size() / 2048);
		for (size_t i = 0; i < fluid.offsets.size(); i += step) {
			const auto& o = fluid.offsets[i];
			V at{fluid.core.x + o.x, fluid.core.y + o.y, fluid.core.z + o.z};
			across.push_back(Dot(at - body.at, side));
			depth.push_back(Dot(at - body.at, flat));
			height.push_back(at.y);
		}
		// はみ出した滴を除く
		std::sort(across.begin(), across.end());
		std::sort(depth.begin(), depth.end());
		std::sort(height.begin(), height.end());
		const size_t trim = across.size() / 50;
		lo = across[trim];
		hi = across[across.size() - 1 - trim];
		nearest = depth[trim];
		farthest = depth[depth.size() - 1 - trim];
		top = height[height.size() - 1 - trim];
	}
	for (const auto& arm : ctx.renderer->GetFluidTendrils())
		for (int end = 0; end < 2; ++end) {
			const auto& p = end ? arm.end : arm.start;
			const float radius = end ? arm.endRadius : arm.radius;
			const V offset = V{p.x, p.y, p.z} - body.at;
			// 体から遠い節 (使っていない枠など) は外形に入れない
			if (Length(offset) > reach * 2.5f)
				continue;
			const float across = Dot(offset, side), along = Dot(offset, flat);
			lo = std::min(lo, across - radius);
			hi = std::max(hi, across + radius);
			nearest = std::min(nearest, along - radius);
			farthest = std::max(farthest, along + radius);
			top = std::max(top, p.y + radius);
		}
	// 粒子の揺れで線が震えないよう、なめらかに追う
	const float follow = resultMeasured_ ? .12f : 1.f;
	resultMeasured_ = true;
	resultOrigin_ = body.at;
	resultLo_ += (lo - resultLo_) * follow;
	resultHi_ += (hi - resultHi_) * follow;
	resultNear_ += (nearest - resultNear_) * follow;
	resultFar_ += (farthest - resultFar_) * follow;
	resultTopY_ += (top - resultTopY_) * follow;
}
// 時間切れの大きさを記録して終わる。最初の目標に届いていればクリア
void ChronoSystem::FinishDevour(Player& p) {
	Engine::LoadProfile::Scope profile("result", "FinishDevour");
	StopLoopSounds();
	auto& body = life_.bodies[0];
	DevourGrow(body, devourDigest_);
	devourDigest_ = 0;
	const auto& stage = CurrentDevourStage();
	float& best = devourBests_[size_t(devourStage_)];
	bool clear = DevourRankAt(stage, body.mass) > 0;
	{
		Engine::LoadProfile::Scope step("result", "SaveDevourLog");
		SaveDevourLog(
		    devourClock_.left <= 0                                            ? "time_up"
		    : challengeMoved_                                                 ? "challenge_move"
		    : devourClock_.left <= ChallengeAutoAt + 1e-3f && BattleEnabled() ? "challenge_auto"
		                                                                      : "all_eaten");
	}
	// 図鑑に足し、結果画面の「おなかの中」の升を作る
	{
		Engine::LoadProfile::Scope step("result", "Collection::Add + BuildDevourShelf");
		std::vector<std::string> ids;
		ids.reserve(devourEaten_.size());
		for (const auto& eaten : devourEaten_)
			ids.push_back(eaten.id);
		BuildDevourShelf(Collection::Add(ids));
	}
	devourNewBest_ = body.mass > best;
	if (devourNewBest_)
		best = body.mass;
	if (clear)
		++lifeClears_;
	if (devourNewBest_ || clear) {
		Engine::LoadProfile::Scope step("result", "SaveSlimeLab");
		SaveSlimeLab();
	}
	// 結果画面の前に変形チャレンジを挟む (DevourBattle.cpp)。自動テストと計測ではそのまま結果へ
	// (材料が ChallengeMinItems 個より少ないまま時間切れになったら、武器を作れないのでチャレンジは飛ばして結果へ)
	if (BattleEnabled() && ChallengeMaterialsReady()) {
		battlePendingRank_ = DevourRankAt(stage, body.mass);
		return;
	}
	{
		Engine::LoadProfile::Scope step("result", "Finish (music)");
		Finish(p, clear);
	}
}
// 保存したステージを読む (--devour-stage=番号 があれば、そのステージを使う)
void ChronoSystem::LoadDevourStage() {
	if (devourStageLoaded_)
		return;
	devourStageLoaded_ = true;
	if (const wchar_t* arg = wcsstr(GetCommandLineW(), L"--devour-stage="))
		devourStage_ = _wtoi(arg + 15);
	else if (!wcsstr(GetCommandLineW(), L"--slime-life-smoke"))
		try {
			std::ifstream file(RecordPath().parent_path() / L"slime-lab-v1.json");
			nlohmann::json data;
			if (file) {
				file >> data;
				devourStage_ = data.value("devourStage", 0);
			}
		} catch (...) {
		}
	devourStage_ = std::clamp(devourStage_, 0, int(DevourStages().size()) - 1);
}
// ずっと小さい物は、通り道で触れただけで沈み込む (前フレームの位置からの線分で調べ、速く動いても取りこぼさない)
void ChronoSystem::DevourTouch(entt::registry& r, V from) {
	auto& body = life_.bodies[0];
	if (body.mass <= 0 || body.down || devourStun_ > 0)
		return;
	float mass = body.mass, scale = LifeScale(mass), reach = 2.1f * life_.recipe.Spread() * scale;
	// タイヤは幅が広いので、通り道の物をより広く吸い込む
	bool tire = body.action == LifeAction::Tire && body.weapon.ready;
	if (tire)
		reach = std::max(reach, (LifeTireRadius + 1) * scale);
	// こまとおみこしも形の幅で吸い込む (こまの胴・おみこしの台の広さ)
	{
		const int kind = GimmickRidingKind();
		if (kind == int(Chrono::GimmickKind::Koma))
			reach = std::max(reach, (Chrono::GimmickKomaRadius + .4f) * scale);
		else if (kind == int(Chrono::GimmickKind::Mikoshi))
			reach = std::max(reach, 2.4f * scale);
	}
	V travel = body.at - from;
	travel.y = 0;
	float squared = Dot(travel, travel);
	for (size_t i = 0; i < life_.props.size(); ++i) {
		const auto& prop = life_.props[i];
		if (!prop.active || prop.sealed || !DevourCanCover(mass, prop.radius))
			continue;
		V delta = prop.at - from;
		delta.y = 0;
		float t = squared > .00001f ? std::clamp(Dot(delta, travel) / squared, 0.f, 1.f) : 0;
		V nearest = Lerp(from, body.at, t);
		if (std::abs(nearest.y - prop.at.y) > 2 * scale + prop.radius)
			continue;
		float gap = LifeDistance(nearest, prop.at);
		// 飲めるのは体に触れた物だけ。少し大きい物が前に近づくと、飲む前に口を開ける
		if (gap > reach + prop.radius * .5f + (tire ? prop.reach : 0)) {
			V side = prop.at - body.at;
			side.y = 0;
			if (gap <= reach * DevourMouthReach + prop.radius * .5f &&
			    prop.radius >= DevourBodyRadius(mass) * DevourCoverRatio * DevourMouthAhead && Length(side) > .01f &&
			    Dot(Unit(side), body.forward) > .4f)
				DevourOpenMouth(prop, false);
			continue;
		}
		DevourPull(r, i, DevourBiteTime(mass, prop.radius), true);
	}
}
// 物を体か吸い口へ引き寄せ始める: 他から選ばれないようにして、元の場所の見た目は隠す
void ChronoSystem::DevourPull(entt::registry& r, size_t index, float flight, bool toBody) {
	auto& prop = life_.props[index];
	prop.sealed = true;
	if (prop.visual != 0xffffffffu) {
		auto e = entt::entity(prop.visual);
		if (r.valid(e) && r.all_of<MeshRendererComponent>(e))
			r.get<MeshRendererComponent>(e).enabled = false;
	}
	devourSucks_.push_back({index, prop.at, 0, flight, toBody});
	if (toBody)
		DevourOpenMouth(prop, true);
}
// 口を開ける: 大きい物ほど大きく開ける。続けて飲むときは開いたまま次を飲む。turn なら物の方を向く
void ChronoSystem::DevourOpenMouth(const LifeCollectible& prop, bool turn) {
	auto& body = life_.bodies[0];
	float ratio = prop.radius / (DevourBodyRadius(body.mass) * DevourCoverRatio);
	if (body.action != LifeAction::Idle || ratio < DevourMouthSmallest)
		return;
	float scale = DevourMouthScale(body.mass, prop.radius);
	V side = prop.at - body.at;
	side.y = 0;
	if (turn && Length(side) > .01f)
		body.forward = Unit(side);
	if (devourBiteAge_ < 0) {
		devourBiteAge_ = DevourWindup + .04f;
		devourBiteScale_ = scale;
		++life_.revision;
	} else {
		devourBiteAge_ = std::min(devourBiteAge_, DevourLandAt);
		devourBiteScale_ = std::max(devourBiteScale_, scale);
	}
}
// 飲めない物へ勢いよくぶつかる: ガンッと弾かれて止まり、体が縮み、飲んだ物が飛び出す (拾い直せる)
void ChronoSystem::DevourBump(entt::registry& r, Player& p, GameContext& ctx, V source, float impact) {
	auto& body = life_.bodies[0];
	if (devourBumpCool_ > 0 || body.mass <= 0)
		return;
	const float scale = LifeScale(body.mass);
	// 1 回目は「ゴチン」と止まるだけ。少しの間にもう一度ぶつかると小さくなる。
	// ベッドの下のチュートリアルでは、まだ飲めない積み木に何度ぶつかっても縮まない (弾かれて「大きさが足りない」と分かるだけ)
	if (DevourTutorialGrowing())
		devourBumpMemory_ = 0;
	if (devourBumpMemory_ <= 0) {
		devourBumpMemory_ = DevourBumpMemory;
		devourBumpCool_ = .5f;
		devourStun_ = .14f;
		V back = body.at - source;
		back.y = 0;
		back = Length(back) > .01f ? Unit(back) : body.forward * -1.f;
		p.velocity = back * 5.f * std::sqrt(scale);
		body.aspectVelocity -= 5;
		const float reach = DevourBodyRadius(body.mass);
		devourPops_.push_back(
		    {body.at - back * reach + V{0, reach * .8f, 0}, DevourWord("bumpSoft"), 0, .35f, 1, DevourSeed()});
		LifeImpact(ctx, ImpactDevourBounce, body.at, back * .6f + V{0, .5f, 0});
		PlayDevourSound(devourSounds_.bounce, .5f);
		return;
	}
	devourBumpMemory_ = 0;
	float loss = DevourBumpLoss(body.mass, impact);
	body.mass -= loss;
	body.maxHealth = body.health = body.mass;
	V away = body.at - source;
	away.y = 0;
	away = Length(away) > .01f ? Unit(away) : body.forward * -1.f;
	// 新しく飲んだ物から順に、体の後ろへ飛び出させる
	int left = DevourBumpPops(impact), popped = 0;
	float bodyRadius = DevourBodyRadius(body.mass);
	for (size_t m = devourMeals_.size(); m-- > 0 && left > 0;) {
		const auto meal = devourMeals_[m];
		if (meal.orb || meal.visual == 0xffffffffu)
			continue;
		for (size_t i = 0; i < life_.props.size(); ++i) {
			auto& prop = life_.props[i];
			if (prop.visual != meal.visual || prop.active || devourBuildingParts_.count(i))
				continue;
			float a = (float(popped) - 1.5f) * .55f;
			V side{away.x * std::cos(a) - away.z * std::sin(a), 0, away.x * std::sin(a) + away.z * std::cos(a)};
			V at = body.at + side * (bodyRadius * (2.6f + 1.6f * impact) + prop.radius + float(popped) * 1.5f);
			at.y = InkGround(V{at.x, body.at.y, at.z}) + 1.2f;
			if (!DevourWalkable(at, prop.radius * .5f))
				at = V{body.at.x, at.y, body.at.z};
			// 体の上から飛び出し、弧を描いて落ちる。着地するまでは拾えない
			V from = body.at + V{0, bodyRadius * .9f, 0};
			auto e = entt::entity(prop.visual);
			DevourFly fly;
			fly.index = i;
			fly.from = from;
			fly.to = at;
			fly.last = prop.at;
			fly.time = .55f + .08f * float(popped);
			fly.height = bodyRadius * 1.8f + prop.radius * 2;
			fly.spin = (DevourSeed() < .5f ? -1.f : 1.f) * (7 + 5 * DevourSeed());
			if (r.valid(e)) {
				if (r.all_of<MeshRendererComponent>(e))
					r.get<MeshRendererComponent>(e).enabled = true;
				if (auto* t = r.try_get<TransformComponent>(e))
					fly.rotate = Read(t->rotate);
			}
			prop.at = at;
			prop.active = true;
			prop.sealed = true;
			devourFlies_.push_back(fly);
			DevourForgetEaten(prop.visual);
			if (life_.absorbed > 0)
				--life_.absorbed;
			devourMeals_.erase(devourMeals_.begin() + std::ptrdiff_t(m));
			--left;
			++popped;
			break;
		}
	}
	// 弾かれて、しばらく動けない
	p.velocity = away * (7 + 7 * impact) * std::sqrt(scale) + V{0, 4 + 3 * impact, 0};
	p.grounded = false;
	body.aspectVelocity -= 8;
	devourStun_ = DevourBumpStun(impact);
	devourBumpCool_ = DevourBumpCooldown;
	devourHeavy_ = 0;
	devourClock_.combo = 0;
	++devourLog_.bounces;
	++life_.revision;
	// ぶつけた所に描き文字を出し、体の周りで小さくなったことを知らせる
	V toward = source - body.at;
	toward.y = 0;
	toward = Length(toward) > .01f ? Unit(toward) : body.forward;
	// (暗い影の上に文字が出るよう、影を先に積む)
	devourPops_.push_back({body.at, "", 0, impact, 2, DevourSeed()});
	devourPops_.push_back(
	    {body.at + toward * bodyRadius + V{0, bodyRadius * .8f, 0}, DevourWord(impact > .5f ? "bumpHard" : "bumpSoft"),
	     0, .5f + .5f * impact, 1, DevourSeed()});
	LifeImpact(ctx, ImpactPlayerHurt, body.at, away * .6f + V{0, .8f, 0}, .8f + .5f * impact);
	PlayDevourSound(devourSounds_.hit, .7f);
	PlayDevourSound(devourSounds_.bounce, .6f);
}
// 飛び出した物を弧の上で動かす: 大きな弧のあと、着地で小さく跳ねて止まる
void ChronoSystem::TickDevourFlies(entt::registry& r, float dt) {
	for (auto& fly : devourFlies_) {
		fly.age = std::min(fly.time, fly.age + dt);
		float u = fly.age / fly.time;
		V at;
		if (u < .78f) {
			float k = u / .78f;
			at = Lerp(fly.from, fly.to, k * .9f);
			at.y = fly.from.y + (fly.to.y - fly.from.y) * k + fly.height * 4 * k * (1 - k);
		} else {
			float k = (u - .78f) / .22f;
			at = Lerp(fly.from, fly.to, .9f + .1f * k);
			at.y = fly.to.y + fly.height * .22f * 4 * k * (1 - k);
		}
		auto& prop = life_.props[fly.index];
		auto e = entt::entity(prop.visual);
		if (r.valid(e))
			if (auto* t = r.try_get<TransformComponent>(e)) {
				t->translate.x += at.x - fly.last.x;
				t->translate.y += at.y - fly.last.y;
				t->translate.z += at.z - fly.last.z;
				t->rotate = Write(u < 1 ? fly.rotate + V{fly.spin * fly.age, fly.spin * .6f * fly.age, 0} : fly.rotate);
			}
		fly.last = at;
		if (u >= 1)
			prop.sealed = false;
	}
	devourFlies_.erase(
	    std::remove_if(devourFlies_.begin(), devourFlies_.end(), [](const DevourFly& f) { return f.age >= f.time; }),
	    devourFlies_.end());
}
// 動く物を登録する: 道は閉じた折れ線で、speed は 1 秒に進む長さ (向きが変わるので、地面に触れる部分ごとの丸は使わない)
void ChronoSystem::AddRoute(entt::entity e, std::vector<V> points, float speed, float phase, bool frontZ) {
	DevourMover m;
	m.visual = uint32_t(e);
	m.points = std::move(points);
	m.speed = speed;
	m.phase = phase;
	m.frontZ = frontZ;
	devourMovers_.push_back(std::move(m));
	for (auto& seed : cityProps_)
		if (seed.entity == e)
			seed.feet.clear();
}
// その場で踊る物: 左右に揺れて、拍に合わせて跳ねる
void ChronoSystem::AddDance(entt::registry& r, entt::entity e, float speed, float sway, float hop) {
	DevourMover m;
	m.visual = uint32_t(e);
	m.speed = speed;
	m.sway = sway;
	m.hop = hop;
	m.phase = DevourSeed() * 6.283f;
	const auto& t = r.get<TransformComponent>(e);
	m.baseY = t.translate.y;
	m.baseYaw = t.rotate.y;
	devourMovers_.push_back(std::move(m));
}
// 動く物を進める。飲まれた物は止まる
void ChronoSystem::TickDevourMovers(entt::registry& r, float dt) {
	const bool groundRoutes = devour_ && CurrentDevourStage().map == "slope";
	for (auto& m : devourMovers_) {
		if (m.index < 0)
			for (size_t i = 0; i < life_.props.size(); ++i)
				if (life_.props[i].visual == m.visual) {
					m.index = int(i);
					break;
				}
		if (m.index < 0)
			continue;
		auto& prop =
		    life_.props[size_t(m.index)]; // (飲まれた物は止まる。門の向こうの物は手が届かないだけなので動き続ける)
		if (!prop.active || prop.sealed) {
			m.speed = 0;
			continue;
		}
		auto e = entt::entity(m.visual);
		auto* t = r.valid(e) ? r.try_get<TransformComponent>(e) : nullptr;
		if (!t || m.speed == 0)
			continue;
		m.age += dt;
		if (m.points.size() >= 2) {
			float total = 0;
			for (size_t i = 0; i < m.points.size(); ++i)
				total += LifeDistance(m.points[i], m.points[(i + 1) % m.points.size()]);
			float s = std::fmod(m.phase * total + m.age * m.speed, total);
			for (size_t i = 0; i < m.points.size(); ++i) {
				const V from = m.points[i], to = m.points[(i + 1) % m.points.size()];
				const float length = LifeDistance(from, to);
				if (s > length) {
					s -= length;
					continue;
				}
				V at = Lerp(from, to, s / std::max(length, .001f));
				at.y = prop.at.y;
				// 坂の町の道を走る物は、地面の高さに合わせて上り下りする
				if (groundRoutes) {
					const float rise = InkGround(at) - InkGround(prop.at);
					at.y += rise;
					t->translate.y += rise;
				}
				t->translate.x += at.x - prop.at.x;
				t->translate.z += at.z - prop.at.z;
				prop.at = at;
				// (車の前は +x、猫などは +z。曲がり角は少しずつ向きを変える)
				const float want = m.frontZ ? std::atan2(to.x - from.x, to.z - from.z)
				                            : std::atan2(-(to.z - from.z), to.x - from.x),
				            turn = std::remainder(want - t->rotate.y, 6.2831853f);
				t->rotate.y += turn * (1 - std::exp(-9 * dt));
				break;
			}
		} else {
			const float beat = m.age * m.speed + m.phase;
			t->rotate.z = std::sin(beat) * m.sway;
			t->rotate.y = m.baseYaw + std::sin(beat * .5f) * m.sway * .5f;
			t->translate.y = m.baseY + std::abs(std::sin(beat)) * m.hop;
		}
	}
}
} // namespace Game
