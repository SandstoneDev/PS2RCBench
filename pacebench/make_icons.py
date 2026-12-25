"""ICON0.PNG of PACEBENCH (144x80, PSPBench style): frames against the vblanks of the display."""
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
d.text((72, 11), "PACEBENCH", font=font(17), fill=(240, 240, 255), anchor="mm")
B, O, W, G = (70, 120, 220), (240, 150, 50), (180, 190, 215), (90, 210, 140)
for k in range(7):                                                               # vblanks of the display
    d.line([(15 + 19 * k, 28), (15 + 19 * k, 60)], fill=(60, 70, 100))
for x0, x1, c in ((15, 40, B), (53, 82, B), (91, 124, O)):                       # frames, the last one is late
    d.rectangle([x0, 32, x1, 41], fill=c)
for x0, x1 in ((53, 91), (91, 129)):                                             # what the screen shows
    d.rectangle([x0 + 1, 48, x1 - 1, 57], fill=G)
d.text((72, 71), "guest time, real time", font=font(10), fill=W, anchor="mm")
im.save(os.path.join(HERE, "ICON0.PNG"))
im.save(os.path.join(HERE, "..", "docs", "images", "pacebench_icon.png"))
im.resize((576, 320), 0).save(os.path.join(os.environ.get("TEMP", "/tmp"), "pacebench4x.png"))
