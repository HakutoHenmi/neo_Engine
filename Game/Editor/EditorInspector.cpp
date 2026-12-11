// EditorInspector.cpp
// Inspector ウィンドウ: 名前・トランスフォーム・各コンポーネントの編集欄、Add Component、
// アセットのパスの入力欄 (Project からのドラッグ&ドロップと一覧からの選択)。
#include "EditorInspectorShared.h"

namespace Game {

using namespace EditorInternal;

// フォルダ以下から指定拡張子のファイルを探し、Resources/ からの相対パスで返す
std::vector<std::string> EditorUI::GetAssetsInDir(const std::string& root, const std::vector<std::string>& extensions) {
	std::vector<std::string> assets;
	// プロジェクトのルートを基準にした絶対パス (フォルダーで無ければ空)
	std::string absRoot = GetUnifiedProjectPath(root);
	std::error_code ec;
	if (!fs::is_directory(Engine::PathUtils::FromUTF8(absRoot), ec))
		return assets;

	// アクセスできないフォルダや日本語のファイル名があっても例外で落ちないよう error_code 版を使う
	fs::recursive_directory_iterator it(
	    Engine::PathUtils::FromUTF8(absRoot), fs::directory_options::skip_permission_denied, ec);
	for (; !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
		// ファイルだけを調べる
		const auto& entry = *it;
		std::error_code fileError;
		if (entry.is_regular_file(fileError)) {
			// 拡張子 (小文字)
			std::string ext = ToLower(Engine::PathUtils::ToUTF8(entry.path().extension().wstring()));

			// 探している拡張子か
			bool match = false;
			for (const auto& targetExt : extensions) {
				if (ext == targetExt) {
					match = true;
					break;
				}
			}

			if (match) {
				// UTF-8 のパスにして、区切りを / にそろえる
				std::string path = Engine::PathUtils::ToUTF8(entry.path().wstring());
				std::replace(path.begin(), path.end(), '\\', '/');

				// 保存の形をそろえるため Resources/ からの相対パスにする
				size_t pos = path.find("/Resources/");
				if (pos != std::string::npos) {
					path = path.substr(pos + 1); // 先頭のスラッシュを除く
				} else {
					pos = path.find("Resources/");
					if (pos != std::string::npos)
						path = path.substr(pos);
				}
				assets.push_back(path);
			}
		}
	}
	return assets;
}

// アセットのパス入力欄 (直接入力・Project からのドラッグ&ドロップ・一覧からの選択)
bool EditorUI::AssetField(const char* label, std::string& path, const std::vector<std::string>& extensions) {
	// 変更されたか / 欄ごとに ID を分ける
	bool modified = false;
	ImGui::PushID(label);

	// 入力欄の文字
	char buf[512];
	CopyToBuffer(buf, path);

	// 右の ... ボタンの分だけ欄を狭くする
	float buttonSize = ImGui::GetFrameHeight();
	ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - buttonSize - ImGui::GetStyle().ItemSpacing.x);

	// 直接入力
	if (ImGui::InputText(label, buf, sizeof(buf))) {
		path = buf;
		modified = true;
	}

	// ドラッグ&ドロップ
	if (ImGui::BeginDragDropTarget()) {
		if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("PROJECT_ASSET")) {
			// 落とされたパスと拡張子
			std::string droppedPath = (const char*)payload->Data;
			std::replace(droppedPath.begin(), droppedPath.end(), '\\', '/');

			std::string ext = ToLower(
			    Engine::PathUtils::ToUTF8(fs::path(Engine::PathUtils::FromUTF8(droppedPath)).extension().wstring()));

			// 受け付ける拡張子なら反映する
			bool valid = false;
			for (const auto& e : extensions) {
				if (ext == e) {
					valid = true;
					break;
				}
			}

			if (valid) {
				path = droppedPath;
				modified = true;
			}
		}
		ImGui::EndDragDropTarget();
	}

	ImGui::SameLine();
	// ... ボタンで一覧を開く
	if (ImGui::Button("...")) {
		ImGui::OpenPopup("AssetDropdown");
	}

	if (ImGui::BeginPopup("AssetDropdown")) {
		// 一覧は開いたときに作り直す
		static std::vector<std::string> assetList;
		if (ImGui::IsWindowAppearing()) {
			assetList = GetAssetsInDir("Resources", extensions);
		}

		// (None) で空にする
		if (ImGui::Selectable("(None)", path.empty())) {
			path = "";
			modified = true;
		}

		// 一覧から選ぶ
		for (const auto& a : assetList) {
			if (ImGui::Selectable(a.c_str(), path == a)) {
				path = a;
				modified = true;
			}
		}
		ImGui::EndPopup();
	}

	ImGui::PopID();
	return modified;
}

// Add Component の項目 (カテゴリ・表示名・持っているかの判定・追加する関数)
namespace {
// インスペクタの「コンポーネントを追加」に出す項目 (分類・名前・持っているか・追加する関数)
struct ComponentEntry {
	const char* category;
	const char* name;
	bool (*has)(SceneComponents&, entt::entity);
	void (*add)(SceneComponents&, entt::entity);
};
// 持っているか / 追加する (共通の関数)
template<class T> bool HasComponent(SceneComponents& r, entt::entity e) {
	return r.all_of<T>(e);
}
template<class T> void AddComponent(SceneComponents& r, entt::entity e) {
	std::ignore = r.get_or_emplace<T>(e);
}

// GPU メッシュコライダーを追加する (描画用のメッシュがあればそれを判定にも使う)
void AddGpuMeshCollider(SceneComponents& r, entt::entity e) {
	auto& gmc = r.get_or_emplace<GpuMeshColliderComponent>(e);
	if (auto* mr = r.try_get<MeshRendererComponent>(e)) {
		gmc.meshPath = mr->modelPath;
		gmc.meshHandle = mr->modelHandle;
	}
}

const ComponentEntry kComponentEntries[] = {
    // 描画: メッシュ・アニメーター・モーション
    {"Rendering", "Mesh Renderer", &HasComponent<MeshRendererComponent>, &AddComponent<MeshRendererComponent>},
    {"Rendering", "Animator", &HasComponent<AnimatorComponent>, &AddComponent<AnimatorComponent>},
    {"Rendering", "Motion (Keyframes)", &HasComponent<MotionComponent>, &AddComponent<MotionComponent>},
    // エフェクト: パーティクル・流体・川
    {"Effects", "Particle Emitter", &HasComponent<ParticleEmitterComponent>, &AddComponent<ParticleEmitterComponent>},
    {"Effects", "Fluid Emitter", &HasComponent<FluidEmitterComponent>, &AddComponent<FluidEmitterComponent>},
    {"Effects", "River", &HasComponent<RiverComponent>, &AddComponent<RiverComponent>},
    // 物理: 箱・剛体・GPU メッシュ
    {"Physics", "Box Collider", &HasComponent<BoxColliderComponent>, &AddComponent<BoxColliderComponent>},
    {"Physics", "Rigidbody", &HasComponent<RigidbodyComponent>, &AddComponent<RigidbodyComponent>},
    {"Physics", "GPU Mesh Collider", &HasComponent<GpuMeshColliderComponent>, &AddGpuMeshCollider},
    // ライト
    {"Lighting", "Directional Light", &HasComponent<DirectionalLightComponent>,
     &AddComponent<DirectionalLightComponent>},
    {"Lighting", "Point Light", &HasComponent<PointLightComponent>, &AddComponent<PointLightComponent>},
    {"Lighting", "Spot Light", &HasComponent<SpotLightComponent>, &AddComponent<SpotLightComponent>},
    // 音
    {"Audio", "Audio Source", &HasComponent<AudioSourceComponent>, &AddComponent<AudioSourceComponent>},
    {"Audio", "Audio Listener", &HasComponent<AudioListenerComponent>, &AddComponent<AudioListenerComponent>},
    // UI
    {"UI", "Rect Transform", &HasComponent<RectTransformComponent>, &AddComponent<RectTransformComponent>},
    {"UI", "UI Image", &HasComponent<UIImageComponent>, &AddComponent<UIImageComponent>},
    {"UI", "UI Text", &HasComponent<UITextComponent>, &AddComponent<UITextComponent>},
    {"UI", "UI Button", &HasComponent<UIButtonComponent>, &AddComponent<UIButtonComponent>},
    // スクリプト・変数・タグ・体力
    {"Scripting", "Script", &HasComponent<ScriptComponent>, &AddComponent<ScriptComponent>},
    {"Scripting", "Variables", &HasComponent<VariableComponent>, &AddComponent<VariableComponent>},
    {"Scripting", "Tag", &HasComponent<TagComponent>, &AddComponent<TagComponent>},
    {"Scripting", "Health", &HasComponent<HealthComponent>, &AddComponent<HealthComponent>},
};
} // namespace

// Unity と同じく検索欄付きの Add Component。検索中はカテゴリを畳まず一覧にする
void EditorUI::DrawAddComponentButton(SceneComponents& registry, entt::entity entity, bool playing) {
	// 検索文字
	static char search[64] = "";
	// ボタンの幅 (最大 260) と中央寄せ
	const float width = (std::min)(ImGui::GetContentRegionAvail().x, 260.0f);
	ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (std::max)(0.0f, (ImGui::GetContentRegionAvail().x - width) * 0.5f));
	ImGui::BeginDisabled(playing);
	// 押したら検索を空にして一覧を開く (PLAY 中は押せない)
	if (ImGui::Button("Add Component", ImVec2(width, 0))) {
		search[0] = '\0';
		ImGui::OpenPopup("AddComp");
	}
	ImGui::EndDisabled();
	if (playing && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
		ImGui::SetTooltip("Stop play mode to add components");
	// 一覧が開いていなければ終わる
	if (!ImGui::BeginPopup("AddComp"))
		return;
	// 開いたときは検索欄に入力できるようにする
	if (ImGui::IsWindowAppearing())
		ImGui::SetKeyboardFocusHere();
	ImGui::SetNextItemWidth(240.0f);
	ImGui::InputTextWithHint("##ComponentSearch", "Search...", search, sizeof(search));
	ImGui::Separator();
	// 小文字で比べる
	const std::string needle = ToLower(search);
	// 1 項目: 持っていればチェック付きで押せない、押したら追加して閉じる
	auto drawEntry = [&](const ComponentEntry& entry) {
		const bool has = entry.has(registry, entity);
		if (ImGui::MenuItem(entry.name, nullptr, has, !has)) {
			entry.add(registry, entity);
			ImGui::CloseCurrentPopup();
		}
	};
	// 検索中: 名前に含むものだけを一列に並べる
	if (!needle.empty()) {
		int shown = 0;
		for (const auto& entry : kComponentEntries) {
			if (ToLower(entry.name).find(needle) == std::string::npos)
				continue;
			drawEntry(entry);
			++shown;
		}
		if (shown == 0)
			ImGui::TextDisabled("No component matches");
	} else {
		// 検索していないとき: カテゴリごとのサブメニューに分ける
		const char* current = nullptr;
		bool open = false;
		for (const auto& entry : kComponentEntries) {
			if (!current || std::string(current) != entry.category) {
				if (open)
					ImGui::EndMenu();
				current = entry.category;
				open = ImGui::BeginMenu(entry.category);
			}
			if (open)
				drawEntry(entry);
		}
		if (open)
			ImGui::EndMenu();
	}
	ImGui::EndPopup();
}

} // namespace Game
