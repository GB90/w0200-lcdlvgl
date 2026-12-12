"""生成放在 SPI Flash 里的 LVGL 字体映像 (1bpp 点阵, Unicode 编码)。

  python gen_font.py <ttf> <字号> <输出.bin> [--l1]    --l1 只含 GB2312 一级汉字

映像: 头 16 字节 magic "SFNT", n u16, size u8, ascii_n u8(=95), asc_bytes u16, cjk_bytes u16, ascent u8, pad
      codes u16[n] (升序; 前 95 个是 ASCII 0x20~0x7E), 之后 ASCII 点阵 (宽 size/2) 和其它字符点阵 (宽 size),
      点阵按行连续 1bpp (行间不补齐), 与 LVGL 的 bpp=1 字形格式一致。
"""
import struct, sys
from PIL import Image, ImageDraw, ImageFont

path, size, out = sys.argv[1], int(sys.argv[2]), sys.argv[3]
l1 = "--l1" in sys.argv
font = ImageFont.truetype(path, size)

chars = [chr(c) for c in range(0x20, 0x7F)]
cjk = []
for hi in range(0xA1, 0xF8):
    if l1 and hi > 0xD7:
        break
    for lo in range(0xA1, 0xFF):
        if l1 and 0xA1 <= hi <= 0xAF:
            pass
        try:
            cjk.append(bytes([hi, lo]).decode("gb2312"))
        except UnicodeDecodeError:
            pass
cjk = sorted(set(cjk) - set(chars))
ascent = font.getmetrics()[0]


def bits(ch, w):
    im = Image.new("1", (w, size), 0)
    d = ImageDraw.Draw(im)
    d.fontmode = "1"
    d.text((0, 0), ch, font=font, fill=1)
    px = [1 if im.getpixel((x, y)) else 0 for y in range(size) for x in range(w)]
    px += [0] * (-len(px) % 8)
    return bytes(sum(b << (7 - i) for i, b in enumerate(px[k:k + 8])) for k in range(0, len(px), 8))


wa, wc = size // 2, size
asc = b"".join(bits(c, wa) for c in chars)
cj = b"".join(bits(c, wc) for c in cjk)
ab, cb = len(asc) // len(chars), len(cj) // max(len(cjk), 1)
codes = [ord(c) for c in chars + cjk]
hdr = struct.pack("<4sHBBHHBB2x", b"SFNT", len(codes), size, len(chars), ab, cb, ascent, 0)
blob = hdr + struct.pack("<%dH" % len(codes), *codes) + asc + cj
open(out, "wb").write(blob)
print("%s: %d 字 (%d 汉字/符号), %d 字节, 字号 %d, ascent %d" % (out, len(codes), len(cjk), len(blob), size, ascent))
