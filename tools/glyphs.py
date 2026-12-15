"""Build the bundled ASCII atlas using Pillow, DejaVu Sans Mono and Lato."""
from PIL import Image, ImageDraw, ImageFont

with open("arm/font.raw", "wb") as atlas:
    for face, size in [("DejaVuSansMono", 14), ("Lato-Medium", 16), ("Lato-Bold", 16)]:
        font = ImageFont.truetype(f"{face}.ttf", size)
        for code in range(32, 127):
            ch = chr(code)
            cell = Image.new("L", (16, 18))
            ImageDraw.Draw(cell).text((0, 14), ch, fill=255, font=font, anchor="ls")
            # Compensate for the second resampling stage on scaled Web canvases.
            # The terminal and editor both address columns in eight-pixel cells.
            alpha = cell.point(lambda value: round(255 * (value / 255) ** .78))
            advance = 8 if face == "DejaVuSansMono" else round(font.getlength(ch))
            atlas.write(bytes([advance]) + alpha.tobytes())
