# チリツモ (neo_Engine)

DirectX 12 の自作ゲームエンジン **neo_Engine** で作った 3D アクションゲーム **「チリツモ」** のリポジトリです。

小さなスライムで身の回りの物を飲み込んで大きくなり、飲み込んだ物を 3 つ合わせて武器を作り、積み木を壊します。

![ぼくの部屋](Docs/images/chiritsumo-room.png)

## 遊び方

1. **飲み込む**: 自分より小さい物を飲み込んで大きくなります。ステージは「ぼくの部屋」と「坂の町」です。
2. **武器づくり**: 飲み込んだ物から 3 つ選びます。物ごとの性質と形が、武器の撃ち方と見た目になります。
3. **こわす**: 作った武器で積み木を壊して点を取ります。続けて壊すとコンボになります。

![積み木を壊す](Docs/images/chiritsumo-blocks.png)

| 操作 | キーボード・マウス | Xbox コントローラー |
| --- | --- | --- |
| 移動 / カメラ | WASD / マウス | 左スティック / 右スティック |
| ジャンプ | Space | A |
| 飲み込む | 右クリック長押し | LT / X 長押し |
| 武器を撃つ | 左クリック長押し | RT 長押し |
| ポーズ (設定もここから) | Esc | メニューボタン |

設定では BGM と効果音の音量・カメラの速さ・コントローラーの上下反転と振動・映像を変えられます。

## エンジンの特徴

- **描画**: HDR ブルーム、GTAO、PBR、ポストエフェクト。対応 GPU では DLSS とレイトレーシングも使えます。
- **GPU 流体**: 粒子シミュレーションと表面の 3D 再構成で、スライムの体を表現します。
- **ECS とエディタ**: EnTT の ECS と、ImGui のエディタ (Hierarchy・Inspector・Scene / Game ビュー・Undo)。Ctrl+P で再生と停止。
- **データの JSON 化**: 配置・調整値・画面の文字はコードを直さずに変えられます ([Docs/GameData.md](Docs/GameData.md))。

## 動かすには

### 必要なもの
- Windows 10 / 11 (64 ビット) と、DirectX 12 に対応した GPU
- Visual Studio 2022 (「C++ によるデスクトップ開発」、ツールセット v143、Windows 10/11 SDK)

### ビルドと実行
1. `DirectXGame_New.sln` を Visual Studio 2022 で開きます。
2. 構成を選び、`DirectXGameApp` をスタートアップ プロジェクトにして実行します (F5)。

| 構成 | 用途 |
| --- | --- |
| `Development` | 普段の開発用。エディタが付き、検証用のシーンも使えます |
| `Debug` | デバッグ用 (最適化なし) |
| `Release` | 配布用。エディタと開発用の検証シーンを除き、配布確認用のシーンは残します |

### コードの整形と静的解析

`clang-format` / `clang-tidy` の導入手順と実行コマンドは [Docs/CodeQuality.md](Docs/CodeQuality.md) を参照してください。

### CI (自動ビルド・テスト)

GitHub Actions で、push / プルリクエスト時に整形チェック、Development ビルド、CPU の回帰テストを実行します。
品質レポートと失敗時のログも保存します。対象テストとマージ制限の設定は [Docs/CI.md](Docs/CI.md) を参照してください。

### DLSS について (任意)
DLSS を使う場合は、NVIDIA Streamline SDK を [`scripts/Setup-Streamline.ps1`](scripts/Setup-Streamline.ps1) で配置します。
ライセンスは [Docs/NVIDIA-RTX-SDK-LICENSE.txt](Docs/NVIDIA-RTX-SDK-LICENSE.txt) です。
配置しなくてもゲームは動きます (DLSS が使えないだけです)。

配布用のパッケージの作り方は [Docs/ReleasePackaging.md](Docs/ReleasePackaging.md) を参照してください。

## フォルダー構成

```
neo_Engine/
├─ Engine/       エンジン本体 (描画・GPU 流体・入力・音・シーン管理・ECS)
├─ Game/         ゲーム
│  ├─ Boot/      起動の準備
│  ├─ Scenes/    タイトル・セレクト・ゲーム
│  ├─ Systems/   毎フレームの処理 (ChronoSystem がチリツモ本編の中心)
│  ├─ Chrono/    ゲームのルール (エンジンに依存しない)
│  ├─ UI/        画面表示
│  ├─ Data/      JSON と設定の読み書き
│  └─ Editor/    エディタ
├─ Resources/    素材 (Data/ に JSON、Shaders/ に HLSL)
├─ tests/        単体テストと、ゲームを起動して確かめるテスト
├─ scripts/      素材の生成・配布の作成・品質チェック
├─ externals/    外部ライブラリ
└─ Docs/         資料 (目次は Docs/README.md)
```

## テスト

PowerShell で、リポジトリのフォルダーから実行します。

```powershell
# ルールの単体テスト
.\tests\Run-ChronoTests.ps1
.\tests\Run-SlimeLifeTests.ps1
.\tests\Run-SlimeTuningTests.ps1

# 起動からタイトルの表示演出完了まで5秒未満か確認 (計測結果と画像は tests/out/)
.\tests\Run-UISmoke.ps1 -Executable <ビルドした DirectXGameApp.exe> -Startup
# タイトル → セレクト → 本編 → タイトルと、3D 初期化の遅延も確認
.\tests\Run-UISmoke.ps1 -Executable <ビルドした DirectXGameApp.exe> -StartupTransitions

# ゲームを起動して、成長・ステージ進行・UI を確かめるスモークテスト
.\tests\Run-SlimeLifeSmoke.ps1 -Executable <ビルドした DirectXGameApp.exe>
.\tests\Run-SlimeLifeSmoke.ps1 -Executable <ビルドした DirectXGameApp.exe> -ProgressionOnly
.\tests\Run-UISmoke.ps1 -Executable <ビルドした DirectXGameApp.exe>
```

結果と画面の保存は `tests/out/` に出ます (Git の管理対象外です)。

## ドキュメント

資料の目次は [Docs/README.md](Docs/README.md) です。

## クラスコメント

確認課題 03_01「クラスコメント」の対応です。自作のすべてのクラスと構造体 (683 個) の定義のすぐ上に、
何をするクラスかを書いたコメント (`//`) があります。

- 方針と結果: [Docs/ClassCommentReview.md](Docs/ClassCommentReview.md)
- 確認のスクリプト: `python scripts/build/check_class_comments.py` (CI でも実行)

## 調整データの外部ファイル化

確認課題 02_02「調整データの外部ファイル化」の対応です。ステージの配置・敵の出現・調整値は `Resources/Data/` の JSON にあり、
書き換えて起動し直すだけで反映されます。

- 一覧: [Docs/GameData.md](Docs/GameData.md)
- 今回の対応 (部屋のステージの配置と明かりを `room_stage.json` へ): [Docs/ExternalDataReview.md](Docs/ExternalDataReview.md)

## クラス設計 (UML クラス図)

確認課題 01_05「UML クラス図」の提出物です。シーン管理と、ゲームシーンが持つシステム群のクラス設計を
UML クラス図にしました (継承・コンポジション・集約・依存を記号で表しています)。

- 画像: [Docs/UML/SceneSystem.png](Docs/UML/SceneSystem.png)
- 元の Mermaid 記法: [Docs/UML/SceneSystem.mmd](Docs/UML/SceneSystem.mmd)

![neo_Engine シーン / システムのクラス図](Docs/UML/SceneSystem.png)

## クレジット

音楽は Kevin MacLeod (incompetech.com, CC BY 4.0) と SackJo22 (CC BY 3.0) です。
効果音の素材・キーとボタンの絵・空の画像・フォント・外部ライブラリの出典とライセンスは
[Resources/Credits/](Resources/Credits/README.md) と、ゲーム内のクレジット画面にまとめています。
