"""The program icon, assets/bof4.ico: a vermilion seal on paper with IV cut out of it in gold.  python tools/make_icon.py"""
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
RED, GOLD, INK = (163, 38, 26, 255), (222, 170, 64, 255), (58, 18, 12, 255)


def icon(side=1024):
    out = Image.new("RGBA", (side, side))
    draw = ImageDraw.Draw(out)
    at = lambda *points: [(x * side / 256, y * side / 256) for x, y in points]
    draw.rounded_rectangle(at((6, 6), (250, 250)), side * 34 / 256, fill=INK)
    draw.rounded_rectangle(at((14, 14), (242, 242)), side * 28 / 256, fill=RED)
    draw.rounded_rectangle(at((26, 26), (230, 230)), side * 18 / 256, outline=GOLD, width=side * 5 // 256)
    for shade, dx, dy in ((INK, 4, 5), (GOLD, 0, 0)):          # serifs, stems and the V
        move = lambda points: at(*((x + dx, y + dy) for x, y in points))
        draw.polygon(move([(48, 66), (100, 66), (100, 80), (88, 84), (88, 172), (100, 176), (100, 190), (48, 190), (48, 176), (60, 172), (60, 84), (48, 80)]), fill=shade)
        draw.polygon(move([(106, 66), (154, 66), (154, 80), (145, 83), (165, 146), (185, 83), (174, 80), (174, 66), (212, 66), (212, 80), (202, 84), (168, 190), (152, 190), (116, 84), (106, 80)]), fill=shade)
    return out


if __name__ == "__main__":
    (ROOT / "assets").mkdir(exist_ok=True)
    icon().resize((512, 512), Image.LANCZOS).save(ROOT / "assets/bof4.ico", sizes=[(n, n) for n in (16, 24, 32, 48, 64, 128, 256)])
