// SlimeLife.cpp
// スライムの生活モード (現在のゲームの本編。ChronoSystem の一部)。
// 吸収で成長し、タイヤと消火栓に変形して街を進む。調合室 (研究所) の画面もここにある。
#include "SlimeLifeShared.h"
#include "../Chrono/RoomRules.h"

namespace Game {
// このファイルの中だけで使う補助の関数
namespace {
// 調合室 (研究所) を使うか。コア部分ができるまでは無効にして、すぐ街から始める
constexpr bool kSlimeLabEnabled = false;
void LifeInterruptTopology(SlimeLife& life) {
	// 持ち主が変わった後は正しい武器を作り直す。小さすぎる武器と、
	// 途中で止めた取り込みだけが液体に戻る。確定した成長は残す
	// 武器の形の体だけを調べる
	for (auto& b : life.bodies)
		if (b.mass > 0 && b.action != LifeAction::Idle) {
			if (LifeCanMorph(b, b.action))
				LifeRetargetWeapon(b);
			else
				LifeReturnToSlime(b);
		}
}
} // namespace
// カメラが映す対象 (中心と半径)。液体のときは体の大きさ、武器のときは攻撃の動き全体を包む範囲
LifeCameraSubject ChronoSystem::GetLifeCameraSubject() const {
	// 本体の大きさの倍率
	const auto& body = life_.bodies[0];
	float scale = LifeScale(body.mass);
	if (!LifeWeaponForm(body.action)) {
		// 液体のときは、動きで伸びた分も含めた体の半径
		auto radii = LifeRadii(body, life_.recipe);
		float radius =
		    std::max({radii.x * (1 + .55f * body.motion), radii.y, radii.z * (1 + .55f * body.motion)}) * 1.25f +
		    .8f * scale;
		return {body.at + body.fluidOffset + V{0, -1.25f + radii.y * .5f + .8f * body.air, 0}, radius};
	}
	// 攻撃の動き全体の範囲を使い、振りやカメラの回り込みでもズームを安定させる
	// タイヤと消火栓は形が決まっているので、その大きさを使う
	if (body.action == LifeAction::Tire)
		return {body.at + V{0, -1.25f + LifeTireRadius * scale, 0}, (LifeTireRadius + .9f) * scale};
	if (body.action == LifeAction::Hydrant)
		return {body.at + V{0, -1.25f + 2.5f * scale, 0}, 4.2f * scale};
	if (body.action == LifeAction::Signal)
		return {body.at + V{0, -1.25f + 3.4f * scale, 0}, 4.8f * scale};
	if (body.action == LifeAction::Vacuum)
		return {body.at + body.forward * scale + V{0, -1.25f + 2.8f * scale, 0}, 6.4f * scale};
	if (body.action == LifeAction::Spring)
		return {body.at + V{0, -1.25f + 4.9f * scale, 0}, 6.2f * scale};
	// 元の頂点はシミュレーションの点群と同じ正規化を使う
	// ハンマー・剣・飛行機それぞれの攻撃の全フレームの頂点から、包む球を一度だけ求める
	static const auto envelopes = []() {
		std::array<LifeCameraSubject, 3> result{};
		for (int shape = 1; shape <= 3; ++shape) {
			const auto& mesh = LifeWeaponMesh(shape);
			auto form = LifeAction(int(LifeAction::Hammer) + shape - 1);
			auto& subject = result[size_t(shape - 1)];
			subject.center = {0, (shape == 1 ? 2.7f : shape == 2 ? .8f : .9f) * mesh.scale, 0};
			subject.radius = 0;
			for (int frame = 0; frame <= 96; ++frame)
				for (const auto& vertex : mesh.vertices) {
					V point{vertex.x * mesh.scale, vertex.y * mesh.scale, vertex.z * mesh.scale};
					auto posed = LifeWeaponPoseAt(
					    form, point, true, LifeWeaponDuration(form) * float(frame) / 96, float(frame) * .13f);
					subject.radius = std::max(subject.radius, Length(posed - subject.center));
				}
			subject.radius = subject.radius * 1.05f + .9f;
		}
		return result;
	}();
	// 今の武器の範囲を、体の位置と大きさに合わせる
	auto subject = envelopes[size_t(int(body.action) - int(LifeAction::Hammer))];
	subject.center = body.at + V{0, -1.25f, 0} + subject.center * scale;
	subject.radius *= scale;
	return subject;
}
// 調合室のレシピを JSON に保存する (一時ファイルに書いてから置き換える)
bool ChronoSystem::SaveSlimeLab() {
	// 自動テスト中は保存しない
	if (slimePlayerDemo_ || wcsstr(GetCommandLineW(), L"--slime-life-smoke"))
		return true;
	// 保存先 (記録と同じフォルダ) に、版・選んだスロット・材料・クリア数・レシピを書く
	try {
		auto path = RecordPath().parent_path() / L"slime-lab-v1.json";
		std::filesystem::create_directories(path.parent_path());
		nlohmann::json data{
		    {"version", 2},
		    {"slot", lifeRecipeSlot_},
		    {"materials", lifeMaterials_},
		    {"clears", lifeClears_},
		    {"devourBests", devourBests_},
		    {"devourStage", devourStage_},
		    {"challengeBrokenBests", challengeBests_},
		    {"tutorialSeen", tutorialSeen_}};
		// 図鑑の記録 (Collection::Add が書く) は残す
		try {
			std::ifstream old(path);
			nlohmann::json previous;
			if (old && (old >> previous) && previous.contains("collection"))
				data["collection"] = previous["collection"];
		} catch (...) {
		}
		data["recipes"] = nlohmann::json::array();
		for (const auto& recipe : lifeRecipes_) {
			auto rgb = recipe.color.ToRGB();
			data["recipes"].push_back(
			    {{"mix", recipe.mix},
			     {"color", {rgb.x, rgb.y, rgb.z}},
			     {"colorHSV", {recipe.color.h, recipe.color.s, recipe.color.v}}});
		}
		// 一時ファイルに書いてから置き換え、途中で壊れないようにする
		auto temp = path;
		temp += L".tmp";
		{
			std::ofstream file(temp);
			if (!file)
				throw std::runtime_error("Recipe save failed");
			file << data.dump(2);
			if (!file)
				throw std::runtime_error("Recipe save failed");
		}
		if (!MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
			throw std::runtime_error("Recipe replace failed");
		return true;
		// 保存に失敗したらメッセージを出す
	} catch (...) {
		life_.message = "SAVE FAILED / PLEASE CHECK STORAGE";
		life_.messageAge = 4;
		return false;
	}
}
// スライムの生活モードを作る: 保存したレシピを読み込み、体・敵・取り込める物・門・音を初期化する
void ChronoSystem::BuildSlimeLife(entt::registry& r) {
	Engine::LoadProfile::Scope profile("phase", "ChronoSystem::BuildSlimeLife");
	// 最初の 1 回だけ保存を読み込む (自動テスト中は読まない)
	if (!lifeLoaded_) {
		lifeLoaded_ = true;
		if (!slimePlayerDemo_ && !wcsstr(GetCommandLineW(), L"--slime-life-smoke"))
			try {
				std::ifstream file(RecordPath().parent_path() / L"slime-lab-v1.json");
				nlohmann::json data;
				if (file) {
					file >> data;
					// スロット・材料の数・クリア数を読み、範囲に収める
					lifeRecipeSlot_ = std::clamp(data.value("slot", 0), 0, 2);
					lifeMaterials_ = std::clamp(data.value("materials", 3), 3, 4);
					lifeClears_ = std::max(0, data.value("clears", 0));
					if (data.contains("devourBests") && data["devourBests"].is_array())
						for (size_t i = 0; i < devourBests_.size() && i < data["devourBests"].size(); ++i)
							devourBests_[i] = std::max(0.f, data["devourBests"][i].get<float>());
					// 一度だけ出す説明のうち、もう見たもの (TutorialHint の組み合わせ)
					tutorialSeen_ = std::max(0, data.value("tutorialSeen", 0));
					// 変形チャレンジの自己ベスト (ステージとチャレンジの組ごとの、こわした積み木の数)。
					// 以前の項目 challengeBests は点数なので読まない
					if (data.contains("challengeBrokenBests") && data["challengeBrokenBests"].is_object())
						for (const auto& [key, value] : data["challengeBrokenBests"].items())
							if (value.is_number())
								challengeBests_[key] = std::max(0, value.get<int>());
					// 各レシピの配合と色 (新しい HSV・古い RGB・さらに古い番号の形式に対応)
					const auto& recipes = data.at("recipes");
					for (size_t i = 0; i < lifeRecipes_.size() && i < recipes.size(); ++i) {
						auto& out = lifeRecipes_[i];
						out.mix = recipes[i].at("mix").get<std::array<int, 4>>();
						for (int& n : out.mix)
							n = std::clamp(n, 0, 100);
						if (lifeMaterials_ < 4)
							out.mix[3] = 0;
						if (out.mix[0] + out.mix[1] + out.mix[2] + out.mix[3] == 0)
							out.mix[0] = 40;
						if (recipes[i].contains("colorHSV")) {
							auto c = recipes[i].at("colorHSV").get<std::array<float, 3>>();
							for (float& v : c)
								if (!std::isfinite(v))
									v = 0;
							out.color = {
							    std::clamp(c[0], 0.f, 1.f), std::clamp(c[1], 0.f, 1.f), std::clamp(c[2], 0.f, 1.f)};
						} else if (recipes[i].contains("color") && recipes[i]["color"].is_array()) {
							auto c = recipes[i]["color"].get<std::array<float, 3>>();
							out.color = SlimeColor::FromRGB({c[0], c[1], c[2]});
						} else
							out.color = SlimeColor::Legacy(recipes[i].value("color", 0));
					}
				}
				// 保存が壊れていたら既定のレシピを使う
			} catch (...) {
				OutputDebugStringA("Slime Lab: using default recipe after invalid save.\n");
			}
	}
	// 生活の状態を作り直し、選んでいるレシピを使う
	life_ = {};
	life_.revision = GetTickCount64();
	life_.recipe = lifeRecipes_[size_t(lifeRecipeSlot_)];
	lifeLastAction_.fill(-1);
	lifeLastCounts_ = {};
	// 消火栓の水の読み戻しを止める
	Engine::Renderer::GetInstance()->EnableHydrantWaterReadback(false);
	hydrantWaterSerial_ = 0;
	// 調合室は使わない
	life_.lab = false;
	lifeWasLab_ = life_.lab;
	lifeReseed_ = true;
	lifePreviewEmitted_ = false;
	// 調合室の見本のスライム (地上から離れた高い所に置く)
	life_.preview.at = {0, 1201.25f, 0};
	life_.preview.mass = LifeStartMass;
	life_.preview.particles = Engine::Renderer::kPlayerFluidParticles;
	life_.preview.forward = {0, 0, -1};
	// プレイヤーを街の開始位置に置く
	auto& p = r.get<Player>(player_);
	p.mass = LifeStartMass;
	p.grounded = true;
	p.velocity = {};
	p.collisionScale = 1;
	auto& t = r.get<TransformComponent>(player_);
	t.translate = slimePlayerDemo_
	                  ? DirectX::XMFLOAT3{0, 1.25f, 0}
	                  : DirectX::XMFLOAT3{
	                        CurrentDevourStage().spawn.x, 1.25f + std::max(0.f, CurrentDevourStage().spawn.y),
	                        CurrentDevourStage().spawn.z};
	t.scale = {1, 1, 1};
	// 本体と子の体を初期化する
	LifeInitializeBodies(life_, Engine::Renderer::kPlayerFluidParticles);
	auto& body = life_.bodies[0];
	body.at = Read(t.translate);
	if (slimePlayerDemo_) {
		body.mass = body.health = body.maxHealth = 600;
		body.tireUnlocked = body.hydrantUnlocked = body.signalUnlocked = body.vacuumUnlocked = body.springUnlocked =
		    true;
		life_.absorbedMass = 500;
		p.mass = 600;
		life_.recipe.color = {.23f, .8f, .9f};
		const float scale = LifeScale(body.mass);
		t.scale = {scale, scale, scale};
		for (int i = 0; i < 24; ++i) {
			LifeCollectible prop;
			prop.at = {-20.f + float(i % 6) * 8, 1.f, 18.f + float(i / 6) * 9};
			prop.required = 1;
			prop.reward = 25;
			prop.orb = true;
			life_.props.push_back(prop);
		}
	}
	// 体力を 100 にする
	auto& health = r.get<HealthComponent>(player_);
	health.SetMaxHp(slimePlayerDemo_ ? 600.f : 100.f);
	health.SetHp(slimePlayerDemo_ ? 600.f : 100.f);
	health.SetDead(false);
	// 強化メニューを止め、群れのモードで戦う
	auto& ink = r.get<InkPlayer>(player_);
	ink.battlePhase = BattlePhase::Horde;
	ink.hordeEnabled = true;
	ink.swarmKills = 0;
	// 旧モードのムービーは使わず、ステージ開始のカメラ演出から始める
	lifeHitStop_ = 0;
	lifeAbsorbBuffer_ = 0;
	cameraBlend_ = {};
	cameraHydrant_ = 0;
	// 最初の段階の敵を出す
	swarm_.clear();
	swarmEffects_.clear();
	life_.signal = {};
	life_.signalNotice = 0;
	signalWalks_.clear();
	signalPulses_.clear();
	ink.swarmSpawned = ink.swarmAlive = int(swarm_.size());
	// 取り込める物は街の景観から作る。鉄の門は騎士団が倒れた後に加わる
	// 街の小物を取り込める物として登録する
	// 吸収モードでは、増える量を物の大きさから決める
	for (const auto& seed : cityProps_) {
		LifeCollectible prop;
		prop.foot = seed.foot;
		prop.height = seed.height;
		prop.feet = seed.feet;
		prop.beacon = seed.beacon;
		prop.at = seed.at;
		prop.required = seed.required;
		prop.reward = devour_ ? DevourReward(seed.radius) * seed.fill * CurrentDevourStage().growth : seed.reward;
		prop.visual = uint32_t(seed.entity);
		prop.morphItem = seed.morphItem;
		prop.radius = seed.radius;
		prop.reach = seed.reach;
		life_.props.push_back(prop);
	}
	// 武器づくりへの門のくぐる所と台の上 (光の膜の囲いの中) には飲める物を残さない (決まった場所に置く物が重なったときも片付ける)
	for (size_t i = 0; i < life_.props.size(); ++i) {
		const auto& prop = life_.props[i];
		if (!prop.active)
			continue;
		for (const auto& gate : exitGates_) {
			const Vec d = prop.at - gate.at;
			if (std::abs(Dot(d, gate.across)) < gate.Open() * .5f + gate.Block() + prop.radius &&
			    std::abs(Dot(d, gate.through)) < gate.Mat() + 6 * gate.size + prop.radius) {
				DevourRemoveProp(r, i);
				break;
			}
		}
	}
	// 部屋のギミック: 動かす物を止め、ばらまく物を隠す
	if (devour_) {
		ResetDevourGimmicks(r);
		// (チャレンジの景色の地球の絵は描くのに数秒かかるので、ステージを始めたときに別の糸で描き始めておく)
		PreparePileWorld(false);
	}
	// 吸収モード: 路地の塀とバリケードも、大きくなれば覆って飲み込める
	devourWallProps_.clear();
	devourBarricadeProp_ = -1;
	devourClock_ = {};
	devourHeli_ = {};
	devourMeals_.clear();
	devourEaten_.clear();
	shelf_ = {};
	Engine::Renderer::GetInstance()->SetFluidInterior(0, 0);
	devourSplashes_.clear();
	devourDigest_ = 0;
	devourGulp_ = {};
	devourBiteAge_ = -1;
	devourChew_ = 0;
	devourSizePulse_ = 0;
	devourPops_.clear();
	devourNewBest_ = false;
	devourRank_ = 0;
	if (devour_)
		devourClock_.left = CurrentDevourStage().time;
	// プレイヤーが動かし始めるまでは、ドーム型に盛り上がった形で待つ (UpdateLifeMovement で普段の形へ戻す)
	devourWaiting_ = devour_ && !life_.bodies.empty();
	if (devourWaiting_) {
		life_.bodies[0].dome = 1;
		life_.bodies[0].aspect = LifeDomeAspect;
		life_.bodies[0].aspectVelocity = 0;
	}
	StartDevourTutorial();
	// 確認用 (Release でも使える): --devour-time=秒 で制限時間を差し替える
	if (const wchar_t* arg = wcsstr(GetCommandLineW(), L"--devour-time="))
		devourClock_.left = float(_wtof(arg + 14));
	devourClock_.total = devourClock_.left;
#ifndef NDEBUG
	// 確認用: --devour-cm=大きさ で体の大きさを差し替える
	if (const wchar_t* arg = wcsstr(GetCommandLineW(), L"--devour-cm="); arg && devour_ && !life_.bodies.empty())
		life_.bodies[0].mass = Chrono::DevourGoalMass(CurrentDevourStage(), float(_wtof(arg + 12)));
	// 確認用: --devour-no-tutorial でベッドの下のチュートリアルを飛ばす (ランクの知らせなど、本番の表示を見るため)
	if (wcsstr(GetCommandLineW(), L"--devour-no-tutorial"))
		devourTutorial_.step = -1;
	// 確認用: --devour-at=x,z,向き(度) で開始の位置と視点の向きを差し替える (ギミックの看板の乗り越えなどを見るため)
	if (const wchar_t* arg = wcsstr(GetCommandLineW(), L"--devour-at="); arg && devour_ && !life_.bodies.empty()) {
		float x = 0, z = 0, deg = 0;
		if (swscanf_s(arg + 12, L"%f,%f,%f", &x, &z, &deg) >= 2) {
			V at{x, InkGround(V{x, 1, z}) + 1.25f, z};
			life_.bodies[0].at = at;
			r.get<TransformComponent>(player_).translate = Write(at);
			yaw_ = deg * 3.1415927f / 180;
		}
	}
#endif
	devourItemReady_ = false;
	devourMorphLeft_ = 0;
	vacuumStation_.rest = 0;
	vacuumStation_.inside = false;
	morphKeyFlash_ = absorbKeyFlash_ = 0;
	gimmickPressAge_ = morphPressAge_ = 1e9f;
	// (設置型の掃除機は最初から使える形にしておく: 拾ったときの「手に入れた」の知らせは出さない)
	if (vacuumStation_.active && !life_.bodies.empty())
		life_.bodies[0].vacuumUnlocked = true;
	devourSucks_.clear();
	devourSuckClock_ = 0;
	devourSucking_ = false;
	devourHop_ = {};
	devourHopCooldown_ = 0;
	devourStepPush_ = 0;
	devourStun_ = 0;
	devourBumpCool_ = 0;
	devourHeavy_ = 0;
	devourHeavyPeak_ = 0;
	devourHeavyKick_ = 0;
	devourGrow_ = {};
	wetMarks_.clear();
	wetHasLast_ = false;
	devourBumpMemory_ = 0;
	devourFlies_.clear();
	StartDevourLog();
	if (devour_)
		devourLog_.bestBefore = devourBests_[size_t(devourStage_)];
	// 変形チャレンジ: このステージで挑むものを決める (成長の間も HUD に出す)
	if (devour_)
		PickChallenge();
	challengeHold_ = 0;
	challengeMoved_ = false;
	// 門・バリケード・弾などの状態を初期化する
	cityGates_ = {};
	if (slimePlayerDemo_)
		cityGates_ = CityGates::AllOpen();
	cityGateUnlocked_ = false;
	cityBarricadeHealth_ = CityBarricadeHealth();
	cityGateHealth_ = CityGateHealth();
	cityAnnounced_ = -1;
	cityHintClock_ = 0;
	ResetCityHazards();
	life_.form = slimePlayerDemo_ ? LifeAction::Tire : LifeForms()[0];
	if (r.valid(cityGateEntity_))
		if (auto* collider = r.try_get<BoxColliderComponent>(cityGateEntity_))
			collider->enabled = true;
	cityShots_.clear();
	cityDebris_.clear();
	cityStomps_.clear();
	// 前回取り込んで隠した小物を表示し直す
	for (auto e : r.view<NameComponent, MeshRendererComponent>())
		if (r.get<NameComponent>(e).name.rfind("Chrono City prop", 0) == 0)
			r.get<MeshRendererComponent>(e).enabled = true;
	// 流体の見本と変形を初期化する
	scene_->ResetFluidPreview();
	auto* render = Engine::Renderer::GetInstance();
	render->SetWorldFrozen(false);
	render->SetFluidMorphTargets({}, 0);
	render->SetFluidTendrils({});
	// 分裂と飲み込みの音を一度だけ読み込む
	if (lifeEngulfSound_ == 0xffffffffu) {
		auto* audio = Engine::Audio::GetInstance();
		for (int i = 0; i < 3; ++i)
			lifeSplitSounds_[i] = audio->Load("Resources/Sound/slime-life-split-" + std::to_string(i) + ".wav");
		lifeEngulfSound_ = audio->Load("Resources/Sound/slime-life-engulf.wav");
	}
	LoadDevourSounds();
}
// スライムが被弾したとき: 体力を減らし、分裂した子を外へ飛ばす。武器の形なら攻撃を止める
void ChronoSystem::DamageSlimeLife(entt::registry& r, Player& p, float amount, GameContext& ctx, V source) {
	// 無敵中・終了後は受けない
	if (amount <= 0 || p.invincible > 0 || finished_)
		return;
	// 吸収モード: 体力は無く、体の一部が剥がれて小さくなる
	if (devour_) {
		(void)r;
		DevourShedBody(p, ctx, amount, source);
		return;
	}
	// 本体の体力を減らし、分裂した子の番号を受け取る
	auto& body = life_.bodies[0];
	float previousHp = body.health;
	int childIndex = LifeTakeHit(life_, amount);
	// 無敵時間と被弾の記録
	p.invincible = .7f;
	p.damageAge = 0;
	p.damageSource = source;
	++p.stats.hitsTaken;
	// 子が分かれたら、攻撃の反対側へ飛ばし、変形を整え直して音とメッセージを出す
	if (childIndex > 0) {
		auto& child = life_.bodies[size_t(childIndex)];
		V away = body.at - source;
		away.y = 0;
		if (Length(away) < .01f)
			away = {body.forward.z, 0, -body.forward.x};
		else
			away = Unit(away);
		child.at = body.at + away * (2.55f * (LifeScale(body.mass) + LifeScale(child.mass)) + .7f);
		child.at.y = InkGround(child.at) + 1.25f;
		LifeInterruptTopology(life_);
		auto* audio = Engine::Audio::GetInstance();
		audio->Play(
		    lifeSplitSounds_[life_.splits % 3], false, .65f * audio->GetMasterSEVolume(),
		    1 + .05f * life_.recipe.Ratio(1));
		life_.message =
		    "被弾分裂：本体HP -" + LifeNumber(previousHp - body.health) + " / 子の大きさ " + LifeNumber(child.mass);
		life_.messageAge = 2;
		// 武器の形なら攻撃を止め (大きさが足りなければ戻る)、それ以外の行動はスライムに戻る
	} else if (LifeWeaponForm(body.action)) {
		LifeStopWeaponAttack(body);
		if (!LifeCanMorph(body, body.action))
			LifeReturnToSlime(body);
	} else if (body.action != LifeAction::Idle)
		LifeReturnToSlime(body);
	++life_.revision;
	// 泡の配合なら攻撃の反対側へ押される
	if (life_.recipe.Ratio(3) > 0) {
		V away = body.at - source;
		away.y = 0;
		if (Length(away) > .01f)
			p.velocity = p.velocity + Unit(away) * (14 * life_.recipe.Ratio(3));
	}
	// 体力の表示を更新し、画面を揺らす
	auto& health = r.get<HealthComponent>(player_);
	health.SetMaxHp(body.maxHealth);
	health.SetHp(body.health);
	health.SetDead(body.health <= 0);
	{
		V push = body.at - source;
		push.y = 0;
		push = Length(push) > .01f ? Unit(push) * .6f + V{0, .8f, 0} : V{0, 1, 0};
		LifeImpact(ctx, ImpactPlayerHurt, body.at, push, std::clamp(amount / 10, .8f, 1.6f));
	}
	// 体力が尽きたら負け
	if (body.health <= 0)
		Finish(p, false);
}
// 子分の自律行動: 本体から離れて敵を狩り、物を集め、弱ったら本体のそばへ戻って回復する
void ChronoSystem::TickLifeChild(entt::registry& r, Player& p, GameContext& ctx, size_t index, float dt) {
	auto& b = life_.bodies[index];
	const auto& body = life_.bodies[0];
	V previousAt = b.at;
	float distance = LifeDistance(b.at, body.at), scale = LifeScale(b.mass), speed = life_.recipe.ChildSpeed();
	// 目標へ向かう (stop の距離を残して止まる)
	auto moveTo = [&](V goal, float stop, float pace) {
		V direction = goal - b.at;
		direction.y = 0;
		float length = Length(direction);
		if (length > stop + .05f) {
			b.forward = direction * (1 / length);
			b.at = b.at + b.forward * std::min(length - stop, dt * pace);
		}
	};
	if (b.down) { /* 倒れた子はここに残る。近づいても本体の体力は回復しない */
	} else if (distance > LifeChildLostRange) {
		// 壁や門の向こうではぐれた: 本体の横へ戻る
		float angle = float(index) * 2.399963f;
		b.at = ConstrainLifeMovement(body.at, body.at + V{std::sin(angle) * 6, 0, std::cos(angle) * 6}, 2);
		b.hunt = 0xffffffffu;
	} else {
		// 体力が減ったら撤退し、本体のそばで回復してから戦いに戻る
		if (b.health < b.maxHealth * LifeChildRetreatHealth)
			b.retreating = true;
		if (b.retreating && b.health >= b.maxHealth * .9f)
			b.retreating = false;
		if (b.retreating || distance > LifeChildLeash) {
			b.hunt = 0xffffffffu;
			moveTo(body.at, 5 * LifeScale(body.mass) + 3, speed * 1.35f);
			if (b.retreating && distance < 14)
				b.health = std::min(b.maxHealth, b.health + b.maxHealth * .18f * dt);
		} else if (b.action == LifeAction::Idle) {
			// 獲物: 今の獲物を追い続け、倒すか本体から離れすぎたら探し直す
			SwarmEnemy* prey = nullptr;
			for (auto& enemy : swarm_)
				if (enemy.id == b.hunt && SwarmAlive(enemy) &&
				    LifeDistance(enemy.at, body.at) < LifeChildHuntRange + 10) {
					prey = &enemy;
					break;
				}
			if (!prey) {
				float best = 1e9f;
				for (auto& enemy : swarm_) {
					if (!SwarmAlive(enemy))
						continue;
					float d = LifeDistance(enemy.at, b.at);
					if (d > LifeChildSight || LifeDistance(enemy.at, body.at) > LifeChildHuntRange)
						continue;
					// 他の子が狙っている敵は避けて、子分を敵の群れに散らす
					int claimed = 0;
					for (size_t other = 1; other < life_.bodies.size(); ++other) {
						const auto& o = life_.bodies[other];
						if (other != index && o.mass > 0 && !o.down && o.hunt == enemy.id)
							++claimed;
					}
					float score = d + 12.f * float(claimed);
					if (score < best) {
						best = score;
						prey = &enemy;
					}
				}
				b.hunt = prey ? prey->id : 0xffffffffu;
			}
			if (prey) {
				// 体当たりの間合いまで詰める。待ち時間の間は獲物の周りを回り込む
				float reach = 3.1f * scale + prey->scale;
				if (b.cooldown > 0 && LifeDistance(prey->at, b.at) < reach + 4) {
					V around = b.at - prey->at;
					around.y = 0;
					around = Unit(around);
					V side{-around.z, 0, around.x};
					if (index % 2)
						side = side * -1.f;
					moveTo(prey->at + Unit(around + side * .8f) * (reach + 1.5f), 0, speed * .8f);
				} else
					moveTo(prey->at, reach * .6f, speed);
			} else {
				// 獲物がいなければ、取り込める物を集めるか、本体の周りを広く巡回する
				const LifeCollectible* food = nullptr;
				float best = LifeChildSight;
				for (size_t i = 0; i < life_.props.size(); ++i) {
					const auto& prop = life_.props[i];
					if (!prop.active || !LifeCanAbsorb(b.mass, prop.required) ||
					    LifeTargetReserved(life_, 0x80000000u | uint32_t(i)))
						continue;
					float d = LifeDistance(prop.at, b.at);
					if (d < best && LifeDistance(prop.at, body.at) < LifeChildHuntRange) {
						best = d;
						food = &prop;
					}
				}
				if (food)
					moveTo(food->at, scale, speed);
				else {
					b.patrolClock -= dt;
					if (b.patrolClock <= 0 || LifeDistance(b.patrol, b.at) < 2) {
						float seed = float(index) * 2.399963f + b.age * .37f;
						float angle = seed + 1.7f * std::sin(seed * 3.1f),
						      radius = 14 + 12 * (.5f + .5f * std::sin(seed * 1.9f));
						b.patrol = body.at + V{std::sin(angle) * radius, 0, std::cos(angle) * radius};
						b.patrolClock = 2.5f + 1.5f * (.5f + .5f * std::sin(seed * 5.3f));
					}
					moveTo(b.patrol, 0, speed * .7f);
				}
			}
			// 正面に取り込める物があれば取り込み、無ければ獲物に体当たりして少し跳ね返る
			if (!StartLifeAbsorb(int(index)) && prey && LifeDistance(prey->at, b.at) < 3.1f * scale + prey->scale &&
			    b.cooldown <= 0) {
				V back = b.at - prey->at;
				back.y = 0;
				LifeHit(r, p, ctx, prey->id, life_.recipe.ChildDamage() * scale, LifeAction::Idle, b.at);
				b.cooldown = life_.recipe.ChildCooldown();
				++life_.childHits;
				b.at = b.at + Unit(back) * (1.2f * scale);
			}
		}
		// 子同士は重ならないように押し合う
		for (size_t other = 1; other < life_.bodies.size(); ++other) {
			const auto& o = life_.bodies[other];
			if (other == index || o.mass <= 0 || o.down)
				continue;
			V apart = b.at - o.at;
			apart.y = 0;
			float d = Length(apart), minimum = 2.2f * (scale + LifeScale(o.mass));
			if (d > .01f && d < minimum)
				b.at = b.at + apart * ((minimum - d) / d * .5f * std::min(1.f, dt * 8));
		}
	}
	// 通れる範囲に収め、地面に合わせて動きを更新する
	if (!b.down)
		b.at = ConstrainLifeMovement(previousAt, b.at, 2.4f * scale * .7f);
	b.at.y = InkGround(b.at) + 1.25f;
	LifeTickMotion(b, life_.recipe, dt > 0 ? (b.at - previousAt) * (1 / dt) : V{}, true, false, dt);
}
// 取り込みを始める: 口の前の取り込める物や敵を近い順に選び、触手でつかむ
bool ChronoSystem::StartLifeAbsorb(int bodyIndex) {
	// 待機中の体だけが取り込みを始められる
	auto& b = life_.bodies[size_t(bodyIndex)];
	if (b.mass <= 0 || b.down || b.action != LifeAction::Idle)
		return false;
	b.grabs.clear();
	// 取り込みの候補 (近く、正面に近いほど優先)
	struct Candidate {
		uint32_t id;
		V at;
		float required, hp, maxHp, reward, score;
	};
	std::vector<Candidate> candidates;
	// 取り込める大きさで口の範囲にあれば候補に加える
	auto candidate = [&](uint32_t id, V point, float required, float hp, float maxHp, float reward) {
		if (!LifeCanAbsorb(b.mass, required, hp, maxHp) ||
		    !LifeInMouth(b.at, b.forward, point, b.mass, 0, life_.recipe))
			return;
		V delta = point - b.at;
		delta.y = 0;
		float score = LifeDistance(point, b.at) + 3 * (1 - Dot(Unit(delta), b.forward));
		candidates.push_back({id, point, required, hp, maxHp, reward, score});
	};
	// 小物と敵から候補を集める
	for (size_t i = 0; i < life_.props.size(); ++i) {
		const auto& prop = life_.props[i];
		if (prop.active)
			candidate(0x80000000u | uint32_t(i), prop.at, prop.required, 0, 1, prop.reward);
	}
	for (const auto& enemy : swarm_)
		if (SwarmAlive(enemy)) {
			auto drop = CityEnemyDrop(enemy);
			candidate(enemy.id, enemy.at, drop.required, enemy.health, enemy.maxHealth, drop.reward);
		}
	// 近い順に触手でつかむ
	std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& c) {
		return a.score == c.score ? a.id < c.id : a.score < c.score;
	});
	for (const auto& c : candidates)
		LifeAddGrab(life_, b, c.id, c.at, c.required, c.hp, c.maxHp, c.reward);
	if (b.grabs.empty())
		return false;
	// 最初につかんだ対象を目標にする
	b.target = b.grabs.front().target;
	b.engulfPoint = b.grabs.front().at;
	++life_.revision;
	return true;
}
// スライムの攻撃が敵に当たったとき (盾持ちと守護者の装甲は特定の武器でだけ崩せる)
// 手応え: 本体の近くで起きたものほど強く揺らして振動させ、すぐ近くならヒットストップも掛ける
void ChronoSystem::LifeImpact(GameContext& ctx, const LifeImpactSpec& spec, V at, V direction, float scale) {
	const auto& body = life_.bodies[0];
	float inner = 6 + 2.5f * LifeScale(body.mass), outer = inner + 80;
	float k = std::clamp(1 - (LifeDistance(at, body.at) - inner) / (outer - inner), 0.f, 1.f);
	if (k <= 0)
		return;
	// 止めるのは本体のすぐ近くだけ。重ねても長くなりすぎないよう、一番長いものに合わせる
	if (spec.stop > 0 && k > .75f)
		lifeHitStop_ = std::min(.12f, std::max(lifeHitStop_, spec.stop));
	if (spec.shake > 0 && ctx.camera)
		ctx.camera->StartImpactShake(spec.shakeTime, spec.shake * k * scale, Write(direction), spec.frequency);
	Rumble::Play(spec.low * k * scale, spec.high * k * scale, spec.rumble);
}
void ChronoSystem::LifeHit(
    entt::registry& r, Player& p, GameContext& ctx, uint32_t id, float damage, LifeAction source, V from) {
	for (auto& enemy : swarm_)
		if (enemy.id == id && SwarmAlive(enemy)) {
			// 触れた敵は気付く
			auto kind = CityKind(enemy);
			enemy.alerted = true;
			// 盾持ちはタイヤの突進 (と消火栓) 以外の攻撃を正面で防ぐ。突進は構えを崩す
			if (CityShieldBlocks(
			        enemy, from,
			        source == LifeAction::Tire || source == LifeAction::Hydrant || source == LifeAction::Signal)) {
				damage *= .25f;
				if (life_.messageAge <= 0) {
					life_.message = "盾に防がれた！ タイヤの突進か放水で体勢を崩そう";
					life_.messageAge = 1.5f;
				}
			} else if (kind == CityEnemy::Shield && (source == LifeAction::Tire || source == LifeAction::Hydrant)) {
				enemy.stagger = source == LifeAction::Hydrant ? .6f : 2.5f;
			}
			// 守護者の足の装甲はタイヤの突進でしか削れない
			if (kind == CityEnemy::Guardian && enemy.armor > 0) {
				if (source == LifeAction::Tire) {
					enemy.armor -= damage;
					life_.message = enemy.armor > 0 ? "足の装甲 残り " + std::to_string(int(std::ceil(enemy.armor))) +
					                                      " / 溜めた突進で砕け"
					                                : std::string("装甲が砕けた！ 本体を叩き込め");
					life_.messageAge = 1.6f;
					damage *= .5f;
				} else {
					damage *= .15f;
					if (life_.messageAge <= 0) {
						life_.message = "装甲が硬い！ タイヤの溜め突進で足の装甲を砕こう";
						life_.messageAge = 1.5f;
					}
				}
			}
			// 体力を減らして光らせる
			enemy.health -= damage;
			enemy.flash = .15f;
			// 倒したら落とし物を残し、エフェクトを出す
			if (enemy.health <= 0) {
				enemy.phase = SwarmPhase::Dead;
				++r.get<InkPlayer>(player_).swarmKills;
				life_.props.push_back(CityEnemyDrop(enemy));
				if (swarmEffects_.size() < 128)
					swarmEffects_.push_back({enemy.at, 0, 3 * std::sqrt(enemy.scale), 2});
				// 倒した瞬間は少し止めて重く揺らす (大きい敵ほど強く)
				LifeImpact(ctx, ImpactKill, enemy.at, {0, 1, 0}, std::clamp(.7f + .15f * enemy.scale, .8f, 1.4f));
			}
			// 倒れていなければ怯ませる (大砲と守護者は怯まない)
			else if (kind != CityEnemy::Cannon && kind != CityEnemy::Guardian) {
				ChangeSwarmPhase(enemy, SwarmPhase::Recover);
			}
			(void)p;
			return;
		}
}

} // namespace Game
