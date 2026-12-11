// RoomRules.h
// 吸収モードの部屋の高さ (ベッド・机・こたつ・座布団・将棋盤と、そこへ登る階段やレール)。エンジンに依存しない。
// 1cm = 1.2 単位の実寸で作り、手前が子ども部屋、奥が和室になっている。見た目はすべてモデルで、地面はモデルと同じ形にする。
// 面は 3 種類: 平らな面・x の向きに高さが変わる坂・周りがなだらかな丘 (hill はなだらかな縁の幅、base は縁の高さ)
#pragma once
#include "CityStageRules.h"
#include <array>
namespace Game::Chrono {
// 面: 床の範囲・高さ (x0 の側・反対側)・物を置く区画 (3 ベッド・4 机。0 は決まった物だけ)
// 丘の縁の幅・縁の高さ・この高さより下にいるときは無い物とする高さ (ベッドと机の下を通る)
struct RoomSurface {
	CityRect foot{};
	float h0 = 0, h1 = 0;
	int area = 0;
	float hill = 0, base = 0, minY = 0;
};
// 本の階段のいちばん上の段の高さ (ベッドへ乗り移る所) と、1 段の高さと奥行き
inline constexpr float RoomBedTop = 56, RoomStairRise = 7;
// ベッドのマットレスと掛け布団の上の面の高さ (モデルに合わせる)
inline constexpr float RoomMattressTop = 54.8f, RoomQuiltTop = 58.6f;
// ベッドの下を囲む収納ケースの高さ (開始の大きさでは跳び越えられず、8cm で跳び越えられる)
inline constexpr float RoomCaseHeight = 8.4f;
// 部屋の外に敷く床の幅。カメラは壁の外のこの範囲まで出られる (間の壁は透かす)
inline constexpr float RoomOutsideFloor = 200;
// 出口の収納ケースの左の端 (x)。ケースは x がこれから -60 まで、z が -192 から -180 まで
inline constexpr float RoomExitX0 = -108;
// ベッドの下 (収納ケースの内側の床。ステージの最初のチュートリアルの場所)。ケースの上やベッドの上は含まない
inline bool RoomUnderBed(Vec p) {
	return p.x < -72 && p.z < -192 && p.y < 20;
}
// ---- ベッドの下のチュートリアルの置き方 (文字を出さず、置き方で進む向きと大きさの意味を伝える) ----
// 左の端は本の仕切り (x が RoomTutorialPartitionX0 から +12、z が RoomTutorialPartitionZ0 から前の本の壁まで) で
// 細い通路になっていて、奥だけが開いている。体は通路の手前で奥 (-z) を向いて始め、物の道をまっすぐ吸収しながら奥へ進む。
// 突き当たり (RoomTutorialCorner) で右 (+x) へ向きを変えないと先が見えない。曲がった先の 1 つ目 (TurnBite) から
// 物の道が奥の壁ぞいに続き、「まだ飲めない積み木」(Blocker。開始の 5cm では飲めず、6cm で飲める) へ斜めに続き、
// その先で出口の前のまとまりへ続く。
// 通路の奥の曲がり角は半透明の壁 (RoomTutorialGate) でふさぎ、通路の物をすべて飲むと RoomTutorialCornerCm ちょうどになって開く
inline constexpr float RoomTutorialPartitionX0 = -256, RoomTutorialPartitionZ0 = -268, RoomTutorialBlockerCm = 4.8f,
                       RoomTutorialCornerCm = 5.5f;
inline constexpr CityRect RoomTutorialGate{
    RoomTutorialPartitionX0 - 2, -300, RoomTutorialPartitionX0 + 2, RoomTutorialPartitionZ0};
inline constexpr Vec RoomTutorialStart{-278, 0, -214}, RoomTutorialCorner{-278, 0, -284},
    RoomTutorialTurnBite{-232, 0, -285}, RoomTutorialBlocker{-140, 0, -226}, RoomTutorialExitPile{-104, 0, -214},
    RoomTutorialExitFront{-88, 0, -200};
// ---- 武器づくりへの門 (積み木のアーチ) ----
// 部屋の 3 か所に最初から立っていて、材料が ChallengeMinItems そろうまでは白い積み木でふさがっている。開いた門の下の台に
// 乗って待つと、残り時間が「壊す時間」の時計へ流れ込み、流れ切ると武器づくりへ進む (台から出るとやめられる)。
// 開いた門の口は、ギミックと同じ光の膜 (口の四角の縁から立つ) で示す。
// at は門の口のまん中、alongX は門をくぐる向きが x か (false なら z)
struct RoomExitGateSpot {
	Vec at;
	bool alongX;
};
inline constexpr RoomExitGateSpot RoomExitGates[] = {
    {{-150, 0, -50}, true}, // 本の階段の降り口の先 (ベッドを出た所から左の斜め前に見える。部屋のまん中の側からくぐる)
    {{215, 0, -120}, true}, // 机と椅子の近く (本棚の手前)
    {{140, 0, 262}, false}, // 和室の奥 (将棋盤の後ろ。こたつ・座布団にかからない)
};
// 門の口の幅・積み木の 1 辺・柱の高さ (横木の下)・くぐる所の奥行きの半分 (この中で待つと流れ込む)
inline constexpr float RoomExitGateOpen = 44, RoomExitGateBlock = 8, RoomExitGateHeight = 40, RoomExitGateMat = 12;
// 本棚とおもちゃ箱・机・こたつ・将棋盤の上の高さ (モデルの上の面に合わせる。tests の --slime-life-room-surfaces で確かめる)
inline constexpr float RoomShelfTop = 141.05f, RoomToyboxTop = 43.2f, RoomDeskTop = 87.f, RoomDeskBackTop = 118.3f,
                       RoomKotatsuTop = 42.5f, RoomShogiTop = 23.f;
inline constexpr std::array<RoomSurface, 26> RoomSurfaces{
    {// ベッド: マットレス・掛け布団・枕・頭の板。範囲と高さはモデル (bed.obj を実寸で置いた形) の上の面に合わせる
     {{-300, -300, -60, -180}, RoomMattressTop, RoomMattressTop, 3, 0, 0, 20},
     {{-234.5f, -298.1f, -67.9f, -180}, RoomQuiltTop, RoomQuiltTop, 0, 1.5f, RoomMattressTop, 20},
     {{-297.6f, -288, -235.2f, -192}, 63.2f, 63.2f, 0, 12, RoomQuiltTop, 20},
     {{-300, -300, -291.5f, -180}, 88.5f, 88.5f, 0, 0, 0, 20},
     // ベッドの下の出口の収納ケース (ベッドの下から見て前の列の右端だけ。ほかは跳び越えられない本の壁 RoomBookWalls)
     {{RoomExitX0, -192, -60, -180}, RoomCaseHeight, RoomCaseHeight},
     // ベッドへ登る本の階段 (高い段から順に)
     {{-230, -180, -130, -168}, 56, 56},
     {{-230, -168, -130, -156}, 49, 49},
     {{-230, -156, -130, -144}, 42, 42},
     {{-230, -144, -130, -132}, 35, 35},
     {{-230, -132, -130, -120}, 28, 28},
     {{-230, -120, -130, -108}, 21, 21},
     {{-230, -108, -130, -96}, 14, 14},
     {{-230, -96, -130, -84}, 7, 7},
     // 机と背の板 (ベッド側へこぼれた蜂蜜をつたって登る)
     {{170, -300, 300, -228}, RoomDeskTop, RoomDeskTop, 4, 0, 0, 40},
     {{170, -300, 300, -296}, RoomDeskBackTop, RoomDeskBackTop, 0, 0, 0, 40},
     // こたつ: 布団の裾からそのまま天板まで登れる
     {{-238, 58, -2, 294}, RoomKotatsuTop, RoomKotatsuTop, 0, 74},
     // 座布団: 周りがなだらかなので乗り越えられる
     {{-299, 139, -225, 213}, 6, 6, 0, 11},
     {{0, 83, 74, 157}, 6, 6, 0, 11},
     {{0, 195, 74, 269}, 6, 6, 0, 11},
     {{133, 93, 207, 167}, 6, 6, 0, 11},
     {{209, 153, 283, 227}, 6, 6, 0, 11},
     // 将棋盤と、積んだ本の段
     {{148.4f, 166.6f, 191.6f, 213.4f}, RoomShogiTop, RoomShogiTop},
     {{136.4f, 179, 148.4f, 201}, 15.3f, 15.3f},
     {{124.4f, 179, 136.4f, 201}, 7.65f, 7.65f},
     // 本棚とおもちゃ箱の上 (こぼれた液体をつたって登る。下にいる間は無い物とする)
     {{264, -110, 300, -10}, RoomShelfTop, RoomShelfTop, 0, 0, 0, 100},
     {{-268, -44, -196, 4}, RoomToyboxTop, RoomToyboxTop, 0, 0, 0, 30}}};
// 面の中のその点の高さ
float RoomSurfaceHeight(const RoomSurface& s, Vec p);
inline bool RoomOnSurface(const RoomSurface& s, Vec p) {
	return p.y >= s.minY && p.x >= s.foot.x0 && p.x <= s.foot.x1 && p.z >= s.foot.z0 && p.z <= s.foot.z1;
}
// その点の一番高い面の高さ (面が無ければ床の 0)。p.y より上の面だけが対象なので、ベッドの下では床になる
float RoomGround(Vec p);
// 高い所も含めた一番上の面の高さ (物を置くときに使う)
float RoomTop(Vec p);
} // namespace Game::Chrono
