"""Image textures painted for the ad (run with system Python + Pillow, not inside Blender).

T_Car_LicencePlate.png - number plate with embossed-looking characters, edge wear and dirt.
"""
import os, random
from PIL import Image, ImageDraw, ImageFont, ImageFilter

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Textures")
os.makedirs(OUT, exist_ok=True)
FONT = "/usr/share/fonts/TTF/DejaVuSansCondensed-Bold.ttf"

W, H = 1040, 240
img = Image.new("RGB", (W, H), (236, 233, 222))
d = ImageDraw.Draw(img)
d.rounded_rectangle((6, 6, W - 7, H - 7), radius=22, outline=(25, 25, 30), width=10)
try:
    f = ImageFont.truetype(FONT, 170)
except OSError:
    f = ImageFont.load_default()
text = "WWN 2026"
tw = d.textlength(text, font=f)
d.text(((W - tw) / 2 + 3, 32 + 3), text, font=f, fill=(150, 148, 140))   # emboss shadow
d.text(((W - tw) / 2, 32), text, font=f, fill=(22, 24, 30))
rnd = random.Random(3)
dirt = Image.new("L", (W, H), 0)
dd = ImageDraw.Draw(dirt)
for _ in range(900):                                   # road grime speckles
    x, y, r = rnd.randrange(W), rnd.randrange(H), rnd.uniform(1, 6)
    dd.ellipse((x - r, y - r, x + r, y + r), fill=rnd.randrange(40, 140))
for _ in range(30):                                    # scratches
    x, y = rnd.randrange(W), rnd.randrange(H)
    dd.line((x, y, x + rnd.randrange(-80, 80), y + rnd.randrange(-10, 10)), fill=110, width=2)
dirt = dirt.filter(ImageFilter.GaussianBlur(1.2))
grime = Image.new("RGB", (W, H), (70, 62, 50))
img = Image.composite(grime, img, dirt)
img.save(os.path.join(OUT, "T_Car_LicencePlate.png"))
print("wrote", os.path.join(OUT, "T_Car_LicencePlate.png"))
