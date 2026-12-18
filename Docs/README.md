# ドキュメント目次

このフォルダーには、ゲームとエンジンの仕様・設計・作業記録をまとめています。
初めて読む場合は、上から順に読むのがおすすめです。

## まず読むもの

| 資料 | 内容 |
| --- | --- |
| [../ReadMe.md](../ReadMe.md) | プロジェクトの概要、ビルドと実行、フォルダー構成 |
| [GameDesign.md](GameDesign.md) | チリツモの概要 (1 ページ) |
| [GameData.md](GameData.md) | 調整値・表・画面の文字を置いている JSON の一覧と編集方法 |

## エンジン

| 資料 | 内容 |
| --- | --- |
| [TDEngine_Manual.md](TDEngine_Manual.md) | エンジンの基本 (ECS とスクリプト) とゲームの作り方 |
| [CodeQuality.md](CodeQuality.md) | clang-format による整形と clang-tidy による静的解析 |
| [CI.md](CI.md) | GitHub Actions の自動ビルド・テスト・品質ログとマージ制限 |
| [TDEngine_Technical_Manual.md](TDEngine_Technical_Manual.md) | エンジンの内部構造 (アーキテクチャ、描画、システム) |
| [FluidVolume.md](FluidVolume.md) | スライムの GPU 流体と、表面の 3D 再構成 |
| [FluidSandbox.md](FluidSandbox.md) | エディタのガラス水槽で流体を試す機能 |
| [GraphicsRenderingAudit.md](GraphicsRenderingAudit.md) | 描画の改善 (HDR ブルーム、GTAO、PBR、DLSS、RT の影) と実機での検証 |
| [PostEffect_ReadMe.md](PostEffect_ReadMe.md) | ポストエフェクトの一覧と使いどころ |

## ゲームの画面と設計の見直し

| 資料 | 内容 |
| --- | --- |
| [UITheme.md](UITheme.md) | UI の配色と共通部品 |
| [StatePatternReview.md](StatePatternReview.md) | State パターンでのリファクタリング |
| [Encapsulation.md](Encapsulation.md) | カプセル化のリファクタリング |
| [DesignPatternReview.md](DesignPatternReview.md) | State / Singleton 以外のデザインパターン (Object Pool・Strategy・Command) の適用 |
| [DataDrivenReview.md](DataDrivenReview.md) | if else / switch からデータテーブルへの置き換え (データドリブン) |

## 配布

| 資料 | 内容 |
| --- | --- |
| [ReleasePackaging.md](ReleasePackaging.md) | リリース版の作り方と、配布する素材の一覧 |
| [NVIDIA-RTX-SDK-LICENSE.txt](NVIDIA-RTX-SDK-LICENSE.txt) | DLSS (Streamline) のライセンス全文 |

## 計画と記録

| 資料 | 内容 |
| --- | --- |
| [AbsorbCity.md](AbsorbCity.md) | 「吸収して大きくなる」ゲームの設計と実装の記録 |
| [BattlePhasePlan.md](BattlePhasePlan.md) / [LaunchStagePlan.md](LaunchStagePlan.md) | 吸収のあとのフェーズの計画 |
| [SlopeTownDesign/](SlopeTownDesign/) | 坂の町の地形の設計図 |
| [UIDesign/chiritsumo/](UIDesign/chiritsumo/README.md) | 画面のデザイン案と、画像の書き出し方 |
| [LoadTimeOptimization.md](LoadTimeOptimization.md) | ロード時間の短縮 |
| [NeuralTextureCompression.md](NeuralTextureCompression.md) | テクスチャ圧縮 (NTC) の調査と実験 |
| [ClassCommentReview.md](ClassCommentReview.md) / [ExternalDataReview.md](ExternalDataReview.md) | 確認課題の対応 |
