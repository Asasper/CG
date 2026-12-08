import sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter

FONT = "/usr/share/fonts/truetype/google-fonts/Poppins-Bold.ttf"


def draw(size, margin=0.0):
    s = 1024
    img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    pad = int(s * margin)
    box = (pad, pad, s - pad, s - pad)
    w = box[2] - box[0]
    grad = Image.new("RGBA", (s, s))
    top, bottom = (16, 185, 129), (8, 47, 73)
    gd = ImageDraw.Draw(grad)
    for y in range(s):
        t = y / (s - 1)
        gd.line([(0, y), (s, y)], fill=tuple(int(top[i] + (bottom[i] - top[i]) * t) for i in range(3)) + (255,))
    mask = Image.new("L", (s, s), 0)
    ImageDraw.Draw(mask).rounded_rectangle(box, radius=int(w * 0.23), fill=255)
    img.paste(grad, (0, 0), mask)
    d = ImageDraw.Draw(img)
    cx = (box[0] + box[2]) / 2
    pts = [(0.18, 0.84), (0.38, 0.72), (0.54, 0.78), (0.82, 0.62)]
    line = [(box[0] + x * w, box[1] + y * w) for x, y in pts]
    overlay = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    ImageDraw.Draw(overlay).line(line, fill=(255, 255, 255, 120), width=int(w * 0.035), joint="curve")
    img = Image.alpha_composite(img, overlay)
    d = ImageDraw.Draw(img)
    font = ImageFont.truetype(FONT, int(w * 0.42))
    text = "CG"
    bb = d.textbbox((0, 0), text, font=font)
    tw, th = bb[2] - bb[0], bb[3] - bb[1]
    d.text((cx - tw / 2 - bb[0], box[1] + w * 0.40 - th / 2 - bb[1]), text, font=font, fill=(255, 255, 255, 255))
    return img.resize((size, size), Image.LANCZOS)


out = sys.argv[1]
art = out + "/Telegram/Resources/art/"
for n in (16, 32, 48, 64, 128, 256, 512):
    draw(n).save(art + f"icon{n}.png")
    draw(n * 2).save(art + f"icon{n}@2x.png")
draw(1024).save(art + "icon_round512@2x.png")
draw(256, margin=0.08).save(art + "logo_256.png")
draw(256).save(art + "logo_256_no_margin.png")
base = draw(256)
base.save(art + "icon256.ico", sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (256, 256)])
draw(512).save("/home/claude/work/cg_icon_preview.png")
