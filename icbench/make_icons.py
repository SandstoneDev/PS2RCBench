"""ICON0.PNG of ICBENCH (144x80, PSPBench style): code blocks in memory, few of them fit the instruction cache."""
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
d.text((72, 11), "ICBENCH", font=font(16), fill=(240, 240, 255), anchor="mm")
C = [(70, 120, 220), (90, 210, 140), (240, 150, 50), (60, 210, 220)]
for y in range(4):
    for x in range(9):
        hot = (x * 5 + y * 3) % 7 == 0
        d.rectangle([8 + 8 * x, 25 + 9 * y, 13 + 8 * x, 31 + 9 * y], fill=C[(x + y) % 4] if hot else (52, 60, 84))
d.line([84, 42, 96, 42], fill=(240, 200, 80), width=2)
d.polygon([(96, 38), (102, 42), (96, 46)], fill=(240, 200, 80))
d.rectangle([107, 28, 135, 56], outline=(240, 200, 80))
for k in range(4):
    d.rectangle([111 + 12 * (k & 1), 32 + 12 * (k >> 1), 119 + 12 * (k & 1), 40 + 12 * (k >> 1)], fill=C[k])
d.text((72, 72), "code size and placement", font=font(9), fill=(180, 190, 215), anchor="mm")
im.save(os.path.join(HERE, "ICON0.PNG"))
im.save(os.path.join(HERE, "..", "docs", "images", "icbench_icon.png"))
im.resize((576, 320), 0).save(os.path.join(os.environ.get("TEMP", "/tmp"), "icbench4x.png"))
