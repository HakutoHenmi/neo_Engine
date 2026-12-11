// DevourAnimation.h
// 吸収モードの飛びかかりの体の形のアニメーション。エンジンに依存しない。
// 体をいくつかの「塊」で表し、時間ごとのキーで各塊の位置・大きさ・形の値を決める。キーの間はなめらかにつなぐ。
// エディタ (Game/Editor/DevourAnimEditor.cpp) で動かして作り、Resources/Data/devour_animation.json に保存する。
// 位置と大きさの単位は体の半径 (大きくなっても同じ形)。x は横・y は上 (地面が 0)・z は前 (飛びかかる向き)。
// 塊の種類:
//   楕円体: 中身の詰まった塊 (胴体など)
//   口: 前が開いた中空のじょうごで、縁は触手のような唇に分かれて前へ伸び、内側へ巻き込む。体の表面には波が前へ流れる
// 体の粒子は、普段の体の中の後ろから前の順に、塊の並び順で割り当てる (塊は後ろの物から並べる)。
// 口の塊では、後ろの粒子ほどのど (奥)、前の粒子ほど縁と触手の先に行くので、体の前の粒子が先に物へ触れる
#pragma once
#include "DevourRules.h"
#include <algorithm>
#include <array>
#include <numeric>
#include <string>
#include <vector>
namespace Game::Chrono {
enum class DevourBlobKind { Lump = 0, Mouth = 1, Tail = 2, Amoeba = 3, Gulp = 4 };
// 保存ファイルでの名前 (DevourBlobKind の順のテーブル)。読み込みと保存の両方がこの表を引く
inline constexpr const char* DevourBlobKindNames[] = {"lump", "mouth", "tail", "amoeba", "gulp"};
const char* DevourBlobKindName(DevourBlobKind kind);
// 名前から種類へ。知らない名前は塊 (古いファイルも読める)
DevourBlobKind DevourBlobKindFromName(const std::string& name);
// 塊: 種類・中心・半径 (口は縁の横と縦の半径と奥行き)。口だけが使う値:
//   thickness 壁の厚さ (0〜1。1 で中まで詰まる)・reach 触手が前へ伸びる長さ・curl 縁が内側へ巻き込む強さ (0〜1)・
//   wave 表面を前へ流れる波の大きさ・tentacles 触手の本数・twist 粒子の流れのねじれ (渦を巻いて流れ込む)
// しずく形 (胴体) が使う値: curl 後ろを細くする強さ (0 で楕円体、1 で後ろへ細く伸びるしずく形)・wave 尾の左右の揺れ
// アメーバ (広がる体) が使う値: thickness 平たさ (0 で楕円体、1 で縁の丸いパンケーキ)・reach 縁から出る仮足の長さ・
//   tentacles 仮足の本数・curl 上ほど前へ傾く強さ・wave 縁を流れる波の大きさ。
//   体の各点をなめらかに動かすだけの形なので、隣の粒子と離れず、広がってもちぎれない
// 大口 (口を開けて飛びかかる体) が使う値: reach 口の開き (0 で楕円体、1 で後ろが尾のように細く、前が大きく丸く開いた口)・
//   thickness 唇と壁の厚さ・curl 唇が内側へ巻き込んで閉じる強さ・wave 口から尾へ流れる波・twist 尾の左右の揺れ。
//   size は口の横と縦の半径と体の前後の長さ。体 1 つを変形させ、粒子は形の量に合わせて前後に配るので、口の壁が薄くまばらにならない
struct DevourBlob {
	Vec at{0, .4f, 0}, size{1.12f, .4f, 1.12f};
	DevourBlobKind kind = DevourBlobKind::Lump;
	float thickness = .4f, reach = 0, curl = 0, wave = 0, tentacles = 6, twist = 0;
};
// 吸収アニメーションのキーフレーム 1 つ (時刻と塊の並び)
struct DevourKey {
	float time = 0;
	std::vector<DevourBlob> blobs;
};
// 吸収アニメーション 1 つ (塊の名前とキーフレームの列)
struct DevourAnimation {
	std::vector<std::string> names;
	std::vector<DevourKey> keys;
};
// 普段の体と同じ量 (半楕円体の体積を体の半径の 3 乗で割った値の 3/4π 倍)。塊の量の合計がこれに等しいと同じ量
inline constexpr float DevourBodyVolume = .5f;
// 塊の量 (楕円体は半径の積。口は壁の分だけ)
// しずく形の前後の位置 t (0 尾の先〜1 前の端) での太さ (0〜1)。taper 0 で楕円体、1 で前が丸く後ろへ細く伸びる
float DevourTailProfile(float t, float taper);
// しずく形の表: 量の割合 (楕円体を 1) と、粒子を量の割合で前後に並べるための累積 (taper ごとに作り直す)
struct DevourTailTable {
	float taper = -1, volume = 1;
	std::array<float, 49> cumulative{};
};
const DevourTailTable& DevourTail(float taper);
// 大口の唇の反りの大きさ (口を開け切ったとき、縁の太さを何割増やすか)
inline constexpr float DevourGulpFlare = .7f;
// 大口の前後の位置 t (0 尾の先〜1 口の縁) での外側と内側 (口の中の空洞) の太さ (0〜1+反り)
void DevourGulpProfile(float t, float open, float wall, float curl, float& outer, float& inner);
// 大口の表: 量の割合 (楕円体を 1) と、粒子を量の割合で前後に並べるための累積 (形の値ごとに作り直す)
struct DevourGulpTable {
	float open = -1, wall = -1, curl = -1, volume = 1;
	std::array<float, 49> cumulative{};
};
const DevourGulpTable& DevourGulp(float open, float wall, float curl);
float DevourBlobVolume(const DevourBlob& b);
float DevourVolume(const std::vector<DevourBlob>& blobs);
// 初めの形: 体 1 つの大口。溜め (ぐっと縮む) → 体ごと前へ突き出しながら口を開け →
// 体と同じくらい大きく丸い口で物を丸ごと包み (後ろは尾のように細く流れる) → 厚い唇を内側へ巻き込んで閉じ →
// 背の高いドームへ行き過ぎてから普段の体に戻る (ぷるん)。体の量はどのキーでも普段の体の 95〜110%
DevourAnimation DevourDefaultAnimation();
// ある時間の塊 (キーの間は 3 次の曲線でなめらかにつなぎ、キーで止まらないようにする。種類はその前のキーのもの)
std::vector<DevourBlob> DevourSampleBlobs(const DevourAnimation& a, float time);
// 体の粒子の割り当ての準備: 普段の体の中の点 (半楕円体 横 2.55・高さ 1.8) ごとの、後ろから前への順位 (0〜1)
std::vector<float> DevourRanks(const std::vector<Vec>& rest);
// 各塊が受け持つ順位の始まり (量の割合で分ける)
std::vector<float> DevourBlobStarts(const std::vector<DevourBlob>& blobs);
// 順位から受け持つ塊の番号
size_t DevourBlobOf(float rank, const std::vector<float>& start);
// 口の塊の中の 1 つの粒子の位置。along は奥 (0) から縁 (1)、angle は口の周りの角度、layer は壁の内側 (0) から外側 (1)
// 0〜1 の疑似乱数 (整数と種から)
float DevourHash(int n, float seed);
// 仮足の伸び (0〜約 1.2): 縁を本数分に分け、1 本ずつ長さ・太さ・向きのずれを乱数で決める。
// 各仮足は幅の広いなめらかな山の形 (ガウス) で、隣と重なって縁が切れ目なくつながる
// (細く長い指にすると、流体の粒子が足りずに先がちぎれて粒になる)。先はゆっくり揺れる
float DevourLobe(float angle, float tentacles, float time, float seed);
// 口ののどから縁への広がり (のど .32〜縁 1)。のどを胴体の前の太さに近くして、胴体と口がくびれずにつながる
inline float DevourMouthFlare(float along) {
	return .32f + .68f * along * std::sqrt(along);
}
// 口の粒子の奥から縁への位置: 順位をそのまま使うと周りの長い縁ほど粒子がまばらになり、縁が破れてちぎれる。
// 広がりの周の長さに比べて並べ、縁にも同じ濃さで粒子を置く (u は 0〜1。順番は変わらない)
float DevourMouthAlong(float u);
Vec DevourMouthPoint(const DevourBlob& b, float along, float angle, float layer, float time, float seed = 0);
// 点を塊の中へ移す。順位で塊を選び、塊の中では普段の体の中の位置関係を保つ。単位は体の半径
// wall には、その点が大口の壁 (形を保つ所) である割合 (0〜1) を返す
Vec DevourBlobPoint(
    Vec rest, float rank, const std::vector<DevourBlob>& blobs, const std::vector<float>& start, float time = 0,
    float seed = 0, float* wall = nullptr);
// ある時間の全部の点の位置 (単位は体の半径。地面より下へは出さない)
// seed は飛びかかりごとの乱数の種 (仮足の形が毎回変わる)
// いちばん後ろの粒子が遅れる時間 (秒)
inline constexpr float DevourFollowLag = .07f;
// wall を渡すと、点ごとの口の壁の割合 (DevourBlobPoint) も返す
void DevourPose(
    const DevourAnimation& a, float time, const std::vector<Vec>& rest, const std::vector<float>& rank,
    std::vector<Vec>& out, float seed = 0, std::vector<float>* wall = nullptr);
// 時間 time のキーを探す (無ければ -1)
int DevourKeyAt(const DevourAnimation& a, float time, float tolerance = .004f);
// 時間 time にキーを作る (既にあればそれ)。作るときは今の形をそのままキーにする。キーの番号を返す
int DevourEnsureKey(DevourAnimation& a, float time);
// キーを時間の順に並べ直す (並べ直した後の、元 index のキーの番号を返す)
int DevourSortKeys(DevourAnimation& a, int index);
// 塊を足す (全部のキーに同じ値で足す) / 消す / 種類を変える (全部のキーで)
void DevourAddBlob(DevourAnimation& a, const std::string& name, DevourBlob blob);
void DevourRemoveBlob(DevourAnimation& a, size_t index);
void DevourSetBlobKind(DevourAnimation& a, size_t index, DevourBlobKind kind);
} // namespace Game::Chrono
namespace Game {
// 使っているアニメーション (初めて使うときに Resources/Data/devour_animation.json から読む。無ければ初めの形)。
// 保存と読み直しは失敗の理由を message に入れる。実装は Game/Systems/SlimeDevour.cpp
Chrono::DevourAnimation& DevourAnim();
bool SaveDevourAnim(std::string& message);
bool ReloadDevourAnim(std::string& message);
} // namespace Game
