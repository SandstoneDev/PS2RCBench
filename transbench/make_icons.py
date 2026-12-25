"""ICON0.PNG of TRANSBENCH (144x80, PSPBench style): a guest instruction and what it becomes per back-end level."""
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
d.text((72, 11), "TRANSBENCH", font=font(16), fill=(240, 240, 255), anchor="mm")
d.rectangle([8, 34, 36, 52], fill=(70, 120, 220))
d.text((22, 43), "EE", font=font(11), fill=(240, 240, 255), anchor="mm")
d.line([40, 43, 52, 43], fill=(240, 200, 80), width=2)
d.polygon([(52, 39), (58, 43), (52, 47)], fill=(240, 200, 80))
for y, w, c in ((26, 74, (240, 150, 50)), (35, 50, (240, 200, 80)), (44, 34, (90, 210, 140)), (53, 16, (60, 210, 220))):
    for x in range(0, w, 8):
        d.rectangle([63 + x, y, 63 + x + 5, y + 5], fill=c)
d.text((72, 72), "guest code cost per codegen", font=font(9), fill=(180, 190, 215), anchor="mm")
im.save(os.path.join(HERE, "ICON0.PNG"))
im.save(os.path.join(HERE, "..", "docs", "images", "transbench_icon.png"))
