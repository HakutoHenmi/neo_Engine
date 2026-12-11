#pragma once
#include <string>
#include <filesystem>
#include <windows.h>
#include <shlobj.h>
#include <knownfolders.h>
#include <algorithm>
#include <vector>
#include <limits>

namespace Engine {

// Resources フォルダや実行ファイルの場所など、パスを求める関数をまとめたクラス
class PathUtils {
public:
	/**
     * @brief Unity's Application.dataPath equivalent. Returns the path to the "Resources" folder.
     * @return Absolute path in UTF-8.
     */
	static std::string GetAssetsPath();

	/**
     * @brief Unity's Application.streamingAssetsPath equivalent. 
     * @return Absolute path in UTF-8.
     */
	static std::string GetStreamingAssetsPath();

	/**
     * @brief Unity's Application.persistentDataPath equivalent.
	 * Returns %LOCALAPPDATA%/neo_Engine.
     * @return Absolute path in UTF-8.
     */
	static std::string GetPersistentDataPath();

	/**
     * @brief Path from either absolute or relative (from root) path.
     * Relative paths use '/' separators; absolute paths are preserved.
     * @param relPath Path string (UTF-8).
     * @return Absolute path in UTF-8.
     */
	static std::string GetUnifiedPath(const std::string& relPath);

	static std::wstring GetUnifiedPathW(const std::wstring& relPath);

	// --- 便利関数: UTF-8 <-> ワイド文字列 ---

	static std::string ToUTF8(const std::wstring& wstr);

	static std::wstring FromUTF8(const std::string& str);

	// 古いコードとの互換用 (非推奨: GetAssetsPath か GetUnifiedPath を使う)
	static std::string GetRootPath() {
		return ToUTF8(GetRootPathInternal().wstring());
	}

private:
	static bool HasProjectFile(const std::filesystem::path& dir);

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 6262)
#endif
	static std::filesystem::path GetRootPathInternal();
#ifdef _MSC_VER
#pragma warning(pop)
#endif
};

} // namespace Engine
