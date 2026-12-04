// GameData.h
// ゲームのデータ (調整値・表・文章) を Resources/Data の JSON から読み込むための共通の窓口。
// コードに数値や文章を直接書かず、JSON を書き換えるだけで調整できるようにする。
#pragma once
#include "../../Engine/ThirdParty/nlohmann/json.hpp"
#include <array>
#include <fstream>
#include <map>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>

namespace Game::Data {

// データファイルの置き場所 (作業ディレクトリ = プロジェクトのルート、またはリリースの実行ファイルの隣)
inline constexpr const char* Folder = "Resources/Data/";

// JSON を読み込んで返す。同じファイルは 1 回だけ読み、以後は使い回す。
// ロード画面のスレッドからも呼ばれるので、読み込みは排他制御する。
// ファイルが無い・壊れているときは、どのファイルかが分かる例外を投げる
const nlohmann::json& Load(const std::string& name);

// JSON の中の文字列を "区切り.項目" の形の名前で取り出す (例: Text("ui_text.json", "title.start"))。
// 見つけた文字列は覚えておくので、毎フレーム呼んでもファイルは読み直さない
const std::string& Text(const std::string& name, const std::string& key);

// 必須の項目を取り出す (無ければどのファイルのどの項目かが分かる例外を投げる)
const nlohmann::json& Require(const nlohmann::json& object, const char* key, const std::string& where);

// 数値の配列を std::array に読み込む (要素数が合わなければ例外)
template<class T, size_t N> inline std::array<T, N> ReadArray(const nlohmann::json& values, const std::string& where) {
	if (!values.is_array() || values.size() != N)
		throw std::runtime_error("Game data expects " + std::to_string(N) + " values in " + where);
	std::array<T, N> out{};
	for (size_t i = 0; i < N; ++i)
		out[i] = values[i].get<T>();
	return out;
}

// 文字列の一覧を読み込む
std::vector<std::string> ReadStrings(const nlohmann::json& values);

} // namespace Game::Data
