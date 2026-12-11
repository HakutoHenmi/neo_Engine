// DebugLab.h
// 確認用の「デバッグ実験室」の状態。エンジンに依存しない。
//  - タイトルで F9 (または起動の引数 --lab) で入る。成長とチャレンジを通らずに、平らな場で変形武器を何度でも作り直して試す
//  - 積み木は壊れてもしばらくすると元の場所に戻る (無限湧き)。時間切れは無い
//  - 強化 (弾数・威力・連射) は全体のレベル 1 つで一度に変えられる
//  - 数字キーで昔の能力 (ハンマー・ばね…) に変身する。床の輪から各ステージのギミックへ行ける (ギミックの場所)
//  - 実験室とギミックの場所を行き来しても、作った武器と強化のレベルは覚えている
#pragma once
#include <array>
#include <string>
namespace Game::Chrono {
// デバッグ実験室の状態 (開いているか・ギミックの場所にいるか・戻るステージ)
struct DebugLabState {
	bool active = false;
	// ギミックの場所 (ステージの成長の場面で、時間を止めてギミックを遊ぶ) にいるか
	bool gimmicks = false;
	// 実験室の材料に使うステージ (ギミックの場所から戻るとき、このステージに戻す)
	int labStage = -1;
	// ギミックの場所で最初に立つギミックの種類 (GimmickKind の番号。-1 は最初のギミック)
	int gimmickKind = -1;
	// 強化の全体のレベル (0〜CraftLevels。弾数・威力・連射を同じレベルにする)
	int boost = 10;
	// 作った武器の材料 (図鑑の id。filled 個)。戻ったときに同じ武器を作り直す
	std::array<std::string, 3> ids;
	int filled = 0;
};
inline DebugLabState& DebugLab() {
	static DebugLabState state;
	return state;
}
// 積み木が壊れてから元の場所に戻るまでの秒 (列ごと。体が列に触れている間は待つ)
inline constexpr float LabBlockRespawn = 2.5f;
} // namespace Game::Chrono
