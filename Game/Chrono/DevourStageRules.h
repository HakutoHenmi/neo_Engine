// DevourStageRules.h
// 吸収モードのステージの規則 (数値は Resources/Data/devour_stages.json)。エンジンに依存しない。
// ステージごとに開始の大きさ・制限時間・目標の大きさの列・変形アイテム 1 つを持つ。
// 最初の目標に届けばクリアで、時間切れまで次の目標を目指す。最後の目標が S ランク
#pragma once
#include "DevourRules.h"
#include "CityStageRules.h"
#include <string>
#include <vector>
namespace Game::Chrono {
// 整数から 0〜1 の疑似乱数 (物の向きや並びのばらつきに使う。同じ番号なら毎回同じ値)
float StageNoise(int seed);
// 通れない敷地 (部屋の家具の足元など): 範囲と、上に乗れる物はその上の面の高さ (0 は上限の無い壁)
struct StageLot {
	CityRect foot{};
	float top = 0;
};
// 半径 margin の円が、敷地 (blocking が true のもの) に入らずにいられるか
template<class Blocking>
inline bool StageWalkable(Vec p, float margin, const std::vector<StageLot>& lots, Blocking&& blocking) {
	for (size_t i = 0; i < lots.size(); ++i) {
		const auto& f = lots[i].foot;
		if (p.x + margin < f.x0 || p.x - margin > f.x1 || p.z + margin < f.z0 || p.z - margin > f.z1)
			continue;
		// 円と矩形が重なるか (角は丸く)
		float dx = std::max({f.x0 - p.x, 0.f, p.x - f.x1}), dz = std::max({f.z0 - p.z, 0.f, p.z - f.z1});
		if (dx * dx + dz * dz < margin * margin && blocking(i))
			return false;
	}
	return true;
}
// 部屋のステージの始め方 (ステージ選択で選ぶ。同じ起動の間は覚えていて、やり直しでも同じ始め方):
//   Full: ベッドの下から始め、チュートリアルの説明を全部出す (前に見た説明も出す)
//   Skip: ベッドの下を飛ばして収納ケースの上から始め、チュートリアルの説明を出さない (カウントダウンだけ)
// ステージ選択を通らない起動 (確認用の起動オプション) は Full
enum class RoomStart : uint8_t { Full, Skip };
RoomStart& ChosenRoomStart();
// map は "room" (部屋) か "slope" (坂の町)。half は部屋の半分の大きさ (坂の町は町の大きさで決まるので 0)
// battleColor: 戦闘フェーズの専用の広いステージの床の色 (DevourBattle.cpp)
struct DevourStage {
	Vec battleColor{.55f, .6f, .66f};
	std::string id, name, map, music = "Battle";
	float time = 240, start = 5, itemTime = 15, half = 0, smallFood = 0, growth = 1;
	std::vector<float> goals, gates;
	// 始まりの札に出すおすすめの物 (collection.json の id。そのステージに置いてある物)
	std::vector<std::string> recommend;
	// 変形武器の強化の上限の点 (弾数・威力・連射。Chrono/WeaponCraftRules.h の CraftCaps)
	std::array<int, 3> craftMax{215, 215, 215};
	LifeMorphItem item = LifeMorphItem::None;
	Vec itemAt{}, spawn{};
};
const std::vector<DevourStage>& DevourStages();
// 体の大きさ (cm) と、その大きさになる量。開始の量のとき開始の大きさになる
inline float DevourSizeCm(const DevourStage& stage, float mass) {
	return stage.start * LifeScale(mass);
}
float DevourGoalMass(const DevourStage& stage, float cm);
// 届いた目標の数 (0 は未クリア、目標の数と同じなら S ランク)
int DevourRankAt(const DevourStage& stage, float mass);
// ランクの名前 (一番上が S。その下は A・B・C の順で、未クリアは D)
std::string DevourRankName(const DevourStage& stage, int rank);
// 大きさの文字 (1 m からは m で出す)
std::string DevourSizeText(float cm);
// 変形アイテムの形
// 変形アイテム → 変形 (LifeMorphItem の順のテーブル)。吸収モードの変形はタイヤ・バネ・掃除機の 3 つで、それ以外は掃除機として扱う
LifeAction DevourItemForm(LifeMorphItem item);
} // namespace Game::Chrono
