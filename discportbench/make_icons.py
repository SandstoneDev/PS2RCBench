"""ICON0.PNG of DISCPORTBENCH (144x80, PSPBench style): a disc, the Memory Stick, sectors."""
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
d.text((72, 11), "DISCPORTBENCH", font=font(14), fill=(240, 240, 255), anchor="mm")
B, O, W, G = (70, 120, 220), (240, 150, 50), (180, 190, 215), (90, 210, 140)
d.ellipse([12, 26, 46, 60], outline=B, width=3)                                  # the disc
d.ellipse([25, 39, 33, 47], outline=B, width=2)
d.line([(52, 43), (68, 43)], fill=W, width=2)
d.polygon([(66, 39), (72, 43), (66, 47)], fill=W)
d.polygon([(82, 26), (104, 26), (104, 60), (76, 60), (76, 32)], outline=O, width=2)  # the Memory Stick
for k in range(4):
    d.line([(83 + 5 * k, 29), (83 + 5 * k, 35)], fill=O)
for k in range(4):                                                               # sectors
    d.rectangle([112, 27 + 9 * k, 130, 33 + 9 * k], fill=G if k < 3 else (60, 70, 100))
d.text((72, 71), "2 KB sectors from files", font=font(9), fill=W, anchor="mm")
im.save(os.path.join(HERE, "ICON0.PNG"))
im.save(os.path.join(HERE, "..", "docs", "images", "discportbench_icon.png"))
im.resize((576, 320), 0).save(os.path.join(os.environ.get("TEMP", "/tmp"), "discportbench4x.png"))
