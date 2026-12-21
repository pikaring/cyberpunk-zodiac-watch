# cyberpunk-zodiac-watch

Pebble Round 2（gabbro、260×260 の丸型）用のサイバーパンク風ウォッチフェイスです。

![プレビュー](docs/preview.png)

## 表示

- 外周は、60本の目盛りで1時間の分を表します。過ぎた分の目盛りがシアンに点灯し、時間が進むにつれて、リングが満ちていきます。現在の分の目盛りは、1秒ごとにマゼンタと白で点滅します。
- 内側のリングには、十二支の文字（子、丑、寅、卯、辰、巳、午、未、申、酉、戌、亥）が12個並びます。いまの時辰の文字は白で表示し、その外側の円弧をマゼンタの太い線にします。子は23時から1時までで、2時間ごとに次の文字に進みます。
- 中央には、電池残量、時刻、曜日と日付、下の英文（`MIDNIGHT COURIER 2078`）を出します。電池残量が20%以下になると、バーがオレンジに変わります。充電中は `CHG` と表示します。

下の英文は、`src/c/zodiac.c` の `TAGLINE` で変えられます。

## フォント

- 時刻と日付は Orbitron、英文と電池残量は Saira Semi Condensed です。どちらも SIL Open Font License です。
- 十二支の文字は IPAゴシックから、この12文字だけを取り出したものです（`resources/fonts/IPAGothic-zodiac.ttf`）。ライセンスは `resources/fonts/IPAGothic-LICENSE.txt` にあります。

## ビルド

gabbro に対応した SDK（4.33 以降。4.44 で確認）が必要です。

```
pebble build
```
