"""ICON0.PNG of MEPORTBENCH (144x80, PSPBench style): jobs to the ME, results back."""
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
d.text((72, 11), "MEPORTBENCH", font=font(16), fill=(240, 240, 255), anchor="mm")
B, O, W, G = (70, 120, 220), (240, 150, 50), (180, 190, 215), (90, 210, 140)
for x, c, t in ((14, B, "CPU"), (98, O, "ME")):                                  # two cores, jobs in between
    d.rounded_rectangle([x, 30, x + 32, 56], 4, outline=c, width=2)
    d.text((x + 16, 43), t, fill=c, anchor="mm")
for k in range(4):
    d.rectangle([54 + 10 * k, 33, 60 + 10 * k, 39], fill=G if k < 3 else W)
d.line([(50, 36), (94, 36)], fill=W)
d.polygon([(92, 33), (97, 36), (92, 39)], fill=W)
d.line([(52, 50), (96, 50)], fill=G)
d.polygon([(54, 47), (49, 50), (54, 53)], fill=G)
d.text((72, 72), "work for the 2nd CPU", font=font(9), fill=W, anchor="mm")
im.save(os.path.join(HERE, "ICON0.PNG"))
im.save(os.path.join(HERE, "..", "docs", "images", "meportbench_icon.png"))
im.resize((576, 320), 0).save(os.path.join(os.environ.get("TEMP", "/tmp"), "meportbench4x.png"))
