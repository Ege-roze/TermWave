"""Synthetic artwork only; Pillow is required to regenerate, not to run tests."""
from pathlib import Path
from PIL import Image

root = Path(__file__).parent / "fixtures"
image = Image.new("RGB", (512, 512))
for y in range(512):
    for x in range(512):
        image.putpixel((x,y), ((255,0,0) if x % 8 < 4 else (0,255,0)) if y < 256
                       else ((0,0,255) if x % 8 < 4 else (255,255,255)))
image.save(root / "detail.png")
for y in range(512):
    for x in range(512):
        image.putpixel((x,y), (x//2,y//2,(x+y)//4))
image.save(root / "gradient.png")
large = Image.new("RGB", (6000,6000), (10,190,170))
large.save(root / "large-cover.jpg", quality=90)
Image.new("RGB", (8192,8192), (0,0,0)).save(root / "too-many-pixels.png", optimize=True)
for ext in ["bmp", "gif"]:
    Image.new("RGB", (32,32), (10,190,170)).save(root / f"teal.{ext}")
