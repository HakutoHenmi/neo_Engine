// EditorSceneIO.cpp
// エディタのシーンの読み書き: JSON からの復元 (RestoreSceneFromJson)、JSON への書き出し (SerializeEntity)、
// シーンファイルの保存・読み込み・追加、メモリ上の保存と復元 (PLAY の巻き戻し)、プレハブの読み込み。
#include "EditorInternal.h"

namespace Game {

using namespace EditorInternal;

// 現在開いているシーンファイル (保存先の既定値)
// 空のときは本編のシーンファイル (game.json の mainStage) に保存する
std::string EditorUI::currentScenePath;

// JSON の数値配列を float 配列へ読み込む。要素不足・型違いは読み飛ばして既定値を残す
// (const json の operator[] は範囲外アクセスが未定義動作になるため、必ずここを経由する)
static bool ReadFloats(const json& o, const char* key, float* out, size_t count) {
	// キーを探し、配列で要素が足りているか調べる
	auto it = o.find(key);
	if (it == o.end() || !it->is_array() || it->size() < count)
		return false;
	// すべて数値か調べる
	for (size_t i = 0; i < count; ++i) {
		if (!(*it)[i].is_number())
			return false;
	}
	// 数値なら書き込む
	for (size_t i = 0; i < count; ++i)
		out[i] = (*it)[i].get<float>();
	return true;
}

// 保存された id を読む。数値以外 (壊れたファイル) は null 扱い
static uint32_t ReadEntityId(const json& o, const char* key) {
	// キーを探し、符号なしの数値でなければ null
	auto it = o.find(key);
	if (it == o.end() || !it->is_number_unsigned())
		return static_cast<uint32_t>(entt::null);
	return it->get<uint32_t>();
}

// 保存された名前を読む (無ければ "Object")
static std::string ReadName(const json& o) {
	// キーを探し、文字列ならその値
	auto it = o.find("name");
	return (it != o.end() && it->is_string()) ? it->get<std::string>() : std::string("Object");
}

// コンポーネントの復元 (定義は後ろ)
static void RestoreComponents(GameScene* scene, const json& obj, entt::entity entity);

// シーンの復元 (ID を対応付けて親子関係を解決する)
// 1オブジェクトの破損でシーン全体の読み込みが止まらないよう、オブジェクト単位で例外を捕捉する
std::vector<entt::entity> EditorInternal::RestoreSceneFromJson(GameScene* scene, const json& j, bool append) {
	// シーンか JSON が無ければ何もしない
	if (!scene || !j.is_object())
		return {};
	// このシーンの ECS
	auto& reg = scene->GetComponents();
	// 追加でなければ、今のシーンを空にしてから読み込む
	if (!append) {
		OutputDebugStringA("[EditorUI] RestoreSceneFromJson: Clearing registry (FULL RELOAD)\n");
		scene->ClearScene(); // reg.clear() ではなく ClearScene を使い、予約や各システムの状態もまとめて消す
		scene->SelectEntity(entt::null);
	}

	// 描画設定 (ポストエフェクトの有無・環境光) の復元
	if (j.contains("settings") && j["settings"].is_object()) {
		// ポストエフェクトの有無と環境光を描画の設定へ反映する
		auto& s = j["settings"];
		auto* r = Engine::Renderer::GetInstance();
		if (s.contains("postProcessEnabled") && s["postProcessEnabled"].is_boolean())
			r->SetPostProcessEnabled(s["postProcessEnabled"].get<bool>());
		Engine::Vector3 ambient{};
		if (ReadFloats(s, "ambientColor", &ambient.x, 3))
			r->SetAmbientColor(ambient);
	}

	// objects の配列が無ければ何もしない
	if (!j.contains("objects") || !j["objects"].is_array())
		return {};
	const json& objects = j["objects"];

	// 保存時の ID → 新しいエンティティ / 配列の順のエンティティ
	std::map<uint32_t, entt::entity> idMap;
	std::vector<entt::entity> entitiesInJson;

	// 1回目: エンティティを作り、保存時の ID と新しいエンティティを対応付ける
	for (const auto& obj : objects) {
		// オブジェクトでない要素は null を入れて順番を保つ
		if (!obj.is_object()) {
			entitiesInJson.push_back(entt::null);
			continue;
		}
		// 名前を付けて作る
		entt::entity newEntity = scene->CreateEntity(ReadName(obj));
		entitiesInJson.push_back(newEntity);
		// 保存時の ID があれば対応付ける
		uint32_t savedId = ReadEntityId(obj, "id");
		if (savedId != (uint32_t)entt::null)
			idMap[savedId] = newEntity;
	}

	// 2回目: コンポーネントの復元と親子関係の接続
	for (size_t i = 0; i < objects.size(); ++i) {
		// この要素と、1 回目で作ったエンティティ
		const auto& obj = objects[i];
		entt::entity entity = entitiesInJson[i];
		if (entity == entt::null)
			continue;

		// 親子関係のコンポーネント
		auto& hc = reg.get_or_emplace<HierarchyComponent>(entity);
		uint32_t savedParentId = ReadEntityId(obj, "parentId");
		// EnTT ではエンティティ 0 も正しい親になれる (単独の水槽など)。
		// 存在しない古い ID と自分自身を親にする指定は外し、正しい 0 は残す
		auto parentIt = idMap.find(savedParentId);
		hc.parentId = (parentIt != idMap.end() && parentIt->second != entity) ? parentIt->second : entt::null;

		// コンポーネントを復元する (失敗したら警告だけ出して続ける)
		try {
			RestoreComponents(scene, obj, entity);
		} catch (const std::exception& e) {
			EditorUI::LogWarning("Object '" + ReadName(obj) + "' was partially restored: " + e.what());
		}
	}
	return entitiesInJson;
}

// 1つのエンティティの名前・トランスフォーム・ロック状態と各コンポーネントを JSON から復元する
static void RestoreComponents(GameScene* scene, const json& obj, entt::entity entity) {
	// このシーンの ECS
	auto& reg = scene->GetComponents();
	{
		// 名前と、位置・回転・大きさ
		(void)reg.get_or_emplace<NameComponent>(entity, ReadName(obj));
		auto& tc = reg.get_or_emplace<TransformComponent>(entity);
		ReadFloats(obj, "translate", &tc.translate.x, 3);
		ReadFloats(obj, "rotate", &tc.rotate.x, 3);
		ReadFloats(obj, "scale", &tc.scale.x, 3);

		// Hierarchy でのロック
		reg.get_or_emplace<EditorStateComponent>(entity).locked = obj.value("locked", false);

		// "components" の各要素を type ごとに対応するコンポーネントへ読み込む。壊れた要素は読み飛ばす
		if (obj.contains("components") && obj["components"].is_array()) {
			for (auto& comp : obj["components"]) {
				if (!comp.is_object())
					continue;
				// コンポーネントの種類
				std::string type = comp.value("type", "");
				try {
					// enabled は全コンポーネント共通
					bool en = comp.value("enabled", true);

					// メッシュ描画: モデル・テクスチャ・シェーダー・色・UV・反射。読み込んだパスからハンドルを作り直す
					if (type == "MeshRenderer") {
						// 見た目のコンポーネント
						auto& c = reg.get_or_emplace<MeshRendererComponent>(entity);
						c.enabled = en;
						// モデル・テクスチャ・シェーダー (コンポーネントに無ければ、旧形式のオブジェクト直下の値を使う)
						c.modelPath = comp.value("modelPath", "");
						if (c.modelPath.empty())
							c.modelPath = obj.value("modelPath", "");
						c.texturePath = comp.value("texturePath", "");
						if (c.texturePath.empty())
							c.texturePath = obj.value("texturePath", "");
						c.shaderName = comp.value("shaderName", "");
						if (c.shaderName.empty())
							c.shaderName = obj.value("shaderName", "Default");

						// 色・UV の繰り返しとずらし
						ReadFloats(comp, "color", &c.color.x, 4);
						ReadFloats(comp, "uvTiling", &c.uvTiling.x, 2);
						ReadFloats(comp, "uvOffset", &c.uvOffset.x, 2);
						// 反射の強さと、空を映すか
						if (comp.contains("reflectivity"))
							c.reflectivity = comp["reflectivity"].get<float>();
						if (comp.contains("useCubemap"))
							c.useCubemap = comp["useCubemap"].get<bool>();
						// パスからモデルとテクスチャを読み込む
						if (!c.modelPath.empty())
							c.modelHandle = Engine::Renderer::GetInstance()->LoadObjMesh(c.modelPath);
						if (!c.texturePath.empty())
							c.textureHandle = Engine::Renderer::GetInstance()->LoadTexture2D(c.texturePath);
						// 箱の当たり判定
					} else if (type == "BoxCollider") {
						auto& c = reg.get_or_emplace<BoxColliderComponent>(entity);
						c.enabled = en;
						// 中心・大きさ・すり抜けるか
						ReadFloats(comp, "center", &c.center.x, 3);
						ReadFloats(comp, "size", &c.size.x, 3);
						c.isTrigger = comp.value("isTrigger", false);
						// 物理挙動
					} else if (type == "Rigidbody") {
						auto& c = reg.get_or_emplace<RigidbodyComponent>(entity);
						c.enabled = en;
						// 速度・重力・自分で動かすか
						ReadFloats(comp, "velocity", &c.velocity.x, 3);
						c.useGravity = comp.value("useGravity", true);
						c.isKinematic = comp.value("isKinematic", false);
						// スクリプト: クラス名から実体を作り、保存されたパラメータを渡す
					} else if (type == "Script") {
						auto& c = reg.get_or_emplace<ScriptComponent>(entity);
						c.enabled = en;
						// 新しい形式: スクリプトの一覧
						if (comp.contains("scripts") && comp["scripts"].is_array()) {
							for (auto& s : comp["scripts"]) {
								// クラス名と保存されたパラメータ
								std::string scriptPath = s.value("path", "");
								std::string paramData = s.value("param", "");

								// 欄を作り、クラス名から実体を作る
								ScriptEntry entry;
								entry.scriptPath = scriptPath;
								entry.parameterData = paramData;
								entry.instance = ScriptEngine::GetInstance()->CreateScript(scriptPath);
								entry.isStarted = false;

								// 実体があればパラメータを読み込む (ログにも残す)
								if (entry.instance && !entry.parameterData.empty()) {
									char logBuf2[2048];
									sprintf_s(
									    logBuf2, "[EditorUI] Immediate Restore: Applying params to %s: %s\n",
									    scriptPath.c_str(), paramData.c_str());
									OutputDebugStringA(logBuf2);
									entry.instance->DeserializeParameters(entry.parameterData);
								}

								// 一覧に追加する
								c.scripts.push_back(entry);
							}
						} else {
							// 旧形式 (スクリプト1つだけの書式) との互換
							std::string path = comp.value("scriptPath", "");
							if (!path.empty()) {
								std::string paramData = comp.value("parameterData", "");
								ScriptEntry entry;
								entry.scriptPath = path;
								entry.parameterData = paramData;
								entry.instance = ScriptEngine::GetInstance()->CreateScript(path);
								entry.isStarted = false;

								if (entry.instance && !entry.parameterData.empty()) {
									entry.instance->DeserializeParameters(entry.parameterData);
								}

								c.scripts.push_back(entry);
							}
						}
						// 汎用の変数 (数値・文字列)
					} else if (type == "Variable") {
						auto& c = reg.get_or_emplace<VariableComponent>(entity);
						c.enabled = en;
						// 数値と文字列の一覧
						if (comp.contains("values"))
							for (auto& [k, v] : comp["values"].items())
								c.values[k] = v;
						if (comp.contains("strings"))
							for (auto& [k, v] : comp["strings"].items())
								c.strings[k] = v;
						// ライト (平行光源・点光源・スポットライト)
					} else if (type == "DirectionalLight") {
						auto& c = reg.get_or_emplace<DirectionalLightComponent>(entity);
						// 色と強さ
						c.enabled = en;
						ReadFloats(comp, "color", &c.color.x, 3);
						c.intensity = comp.value("intensity", 1.0f);
						// 点光源: 色・強さ・届く範囲
					} else if (type == "PointLight") {
						auto& c = reg.get_or_emplace<PointLightComponent>(entity);
						c.enabled = en;
						ReadFloats(comp, "color", &c.color.x, 3);
						c.intensity = comp.value("intensity", 1.0f);
						c.range = comp.value("range", 10.0f);
						// スポットライト: 色・強さ・届く範囲
					} else if (type == "SpotLight") {
						auto& c = reg.get_or_emplace<SpotLightComponent>(entity);
						c.enabled = en;
						ReadFloats(comp, "color", &c.color.x, 3);
						c.intensity = comp.value("intensity", 1.0f);
						c.range = comp.value("range", 10.0f);
						// 体力
					} else if (type == "Health") {
						auto& c = reg.get_or_emplace<HealthComponent>(entity);
						// 体力・最大体力・死んでいるか
						c.enabled = en;
						c.SetHp(comp.value("hp", 100.0f));
						c.SetMaxHp(comp.value("maxHp", 100.0f));
						c.SetDead(comp.value("isDead", false));
						// タグ
					} else if (type == "Tag") {
						auto& c = reg.get_or_emplace<TagComponent>(entity);
						// タグの文字列を列挙値にする
						c.enabled = en;
						c.tag = StringToTag(comp.value("tag", "Untagged"));
						// 音の発信源
					} else if (type == "AudioSource") {
						auto& c = reg.get_or_emplace<AudioSourceComponent>(entity);
						// 音のファイル・音量・ループ・開始時に鳴らすか
						c.enabled = en;
						c.soundPath = comp.value("soundPath", "");
						c.volume = comp.value("volume", 1.0f);
						c.loop = comp.value("loop", false);
						c.playOnStart = comp.value("playOnStart", false);
						// 川 (制御点の一覧)
					} else if (type == "River") { // 川 (制御点の一覧)
					} else if (type == "River") {
						auto& c = reg.get_or_emplace<RiverComponent>(entity);
						// 幅・流れの速さ・UV の倍率・テクスチャ
						c.enabled = en;
						c.width = comp.value("width", 5.0f);
						c.flowSpeed = comp.value("flowSpeed", 1.0f);
						c.uvScale = comp.value("uvScale", 1.0f);
						c.texturePath = comp.value("texturePath", "Resources/Water/water.png");
						// 制御点を読み込み直す (3 要素の配列だけ)
						if (comp.contains("points") && comp["points"].is_array()) {
							c.points.clear();
							for (auto& pt : comp["points"]) {
								if (pt.is_array() && pt.size() >= 3)
									c.points.push_back({pt[0], pt[1], pt[2]});
							}
						}
					} else if (type == "GpuMeshCollider") {
						auto& c = reg.get_or_emplace<GpuMeshColliderComponent>(entity);
						c.enabled = en;
						// 当たり判定に使うモデルのパス
						c.meshPath = comp.value("meshPath", "");
						if (c.meshPath.empty())
							c.meshPath = obj.value("modelPath", "");
						// すり抜けるか / パスからモデルを読み込む
						c.isTrigger = comp.value("isTrigger", false);
						if (!c.meshPath.empty())
							c.meshHandle = Engine::Renderer::GetInstance()->LoadObjMesh(c.meshPath);
						// アニメーター
					} else if (type == "Animator") {
						auto& c = reg.get_or_emplace<AnimatorComponent>(entity);
						// 再生中のクリップ・速さ・再生中か・ループ
						c.enabled = en;
						c.currentAnimation = comp.value("currentAnimation", "");
						c.speed = comp.value("speed", 1.0f);
						c.isPlaying = comp.value("isPlaying", false);
						c.loop = comp.value("loop", true);
						// 流体エミッター
					} else if (type == "FluidEmitter") {
						auto& c = reg.get_or_emplace<FluidEmitterComponent>(entity);
						c.enabled = en;
						// 1 フレームの数・水を残すか・合計の上限
						c.emitCountPerFrame = comp.value("emitCountPerFrame", 80);
						c.retainWater = comp.value("retainWater", false);
						c.particleLimit = (std::max)(0, comp.value("particleLimit", 0));
						// 色・初速・流体の種類
						ReadFloats(comp, "color", &c.color.x, 4);
						ReadFloats(comp, "velocity", &c.velocity.x, 3);
						c.fluidType = comp.value("fluidType", 1.0f);
						// パーティクルエミッター: 発生・寿命・速度・大きさ・色・回転・見た目の設定
					} else if (type == "ParticleEmitter") {
						auto& c = reg.get_or_emplace<ParticleEmitterComponent>(entity);
						// 設定ファイルのパス
						c.enabled = en;
						c.assetPath = comp.value("assetPath", "");

						// 発生の数・形・寿命
						auto& p = c.emitter.params;
						if (comp.contains("emitRate"))
							p.emitRate = comp["emitRate"].get<float>();
						if (comp.contains("burstCount"))
							p.burstCount = comp["burstCount"].get<int>();
						if (comp.contains("shape"))
							p.shape = static_cast<Engine::EmissionShape>(comp["shape"].get<int>());
						if (comp.contains("shapeRadius"))
							p.shapeRadius = comp["shapeRadius"].get<float>();
						if (comp.contains("shapeAngle"))
							p.shapeAngle = comp["shapeAngle"].get<float>();
						if (comp.contains("lifeTime"))
							p.lifeTime = comp["lifeTime"].get<float>();
						if (comp.contains("lifeTimeVariance"))
							p.lifeTimeVariance = comp["lifeTimeVariance"].get<float>();

						// 速度・ばらつき・加速度・減衰
						ReadFloats(comp, "startVelocity", &p.startVelocity.x, 3);
						ReadFloats(comp, "velocityVariance", &p.velocityVariance.x, 3);
						ReadFloats(comp, "acceleration", &p.acceleration.x, 3);
						if (comp.contains("damping"))
							p.damping = comp["damping"].get<float>();

						// 大きさ (始まりと終わり、ばらつき)
						ReadFloats(comp, "startSize", &p.startSize.x, 3);
						ReadFloats(comp, "startSizeVariance", &p.startSizeVariance.x, 3);
						ReadFloats(comp, "endSize", &p.endSize.x, 3);
						ReadFloats(comp, "endSizeVariance", &p.endSizeVariance.x, 3);

						// 色 (始まりと終わり)
						ReadFloats(comp, "startColor", &p.startColor.x, 4);
						ReadFloats(comp, "endColor", &p.endColor.x, 4);

						// 回転の速さとばらつき
						ReadFloats(comp, "angularVelocity", &p.angularVelocity.x, 3);
						ReadFloats(comp, "angularVelocityVariance", &p.angularVelocityVariance.x, 3);

						// テクスチャ・シェーダー・ビルボード・加算合成・UV アニメーション
						if (comp.contains("texturePath"))
							p.texturePath = comp["texturePath"].get<std::string>();
						if (comp.contains("shaderName"))
							p.shaderName = comp["shaderName"].get<std::string>();
						if (comp.contains("useBillboard"))
							p.useBillboard = comp["useBillboard"].get<bool>();
						if (comp.contains("isAdditive"))
							p.isAdditive = comp["isAdditive"].get<bool>();
						if (comp.contains("useUvAnim"))
							p.useUvAnim = comp["useUvAnim"].get<bool>();
						if (comp.contains("uvAnimCols"))
							p.uvAnimCols = comp["uvAnimCols"].get<int>();
						if (comp.contains("uvAnimRows"))
							p.uvAnimRows = comp["uvAnimRows"].get<int>();
						if (comp.contains("uvAnimFps"))
							p.uvAnimFps = comp["uvAnimFps"].get<float>();

						c.isInitialized = false; // 読み込んだ設定で必ず初期化し直す
						                         // UI: 配置・画像・文字・ボタン
					} else if (type == "RectTransform") {
						auto& c = reg.get_or_emplace<RectTransformComponent>(entity);
						// 位置・大きさ・基準点・回転の中心・回転
						c.enabled = en;
						ReadFloats(comp, "pos", &c.pos.x, 2);
						ReadFloats(comp, "size", &c.size.x, 2);
						ReadFloats(comp, "anchor", &c.anchor.x, 2);
						ReadFloats(comp, "pivot", &c.pivot.x, 2);
						c.rotation = comp.value("rotation", 0.0f);
						// 画像: テクスチャ・色・重なり順・9 分割の境界
					} else if (type == "UIImage") {
						auto& c = reg.get_or_emplace<UIImageComponent>(entity);
						c.enabled = en;
						c.texturePath = comp.value("texturePath", "");
						ReadFloats(comp, "color", &c.color.x, 4);
						c.layer = comp.value("layer", 0);
						c.is9Slice = comp.value("is9Slice", false);
						c.borderTop = comp.value("borderTop", 10.0f);
						c.borderBottom = comp.value("borderBottom", 10.0f);
						c.borderLeft = comp.value("borderLeft", 10.0f);
						c.borderRight = comp.value("borderRight", 10.0f);
						// UI のテクスチャは色が変わらないよう sRGB 変換をせずに読み込む
						if (!c.texturePath.empty())
							c.textureHandle = Engine::Renderer::GetInstance()->LoadTexture2D(c.texturePath, false);
						// 文字: 内容・大きさ・フォント・色
					} else if (type == "UIText") {
						auto& c = reg.get_or_emplace<UITextComponent>(entity);
						c.enabled = en;
						c.text = comp.value("text", "");
						c.fontSize = comp.value("fontSize", 24.0f);
						c.fontPath = comp.value("fontPath", "C:\\Windows\\Fonts\\msgothic.ttc");
						ReadFloats(comp, "color", &c.color.x, 4);
						// ボタン: 通常・乗ったとき・押したときの色、押したときの処理名、当たり範囲
					} else if (type == "UIButton") {
						auto& c = reg.get_or_emplace<UIButtonComponent>(entity);
						c.enabled = en;
						ReadFloats(comp, "normalColor", &c.normalColor.x, 4);
						ReadFloats(comp, "hoverColor", &c.hoverColor.x, 4);
						ReadFloats(comp, "pressedColor", &c.pressedColor.x, 4);
						c.onClickCallback = comp.value("onClickCallback", "");
						ReadFloats(comp, "hitboxOffset", &c.hitboxOffset.x, 2);
						ReadFloats(comp, "hitboxScale", &c.hitboxScale.x, 2);
						// 音を聞く位置
					} else if (type == "AudioListener") {
						reg.get_or_emplace<AudioListenerComponent>(entity).enabled = en;
						// モーション (キーフレームアニメーション): クリップごとのキーフレーム
					} else if (
					    type == "Motion") { // モーション (キーフレームアニメーション): クリップごとのキーフレーム
					} else if (type == "Motion") {
						auto& c = reg.get_or_emplace<MotionComponent>(entity);
						c.enabled = en;
						if (comp.contains("clips") && comp["clips"].is_object()) {
							// クリップを読み込み直す
							c.clips.clear();
							for (auto& [name, clipJ] : comp["clips"].items()) {
								// クリップの名前・長さ・ループ
								MotionComponent::MotionClip clip;
								clip.name = name;
								clip.totalDuration = clipJ.value("totalDuration", 1.0f);
								clip.loop = clipJ.value("loop", false);
								if (clipJ.contains("keyframes") && clipJ["keyframes"].is_array()) {
									// キーフレームの時刻・位置・回転・大きさ
									for (auto& kf : clipJ["keyframes"]) {
										MotionComponent::Keyframe k;
										k.time = kf.value("time", 0.0f);
										ReadFloats(kf, "translate", &k.translate.x, 3);
										ReadFloats(kf, "rotate", &k.rotate.x, 3);
										ReadFloats(kf, "scale", &k.scale.x, 3);
										clip.keyframes.push_back(k);
									}
								}
								// 名前で登録する
								c.clips[name] = clip;
							}
						} else if (comp.contains("keyframes")) {
							// 旧形式 (クリップ1つだけの書式) との互換
							MotionComponent::MotionClip clip;
							// Default という名前のクリップにする
							clip.name = "Default";
							clip.totalDuration = comp.value("totalDuration", 1.0f);
							clip.loop = comp.value("loop", true);
							// キーフレームを読み込む
							for (auto& kf : comp["keyframes"]) {
								MotionComponent::Keyframe k;
								k.time = kf.value("time", 0.0f);
								ReadFloats(kf, "translate", &k.translate.x, 3);
								ReadFloats(kf, "rotate", &k.rotate.x, 3);
								ReadFloats(kf, "scale", &k.scale.x, 3);
								clip.keyframes.push_back(k);
							}
							c.clips["Default"] = clip;
						}
						// 再生するクリップ
						c.activeClip = comp.value("activeClip", "Default");
					}
					// この要素だけ読み飛ばし、警告を出して次へ進む
				} catch (const std::exception& e) {
					EditorUI::LogWarning(
					    "Skipped broken component '" + type + "' on '" + ReadName(obj) + "': " + e.what());
				}
			}
		}
	}
}

} // namespace Game
