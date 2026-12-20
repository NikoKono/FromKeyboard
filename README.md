# FromKeyboard

DirectX 11 と Live2D Cubism Core を使って作った、2D ゲームの就職作品です。

## 開発環境
- Windows 11
- Visual Studio 2022（C++、プラットフォームツールセット v143）
- DirectX 11
- Live2D Cubism SDK for Native（Cubism Core のみ使用）
- Dear ImGui（開発用のツール画面）

## ビルドの手順
1. このリポジトリをダウンロードする
2. Live2D Cubism Core を用意する（下の「このリポジトリに含めていないもの」を参照）
3. `DX22_01_plane.vcxproj` を Visual Studio 2022 で開く
4. 構成を `Debug` または `Release`、プラットフォームを `x64` にしてビルドする

## このリポジトリに含めていないもの
### Live2D Cubism Core
Live2D 社のライセンス（Live2D Proprietary Software License）のため、このリポジトリには含めていません。
1. Live2D 公式サイトから「Cubism SDK for Native」をダウンロードする
2. 中の `Core` フォルダを、`assets/animation/Live2D/Core` に置く

### BGM・効果音
フリー素材サイトの素材を使っているため、再配布せずに除いています。
`sounds` フォルダが無い場合も、音が鳴らないだけでゲームは動きます。
