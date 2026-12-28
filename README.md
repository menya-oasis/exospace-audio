# ExoSpace

ステレオの音楽やパソコンの音を、ヘッドホンで空間的に聴くためのアプリです。ブラウザで動き、スマホにも入れられます (PWA)。

## 開く

| | |
|---|---|
| ExoSpace について (紹介ページ) | https://menya-oasis.github.io/exospace-audio/about.html |
| ExoSpace Mobile (スマホ・パソコン) | https://menya-oasis.github.io/exospace-audio/ |
| ExoSpace ASMR | https://menya-oasis.github.io/exospace-audio/asmr.html |
| N1・N2 聴き合わせ | https://menya-oasis.github.io/exospace-audio/n1n2.html |
| 耳形HRTFラボ | https://menya-oasis.github.io/exospace-audio/ear.html |
| Windows 用ランチャー | [`pc-launcher/`](pc-launcher/) (パソコン全体の音に掛けます。VB-CABLE が必要です) |

作者は Android の Chrome と、Windows の Chrome / Edge で使っています。ほかの環境では確かめていません。ヘッドホンで使ってください。

## 作り方

- 最終的な判断は、作者の耳です。
- 変更は、前の版と比べて測ってから入れます。
- 「試験中」のモードや機能は、聴き比べが終わっていないものです。切り替えスイッチの初期状態は「切」で、切のときの音は変更前と同じです。

## モード

重さは、軽くする前 (rev125) の Pro 11 v4 を 1 としたおおよその目安です (EQ と HRTF、正面の初期反射 CER の分は別にかかります)。重いモードは、古いスマホでは音が途切れることがあります。

| 分類 | モード | 重さ |
|---|---|---|
| よく使う | クロスフィードのみ | 0.2 |
| | Pro 11 v4 | 0.4 |
| | Pro 13 | 1.1 |
| | Pro 14 v2 | 0.7 |
| | Pro 22 | 0.8 |
| | AIR 8 | 1.3 |
| | ROOM | 1.1 |
| | Pro 20 | 2.6 |
| 試験中 | ROOM 2 | 1.2 |
| | 融合の厚み | 0.3 |
| | 胸の距離 | 1.2 |
| | 点と面 | 0.9 |
| | AIR Lite | 0.7 |
| | COUPLED 隣室 | 0.7 |
| | Pro 23 恒常場 | 0.7 |
| | FIELD | 0.8 |
| | HI-END | 0.9 |
| | AIR 9 | 1.2 |
| その他 | Pro 10 v3 | 0.8 |
| | Pro 12 v2 | 1.1 |
| | Pro 21 | 0.7 |

「残響をなめらかに (VFM・試験中)」のスイッチは、Pro 23・AIR Lite・FIELD・AIR 8・Pro 20・AIR 9 にあります。入れると、上の重さより 1 割前後増えます (AIR 8・AIR 9・Pro 20 はほとんど変わりません)。

音がブツブツ途切れる機種では、再生設定の「先に作ってためる再生 (試験中)」を試してください。空間処理した音を約 8 秒先まで作っておき、それを流します。モードや設定の変化は 1 秒前後遅れて音に出ます。初期はオフです。

「曲の書き出し (試験中)」では、いまの設定を掛けた曲を FLAC / AAC / WAV に保存できます (AAC は、ブラウザが対応している場合だけ)。再生中に空間処理をしないので、ふだんの音楽プレーヤーや古い機種でも、重いモードの音を途切れずに聴けます。

重い計算は WebAssembly (SIMD) で動きます。Pro 10 v3・12 v2・13 は音色の補正とクロスフィードだけ、AIR Lite は正面の初期反射だけです (元のコード: `wasm/exo_wk.c`)。使えないブラウザでは、同じ計算の JavaScript 版に自動で切り替わります。

次の改良版 (試験中) の項目は、初期はオフです。切ると今までと同じ音です。

- Pro 20「声の反射を並べ直す」: 正面の初期反射 4 本の角度と時間差を変え、中央の声の左右の相関が負になる帯域をなくします。重さは同じです。
- HI-END「低音の凸凹をならす」: 部屋の響きが 70〜400 Hz に作る山と谷を、EQ 5 個で浅くします。重さはほぼ同じです。
- HI-END「横の反射を散らす」: 左右の壁からの反射を強める分を、細かく散らばった反射に替えます。重さは同じです。
- ROOM「残響の長さ」(スライダー、0 = 今までと同じ): 響きの減り方を 0.15〜1.2 秒に合わせます。「手拍子で部屋を測る」で、いまいる部屋の残響時間をマイクで測って合わせられます (音は端末の中で計算し、保存も送信もしません)。
- ROOM「声の響きを減らす」: 中央の声だけ、後ろの響きを 3 dB 下げます (Ver 3・4)。重さは約 4 割増えます。

## 参考にした文献・規格

- Schlecht & Habets, "Scattering in Feedback Delay Networks" (IEEE/ACM TASLP, 2020): 残響をなめらかにするスイッチ (VFM = velvet feedback matrix)
- Algazi, Avendano & Duda (2001): 頭の寸法から等価な球の半径を求める式
- CIPIC データベース: 頭の高さの平均値
- ISO 226: 音量による聞こえ方の補正
- ISO 9613-1: ROOM の空気による高域の減衰
- Das, Abel & Canfield-Dafilou, "Delay Network Architectures for Room and Coupled Space Modeling" (DAFx-20): COUPLED の残響 (GFDN)

これらは考え方や数式を参考にしたもので、文献のデータそのものは含みません。

## 使用条件

Copyright (c) 2026 麺屋おあしす (Menya Oasis). All rights reserved.

このリポジトリのコード、画像、実行ファイル (`pc-launcher/` を含む) は、作者の許可なく、コピー、改変、再配布、再利用、ほかのプロジェクトへの組み込みをすることはできません。ブラウザで開いて、個人で聴くことは自由です。

GitHub の利用規約により、公開リポジトリは GitHub 上で閲覧とフォークができますが、それは上の許可にはあたりません。
