"""Regenerate the bundled ASCII atlas with Pillow and DejaVu 2.37."""
from PIL import Image, ImageDraw, ImageFont

with open("arm/font.raw", "wb") as atlas:
    for family, size in [("SansMono", 14), ("Sans", 14), ("Sans-Bold", 14)]:
        font = ImageFont.truetype(f"DejaVu{family}.ttf", size)
        for code in range(32, 127):
            cell = Image.new("L", (16, 18))
            ImageDraw.Draw(cell).text((0, 0), chr(code), fill=255, font=font)
            atlas.write(bytes([round(font.getlength(chr(code)))]) + cell.tobytes())
