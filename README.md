# cyberpunk-zodiac-watch

Pebble Round 2（gabbro、260×260 の丸型）用のサイバーパンク風ウォッチフェイスです。

![プレビュー](docs/preview.png)

## 表示

- 外周は、60本の目盛りで1時間の分を表します。過ぎた分の目盛りがシアンに点灯し、時間が進むにつれて、リングが満ちていきます。現在の分の目盛りは、1秒ごとにマゼンタと白で点滅します。
- 内側のリングには、十二支の文字（子、丑、寅、卯、辰、巳、午、未、申、酉、戌、亥）が12個並びます。いまの時辰の文字は白で表示し、その外側の円弧をマゼンタの太い線にします。子は23時から1時までで、2時間ごとに次の文字に進みます。
- 中央には、電池残量、時刻、曜日と日付、下の英文（`MIDNIGHT COURIER` と `2078` の2行）を出します。電池のバーは、31%以上でシアン、16〜30%で琥珀、15%以下でマゼンタになります。充電中は `CHG` と表示します。

下の英文は、`src/c/zodiac.c` の `TAGLINE_1`（1行目）と `TAGLINE_2`（2行目）で変えられます。

## 設定画面

時計のアプリから設定画面を開き、外周に出すものを選びます。

| モード | 外周の目盛り | 中央下の表示 |
|---|---|---|
| 時間 | 1時間の分の進み | 英文（`MIDNIGHT COURIER 2078`） |
| ポモドーロタイマー | 作業または休憩の経過 | `WORK 14:43` のような残り時間 |
| 1日のタイムライン | いまの区間（作業、休憩、睡眠）の経過 | 同上（1時間以上は `WORK 3h12m`） |

![3つのモード](docs/modes.png)

左から、時間、ポモドーロ（残り1分10秒）、1日のタイムライン（作業の残り48分）、1日のタイムライン（睡眠中、残り19時間48分）です。

- 休憩は紫、睡眠は青で、点灯した目盛りと、中央下の文字の色が変わります。
- ポモドーロでは、設定を保存した時刻から数え始めます。区間が切り替わるときに、時計が長く振動します。
- 1日のタイムラインは、起床、始業、昼休み開始、昼休み終了、終業、就寝の6つの時刻で決まります。

設定画面のページは `docs/config.html` です。GitHub Pages で公開し、`src/pkjs/index.js` の `CONFIG_URL` にそのアドレスを書きます。

## フォント

| 用途 | フォント | サイズ |
|---|---|---|
| 時刻 | Orbitron Bold | 42px |
| 日付 | Orbitron Bold | 15px |
| 電池残量、タイマーの残り時間 | Orbitron Bold | 11px |
| ロゴ | Orbitron Bold | 9px |
| 十二支の文字 | Noto Sans CJK JP Bold | 22px |

- Orbitron は SIL Open Font License 1.1 です（`resources/fonts/OrbitronBold-LICENSE.txt`）。使う文字だけをリソースにしています。
- ロゴ用の `OrbitronBold-logo.ttf` は、9px でも読めるように、「I」の左右に約0.5pxずつ余白を足したものです。余白がないと、「ID」がつながって「O」に見えます。
- 十二支の文字は、Noto Sans CJK JP Bold から12文字だけを取り出したものです（`resources/fonts/NotoSansCJKjp-Bold-zodiac.ttf`）。ライセンスは SIL Open Font License 1.1 で、`resources/fonts/NotoSansCJK-LICENSE.txt` にあります。

## 十二支の文字の位置

文字の中心を、画面の中心（130, 130）から半径90pxの円周上に置いています。文字を描く枠の左上ではなく、字形の中心で合わせています。

字形の中心は、文字ごとに枠の中で少しずつ違います。そのため `src/c/zodiac.c` の `KANJI_ADJ` に、文字ごとの補正値（x, y のピクセル）を持たせています。エミュレータで測ると、12文字とも中心の誤差が1px以内です。フォントやサイズを変えたときは、`scripts/measure_kanji.py` で測り直し、`KANJI_ADJ` を更新してください。

```
pebble screenshot --qemu localhost:<ポート> shot.png
python3 scripts/measure_kanji.py shot.png
```

## ビルド

gabbro に対応した SDK（4.33 以降。4.44 で確認）が必要です。

```
pebble build
```
