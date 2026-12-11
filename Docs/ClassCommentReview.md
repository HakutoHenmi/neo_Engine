# クラスコメントの追加

## 方針

確認課題「03_01 クラスコメント」に沿って、自作のすべてのクラスと構造体の定義に、クラスコメントを付けた。

- **対象**:git が管理する `Engine/` `Game/` `tests/` `scripts/` の `.h` `.hpp` `.cpp` `.inl`。外部のライブラリ (`Engine/ThirdParty/`) は除く。
  ヘッダーだけでなく、ソースファイルの中で定義したクラス・構造体 (関数の中の小さな構造体や、シェーダーへ渡す定数バッファの構造体も含む) にも付けた。
- **書き方**:定義のすぐ上の行に `//` で書く。このプロジェクトの既存のコメントがすべてこの形なので、それに統一した
  (資料の補足のとおり、XML 形式の `///` でなくても、統一されていればよい)。
  - `template<...>` の行は、コメントと定義の間に挟んでよい。
  - マクロの中の定義だけは、行をまたげないため `/* ... */ \` の形で書く (`REGISTER_SCRIPT`)。
- **内容**:「何を表す・何をするクラスか」を 1 行で書く。単一責任の原則に沿って 1 つの役割を書き、
  構造体はどんな値の組か (例: 「点光源 (シェーダーの定数バッファと同じ並び)」) を書いた。
  RAII の型・Command パターン・Observer パターンなど、使い方の決まりがあるものはそれも書いた。

## 結果

| | 数 |
| --- | --- |
| クラス・構造体の定義 | 683 |
| もともとコメントがあった | 417 |
| 今回コメントを足した | 266 (125 ファイル) |
| コメントの無い定義 | 0 |

コードの中身は変えていない (コメントの行を足しただけ)。Release でビルドが通ることを確かめた。

例 (`Engine/Core/CommandHistory.h`):

```cpp
// 元に戻す / やり直しができる 1 つの操作 (Command パターン)
class ICommand {
```

例 (関数の中の構造体、`Game/Systems/RoomStageSets.cpp`):

```cpp
// 将棋盤の上の駒 1 枚 (種類と升目の列・段)
struct Piece {
```

## これからも守るための確認

[`scripts/build/check_class_comments.py`](../scripts/build/check_class_comments.py) が、すべての定義のすぐ上にコメントがあるかを調べる。
コメントの無い定義があれば、場所を一覧にして失敗する。CI (`.github/workflows/ci.yml` の「Check class comments」) でも毎回実行する。

```powershell
python scripts/build/check_class_comments.py
```

## Concepts によるテンプレートの制約

資料の Appendix のとおり、クラステンプレートは制約をコメントだけでなくコードにも書けるか検討した。
このプロジェクトは C++20 (`stdcpp20`) なので、`concepts` が使える。

- `Engine::ObjectPool<T>` (`Engine/Core/ObjectPool.h`):始めにすべての要素を `T{}` で作り、それをコピーして並べるので、
  `T` は既定の値で作れて (`std::default_initializable`)、コピーで作れる (`std::copy_constructible`) 必要がある。
  これを `requires` で書いた。条件を満たさない型を使うと、プールの中の深い所ではなく、使った場所で分かりやすいエラーになる。
- そのほかのテンプレート (`ComponentArray<T>` など) は、どんな型でも受け取れる作りなので、制約は付けていない。
