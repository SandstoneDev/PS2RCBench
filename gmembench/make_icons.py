"""ICON0.PNG of GMEMBENCH (144x80, PSPBench style): one guest window, four PSP memories."""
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
d.text((72, 11), "GMEMBENCH", font=font(16), fill=(240, 240, 255), anchor="mm")
C = [(70, 120, 220), (90, 210, 140), (240, 150, 50), (60, 210, 220)]
W, G = (180, 190, 215), (240, 200, 80)
d.rectangle([10, 30, 38, 58], outline=G, width=2)                              # the guest's window
for y in (37, 44, 51):
    d.line([15, y, 33, y], fill=W)
for k, (name, w) in enumerate(((("RAM"), 46), ("VOLATILE", 34), ("VRAM", 26), ("SPAD", 10))):
    y = 25 + 10 * k
    d.line([40, 44, 56, y + 3], fill=G)
    d.rectangle([58, y, 58 + w // 2 + 4, y + 6], fill=C[k])
    d.text((92, y + 3), name, font=font(8), fill=W, anchor="lm")
d.text((72, 72), "guest memory", font=font(9), fill=W, anchor="mm")
im.save(os.path.join(HERE, "ICON0.PNG"))
im.save(os.path.join(HERE, "..", "docs", "images", "gmembench_icon.png"))
im.resize((576, 320), 0).save(os.path.join(os.environ.get("TEMP", "/tmp"), "gmembench4x.png"))
