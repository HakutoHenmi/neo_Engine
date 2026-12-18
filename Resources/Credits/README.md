# Third-party credits / 素材・ライブラリのクレジット

タイトル右下の CREDITS ボタンから、音楽とライブラリを閲覧できます。
効果音・絵・フォントの出典は、ゲーム内には出さず本書に記載します。

## Music
Kevin MacLeod (https://incompetech.com/), CC BY 4.0、タイトル曲 "Lamadio Tiado" は SackJo22, CC BY 3.0。
曲別の出典は Music.md および ../Sound/BGM/CREDITS.md、ライセンス原文は
../Sound/BGM/CC-BY-4.0.txt に同梱しています。音源は未加工、ゲーム内で音量と速さの調整・ループ再生をします。

## Sound effects
吸収モードの効果音: EZduzziteh, rubberduck (OpenGameArt), Kenney (Music Jingles), すべて CC0。
scripts/BuildDevourAudio.py で素材と合成音を組み合わせて作成。出典は ../Sound/Devour/CREDITS.md。

## Models / UI
- 部屋と町のモデル・絵・スライムの飛沫は、このゲームのために作ったものです (Blender: scripts/lowpoly、
  生成スクリプト: tests/GenerateSlimeMeshes.ps1 など)。
- Kenney: Input Prompts (1.5A)。キーとボタンの絵。https://www.kenney.nl/ — CC0 1.0.
  原文: ../Textures/UI/kenney_input-prompts_1.5/License.txt.
- Poly Haven: 空 "Kloppenheim 06 (Pure Sky)"。背景とスライムへの映り込み。CC0 1.0. See Skybox.md.

Release に同梱しない、開発用シーンとテストだけで使う素材:
- Quaternius: Ultimate Platformer Pack の Cube_Grass_Single.fbx (試験場の足場)。https://quaternius.com/ — CC0 1.0.
  原文: ../Models/Quaternius/License.txt.
- Poly Haven: boulder_01, grass_medium_02, asphalt_02, concrete_floor_worn_001。https://polyhaven.com/ — CC0 1.0.
- ambientCG: Grass004。https://ambientcg.com/view?id=Grass004 — CC0 1.0.

## Fonts
All fonts below are distributed under SIL Open Font License 1.1.
- Anton: Copyright 2020 The Anton Project Authors. ../Fonts/Anton/OFL.txt.
- Zen Kaku Gothic New: Copyright 2022 The Zen Kaku Gothic Project Authors. ../Fonts/ZenKakuGothicNew/OFL.txt.
- Rajdhani: Copyright (c) 2014 Indian Type Foundry. ../Fonts/Rajdhani/OFL.txt.
- M PLUS Rounded 1c: Copyright 2016 The Rounded M+ Project Authors.
  ../Fonts/MPLUSRounded1c/OFL.txt.
- Huninn (開発用ソースにのみ保持、Releaseには同梱しない): Copyright 2025 The Huninn Project Authors.
  ../Textures/fonts/Huninn/OFL.txt.

## Software
- Dear ImGui: Copyright (c) 2014-2023 Omar Cornut. MIT. See Dear-ImGui-LICENSE.txt.
- DirectXTex: Copyright (c) Microsoft Corporation. MIT (DirectXTex.h).
- JSON for Modern C++: Copyright (c) 2013-2022 Niels Lohmann. MIT (json.hpp).
- Assimp: Copyright (c) 2006-2023 assimp team. See Assimp-LICENSE.txt.
- stb_truetype: Copyright (c) 2017 Sean Barrett. See stb_truetype-LICENSE.txt.
- cpp-httplib: Copyright (c) 2026 Yuji Hirose. MIT (httplib.h).
- EnTT and ufbx: project contributors. Bundled source files do not contain a
  standalone license notice; confirm the matching upstream version's notice when packaging.

- NVIDIA Streamline (DLSS) / RTX Neural Texture Compression: NVIDIA Corporation. 配布物に同梱のライセンスを参照。

## 出典確認が必要な既存素材
今回の一覧は、リポジトリ内のライセンス原文・ソース・生成スクリプトで確認できた範囲です。
旧効果音 kettei.mp3 / suittikirikae.mp3 / idou.mp3 などと旧BGM1.mp3 / BGM2.mp3、
その他ライセンスファイルのない旧モデル・テクスチャについては、作者・入手元の記録が
見つからないため推測でクレジットを付けていません。kettei.mp3 / suittikirikae.mp3 は
2026-11-06 にゲームから外し、Release にも同梱していません。元の配布ページや購入・制作記録が確認できたら、表示と本書を追記してください。
