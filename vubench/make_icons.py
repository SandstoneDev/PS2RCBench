"""ICON0.PNG of VUBENCH (144x80, PSPBench style): a VU vector goes to FPU lanes or to one VFPU vector."""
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
d.text((72, 11), "VUBENCH", font=font(16), fill=(240, 240, 255), anchor="mm")
C = [(70, 120, 220), (90, 210, 140), (240, 150, 50), (60, 210, 220)]
W, G = (180, 190, 215), (240, 200, 80)
for k in range(4):
    d.rectangle([24 + 8 * k, 38, 30 + 8 * k, 48], fill=C[k])                     # the VU register
    d.rectangle([84 + 9 * k, 24, 89 + 9 * k, 30], fill=C[k])                     # four separate operations
    d.rectangle([84 + 8 * k, 53, 90 + 8 * k, 60], fill=C[k])                     # one vector operation
d.rectangle([81, 50, 118, 63], outline=G)
for y in (28, 57):
    d.line([58, 43, 74, y], fill=G, width=2)
    d.polygon([(72, y - 3), (79, y), (72, y + 3)], fill=G)
d.text((12, 43), "VU", font=font(9), fill=W, anchor="mm")
d.text((132, 27), "FPU", font=font(8), fill=W, anchor="mm")
d.text((132, 57), "VFPU", font=font(8), fill=W, anchor="mm")
d.text((72, 72), "vector unit code", font=font(9), fill=W, anchor="mm")
im.save(os.path.join(HERE, "ICON0.PNG"))
im.save(os.path.join(HERE, "..", "docs", "images", "vubench_icon.png"))
im.resize((576, 320), 0).save(os.path.join(os.environ.get("TEMP", "/tmp"), "vubench4x.png"))
