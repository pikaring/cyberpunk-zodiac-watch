#!/usr/bin/env python3
"""十二支の筆文字画像を作る。

Yuji Boku で1文字ずつ4倍の大きさに描いて縮小し、濃さを3段階
（透明・暗いティール・ティール）に分けた2ビットのパレットPNGにする。
文字の外形の中心を画像の中心に合わせるので、時計側では画像の中心を
円周上の点に置くだけでよい。

使い方: python3 tools/make_kanji_images.py   （Pillow が必要）
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
FONT = ROOT / "tools" / "YujiBoku-zodiac.ttf"
OUT = ROOT / "resources" / "images"
CHARS = "子丑寅卯辰巳午未申酉戌亥"
EM = 22          # 文字の大きさ (px)
SIZE = 26        # 画像の一辺 (px)
SS = 4           # 縮小前の倍率
LOW, HIGH = 64, 170   # 濃さの境目 (0-255)

# パレット: 0=透明, 1=暗いティール (0,85,85), 2=ティール (0,170,170)
PALETTE = [0, 0, 0, 0, 85, 85, 0, 170, 170, 255, 255, 255]


def render(ch, font):
    big = SIZE * SS
    im = Image.new("L", (big * 2, big * 2), 0)
    ImageDraw.Draw(im).text((big // 2, big // 2), ch, font=font, fill=255)
    x0, y0, x1, y1 = im.getbbox()
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    left, top = round(cx - big / 2), round(cy - big / 2)
    im = im.crop((left, top, left + big, top + big))
    return im.resize((SIZE, SIZE), Image.LANCZOS)


def main():
    font = ImageFont.truetype(str(FONT), EM * SS)
    OUT.mkdir(parents=True, exist_ok=True)
    for i, ch in enumerate(CHARS):
        gray = render(ch, font)
        idx = gray.point(lambda v: 0 if v < LOW else (1 if v < HIGH else 2))
        out = Image.frombytes("P", (SIZE, SIZE), idx.tobytes())
        out.putpalette(PALETTE)
        out.save(OUT / f"kanji_{i:02d}.png", transparency=0, bits=2)
        print(ch, f"kanji_{i:02d}.png")


if __name__ == "__main__":
    main()
