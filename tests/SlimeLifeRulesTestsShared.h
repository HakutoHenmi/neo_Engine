// SlimeLifeRulesTestsShared.h
// スライムの規則のテスト (SlimeLifeRulesTests*.cpp) の確かめる関数と、テストの関数の宣言。
#pragma once
#include "../Game/Chrono/SlimeWeaponRules.h"
#include "../Game/Chrono/SlimeHydrantRules.h"
#include "../Game/Chrono/SlimeSignalRules.h"
#include "../Game/Chrono/CityStageRules.h"
#include "../Game/Chrono/SlopeTownRules.h"
#include "../Game/Chrono/DevourMorphRules.h"
#include "../Game/Chrono/DevourStageRules.h"
#include "../Game/Chrono/RoomRules.h"
#include "../Game/Chrono/DevourSpillRules.h"
#include "../Game/Chrono/DevourGimmickRules.h"
#include "../Game/Chrono/SlimeTentacleRules.h"
#include "../Game/Chrono/DevourAnimation.h"
#include "../Engine/Fluid/FluidMorphShape.h"
#include "../Engine/Fluid/SlimeEngulfShape.h"
#include <cstdio>
#include <stdexcept>

inline void CheckLife(bool value, const char* message) {
	if (!value)
		throw std::runtime_error(message);
}
void TestLifeBatchAbsorb();
void TestLifeWeapons();
void TestCityStage();
void TestTireMorph();
void TestHydrantMorph();
// タイヤ: 押している間はその場で溜め、離すと溜めに応じて突進する。短い押しは突進しない
void TestTireCharge();
// 信号機: 赤 → 青 → 黄の順だけ、色ごとの待ちと黄の後の点検、足止め・整列・マーカー
void TestSignal();
// 吸収モード: 覆える大きさ・成長・段階と時間・飛びかかりの目標と形
void TestDevour();
// 部屋のギミック: 形の体積・だるま落としの狙い・ボウリングのピン・道のたどり方・家具の上の面
void TestGimmick();
