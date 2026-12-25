"""ICON0.PNG of SNDBENCH (144x80, PSPBench style): four voices -> one mix."""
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
d.text((72, 11), "SNDBENCH", font=font(16), fill=(240, 240, 255), anchor="mm")
import math
C = [(70, 120, 220), (90, 210, 140), (240, 150, 50), (60, 210, 220)]
W, G = (180, 190, 215), (240, 200, 80)
for k in range(4):                                                             # voices -> one mix
    y = 28 + k * 10
    d.line([(10 + x, y + round(3 * math.sin(x * (0.35 + 0.22 * k)))) for x in range(44)], fill=C[k])
    d.line([(58, y), (72, 43)], fill=W)
d.polygon([(74, 38), (80, 43), (74, 48)], fill=G)
d.line([(86 + x, 43 + round(sum(4 * math.sin(x * (0.35 + 0.22 * k)) for k in range(4)))) for x in range(48)], fill=G)
d.text((72, 72), "SPU2 voices to a mix", font=font(9), fill=W, anchor="mm")
im.save(os.path.join(HERE, "ICON0.PNG"))
im.save(os.path.join(HERE, "..", "docs", "images", "sndbench_icon.png"))
im.resize((576, 320), 0).save(os.path.join(os.environ.get("TEMP", "/tmp"), "sndbench4x.png"))
