// PlayerOptions.h
// プレイヤーが変える設定 (音量・カメラの速さ・コントローラーの上下反転と振動)。
// %LOCALAPPDATA%/LiquidTime/options-v1.json に保存する。映像の設定は Renderer が別のファイルに持つ。
#pragma once

namespace Game::Data {

// 設定の値。音量は 0〜1、camera はカメラの速さの倍率
struct PlayerOptions {
	float bgm = 1, se = 1, camera = 1;
	bool invertY = false, rumble = true;
};
// 今の設定 (最初に使われたときに読み込む。ファイルが無い・壊れているときは既定値)
PlayerOptions& Options();
// 音量を再生中の音へ反映する
void ApplyOptions();
// 保存する。書けなければ false
bool SaveOptions();

} // namespace Game::Data
