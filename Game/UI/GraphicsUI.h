// GraphicsUI.h
// ポーズ中に開くグラフィック設定画面 (ブルームなどの効果の ON/OFF・DLSS・レイトレーシング・露出・プリセット)。
// 文字は ui_text.json の graphics、プリセットと既定の強さは graphics.json に置く。
#pragma once
// 共通の UI 描画 (Canvas・色・ボタン)
#include "ScaleUI.h"
#include <array>
// UI 関連はすべて Game::UI 名前空間に置く
namespace Game::UI {
// ボタンの位置 (1280x720 の UI 座標)
inline constexpr Rect GraphicsButton{1046, 38, 190, 46}, GraphicsBack{1104, 36, 136, 42};
// DLSS の ON / OFF
inline constexpr Rect DlssQualityButton{650, 208, 288, 40}, DlssOffButton{942, 208, 288, 40};
// RT の影・反射・間接光の ON / OFF
inline constexpr Rect RtOnButton{1042, 286, 92, 38}, RtOffButton{1138, 286, 92, 38};
inline constexpr Rect RtReflectionOn{1042, 336, 92, 38}, RtReflectionOff{1138, 336, 92, 38};
inline constexpr Rect RtIndirectOn{1042, 386, 92, 38}, RtIndirectOff{1138, 386, 92, 38};
// 露出の増減
inline constexpr Rect ExposureDown{810, 442, 44, 38}, ExposureUp{1186, 442, 44, 38};
// プリセット (低・標準・高): 巻尺の上の帯
inline constexpr Rect PresetLow{170, 564, 210, 43}, PresetBalanced{600, 564, 210, 43}, PresetHigh{1040, 564, 210, 43};
// 効果の i 行目の位置
inline Rect GraphicsRow(int i) {
	return {48, 176 + float(i) * 54, 520, 50};
}
// graphics.json の中身 (効果を ON にしたときの強さ・プリセット・露出の範囲)
struct GraphicsData {
	std::array<float, 6> effectDefaults{};
	Engine::Renderer::GraphicsSettings low, balanced, high;
	float exposureMin = 0, exposureMax = 0, exposureStep = 0;
};
// graphics.json を読み込む (最初に使われたときに 1 回だけ)
const GraphicsData& GraphicsPresets();
// 入力の処理: 各行のクリックか 1〜6 キーで効果を切り替え、プリセット・露出・RT・DLSS のボタンを反映する。
// 戻る操作で true を返す (画面を閉じる)
bool UpdateGraphics(Canvas& ui, Engine::Renderer& renderer);
// 切り替えの片側。選ばれている側は黒い台にする
void Segment(Canvas& ui, Rect b, const std::string& label, bool active);
// 今の設定に一致するプリセットの番号 (無ければ -1)
int ActivePreset(const Engine::Renderer::GraphicsSettings& s);
// 画面の描画
void DrawGraphics(Canvas& ui, const Engine::Renderer& renderer);
} // namespace Game::UI
