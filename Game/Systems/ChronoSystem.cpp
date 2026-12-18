// ChronoSystem.cpp
// 現在のゲームの中心のシステムの共通の処理: 初期化、当たり判定 (箱の掃引と移動)、ダメージと反応、演出、
// 終了と記録、毎フレームの更新・描画・UI の振り分け。本編の処理は別の .cpp にある (ChronoSystemInternal.h の一覧)。
#include "ChronoSystemInternal.h"

namespace Game {

// 名前付きのメッシュのエンティティを作る (当たり判定の箱とカメラの遮蔽も付ける)
entt::entity ChronoSystem::Mesh(entt::registry& r, const std::string& name, const std::string& path, V center, V size) {
	// 名前に「Chrono 」を付けたエンティティを作り、モデルを読み込む
	auto e = r.create();
	r.emplace<NameComponent>(e, "Chrono " + name);
	auto& mr = r.emplace<MeshRendererComponent>(e);
	mr.modelPath = path;
	mr.modelHandle = Engine::Renderer::GetInstance()->LoadObjMesh(path);
	mr.useCubemap = false;
	// 中心の位置に置く
	auto& t = r.emplace<TransformComponent>(e);
	t.translate = Write(center);
	auto* model = Engine::Renderer::GetInstance()->GetModel(mr.modelHandle);
	// モデルの頂点の範囲を求め、指定の大きさに合うよう拡大して中心をそろえる
	if (model && !model->GetData().vertices.empty()) {
		V lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
		for (const auto& v : model->GetData().vertices) {
			lo = {std::min(lo.x, v.position.x), std::min(lo.y, v.position.y), std::min(lo.z, v.position.z)};
			hi = {std::max(hi.x, v.position.x), std::max(hi.y, v.position.y), std::max(hi.z, v.position.z)};
		}
		V scale{
		    size.x / std::max(hi.x - lo.x, 0.001f), size.y / std::max(hi.y - lo.y, 0.001f),
		    size.z / std::max(hi.z - lo.z, 0.001f)};
		V mid = (lo + hi) * 0.5f;
		t.scale = Write(scale);
		t.translate = Write(center - V{mid.x * scale.x, mid.y * scale.y, mid.z * scale.z});
	}
	// 草のブロックと自然物はカメラを遮る物として登録する
	if (path == grass || path.find("/Nature/") != std::string::npos)
		r.emplace<CameraOccluder>(e, center, size, 1.0f);
	return e;
}

// PLAY 開始時の初期化: モードを決め、前回のエンティティを消し、プレイヤー・音・ステージ・記録を用意する
void ChronoSystem::Reset(entt::registry& r) {
	// 確認用: --lab で起動すると、デバッグ実験室から始める (Chrono/DebugLab.h。最初の 1 回だけ読む)
	{
		static bool labArgRead = false;
		if (!labArgRead) {
			labArgRead = true;
			if (HasArg(L"--lab"))
				Chrono::DebugLab().active = true;
		}
	}
	// 結果の間に隠した物を戻す
	for (auto e : resultHidden_)
		if (r.valid(e) && r.all_of<MeshRendererComponent>(e))
			r.get<MeshRendererComponent>(e).enabled = true;
	resultHidden_.clear();
	// 戦闘の状態を消す
	battle_ = {};
	CraftScreenOpen() = false;
	ExitAskOpen() = false;
	battlePendingRank_ = -1;
	exitFade_ = -1;
	exitAsk_ = -1;
	exitCut_ = -1;
	gateEatenFrom_ = 0;
	exitArrowQuiet_ = 0;
	exitAskForced_ = -1;
	exitDeclined_ = false;
	exitFadeIn_ = 0;
	battleArenaEntity_ = entt::null;
	blocksStage_.clear();
	blocksStageUnit_ = 0;
	Engine::LoadProfile::Scope profile("phase", "ChronoSystem::Reset");
	// デモのシーンか
	slimePlayerDemo_ = scene_->IsSlimePlayerDemo();
	// 吸収モード: 通常のプレイ。従来の進行を確かめる自動テストでは使わない
	devour_ = !slimePlayerDemo_;
	if (devour_)
		LoadDevourStage();
	// スライムの変形のターゲットを消す
	Engine::Renderer::GetInstance()->SetFluidMorphTargets({}, 0);
	inkSurfaces_.clear();
	// 前回作った「Chrono 」のエンティティを消す
	std::vector<entt::entity> remove;
	for (auto e : r.view<NameComponent>())
		if (r.get<NameComponent>(e).name.rfind("Chrono ", 0) == 0)
			remove.push_back(e);
	for (auto e : remove)
		r.destroy(e);
	// 名前でプレイヤーを探す
	player_ = entt::null;
	for (auto e : r.view<NameComponent>())
		if (r.get<NameComponent>(e).name == "Player") {
			player_ = e;
			break;
		}
	// 終了・カメラの状態を初期化する
	initialized_ = r.valid(player_);
	finished_ = won_ = false;
	finishAge_ = 0;
	prevSpace_ = Controls::Jump();
	yaw_ = 0;
	pitch_ = 0.12f;
	fov_ = 1.0472f;
	cameraReady_ = false;
	postStrength_ = 0;
	// プレイヤーがいなければここまで
	if (!initialized_)
		return;
	// ステージの BGM を流す (街は専用の曲)
	Music::Play(devour_ ? Music::TrackFromName(CurrentDevourStage().music) : Music::Battle);
	// 結果画面の曲と、「つぎへ」で進むステージの曲を裏で展開しておく (結果を出す瞬間に MP3 を展開して止まらないように)
	Music::Preload(Music::Victory);
	Music::Preload(Music::Defeat);
	if (devour_ && devourStage_ + 1 < int(Chrono::DevourStages().size()))
		Music::Preload(Music::TrackFromName(Chrono::DevourStages()[size_t(devourStage_ + 1)].music));
	// プレイヤーの状態を作り直し、位置・体力・入力を初期化する
	r.emplace_or_replace<Player>(player_);
	auto& pt = r.get<TransformComponent>(player_);
	pt.translate = {0, 1.3f, -27};
	pt.scale = {1, 1, 1};
	auto& hp = r.get<HealthComponent>(player_);
	hp.SetHp(100);
	hp.SetMaxHp(200);
	hp.SetDead(false);
	if (auto* box = r.try_get<BoxColliderComponent>(player_))
		box->enabled = false;
	// 白テクスチャ・球のメッシュ・音を読み込む
	auto* renderer = Engine::Renderer::GetInstance();
	white_ = renderer->LoadTexture2D("Resources/Textures/white1x1.png");
	sphere_ = renderer->LoadObjMesh(ball);
	// 床のゲージ用の板: 2x2 の XZ 板を両面で (どちら向きの巻きでも見える)
	if (plane_ == 0) {
		std::vector<Engine::VertexData> v(4);
		const float xs[4] = {-1, 1, -1, 1}, zs[4] = {-1, -1, 1, 1};
		for (int i = 0; i < 4; ++i) {
			v[size_t(i)].position = {xs[i], 0, zs[i], 1};
			v[size_t(i)].normal = {0, 1, 0};
			v[size_t(i)].texcoord = {(xs[i] + 1) * .5f, (zs[i] + 1) * .5f};
		}
		plane_ = renderer->CreateDynamicMesh(v, {0, 2, 3, 0, 3, 1, 0, 3, 2, 0, 1, 3});
	}
	// チャレンジの積み木用の立方体 (1 辺 2、中心が原点。面ごとに法線を分ける)
	if (cube_ == 0) {
		std::vector<Engine::VertexData> v;
		std::vector<uint32_t> idx;
		const float n[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
		for (int f = 0; f < 6; ++f) {
			const V normal{n[f][0], n[f][1], n[f][2]};
			const V u = std::abs(normal.y) > .5f ? V{1, 0, 0} : V{0, 1, 0};
			const V w{
			    normal.y * u.z - normal.z * u.y, normal.z * u.x - normal.x * u.z, normal.x * u.y - normal.y * u.x};
			const uint32_t base = uint32_t(v.size());
			const float cs[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
			for (const auto& c : cs) {
				const V p = normal + u * c[0] + w * c[1];
				Engine::VertexData x{};
				x.position = {p.x, p.y, p.z, 1};
				x.normal = {normal.x, normal.y, normal.z};
				x.texcoord = {(c[0] + 1) * .5f, (c[1] + 1) * .5f};
				v.push_back(x);
			}
			for (uint32_t k : {0u, 1u, 2u, 0u, 2u, 3u, 0u, 2u, 1u, 0u, 3u, 2u})
				idx.push_back(base + k);
		}
		cube_ = renderer->CreateDynamicMesh(v, idx);
	}
	// 床に貼る円 (半径 1 の XZ の 32 角形。両面): チャレンジの的やエリア
	if (disc_ == 0) {
		std::vector<Engine::VertexData> v;
		std::vector<uint32_t> idx;
		Engine::VertexData c{};
		c.position = {0, 0, 0, 1};
		c.normal = {0, 1, 0};
		c.texcoord = {.5f, .5f};
		v.push_back(c);
		for (int k = 0; k < 32; ++k) {
			const float a = 6.2831853f * float(k) / 32;
			Engine::VertexData x{};
			x.position = {std::cos(a), 0, std::sin(a), 1};
			x.normal = {0, 1, 0};
			x.texcoord = {.5f + .5f * std::cos(a), .5f + .5f * std::sin(a)};
			v.push_back(x);
		}
		for (uint32_t k = 0; k < 32; ++k) {
			const uint32_t a = 1 + k, b = 1 + (k + 1) % 32;
			idx.insert(idx.end(), {0, a, b, 0, b, a});
		}
		disc_ = renderer->CreateDynamicMesh(v, idx);
	}
	// 変形武器を作る画面の見本の窓の背景 (光も影も受けない無地。影も落とさない: Engine/Graphics/ShadowCaster.h)
	renderer->CreateShaderPipeline(
	    "CraftBackdrop", L"Resources/Shaders/InstancedObjVS.hlsl", L"Resources/Shaders/CraftBackdropPS.hlsl");
	if (hitSound_ == 0xffffffff)
		hitSound_ = Engine::Audio::GetInstance()->Load("Resources/Sound/Devour/hit.wav");
	if (coreSound_ == 0xffffffff)
		coreSound_ = Engine::Audio::GetInstance()->Load("Resources/Sound/Devour/confirm.wav");
	// ポストエフェクトを既定に戻してから、ステージを作る
	renderer->SetPostEffect("Default");
	renderer->SetPostProcessParams({});
	BuildInk(r);
	CacheSolids(r);
	renderer->SetPostEffect("ChronoFocus");
	renderer->SetAmbientColor({0.65f, 0.68f, 0.75f});
	// 確認用 (Release でも使える): --devour-battle で吸収を飛ばして戦闘から始める。
	// 大きさは --devour-battle-cm=大きさ (省略で 2 番目の目標)、ステージは --devour-stage=番号、戦闘の秒数は --devour-battle-time=秒。
	// --devour-battle-auto を足すと自動で戦い、記録を tests/out/devour-battle.txt に書く
	// (--devour-battle-auto などだけのときは、吸収から普通に始める)
	const auto skipGrowth = [] {
		const wchar_t* line = GetCommandLineW();
		for (const wchar_t* at = wcsstr(line, L"--devour-battle"); at; at = wcsstr(at + 1, L"--devour-battle")) {
			const wchar_t next = at[15];
			if (next == 0 || next == L' ' || next == L'"')
				return true;
		}
		return false;
	};
	// (タイトルの隠しコマンドのチャレンジ直行も、成長を飛ばしてフル装備で始める)
	// (デバッグ実験室も、成長を飛ばしてステージの物を全部持って始める。ギミックの場所は成長の場面のまま: StartLabGimmicks)
	if (LabGimmicks())
		StartLabGimmicks(r);
	else if (
	    devour_ && (skipGrowth() || Chrono::QuickChallenge().active || Chrono::DebugLab().active) &&
	    !life_.bodies.empty()) {
		PrepareBattleForTest(r);
		StopLoopSounds();
		battlePendingRank_ = DevourRankAt(CurrentDevourStage(), life_.bodies[0].mass);
	}
}

// 当たり判定に使う箱の一覧を作る
void ChronoSystem::CacheSolids(entt::registry& r) {
	solids_.clear();
	// 固い物の箱を ワールド座標の AABB として集める
	for (auto e : r.view<Solid, BoxColliderComponent, TransformComponent>()) {
		const auto& b = r.get<BoxColliderComponent>(e);
		const auto& t = r.get<TransformComponent>(e);
		V c = Read(t.translate) + Read(b.center), h = Read(b.size) * 0.5f;
		solids_.push_back({c - h, c + h});
	}
}

// 箱をずらしながら動かしたとき、最初に当たる箱を求める
bool ChronoSystem::Sweep(V p, V d, V half, float& fraction, V& normal) const {
	// 地形の箱の中で一番早く当たるものを選ぶ
	bool found = false;
	fraction = 1;
	for (const auto& box : solids_) {
		float f;
		V n;
		if (Chrono::Sweep(p, d, box, half, f, n) && f < fraction) {
			fraction = f;
			normal = n;
			found = true;
		}
	}
	return found;
}

// 2 点の間が空いているか
bool ChronoSystem::Clear(V a, V b, float radius) const {
	float f;
	V n;
	return !Sweep(a, b - a, {radius, radius, radius}, f, n);
}

// 壁に沿って動かす (接地も判定する)
ChronoSystem::V ChronoSystem::Move(V p, V d, V half, bool& grounded, V* velocity) const {
	grounded = false;
	// 最大 3 回、当たった壁に沿って残りの移動を滑らせる
	for (int i = 0; i < 3 && Length(d) > 1e-5f; ++i) {
		float f;
		V n;
		if (!Sweep(p, d, half, f, n)) {
			p = p + d;
			break;
		}
		p = p + d * std::max(0.0f, f - 0.001f);
		if (n.y > 0.5f)
			grounded = true;
		if (Length(n) < 0.5f)
			break;
		d = d * (1 - f);
		d = d - n * Dot(d, n);
		if (velocity)
			*velocity = *velocity - n * std::min(0.0f, Dot(*velocity, n));
	}
	// 少し下に何かあれば接地とする
	float f;
	V n;
	if (Sweep(p, {0, -0.06f, 0}, half, f, n) && n.y > 0.5f)
		grounded = true;
	return p;
}

// プレイヤーへのダメージ (完璧な回避の判定を含む)
void ChronoSystem::Damage(entt::registry& r, Player& p, float amount, GameContext& ctx, V source, float perfectWindow) {
	// スライムの生活モードの被弾
	DamageSlimeLife(r, p, amount, ctx, source);
	(void)perfectWindow;
}

// 演出: 時間の遅さや被弾に応じてポスト効果をかける
void ChronoSystem::Presentation(entt::registry& r, Player& p, GameContext& ctx) {
	V player = Read(r.get<TransformComponent>(player_).translate);
	// 時間が遅いほど強いポスト効果をかける
	float intensity = finished_ ? 0 : std::clamp((1 - p.worldScale) / .8f, 0.f, 1.f);
	postStrength_ += (intensity - postStrength_) * (1 - std::exp(-8 * ctx.dt));
	Engine::Renderer::PostProcessParams params{};
	params.time = ctx.renderer->GetPostProcessParams().time;
	params.san = postStrength_;
	// 引き寄せ中は歪みを強め、被弾直後は周辺を暗くする
	params.distortion = p.action == Action::Pulling ? 1.0f : 0.65f;
	params.vignette = p.damageAge < .35f ? 1 - p.damageAge / .35f : 0;
	// 大きい物を飲んだ直後だけ、画面の縁をうっすら金色に光らせて約 0.6 秒で消す
	// (「大きくなった」の主役は体の伸びと飛び散るしずく (DevourGrowth.cpp)。画面は控えめにする)
	{
		const float size = std::clamp((devourHeavyPeak_ - .5f), 0.f, 1.f);
		devourHeavyKick_ = std::max(0.f, devourHeavyKick_ - ctx.dt * 1.7f);
		params.grow = finished_ ? 0 : devourHeavyKick_ * devourHeavyKick_ * (.6f + .4f * size);
	}
	// プレイヤーの深度を被写界深度に渡す
	if (!finished_) {
		using namespace DirectX;
		XMFLOAT3 playerView;
		XMStoreFloat3(
		    &playerView, XMVector3TransformCoord(XMVectorSet(player.x, player.y, player.z, 1), ctx.camera->View()));
		params.dofFocus = std::max(8.f, playerView.z);
		params.dofRange = 32;
		params.dofStrength = 0;
	}
	// 積み木の山が月へ伸びる間: 速さの演出 (ChronoFocus では scanline の枠を速さに使う。画面の縁を暗くし、速さの筋を流す)
	params.scanline = finished_ && pile_.active ? pile_.rush : 0;
	ctx.renderer->SetPostProcessParams(params);
	ctx.renderer->SetPostEffect("ChronoFocus");
}

// ゲームを終える
void ChronoSystem::Finish(Player& p, bool win) {
	if (finished_)
		return;
	// 勝ち負けの曲を流し、プレイヤーの状態を止める
	Music::Play(win ? Music::Victory : Music::Defeat);
	finished_ = true;
	won_ = win;
	finishAge_ = 0;
	resultCameraAge_ = 0;
	resultMeasured_ = false;
	resultScreenSet_ = false;
	pile_ = {};
	p.target = entt::null;
	p.preview = entt::null;
	p.action = Action::Free;
	p.velocity = {};
	p.flow.remaining = 0;
	p.flow.scale = 1;
	p.aimScale = 1;
	p.worldScale = 1;
	p.aiming = false;
	p.hitStop = 0;
	p.damageAge = 1;
}

// 毎フレームの更新: 終了後は結果画面の操作、それ以外はスライムの生活モードの更新
void ChronoSystem::Update(entt::registry& r, GameContext& ctx) {
	// 初期化前・プレイヤーがいないときは何もしない
	if (!initialized_ || !r.valid(player_))
		return;
	// スライムの生活モードで確認用のやり直しの指示があれば初期化する
	if (slimePlayerDemo_ && ctx.input && ctx.input->Trigger(DIK_F5)) {
		Reset(r);
		return;
	}
	{
		const auto* control = r.try_get<ControlFrame>(player_);
		if (control && control->restart) {
			Reset(r);
			return;
		}
	}
	// 吸収が終わったら戦闘を始め、戦闘の間は戦闘だけを進める (DevourBattle.cpp)
	if (battlePendingRank_ >= 0 && !finished_) {
		const int rank = battlePendingRank_;
		battlePendingRank_ = -1;
		exitFade_ = -1;
		exitAsk_ = -1;
		exitCut_ = -1;
		gateEatenFrom_ = 0;
		exitArrowQuiet_ = 0;
		exitAskForced_ = -1;
		exitDeclined_ = false;
		exitFadeIn_ = 0;
		StartDevourBattle(r, rank);
	}
	TickExitFade(ctx.dt);
	if (BattleActive() && !finished_) {
		UpdateDevourBattle(r, r.get<Player>(player_), ctx);
		return;
	}
	// デバッグ実験室のギミックの場所: 時間を止め、キーで移る・戻る (作り直したらこのフレームは終わり)
	if (LabGimmicks() && !finished_ && TickLabGimmicks(r, ctx))
		return;
	if (finished_) {
		auto& p = r.get<Player>(player_);
		{
			auto& ink = r.get<InkPlayer>(player_);
			ink.monoAge = -1;
			ink.phase = SlimePhase::Roaming;
			ink.charge = ink.spent = 0;
			// (積み木クラッシャーの結果: こわした積み木の山を積み、スライムをてっぺんに乗せる)
			if (BlocksPileResult())
				TickBlocksPile(ctx.dt);
			InkCamera(r, p, ctx);
			Presentation(r, p, ctx);
			// 吸収モードの結果では本物の体を映し続ける
			if (devour_)
				SyncSlimeBodies(ctx);
		}
		finishAge_ += ctx.dt;
		Engine::WindowDX::SetCursorVisible(true);
		// 結果画面: R / Enter でやり直し、TAB でタイトルへ
		if (finishAge_ > 0.2f && ctx.input) {
			UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
			if (ctx.useOverrideMouse)
				ui.SetPointer(ctx.overrideMouseX, ctx.overrideMouseY);
			// 吸収モードの結果: 演出の途中は操作で最後まで飛ばす。N / Enter で次のステージへ (クリアしていなくても進める)
			if (devour_) {
				using namespace UI::Scale;
				const bool next = devourStage_ + 1 < int(Chrono::DevourStages().size());
				const bool confirm = UI::Pressed(DIK_RETURN) || UI::PadPressed(XINPUT_GAMEPAD_A);
				// (こわした積み木の山の結果は、積み終わってランクと「山となる！」が出るまで。飛ばすとそこへ行く)
				const bool pile = BlocksPileResult();
				const float shown = pile ? UI::Scale::PileEnd(BlocksPileCount()) : 2.2f;
				if (finishAge_ < shown) {
					if (confirm || ctx.input->IsMouseTrigger(0))
						finishAge_ = shown;
					return;
				}
				// 計測用 (--load-profile-auto): 「おなかの中」を見せたあと、やり直しを 1 回押したことにする
				static bool autoRetried = false;
				if (!autoRetried && finishAge_ > 8.f && wcsstr(GetCommandLineW(), L"--load-profile-auto")) {
					autoRetried = true;
					Engine::LoadProfile::Record("drive", "result: auto retry", 0);
					Reset(r);
					return;
				}
				// 「おなかの中」の升の操作 (大きく見ている間は他の操作を止める)
				if (!pile && UpdateDevourShelf(ctx, ui))
					return;
				// L / B: チャレンジだけやり直す (吸収が終わったときの体と在庫から)
				if (battle_.tries > 0 &&
				    (UI::Pressed(DIK_L) || UI::PadPressed(XINPUT_GAMEPAD_B) || (pile && ui.Click(ResultChallenge)))) {
					RetryDevourBattle(r);
					return;
				}
				if (next && (UI::Pressed(DIK_N) || UI::Pressed(DIK_RETURN) || ui.Click(ResultNext))) {
					++devourStage_;
					SaveSlimeLab();
					Reset(r);
					return;
				}
				if (UI::Pressed(DIK_R) || (!next && UI::Pressed(DIK_RETURN)) || UI::PadPressed(XINPUT_GAMEPAD_X) ||
				    ui.Click(next ? ResultRetry : ResultRetryOnly)) {
					Reset(r);
					return;
				}
				if (UI::Pressed(DIK_TAB) || UI::PadPressed(XINPUT_GAMEPAD_Y) ||
				    ui.Click(next ? ResultTitle : ResultTitleOnly))
					Engine::SceneManager::GetInstance()->RequestCoveredChange("Title");
				return;
			}
			if (UI::Pressed(DIK_R) || UI::Pressed(DIK_RETURN) || UI::PadPressed(XINPUT_GAMEPAD_X) ||
			    ui.Click(UI::Retry)) {
				Reset(r);
				return;
			}
			if (UI::Pressed(DIK_TAB) || UI::PadPressed(XINPUT_GAMEPAD_Y) || ui.Click(UI::Select))
				Engine::SceneManager::GetInstance()->RequestCoveredChange("Title");
		}
		return;
	}
	// スライムの生活モードの更新
	UpdateSlimeLife(r, r.get<Player>(player_), ctx);
}

// 3D の描画
void ChronoSystem::Draw(entt::registry& r, GameContext& ctx) {
	if (!initialized_ || !ctx.isPlaying || !r.valid(player_) || !ctx.renderer)
		return;
	DrawSlimeLife(r, ctx);
	DrawDevourBattle(ctx);
}

// UI の描画
void ChronoSystem::DrawUI(entt::registry& r, GameContext& ctx) {
	if (!initialized_ || !r.valid(player_) || !ctx.renderer)
		return;
	DrawSlimeLifeUI(r, ctx);
}

} // namespace Game

namespace Game {

void ChronoSystem::OpenShelfDetailForTest(int cell) {
	if (cell >= 0 && cell < int(shelf_.cells.size()) && shelf_.detail != cell) {
		shelf_.detail = cell;
		shelf_.detailAt = finishAge_;
	}
}

auto ChronoSystem::TownGimmicks() const -> std::vector<TownGimmickView> {
	std::vector<TownGimmickView> out;
	for (const auto& g : gimmicks_) {
		if (g.kind < Chrono::GimmickKind::Glide)
			continue;
		int alive = 0;
		if (g.wireNode >= 0)
			for (int e : wireNodes_[size_t(g.wireNode)].edges)
				alive += wireEdges_[size_t(e)].alive ? 1 : 0;
		out.push_back({int(g.kind), g.at, g.anchor, alive, g.done});
	}
	return out;
}

int ChronoSystem::TownWireEdges(bool aliveOnly) const {
	int n = 0;
	for (const auto& e : wireEdges_)
		n += (!aliveOnly || e.alive) ? 1 : 0;
	return n;
}

bool ChronoSystem::DevourRouteMover(uint32_t visual) const {
	for (const auto& m : devourMovers_)
		if (m.visual == visual && m.points.size() >= 2)
			return true;
	return false;
}

auto ChronoSystem::DevourMoverCounts() const -> std::pair<size_t, size_t> {
	size_t routes = 0, dancing = 0;
	for (const auto& m : devourMovers_)
		(m.points.size() >= 2 ? routes : dancing) += 1;
	return {routes, dancing};
}

float ChronoSystem::DevourPauseTimeLeft() const {
	return BattleActive() ? std::max(0.f, battle_.time - battle_.clock) : devourClock_.left;
}

void ChronoSystem::DevourTestForm(Chrono::LifeAction form) {
	devourTestForm_ = int(form);
	devourItemReady_ = true;
}

float ChronoSystem::DevourPopLife(int kind) {
	static constexpr float life[] = {.8f, .9f, 1.1f};
	return life[kind >= 0 && kind < 2 ? kind : 2];
}

int ChronoSystem::DevourToolShape() const {
	if (BattleShapeShown() && battle_.weaponShape > 0 && battle_.weaponForm > 0)
		return battle_.weaponShape;
	if (BattleShapeShown() && battle_.toolShape > 0)
		return battle_.toolShape;
	return devour_ && GimmickRiding() && gimmickRide_.shape > 0 ? gimmickRide_.shape
	       : devour_ && devourHeli_.active                      ? Chrono::GimmickHeliShape
	                                                            : 0;
}

float ChronoSystem::DevourToolAge() const {
	if (BattleShapeShown() && battle_.weaponShape > 0 && battle_.weaponForm > 0)
		return battle_.weaponAge;
	if (BattleShapeShown() && battle_.toolShape > 0)
		return battle_.toolAge;
	return GimmickRiding() ? gimmickRide_.age : devourHeli_.age;
}

auto ChronoSystem::DevourToolPose(bool previous) const -> const Chrono::GimmickPose& {
	if (BattleShapeShown() && battle_.weaponShape > 0 && battle_.weaponForm > 0)
		return previous ? battle_.weaponPosePrevious : battle_.weaponPose;
	if (BattleShapeShown() && battle_.toolShape > 0)
		return previous ? battle_.toolPrevious : battle_.toolPose;
	return GimmickRiding() ? (previous ? gimmickRide_.previous : gimmickRide_.pose)
	                       : (previous ? devourHeli_.previous : devourHeli_.pose);
}

auto ChronoSystem::LifeForms() const -> const std::vector<Chrono::LifeAction>& {
	using A = Chrono::LifeAction;
	static const std::vector<A> all{A::Hammer, A::Tire, A::Vacuum, A::Spring},
	    battle{A::Hammer, A::Tire, A::Hydrant, A::Signal},
	    demo{A::Hammer, A::Tire, A::Hydrant, A::Signal, A::Vacuum, A::Spring, A::Sword, A::Plane};
	// ステージのアイテムの形 1 つだけの並び (行動ごとに作っておき、行動の番号で引く)
	static const auto single = [] {
		std::array<std::vector<A>, Chrono::LifeActionTable.size()> t;
		for (size_t i = 0; i < t.size(); ++i)
			t[i] = {A(i)};
		return t;
	}();
	// (デバッグ実験室のギミックの場所では、昔のようにハンマー・タイヤ・掃除機・ばねを全部使える)
	if (LabGimmicks())
		return all;
	if (devour_)
		return single[size_t(
		    devourTestForm_ >= 0 ? devourTestForm_ : int(Chrono::DevourItemForm(CurrentDevourStage().item)))];
	return slimePlayerDemo_ ? demo : battle;
}

int ChronoSystem::LifeFormIndex() const {
	const auto& forms = LifeForms();
	for (size_t i = 0; i < forms.size(); ++i)
		if (forms[i] == life_.form)
			return int(i);
	return 0;
}

bool ChronoSystem::DevourWalkable(Chrono::Vec p, float margin) const {
	// 坂の町は建物の敷地を持たず (家は飲み込む物として体を止める)、町の端だけを調べる
	if (CurrentDevourStage().map == "slope")
		return Chrono::SlopeInside(p, margin);
	float half = CurrentDevourStage().half;
	if (half > 0 && (std::abs(p.x) + margin > half || std::abs(p.z) + margin > half))
		return false;
	// (部屋の本棚やおもちゃ箱のように上に乗れる家具は、その上の面より上にいれば止めない)
	return Chrono::StageWalkable(
	    p, margin, stageLots_, [&](size_t i) { return !(stageLots_[i].top > 0 && p.y >= stageLots_[i].top); });
}

} // namespace Game
