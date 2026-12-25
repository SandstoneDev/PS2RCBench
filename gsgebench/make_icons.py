"""ICON0.PNG of GSGEBENCH (144x80, PSPBench style): GS order -> GE order -> a strip."""
import os
from PIL import Image, ImageDraw, ImageFont


def font(size):
    for f in ("C:/Windows/Fonts/arialbd.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"):
        if os.path.exists(f):
            return ImageFont.truetype(f, size)
    return ImageFont.load_default(size)


HERE = os.path.dirname(os.path.abspath(__file__))
im = Image.new("RGB", (144, 80), (16, 20, 32))
d = ImageDraw.Draw(im)
d.text((72, 11), "GSGEBENCH", font=font(16), fill=(240, 240, 255), anchor="mm")
C = [(70, 120, 220), (90, 210, 140), (240, 150, 50), (60, 210, 220)]
W, G = (180, 190, 215), (240, 200, 80)
ORDER = [0, 5, 10, 15, 6, 3, 12, 9, 11, 14, 1, 4, 13, 8, 7, 2]                 # scrambled tiles -> tiles in order
for k in range(16):
    for x0, n in ((14, ORDER[k]), (58, k)):
        x, y = x0 + k % 4 * 8, 27 + k // 4 * 8
        d.rectangle([x, y, x + 6, y + 6], fill=C[n // 4])
for x in (49, 93):
    d.polygon([(x, 38), (x + 6, 42), (x, 46)], fill=G)
P = [(104, 56), (110, 28), (116, 56), (122, 28), (128, 56), (134, 28)]         # a strip
for a, b in list(zip(P, P[1:])) + list(zip(P, P[2:])):
    d.line([a, b], fill=W)
d.text((72, 72), "PS2 graphics to GE", font=font(9), fill=W, anchor="mm")
im.save(os.path.join(HERE, "ICON0.PNG"))
im.save(os.path.join(HERE, "..", "docs", "images", "gsgebench_icon.png"))
im.resize((576, 320), 0).save(os.path.join(os.environ.get("TEMP", "/tmp"), "gsgebench4x.png"))
