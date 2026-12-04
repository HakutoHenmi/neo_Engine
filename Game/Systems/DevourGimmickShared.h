// DevourGimmickShared.h
// 部屋のギミック (DevourGimmick*.cpp) の、描き文字の種類と「無し」を表す番号。
#pragma once
#include "ChronoSystemInternal.h"
#include "../Chrono/RoomRules.h"

namespace Game {

using Chrono::GimmickKind;

// 画面の言葉を出す種類 (0 飲む音のように跳ねる・1 ぶつかる音のように集中線つき)
inline constexpr int kPopRise = 0, kPopHit = 1;
inline constexpr uint32_t kNone = 0xffffffffu;

} // namespace Game
