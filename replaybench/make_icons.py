"""ICON0.PNG of REPLAYBENCH (144x80, PSPBench style): functions scattered and in order."""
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
d.text((72, 11), "REPLAYBENCH", font=font(16), fill=(240, 240, 255), anchor="mm")
C = [(70, 120, 220), (240, 150, 50), (90, 210, 140)]
W = (180, 190, 215)
for y, seq in ((27, "0120210120"), (47, "0000111222")):                          # functions scattered, then sorted
    for k, c in enumerate(seq):
        d.rectangle([13 + 12 * k, y, 22 + 12 * k, y + 11], fill=C[int(c)])
d.line([(72, 40), (72, 45)], fill=W)
d.text((72, 71), "link order, real calls", font=font(10), fill=W, anchor="mm")
im.save(os.path.join(HERE, "ICON0.PNG"))
im.save(os.path.join(HERE, "..", "docs", "images", "replaybench_icon.png"))
im.resize((576, 320), 0).save(os.path.join(os.environ.get("TEMP", "/tmp"), "replaybench4x.png"))
