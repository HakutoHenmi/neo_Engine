// EditorSceneFiles.cpp
// シーンの書き出し (JSON) と、ファイル・メモリへの保存と読み込み。
#include "EditorInternal.h"

namespace Game {

using namespace EditorInternal;

// JSON への書き出し
// 文字列を JSON 用にエスケープする (引用符・バックスラッシュ・制御文字)
static std::string EscapeJson(const std::string& s) {
	// 結果の文字列
	std::string o;
	for (char c : s) {
		switch (c) {
		case '"':
			o += "\\\"";
			break;
		case '\\':
			o += "\\\\";
			break;
		case '\b':
			o += "\\b";
			break;
		case '\f':
			o += "\\f";
			break;
		case '\n':
			o += "\\n";
			break;
		case '\r':
			o += "\\r";
			break;
		case '\t':
			o += "\\t";
			break;
		default:
			// その他の制御文字は \u で書く
			if (static_cast<unsigned char>(c) < 32) {
				char buf[8];
				sprintf_s(buf, "\\u%04x", static_cast<int>(c));
				o += buf;
			} else {
				o += c;
			}
		}
	}
	return o;
}

// 1つのエンティティを JSON の文字列にする (ID・親 ID・名前・ロック・トランスフォーム・各コンポーネント)
std::string EditorInternal::SerializeEntity(SceneComponents& registry, entt::entity entity) {
	// 書き込み先
	std::stringstream ss;
	ss << "    {\n";
	uint32_t id = static_cast<uint32_t>(entt::to_entity(entity)); // バージョン情報を除いた番号だけを ID として保存する
	ss << "      \"id\": " << id << ",\n";

	// 親の ID (親がいなければ null)
	uint32_t parentId = static_cast<uint32_t>(entt::null);
	if (auto* hc = registry.try_get<HierarchyComponent>(entity)) {
		if (registry.valid(hc->parentId)) {
			parentId = static_cast<uint32_t>(entt::to_entity(hc->parentId));
		}
	}
	ss << "      \"parentId\": " << parentId << ",\n";

	// 名前 (無ければ Object)
	std::string name = "Object";
	if (auto* nc = registry.try_get<NameComponent>(entity))
		name = nc->name;
	ss << "      \"name\": \"" << EscapeJson(name) << "\",\n";

	// Hierarchy でのロック
	bool locked = false;
	if (auto* es = registry.try_get<EditorStateComponent>(entity))
		locked = es->locked;
	ss << "      \"locked\": " << (locked ? "true" : "false") << ",\n";

	// 位置・回転・大きさ
	auto* tc = registry.try_get<TransformComponent>(entity);
	if (tc) {
		ss << "      \"translate\": [" << tc->translate.x << ", " << tc->translate.y << ", " << tc->translate.z
		   << "],\n";
		ss << "      \"rotate\": [" << tc->rotate.x << ", " << tc->rotate.y << ", " << tc->rotate.z << "],\n";
		ss << "      \"scale\": [" << tc->scale.x << ", " << tc->scale.y << ", " << tc->scale.z << "],\n";
	} else {
		ss << "      \"translate\": [0,0,0], \"rotate\": [0,0,0], \"scale\": [1,1,1],\n";
	}

	// 持っているコンポーネントを順に書き出す
	ss << "      \"components\": [\n";
	// 最初の要素の前にはカンマを付けない
	bool first = true;
	auto addComma = [&]() {
		if (!first)
			ss << ",\n";
		first = false;
	};

	// 見た目: モデル・テクスチャ・シェーダー・色・UV・反射
	if (auto* cp = registry.try_get<MeshRendererComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"MeshRenderer\", \"enabled\": " << (cp->enabled ? "true" : "false")
		   << ", \"modelPath\": \"" << EscapeJson(cp->modelPath) << "\", \"texturePath\": \""
		   << EscapeJson(cp->texturePath) << "\", \"shaderName\": \"" << EscapeJson(cp->shaderName)
		   << "\", \"color\": [" << cp->color.x << "," << cp->color.y << "," << cp->color.z << "," << cp->color.w
		   << "], \"uvTiling\": [" << cp->uvTiling.x << "," << cp->uvTiling.y << "], \"uvOffset\": [" << cp->uvOffset.x
		   << "," << cp->uvOffset.y << "], \"reflectivity\": " << cp->reflectivity
		   << ", \"useCubemap\": " << (cp->useCubemap ? "true" : "false") << "}";
	}
	// 箱の当たり判定
	if (auto* cp = registry.try_get<BoxColliderComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"BoxCollider\", \"enabled\": " << (cp->enabled ? "true" : "false")
		   << ", \"center\": [" << cp->center.x << "," << cp->center.y << "," << cp->center.z << "], \"size\": ["
		   << cp->size.x << "," << cp->size.y << "," << cp->size.z
		   << "], \"isTrigger\": " << (cp->isTrigger ? "true" : "false") << "}";
	}
	// 物理挙動
	if (auto* cp = registry.try_get<RigidbodyComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"Rigidbody\", \"enabled\": " << (cp->enabled ? "true" : "false")
		   << ", \"velocity\": [" << cp->velocity.x << "," << cp->velocity.y << "," << cp->velocity.z
		   << "], \"useGravity\": " << (cp->useGravity ? "true" : "false")
		   << ", \"isKinematic\": " << (cp->isKinematic ? "true" : "false") << "}";
	}
	// 音の発信源
	if (auto* cp = registry.try_get<AudioSourceComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"AudioSource\", \"enabled\": " << (cp->enabled ? "true" : "false")
		   << ", \"soundPath\": \"" << EscapeJson(cp->soundPath) << "\", \"volume\": " << cp->volume
		   << ", \"loop\": " << (cp->loop ? "true" : "false")
		   << ", \"playOnStart\": " << (cp->playOnStart ? "true" : "false") << "}";
	}
	// スクリプトの一覧 (実体があれば今のパラメータを書き出す)
	if (auto* cp = registry.try_get<ScriptComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"Script\", \"enabled\": " << (cp->enabled ? "true" : "false") << ", \"scripts\": [";
		for (size_t i = 0; i < cp->scripts.size(); ++i) {
			auto& entry = cp->scripts[i];
			std::string params = entry.parameterData;
			if (entry.instance)
				params = entry.instance->SerializeParameters();

			// 書き出す内容をログに残す
			char logBuf[2048];
			sprintf_s(
			    logBuf, "[EditorUI] SerializeEntity [Script]: %s, params: %s (instance=%p)\n", entry.scriptPath.c_str(),
			    params.c_str(), entry.instance.get());
			OutputDebugStringA(logBuf);

			// クラス名とパラメータ
			ss << "{\"path\": \"" << EscapeJson(entry.scriptPath) << "\", \"param\": \"" << EscapeJson(params) << "\"}";
			if (i < cp->scripts.size() - 1)
				ss << ", ";
		}
		ss << "]}";
	}
	// ライト (平行光源・点光源・スポットライト)
	if (auto* cp = registry.try_get<DirectionalLightComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"DirectionalLight\", \"enabled\": " << (cp->enabled ? "true" : "false")
		   << ", \"color\": [" << cp->color.x << "," << cp->color.y << "," << cp->color.z
		   << "], \"intensity\": " << cp->intensity << "}";
	}
	if (auto* cp = registry.try_get<PointLightComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"PointLight\", \"enabled\": " << (cp->enabled ? "true" : "false") << ", \"color\": ["
		   << cp->color.x << "," << cp->color.y << "," << cp->color.z << "], \"intensity\": " << cp->intensity
		   << ", \"range\": " << cp->range << "}";
	}
	if (auto* cp = registry.try_get<SpotLightComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"SpotLight\", \"enabled\": " << (cp->enabled ? "true" : "false") << ", \"color\": ["
		   << cp->color.x << "," << cp->color.y << "," << cp->color.z << "], \"intensity\": " << cp->intensity
		   << ", \"range\": " << cp->range << "}";
	}
	// 体力
	if (auto* cp = registry.try_get<HealthComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"Health\", \"enabled\": " << (cp->enabled ? "true" : "false")
		   << ", \"hp\": " << cp->Hp() << ", \"maxHp\": " << cp->MaxHp()
		   << ", \"isDead\": " << (cp->IsDead() ? "true" : "false") << "}";
	}
	// タグ
	if (auto* cp = registry.try_get<TagComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"Tag\", \"enabled\": " << (cp->enabled ? "true" : "false") << ", \"tag\": \""
		   << EscapeJson(TagToString(cp->tag)) << "\"}";
	}
	// 川 (制御点の一覧)
	if (auto* cp = registry.try_get<RiverComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"River\", \"enabled\": " << (cp->enabled ? "true" : "false")
		   << ", \"width\": " << cp->width << ", \"flowSpeed\": " << cp->flowSpeed << ", \"uvScale\": " << cp->uvScale
		   << ", \"texturePath\": \"" << EscapeJson(cp->texturePath) << "\", \"points\": [";
		for (size_t pi = 0; pi < cp->points.size(); ++pi) {
			if (pi > 0)
				ss << ", ";
			ss << "[" << cp->points[pi].x << "," << cp->points[pi].y << "," << cp->points[pi].z << "]";
		}
		ss << "]}";
	}
	// GPU メッシュコライダー
	if (auto* cp = registry.try_get<GpuMeshColliderComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"GpuMeshCollider\", \"enabled\": " << (cp->enabled ? "true" : "false")
		   << ", \"meshPath\": \"" << EscapeJson(cp->meshPath)
		   << "\", \"isTrigger\": " << (cp->isTrigger ? "true" : "false") << "}";
	}
	// アニメーター
	if (auto* cp = registry.try_get<AnimatorComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"Animator\", \"enabled\": " << (cp->enabled ? "true" : "false")
		   << ", \"currentAnimation\": \"" << EscapeJson(cp->currentAnimation) << "\", \"speed\": " << cp->speed
		   << ", \"isPlaying\": " << (cp->isPlaying ? "true" : "false")
		   << ", \"loop\": " << (cp->loop ? "true" : "false") << "}";
	}
	// 汎用の変数 (数値と文字列)
	if (auto* cp = registry.try_get<VariableComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"Variable\", \"enabled\": " << (cp->enabled ? "true" : "false") << ", \"values\": {";
		bool firstVar = true;
		for (auto& [k, v] : cp->values) {
			if (!firstVar)
				ss << ",";
			ss << "\"" << EscapeJson(k) << "\": " << v;
			firstVar = false;
		}
		ss << "}, \"strings\": {";
		firstVar = true;
		for (auto& [k, v] : cp->strings) {
			if (!firstVar)
				ss << ",";
			ss << "\"" << EscapeJson(k) << "\": \"" << EscapeJson(v) << "\"";
			firstVar = false;
		}
		ss << "}}";
	}
	// パーティクルエミッターの設定一式
	if (auto* cp = registry.try_get<ParticleEmitterComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"ParticleEmitter\", \"enabled\": " << (cp->enabled ? "true" : "false")
		   << ", \"assetPath\": \"" << EscapeJson(cp->assetPath) << "\"";

		auto& p = cp->emitter.params;
		ss << ", \"emitRate\": " << p.emitRate << ", \"burstCount\": " << p.burstCount;
		ss << ", \"shape\": " << static_cast<int>(p.shape) << ", \"shapeRadius\": " << p.shapeRadius
		   << ", \"shapeAngle\": " << p.shapeAngle;
		ss << ", \"lifeTime\": " << p.lifeTime << ", \"lifeTimeVariance\": " << p.lifeTimeVariance;
		ss << ", \"startVelocity\": [" << p.startVelocity.x << "," << p.startVelocity.y << "," << p.startVelocity.z
		   << "]";
		ss << ", \"velocityVariance\": [" << p.velocityVariance.x << "," << p.velocityVariance.y << ","
		   << p.velocityVariance.z << "]";
		ss << ", \"acceleration\": [" << p.acceleration.x << "," << p.acceleration.y << "," << p.acceleration.z << "]";
		ss << ", \"damping\": " << p.damping;
		ss << ", \"startSize\": [" << p.startSize.x << "," << p.startSize.y << "," << p.startSize.z << "]";
		ss << ", \"startSizeVariance\": [" << p.startSizeVariance.x << "," << p.startSizeVariance.y << ","
		   << p.startSizeVariance.z << "]";
		ss << ", \"endSize\": [" << p.endSize.x << "," << p.endSize.y << "," << p.endSize.z << "]";
		ss << ", \"endSizeVariance\": [" << p.endSizeVariance.x << "," << p.endSizeVariance.y << ","
		   << p.endSizeVariance.z << "]";
		ss << ", \"startColor\": [" << p.startColor.x << "," << p.startColor.y << "," << p.startColor.z << ","
		   << p.startColor.w << "]";
		ss << ", \"endColor\": [" << p.endColor.x << "," << p.endColor.y << "," << p.endColor.z << "," << p.endColor.w
		   << "]";
		ss << ", \"angularVelocity\": [" << p.angularVelocity.x << "," << p.angularVelocity.y << ","
		   << p.angularVelocity.z << "]";
		ss << ", \"angularVelocityVariance\": [" << p.angularVelocityVariance.x << "," << p.angularVelocityVariance.y
		   << "," << p.angularVelocityVariance.z << "]";
		ss << ", \"texturePath\": \"" << EscapeJson(p.texturePath) << "\"";
		ss << ", \"shaderName\": \"" << EscapeJson(p.shaderName) << "\"";
		ss << ", \"useBillboard\": " << (p.useBillboard ? "true" : "false");
		ss << ", \"isAdditive\": " << (p.isAdditive ? "true" : "false");
		ss << ", \"useUvAnim\": " << (p.useUvAnim ? "true" : "false");
		ss << ", \"uvAnimCols\": " << p.uvAnimCols << ", \"uvAnimRows\": " << p.uvAnimRows
		   << ", \"uvAnimFps\": " << p.uvAnimFps;

		ss << "}";
	}
	// 流体エミッター
	if (auto* fec = registry.try_get<FluidEmitterComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"FluidEmitter\", \"enabled\": " << (fec->enabled ? "true" : "false")
		   << ", \"emitCountPerFrame\": " << fec->emitCountPerFrame
		   << ", \"retainWater\": " << (fec->retainWater ? "true" : "false")
		   << ", \"particleLimit\": " << fec->particleLimit << ", \"color\": [" << fec->color.x << "," << fec->color.y
		   << "," << fec->color.z << "," << fec->color.w << "]"
		   << ", \"velocity\": [" << fec->velocity.x << "," << fec->velocity.y << "," << fec->velocity.z << "]"
		   << ", \"fluidType\": " << fec->fluidType << "}";
	}
	// UI: 配置・画像・文字・ボタン
	if (auto* cp = registry.try_get<RectTransformComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"RectTransform\", \"enabled\": " << (cp->enabled ? "true" : "false")
		   << ", \"pos\": [" << cp->pos.x << "," << cp->pos.y << "], \"size\": [" << cp->size.x << "," << cp->size.y
		   << "], \"anchor\": [" << cp->anchor.x << "," << cp->anchor.y << "], \"pivot\": [" << cp->pivot.x << ","
		   << cp->pivot.y << "], \"rotation\": " << cp->rotation << "}";
	}
	if (auto* cp = registry.try_get<UIImageComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"UIImage\", \"enabled\": " << (cp->enabled ? "true" : "false")
		   << ", \"texturePath\": \"" << EscapeJson(cp->texturePath) << "\", \"color\": [" << cp->color.x << ","
		   << cp->color.y << "," << cp->color.z << "," << cp->color.w << "], \"layer\": " << cp->layer
		   << ", \"is9Slice\": " << (cp->is9Slice ? "true" : "false") << ", \"borderTop\": " << cp->borderTop
		   << ", \"borderBottom\": " << cp->borderBottom << ", \"borderLeft\": " << cp->borderLeft
		   << ", \"borderRight\": " << cp->borderRight << "}";
	}
	if (auto* cp = registry.try_get<UITextComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"UIText\", \"enabled\": " << (cp->enabled ? "true" : "false") << ", \"text\": \""
		   << EscapeJson(cp->text) << "\", \"fontSize\": " << cp->fontSize << ", \"fontPath\": \""
		   << EscapeJson(cp->fontPath) << "\", \"color\": [" << cp->color.x << "," << cp->color.y << "," << cp->color.z
		   << "," << cp->color.w << "]}";
	}
	if (auto* cp = registry.try_get<UIButtonComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"UIButton\", \"enabled\": " << (cp->enabled ? "true" : "false")
		   << ", \"normalColor\": [" << cp->normalColor.x << "," << cp->normalColor.y << "," << cp->normalColor.z << ","
		   << cp->normalColor.w << "], \"hoverColor\": [" << cp->hoverColor.x << "," << cp->hoverColor.y << ","
		   << cp->hoverColor.z << "," << cp->hoverColor.w << "], \"pressedColor\": [" << cp->pressedColor.x << ","
		   << cp->pressedColor.y << "," << cp->pressedColor.z << "," << cp->pressedColor.w
		   << "], \"onClickCallback\": \"" << EscapeJson(cp->onClickCallback) << "\", \"hitboxOffset\": ["
		   << cp->hitboxOffset.x << "," << cp->hitboxOffset.y << "], \"hitboxScale\": [" << cp->hitboxScale.x << ","
		   << cp->hitboxScale.y << "]}";
	}
	// 音を聞く位置
	if (auto* cp = registry.try_get<AudioListenerComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"AudioListener\", \"enabled\": " << (cp->enabled ? "true" : "false") << "}";
	}
	// モーション: クリップごとのキーフレーム
	if (auto* cp = registry.try_get<MotionComponent>(entity)) {
		addComma();
		ss << "        {\"type\": \"Motion\", \"enabled\": " << (cp->enabled ? "true" : "false")
		   << ", \"activeClip\": \"" << EscapeJson(cp->activeClip) << "\", \"clips\": {\n";
		bool firstClip = true;
		for (auto& [clipName, clip] : cp->clips) {
			if (!firstClip)
				ss << ",\n";
			firstClip = false;
			ss << "          \"" << EscapeJson(clipName) << "\": {\"totalDuration\": " << clip.totalDuration
			   << ", \"loop\": " << (clip.loop ? "true" : "false") << ", \"keyframes\": [\n";
			for (size_t i = 0; i < clip.keyframes.size(); ++i) {
				auto& kf = clip.keyframes[i];
				ss << "            {\"time\": " << kf.time << ", \"translate\": [" << kf.translate.x << ","
				   << kf.translate.y << "," << kf.translate.z << "], \"rotate\": [" << kf.rotate.x << "," << kf.rotate.y
				   << "," << kf.rotate.z << "], \"scale\": [" << kf.scale.x << "," << kf.scale.y << "," << kf.scale.z
				   << "]}";
				if (i < clip.keyframes.size() - 1)
					ss << ",\n";
			}
			ss << "\n          ]}";
		}
		ss << "\n        }}";
	}

	// 配列とオブジェクトを閉じる
	ss << "\n      ]\n";
	ss << "    }";
	return ss.str();
}

// シーン全体を JSON の文字列にする (描画設定と全エンティティ)
std::string EditorUI::SaveToMemory(GameScene* scene) {
	// シーンが無ければ空
	if (!scene)
		return "";
	std::stringstream ss;
	// 描画の設定 (ポストエフェクトの有無・環境光・周辺減光・ノイズ)
	ss << "{\n  \"settings\": {\n";
	auto* r = Engine::Renderer::GetInstance();
	auto pp = r->GetPostProcessParams();
	ss << "    \"postProcessEnabled\": " << (r->GetPostProcessEnabled() ? "true" : "false") << ",\n";
	auto ambient = r->GetLightCB().ambientColor;
	ss << "    \"ambientColor\": [" << ambient.x << ", " << ambient.y << ", " << ambient.z << "],\n";
	ss << "    \"vignette\": " << pp.vignette << ",\n";
	ss << "    \"noiseStrength\": " << pp.noiseStrength << "\n";
	ss << "  },\n";
	// エンティティの一覧
	ss << "  \"objects\": [\n";

	// 名前を持つエンティティを集めて、順に書き出す
	auto& registry = scene->GetComponents();
	auto view = registry.view<NameComponent>();
	std::vector<entt::entity> sortedEntities;
	view.each([&](entt::entity e, const NameComponent&) { sortedEntities.push_back(e); });
	for (size_t i = 0; i < sortedEntities.size(); ++i) {
		if (i > 0)
			ss << ",\n";
		ss << SerializeEntity(registry, sortedEntities[i]);
	}
	// 閉じる
	ss << "\n  ]\n}\n";
	return ss.str();
}

// シーンをファイルに保存する (パスを省略すると現在のシーンファイル)
void EditorUI::SaveScene(GameScene* scene, const std::string& path) {
	// シーンが無ければ何もしない
	if (!scene)
		return;
	// PLAY 中は保存しない (実行中に作られた物まで保存されるため)
	if (scene->GetIsPlaying()) {
		LogWarning("Stop play mode before saving the scene (runtime objects would be saved).");
		return;
	}
	// 保存先 (指定があれば現在のシーンファイルも変える)
	std::string targetPath = path;
	if (targetPath.empty())
		targetPath = currentScenePath.empty() ? Data::MainStagePath() : currentScenePath;
	else
		currentScenePath = targetPath;

	// プロジェクトのルートを基準にした絶対パス
	std::string absPath = GetUnifiedProjectPath(targetPath);
	OutputDebugStringA(("[EditorUI] Saving scene to: " + absPath + "\n").c_str());

	// シーンを JSON の文字列にする
	std::string content = SaveToMemory(scene);
	if (content.empty()) {
		LogError("Save failed: empty content");
		return;
	}

	// 上書きで開いて書き込む
	std::ofstream f(Engine::PathUtils::FromUTF8(absPath), std::ios::out | std::ios::trunc);
	if (!f.is_open()) {
		LogError("Save failed (cannot open): " + absPath);
		return;
	}
	f << content;
	f.flush(); // 確実にディスクへ書き出す
	// 書き込みに失敗したらエラーを出す
	if (f.bad() || f.fail()) {
		LogError("Save failed (write error): " + absPath);
		f.close();
		return;
	}
	f.close();
	Log("Scene saved: " + absPath);
}

// シーンファイルを読み込む (append が true なら今のシーンに追加する)
static void LoadSceneInternal(GameScene* scene, const std::string& path, bool append) {
	// シーンが無ければ何もしない
	if (!scene)
		return;
	// プロジェクトのルートを基準にした絶対パス
	std::string absPath = EditorUI::GetUnifiedProjectPath(path);
	OutputDebugStringA(("[EditorUI] LoadSceneInternal: " + absPath + "\n").c_str());

	// 開けなければ、指定されたパスのままでもう一度試す
	std::ifstream f(Engine::PathUtils::FromUTF8(absPath));
	if (!f.is_open()) {
		absPath = path;
		f.open(Engine::PathUtils::FromUTF8(absPath));
		if (!f.is_open()) {
			// それでも開けなければエラーを出す
			EditorUI::LogError("Load failed: " + absPath);
			MessageBoxA(NULL, ("Failed to open scene file:\n" + absPath).c_str(), "Load Error", MB_OK | MB_ICONERROR);
			return;
		}
	}
	json j;
	try {
		// JSON を読み込み、シーンを復元する
		f >> j;
		RestoreSceneFromJson(scene, j, append);
		EditorUI::Log((append ? "Scene appended: " : "Scene loaded: ") + absPath);
	} catch (const std::exception& e) {
		// 読み込みに失敗したらエラーを出す
		std::string msg = "JSON Parse Error in " + absPath + ": " + std::string(e.what());
		EditorUI::LogError(msg);
		MessageBoxA(NULL, msg.c_str(), "JSON Error", MB_OK | MB_ICONERROR);
	}
}

// PLAY のスナップショットはこのレンダラーのセッション中だけ有効。手続き生成の街のメッシュや
// デモの形状には素材のパスが無いので、その GPU リソースのハンドルも保持する。
std::string EditorUI::SavePlaySnapshot(GameScene* scene) {
	auto j = json::parse(SaveToMemory(scene));
	auto& reg = scene->GetComponents();
	for (auto& obj : j["objects"]) {
		auto e = entt::entity(obj["id"].get<uint32_t>());
		if (auto* mesh = reg.try_get<MeshRendererComponent>(e))
			obj["_playMesh"] = {
			    {"model", mesh->modelHandle}, {"texture", mesh->textureHandle}, {"extra", mesh->extraTextureHandles}};
	}
	return j.dump();
}

// シーンを開く / シーンを追加で読み込む
void EditorUI::LoadScene(GameScene* scene, const std::string& path) {
	// 保存先を覚えてから読み込む
	currentScenePath = path;
	(void)LoadSceneInternal(scene, path, false);
}
void EditorUI::AddScene(GameScene* scene, const std::string& path) {
	(void)LoadSceneInternal(scene, path, true);
}

// 文字列からシーンを復元する (PLAY 停止時の巻き戻しに使う)
void EditorUI::LoadFromMemory(GameScene* scene, const std::string& data) {
	// シーンが無ければ何もしない
	if (!scene)
		return;
	json j;
	OutputDebugStringA(("[EditorUI] LoadFromMemory: data size = " + std::to_string(data.size()) + "\n").c_str());
	try {
		// JSON を読み込み、今のシーンを置き換える
		j = json::parse(data);
		const auto entities = RestoreSceneFromJson(scene, j, false);
		auto& reg = scene->GetComponents();
		for (size_t i = 0; i < entities.size(); ++i) {
			if (!reg.valid(entities[i]) || !j["objects"][i].contains("_playMesh"))
				continue;
			auto* mesh = reg.try_get<MeshRendererComponent>(entities[i]);
			if (!mesh)
				continue;
			const auto& resources = j["objects"][i]["_playMesh"];
			mesh->modelHandle = resources["model"].get<uint32_t>();
			mesh->textureHandle = resources["texture"].get<uint32_t>();
			mesh->extraTextureHandles = resources["extra"].get<std::vector<uint32_t>>();
		}
	} catch (const std::exception& e) {
		LogError("Failed to restore memory snapshot: " + std::string(e.what()));
	}
}
// プレハブを読み込んで配置する ("objects" 形式・"prefab" キー・単一エンティティのどれでも可)
std::vector<entt::entity> EditorUI::LoadPrefab(GameScene* scene, const std::string& path) {
	// シーンが無ければ何もしない
	if (!scene)
		return {};
	// プロジェクトのルートを基準にした絶対パス (開けなければ指定のまま)
	std::string absPath = GetUnifiedProjectPath(path);
	std::ifstream f(Engine::PathUtils::FromUTF8(absPath));
	if (!f.is_open()) {
		absPath = path;
		f.open(Engine::PathUtils::FromUTF8(absPath));
		if (!f.is_open()) {
			LogError("Prefab load failed: " + absPath);
			return {};
		}
	}
	json j;
	// JSON を読み込む
	try {
		f >> j;
	} catch (...) {
		LogError("Prefab JSON error: " + path);
		return {};
	}

	// 作ったエンティティ
	std::vector<entt::entity> createdEntities;
	try {
		if (j.contains("objects") && j["objects"].is_array()) {
			createdEntities = RestoreSceneFromJson(scene, j, true); // 追加で読み込む
		} else {
			// "prefab" ルートキー、または単一エンティティのプレハブ
			// objects 配列に包んでから読み込む
			json wrapper = json::object();
			wrapper["objects"] = json::array();
			wrapper["objects"].push_back(j.contains("prefab") ? j["prefab"] : j);
			createdEntities = RestoreSceneFromJson(scene, wrapper, true);
		}
	} catch (const std::exception& e) {
		LogError("Prefab restore error: " + path + ": " + e.what());
	}
	// 復元に失敗したオブジェクトの穴 (entt::null) は呼び出し側に返さない
	createdEntities.erase(
	    std::remove(createdEntities.begin(), createdEntities.end(), entt::entity{entt::null}), createdEntities.end());

	// 結果をログに残す
	if (createdEntities.empty()) {
		LogError("Prefab created no entities: " + absPath);
	} else {
		Log("Prefab loaded: " + absPath + " (" + std::to_string(createdEntities.size()) + " entities)");
	}
	return createdEntities;
}

// プロジェクトのルートを基準にした絶対パスへ変換する (絶対パスはそのまま)
std::string EditorUI::GetUnifiedProjectPath(const std::string& path) {
	// 空なら空
	if (path.empty())
		return "";
	// UTF-8 の文字列を直接 fs::path に渡すと Windows で文字化けするので FromUTF8 を通す
	if (std::filesystem::path(Engine::PathUtils::FromUTF8(path)).is_absolute())
		return path;

	// プロジェクトのルート
	std::string root = Engine::PathUtils::GetRootPath();
	std::filesystem::path combined =
	    std::filesystem::path(Engine::PathUtils::FromUTF8(root)) / Engine::PathUtils::FromUTF8(path);
	// UTF-8 に戻し、区切りを / にそろえる
	std::string res = Engine::PathUtils::ToUTF8(combined.wstring());
	std::replace(res.begin(), res.end(), '\\', '/');
	return res;
}

} // namespace Game
