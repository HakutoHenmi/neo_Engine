// Collection.h
// 図鑑: 飲みこんだ物の種類と数。項目は Resources/Data/collection.json、集めた数は保存の記録
// (%LOCALAPPDATA%/LiquidTime/slime-lab-v1.json の "collection") に書く。
// 結果画面の「おなかの中」とタイトルの「ずかん」が同じ記録を読む。
#pragma once
#include "GameData.h"
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>
#include <Windows.h>

namespace Game::Collection {

// 図鑑の 1 項目。image は画像の名前 (Resources/Textures/UI/Collection/<image>.png)、model は 3D で見せるモデル
// stand は寝かせて作ったモデル (上の面が表、先が +z) を、3D で見せるとき起こして表をこちらへ向ける印 (将棋の駒)
// bundle は戦闘フェーズで何個をまとめて 1 回分にするか (小さい物。省略は 1)
// action は戦闘フェーズの能力 (DevourBattleRules.h の BattleActionOf。省略は battle の分類の動き)
// battle は戦闘フェーズでの使い道 (throw / ride / smash / guard / heal / building。省略は throw)
struct Entry {
	std::string id, name, text, image, model, battle = "throw", action;
	int bundle = 1;
	std::vector<std::string> ids;
	bool stand = false;
};

// 項目の一覧 (図鑑の順)
const std::vector<Entry>& Entries();
// 項目の番号 (無ければ -1)
int IndexOf(const std::string& id);
// 置いた物の名前 (NameComponent) から項目の id を求める。図鑑に無い物は空
std::string KeyOfName(const std::string& name);
inline std::string ImagePath(const Entry& entry, bool silhouette = false) {
	return "Resources/Textures/UI/Collection/" + entry.image + (silhouette ? "_sil.png" : ".png");
}

// 保存の記録の場所 (ScaleUI の LabPath と同じ)
std::filesystem::path SavePath();
// 集めた数 (項目の id → これまでに飲みこんだ数)
using Counts = std::map<std::string, int>;
Counts Load();
// 今回飲みこんだ物を足して保存する。今回はじめて見つけた項目の id を返す
std::vector<std::string> Add(const std::vector<std::string>& eaten);
} // namespace Game::Collection
