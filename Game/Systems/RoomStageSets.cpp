// RoomStageSets.cpp
// 部屋のステージの家具や小物の組み合わせを作る。
#include "RoomStageShared.h"

namespace Game {

using namespace CityParts;

// セットの物: 土台のまわりに、整った物と散らかった物を置く
void ChronoSystem::BuildRoomSets(entt::registry& r) {
	using namespace Chrono;
	int seed = 211;
	constexpr float mikan = .7f;
	const auto& stage = Chrono::DevourStages()[size_t(devourStage_)];
	auto real = [&](const std::string& id, V at, float yaw, float fill, float mult = 1, Engine::Vector4 tint = kPlain,
	                float tilt = 0) { return LowProp(r, id, at, kUnit * mult, yaw, fill, tint, tilt); };
	auto spin = [&] { return StageNoise(++seed) * 6.283f; };
	// その場所の一番上の面に置く
	auto ground = [&](float x, float z) { return V{x, RoomTop({x, 0, z}), z}; };
	// 幅 (cm) を決めて置く
	auto sized = [&](const char* id, V at, float cm, float yaw, float fill, Engine::Vector4 tint = kPlain) {
		return LowProp(r, id, at, LowScaleFor(id, cm * kUnit), yaw, fill, tint, 0);
	};
	// 積み上げる
	auto stack = [&](const char* id, V at, int count, float height, float fill, float mult = 1) {
		for (int i = 0; i < count; ++i)
			real(id, at + V{0, float(i) * height * kUnit * mult, 0}, float(i % 2) * .14f - .07f, fill, mult);
	};
	// こたつ: 天板にかごのみかん・急須・湯呑・リモコン。みかんは布団の上を転がって床まで落ちている
	{
		const V k{-120, 0, 176};
		const float top = 42;
		real("kotatsu", k, 0, 0);
		real("zabuton", {-262, 0, 176}, 0, 0);
		real("zabuton", {37, 0, 120}, 0, 0);
		real("zabuton", {37, 0, 232}, 0, 0);
		V basket = k + V{-14, top, -12};
		real("kago", basket, .3f, .7f, .75f);
		for (int i = 0; i < 4; ++i) {
			float a = .8f + 1.5708f * float(i);
			real("mikan", basket + V{std::cos(a) * 5, 2.2f, std::sin(a) * 5}, a, 1, mikan);
		}
		real("mikan", basket + V{0, 7, 0}, 2, 1, mikan);
		real("kyusu", k + V{18, top, 16}, 2.4f, .8f, .8f);
		real("yunomi", k + V{22, top, -16}, 0, .9f, .9f);
		real("yunomi", k + V{-22, top, 22}, 1, .9f, .9f);
		real("remocon", k + V{-2, top, 24}, .5f, .8f);
		real("mikan", k + V{6, top, 2}, 4, 1, mikan);
		real("mikan", k + V{-30, top, 8}, 1, 1, mikan);
		const float rolled[][2] = {{-60, 150}, {-40, 190}, {-78, 250}, {-170, 262}, {-196, 120}, {-150, 84},
		                           {-52, 96},  {-14, 70},  {10, 176},  {-22, 282},  {-250, 262}, {-262, 92}};
		for (const auto& p : rolled)
			real("mikan", ground(p[0], p[1]), spin(), 1, mikan);
		real("yunomi", {-24, 3.4f, 276}, .9f, .9f, .9f, kPlain, 1.5708f);
	}
	// 将棋: 盤の上は対局の途中で、駒は盤のまわりにも落ちている
	{
		const V s{170, 0, 190};
		const float w = 21.6f, d = 23.4f, edge = 1.68f, top = RoomShogiTop, cellX = 2 * (w - edge) / 9,
		            cellZ = 2 * (d - edge) / 9;
		real("shogi_board", s, 0, 0);
		real("zabuton", {170, 0, 130}, 0, 0);
		real("zabuton", {246, 0, 190}, 0, 0);
		struct Piece {
			const char* id;
			int col, row;
		};
		const Piece mine[] = {{"ou", 4, 0}, {"kin", 3, 0}, {"kin", 5, 1}, {"gin", 2, 1}, {"kaku", 1, 1},
		                      {"hi", 7, 1}, {"kei", 1, 0}, {"kyo", 0, 0}, {"kyo", 8, 0}, {"fu", 0, 2},
		                      {"fu", 1, 2}, {"fu", 3, 2},  {"fu", 5, 3},  {"fu", 6, 2},  {"fu", 8, 2}};
		const Piece theirs[] = {{"ou", 4, 8},   {"kin", 3, 8}, {"kin", 5, 8}, {"gin", 6, 7}, {"hi", 1, 7},
		                        {"kaku", 7, 7}, {"kei", 7, 8}, {"kyo", 0, 8}, {"kyo", 8, 8}, {"fu", 0, 6},
		                        {"fu", 2, 6},   {"fu", 3, 6},  {"fu", 4, 5},  {"fu", 7, 6},  {"fu", 8, 6}};
		auto piece = [&](const Piece& p, float yaw) {
			real(
			    std::string("koma_") + p.id,
			    s + V{-(w - edge) + (float(p.col) + .5f) * cellX, top, -(d - edge) + (float(p.row) + .5f) * cellZ}, yaw,
			    1);
		};
		for (const auto& p : mine)
			piece(p, 0);
		for (const auto& p : theirs)
			piece(p, 3.14159f);
		const char* spilled[] = {"fu", "fu",  "fu", "gin", "kei", "fu", "kaku",
		                         "fu", "kin", "fu", "kyo", "fu",  "fu", "gin"};
		for (int i = 0, placed = 0; placed < 14 && i < 300; ++i) {
			float a = spin(), dist = 30 + 34 * StageNoise(++seed) * StageNoise(++seed);
			V at = s + V{std::cos(a) * dist, 0, std::sin(a) * dist};
			if (at.z < kWallZ + kWallDepth + 6 || at.z > 294 || at.x > 294 || RoomTop(at) > .1f)
				continue;
			real(std::string("koma_") + spilled[placed], at, spin(), 1);
			++placed;
		}
		real("yunomi", {132, 0, 226}, 0, .9f, .9f);
		real("mikan", {120, 0, 240}, 1, 1, mikan);
	}
	// トランプ: 床に配った手札と、飛び散ったカード
	{
		const V c{120, 0, 272};
		const char* cards[] = {"trump_red", "trump_black", "trump_back"};
		for (int i = 0; i < 5; ++i)
			real("trump_back", c + V{float(i) * 1.6f - 8, float(i) * .2f, 0}, (float(i) - 2) * .25f, .7f);
		for (int i = 0; i < 24; ++i) {
			float a = spin(), dist = 10 + 36 * StageNoise(++seed);
			V at = c + V{std::cos(a) * dist, 0, std::sin(a) * dist * .5f};
			real(cards[i % 3], at, spin(), .7f);
		}
	}
	// 床の間: 招き猫・だるま・ティッシュ
	// 床の間: 招き猫が寄り集まって踊り、だるまは転がって揺れている
	{
		const float maneki[][3] = {
		    {288, 272, 1.1f}, {268, 262, .9f}, {282, 248, 1}, {252, 280, 1.2f}, {262, 242, .85f}};
		for (const auto& m : maneki)
			AddDance(
			    r, real("maneki", {m[0], 0, m[1]}, 3.14f + (StageNoise(++seed) - .5f) * 1.2f, .8f, m[2]),
			    5 + StageNoise(++seed) * 2, .22f, 2.5f);
		const float daruma[][3] = {{200, 282, 1.3f}, {178, 270, .9f}, {214, 262, 1}, {160, 284, .7f}, {226, 288, 1.1f}};
		for (const auto& d : daruma)
			AddDance(
			    r, real("daruma", {d[0], 0, d[1]}, 3.14f + (StageNoise(++seed) - .5f) * 1.6f, .8f, d[2]), 3, .2f, 0);
	}
	real("tissue", {86, 0, 240}, .3f, .7f);
	// 子ども部屋: 積み木の山
	{
		const V c{70, 0, -110};
		const Engine::Vector4 colors[] = {kRed, kYellow, kBlue, kGreen};
		constexpr float m = 1.4f, side = 4 * kUnit * m;
		int k = 0;
		for (int level = 0; level < 3; ++level) {
			int n = 3 - level;
			for (int x = 0; x < n; ++x)
				for (int z = 0; z < n; ++z)
					real(
					    "tsumiki",
					    c + V{(float(x) - float(n - 1) * .5f) * side, float(level) * side,
					          (float(z) - float(n - 1) * .5f) * side},
					    0, .7f, m, colors[k++ % 4]);
		}
	}
	// ぬいぐるみのお茶会: 3 匹が輪になってお菓子を囲む
	{
		const V c{-5, 0, -65};
		for (int i = 0; i < 3; ++i) {
			float a = 1.2f + 2.094f * float(i);
			AddDance(
			    r, real("nuigurumi", c + V{std::cos(a) * 22, 0, std::sin(a) * 22}, -a - 1.5708f, .8f, .75f), 5, .12f,
			    1.5f);
		}
		for (int i = 0; i < 6; ++i) {
			float a = float(i) * 1.05f;
			real("candy", c + V{std::cos(a) * 7, 0, std::sin(a) * 7}, a, 1);
		}
	}
	// ミニカーの渋滞: じゅうたんの端に一列に並ぶ
	// ミニカーの周回: じゅうたんの縁の道を走る。止まったミニカーは駐車場に並ぶ
	{
		const Engine::Vector4 colors[] = {kPlain, kYellow, kBlue, kGreen};
		const std::vector<V> track{{-26, 0, -146}, {146, 0, -146}, {146, 0, -64}, {-26, 0, -64}};
		for (int i = 0; i < 7; ++i)
			AddRoute(real("minicar", track[0], 0, .7f, 1, colors[i % 4]), track, 34, float(i) / 7);
		for (int i = 0; i < 6; ++i) {
			const float a = StageNoise(++seed) * 6.283f, d = 60 * StageNoise(++seed);
			real(
			    "minicar", {60 + std::cos(a) * d * 1.4f, 0, -104 + std::sin(a) * d * .7f}, spin(), .7f, 1,
			    colors[(i + 1) % 4]);
		}
	}
	// おもちゃ箱: ひっくり返したように、ボールとミニカーと積み木が広がる
	{
		const V c{-232, 0, -20};
		const char* toys[] = {"toy_ball", "minicar", "tsumiki", "nuigurumi", "tsumiki", "minicar"};
		const float mult[] = {.6f, 1, 1, .6f, 1, 1};
		const Engine::Vector4 colors[] = {kPlain, kBlue, kYellow, kPlain, kRed, kPlain};
		for (int i = 0; i < 30; ++i) {
			float a = -.6f + 2.4f * StageNoise(++seed), dist = 46 + 44 * StageNoise(++seed);
			V at = c + V{std::cos(a) * dist, 0, std::sin(a) * dist};
			if (at.z > kWallZ - 6 || at.x < -294 || GimmickClear(at, 4))
				continue;
			real(toys[i % 6], at, spin(), .7f, mult[i % 6], colors[i % 6]);
		}
	}
	// 漫画の山と、読みかけで広げた物
	{
		const V c{-20, 0, -215};
		for (int i = 0; i < 6; ++i)
			real("manga", c + V{float(i % 2) * .6f, float(i) * 2 * kUnit, 0}, float(i) * .11f - .3f, .6f);
		real("manga", c + V{30, 0, 14}, 1.2f, .6f);
		real("manga", c + V{-28, 0, 20}, 2.4f, .6f);
	}
	// 本棚の前に落ちた漫画
	for (int i = 0; i < 4; ++i)
		real("manga", {240 - float(i) * 12, 0, -90 + float(i) * 18}, spin(), .6f);
	// 机の上: ノートと筆記用具。机の下には鉛筆と消しゴムが落ちている
	{
		const float y = RoomDeskTop;
		real("note", {205, y, -264}, .1f, .6f);
		real("manga", {270, y, -250}, .4f, .7f);
		real("enpitsu", {196, y, -246}, .7f, .8f);
		real("enpitsu", {232, y, -280}, 2.4f, .8f);
		real("keshigomu", {222, y, -250}, 1, 1);
		for (int i = 0; i < 8; ++i)
			real(i % 2 ? "keshigomu" : "enpitsu", {176 + float(i) * 15, 0, -262 + float(i % 3) * 22}, spin(), .6f);
	}
	// ベッドの上: 枕元のぬいぐるみ・リモコン・靴下
	real("nuigurumi", ground(-210, -214), 1.5f, .9f, .8f);
	real("remocon", ground(-170, -236), .8f, .8f);
	real("sock", ground(-130, -260), 2, .8f);
	real("tissue", {40, 0, -292}, .3f, .7f);
	// ---- 散らかし方: 遊んだ跡やこぼれた跡が分かるように、まとまりの中で向きも間隔も崩す ----
	const auto blocked = [](size_t) { return true; };
	// その場所に置けるか (家具や収納ケースの中・部屋の外には置かない)
	auto free = [&](V at, float margin) {
		return std::abs(at.x) < 294 - margin && std::abs(at.z) < 294 - margin &&
		       StageWalkable(at, margin, stageLots_, blocked) && !GimmickClear(at, margin);
	};
	// 範囲 (x0, z0, x1, z1) に一面に散らす。床の高さ (ベッドの上なら y) に置く
	auto dust = [&](const char* id, float x0, float z0, float x1, float z1, int count, float low, float high,
	                float fill, Engine::Vector4 tint, float y = -1) {
		for (int i = 0, tries = 0; i < count && tries < count * 8; ++tries) {
			V at{x0 + (x1 - x0) * StageNoise(++seed), 0, z0 + (z1 - z0) * StageNoise(++seed)};
			at.y = y < 0 ? 0 : y;
			const float cm = low + (high - low) * StageNoise(++seed);
			if (y < 0 && (RoomGround(at) > .1f || !free(at, cm * .6f)))
				continue;
			sized(id, at, cm, spin(), fill, tint);
			++i;
		}
	};
	// まわりへ散らばった山: 真ん中ほど多い
	auto scatter = [&](const char* id, V center, float radius, int count, float low, float high, float fill,
	                   Engine::Vector4 tint = kPlain) {
		for (int i = 0, tries = 0; i < count && tries < count * 8; ++tries) {
			const float a = StageNoise(++seed) * 6.283f, d = radius * (StageNoise(++seed) + StageNoise(++seed)) * .5f;
			V at = center + V{std::cos(a) * d, 0, std::sin(a) * d};
			const float cm = low + (high - low) * StageNoise(++seed);
			at.y = RoomTop(at);
			if (at.y < .1f && !free(at, cm * .6f))
				continue;
			sized(id, at, cm, spin(), fill, tint);
			++i;
		}
	};
	// 転がって続いた跡: 曲がりながら、間隔も揃えない
	auto trail = [&](const char* id, V from, V to, int count, float low, float high, float fill,
	                 Engine::Vector4 tint = kPlain, float wiggle = 18) {
		const V side = Unit(V{-(to.z - from.z), 0, to.x - from.x});
		for (int i = 0; i < count; ++i) {
			const float u = (float(i) + StageNoise(++seed) * .8f) / float(count);
			V at = Lerp(from, to, u) +
			       side * (std::sin(u * 7.5f + float(seed % 7)) * wiggle + (StageNoise(++seed) - .5f) * wiggle * .6f);
			at.y = RoomTop(at);
			const float cm = low + (high - low) * StageNoise(++seed);
			if (at.y < .1f && !free(at, cm * .6f))
				continue;
			sized(id, at, cm, spin(), fill, tint);
		}
	};
	const Engine::Vector4 marbleColors[] = {kPink, kSky, kGreen, kYellow};
	// ベッドの下 (5cm〜8cm): 開始の場所のまわりから一面に、なくした小物がほこりのように積もっている。出口の収納ケースへ近いほど少し大きい
	for (int k = 0; k < 4; ++k)
		dust("marble", -294, -294, -76, -198, 48, 1, 1.8f, 1, marbleColors[k]);
	dust("coin", -294, -294, -76, -198, 40, 2.2f, 2.8f, 1, kPlain);
	dust("candy", -294, -294, -76, -198, 30, 2.4f, 3.2f, 1, kPlain);
	scatter("marble", stage.spawn, 26, 40, 1, 1.6f, 1, kPink);
	scatter("coin", stage.spawn + V{18, 0, 8}, 22, 14, 2.2f, 2.6f, 1);
	dust("tsumiki", -294, -232, -76, -198, 22, 3, 3.8f, .7f, kRed);
	dust("tsumiki", -110, -294, -76, -198, 10, 3, 3.8f, .7f, kYellow);
	// 収納ケースを越えた先: ビー玉と硬貨が曲がりながら、崩れた積み木の塔へ続く
	trail("marble", {-84, 0, -172}, {40, 0, -130}, 26, 1.6f, 2.6f, 1, kSky);
	trail("coin", {-96, 0, -170}, {-40, 0, -60}, 22, 2.2f, 2.8f, 1, kPlain, 26);
	// 崩れた積み木の塔: 塔の残りのまわりへ、色も大きさもまちまちに崩れている
	for (int k = 0; k < 4; ++k)
		scatter(
		    "tsumiki", {70, 0, -110}, 90, 26, 3, 5, .7f,
		    k == 0   ? kRed
		    : k == 1 ? kYellow
		    : k == 2 ? kGreen
		             : kBlue);
	// ジャーからこぼれたビー玉 (本棚の前) と、壁際まで転がった物
	scatter("marble", {230, 0, -30}, 46, 70, 1.6f, 2.6f, 1, kSky);
	scatter("marble", {230, 0, -30}, 70, 20, 1.6f, 2.6f, 1, kPink);
	// 脱ぎ散らかした靴下 (ベッドの足元) と、転がって部屋の隅に寄ったボール
	scatter("sock", {-90, 0, -120}, 60, 12, 8, 10, .7f);
	scatter("toy_ball", {-262, 0, -96}, 40, 5, 7, 10, .7f);
	scatter("toy_ball", {170, 0, 10}, 30, 3, 7, 9, .7f);
	// 机のまわり: 鉛筆と消しゴムが机の下から椅子のまわりへ転がっている
	scatter("enpitsu", {230, 0, -200}, 70, 14, 16, 18, .4f);
	scatter("keshigomu", {220, 0, -190}, 60, 18, 4, 6, .7f);
	scatter("coin", {250, 0, -170}, 40, 16, 2.2f, 2.8f, 1);
	// 和室へ続く跡: 入口からトランプとみかんが中へ散らばる
	trail("trump_back", {50, 0, 30}, {110, 0, 250}, 14, 7, 8, .7f, kPlain, 22);
	trail("mikan", {-10, 0, 50}, {-110, 0, 120}, 6, 5, 5.5f, 1, kPlain, 14);
	// 和室: 壁際の漫画の山は崩れかけ、ティッシュは丸めて散らかっている
	for (int i = 0; i < 4; ++i) {
		const V at{112 + float(i) * 44 + (StageNoise(++seed) - .5f) * 14, 0, 66 + (StageNoise(++seed) - .5f) * 10};
		stack("manga", at, 2 + i % 3, 2, .6f);
		scatter("manga", at, 22, 1 + i % 2, 10, 12, .6f);
	}
	scatter("tissue", {40, 0, 90}, 26, 3, 11, 13, .6f);
	scatter("mikan", {-270, 0, 100}, 30, 6, 5, 5.5f, 1);
	scatter("daruma", {120, 0, 110}, 40, 3, 8, 10, .7f);
	// ベッドの上: 枕のまわりにぬいぐるみと靴下、布団の上にビー玉
	scatter("nuigurumi", {-250, 0, -240}, 40, 4, 8, 10, .8f);
	scatter("sock", {-130, 0, -245}, 50, 6, 6, 8, .8f);
	scatter("marble", {-170, 0, -230}, 40, 30, 1.6f, 2.6f, 1, kPink);
	// 机の上: 宿題の途中の散らかり
	scatter("enpitsu", {220, 0, -262}, 30, 6, 12, 14, 1);
	scatter("keshigomu", {260, 0, -250}, 26, 6, 5, 7, 1.5f);
	scatter("coin", {200, 0, -280}, 20, 20, 2.2f, 2.8f, 1.5f);
	// ---- 戦闘フェーズの能力の元になるおもちゃ (collection.json の action)。小さい物ほど早く飲めて、袋に多く入る ----
	// 和室の畳: 回したまま止まったこま。机の下: ばねのおもちゃ。おもちゃ箱のまわり: 竹とんぼ (準備フェーズの前半に飲める)
	scatter("toy_koma", {60, 0, 170}, 60, 6, 5, 6, .8f);
	scatter("bane", {205, 0, -175}, 45, 5, 5, 6, .7f);
	scatter("taketombo", {-215, 0, -35}, 55, 5, 8, 10, .6f);
	// じゅうたんのまわり: ラジコンカーと水鉄砲 (中盤)
	scatter("rc_car", {60, 0, -100}, 70, 4, 12, 14, .7f);
	scatter("mizudeppo", {-60, 0, -15}, 35, 4, 10, 12, .7f);
	// ベッドの上の飛行機・おもちゃ箱の前の剣・本棚の横の掃除機・部屋の真ん中の床のボウリングの玉 (後半)
	scatter("toy_plane", {-190, 0, -235}, 35, 3, 14, 16, .7f);
	scatter("toy_sword", {-150, 0, -50}, 40, 3, 18, 20, .5f);
	scatter("handy_cleaner", {235, 0, 20}, 18, 2, 18, 20, .6f);
	scatter("bowling_ball", {10, 0, 0}, 40, 2, 18, 20, .9f);
}

} // namespace Game
