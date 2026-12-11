// RoomStageData.h
// ステージ 1「ぼくの部屋」の配置と照明のデータ (Resources/Data/room_stage.json)。エンジンに依存しない。
// 家具・1 つずつ置く小物・転がったみかん・床の間の置物・明かりの値をコードから追い出し、JSON を書き換えるだけで調整できるようにした。
// 並べ方そのもの (本の壁・ドミノの道・積み木の山・散らかし方) は手順なのでコードに残す。
#pragma once
#include "CityStageRules.h"
#include <array>
#include <string>
#include <vector>

namespace Game::Chrono {

// 1 つずつ置く物の高さの決め方
enum class RoomPropOn {
	Floor, // 書いた高さのまま
	Top,   // その場所の一番上の面 (ベッドの上など)
	Desk,  // 机の天板の高さ
};

// 1 つずつ置く物 (yaw と tilt はラジアン、fill は吸収できる割合、mult は実寸に対する倍率)
struct RoomProp {
	std::string id;
	Vec at;
	float yaw = 0, fill = 0, mult = 1, tilt = 0;
	std::string tint = "plain";
	RoomPropOn on = RoomPropOn::Floor;
};

// 点光源
struct RoomLight {
	Vec at;
	std::array<float, 3> color{};
	float intensity = 0, range = 0;
};

// 真上からの光 (角度は度)
struct RoomSun {
	float pitch = 0, yaw = 0, intensity = 0;
	std::array<float, 3> color{};
};

// room_stage.json から読んだ部屋の配置と照明のデータ全体
struct RoomStageData {
	// 組の名前 → 置く物 (JSON に書いた順)
	std::vector<std::pair<std::string, std::vector<RoomProp>>> groups;
	// こたつから転がり落ちたみかん [x, z]
	std::vector<std::array<float, 2>> rolledMikan;
	// 床の間で踊る置物 [x, z, 大きさの倍率]
	std::vector<std::array<float, 3>> maneki, daruma;
	std::vector<RoomLight> lights;
	std::array<float, 3> ambient{};
	RoomSun sun;

	// 組を名前で引く (無ければどの組かが分かる例外を投げる)
	const std::vector<RoomProp>& Group(const std::string& name) const;
};

// room_stage.json を最初の 1 回だけ読み、検証した結果を返す
const RoomStageData& RoomData();

} // namespace Game::Chrono
