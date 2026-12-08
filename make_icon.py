"""生成影视风格 app_icon.ico（纯标准库，无第三方依赖）。

用法: python make_icon.py
输出: app_icon.ico（16x16 / 32x32 / 48x48，PNG 压缩的 ICO）
"""
import struct
import zlib

OUT = "app_icon.ico"
S = 4  # 超采样倍数


def new_canvas(n):
    return [[(0, 0, 0, 0)] * (n * S) for _ in range(n * S)]


def blend(buf, x, y, color, alpha=1.0):
    n = len(buf) // S
    if x < 0 or y < 0 or x >= n * S or y >= n * S or alpha <= 0:
        return
    r, g, b = color[:3]
    a = color[3] if len(color) > 3 else 255
    a = a * alpha
    sr, sg, sb, sa = buf[y][x]
    na = a + sa * (1 - a / 255.0)
    if na <= 0:
        buf[y][x] = (0, 0, 0, 0)
        return
    buf[y][x] = (
        int((r * a + sr * sa * (1 - a / 255.0)) / na),
        int((g * a + sg * sa * (1 - a / 255.0)) / na),
        int((b * a + sb * sa * (1 - a / 255.0)) / na),
        int(na),
    )


def rounded_rect(buf, x0, y0, x1, y1, r, color):
    """圆角矩形（超采样像素坐标）"""
    for y in range(int(y0), int(y1)):
        for x in range(int(x0), int(x1)):
            cx = min(max(x + 0.5, x0 + r), x1 - r)
            cy = min(max(y + 0.5, y0 + r), y1 - r)
            dx, dy = x + 0.5 - cx, y + 0.5 - cy
            if dx * dx + dy * dy <= r * r:
                blend(buf, x, y, color)


def rect(buf, x0, y0, x1, y1, color):
    for y in range(int(y0), int(y1)):
        for x in range(int(x0), int(x1)):
            blend(buf, x, y, color)


def triangle(buf, pts, color):
    (ax, ay), (bx, by), (cx, cy) = pts
    area = abs((bx - ax) * (cy - ay) - (cx - ax) * (by - ay))
    if area == 0:
        return
    for y in range(int(min(ay, by, cy)), int(max(ay, by, cy)) + 1):
        for x in range(int(min(ax, bx, cx)), int(max(ax, bx, cx)) + 1):
            px, py = x + 0.5, y + 0.5
            s = ((bx - ax) * (py - ay) - (by - ay) * (px - ax)) / area
            t = ((cx - bx) * (py - by) - (cy - by) * (px - bx)) / area
            u = ((ax - cx) * (py - cy) - (ay - cy) * (px - cx)) / area
            if s >= 0 and t >= 0 and u >= 0:
                blend(buf, x, y, color)


def polygon(buf, pts, color):
    ys = [p[1] for p in pts]
    for y in range(int(min(ys)), int(max(ys)) + 1):
        xs = []
        for i in range(len(pts)):
            x1, y1 = pts[i]
            x2, y2 = pts[(i + 1) % len(pts)]
            if (y1 <= y + 0.5 < y2) or (y2 <= y + 0.5 < y1):
                xs.append(x1 + (y + 0.5 - y1) * (x2 - x1) / (y2 - y1))
        xs.sort()
        for i in range(0, len(xs) - 1, 2):
            for x in range(int(xs[i]), int(xs[i + 1])):
                blend(buf, x, y, color)


def downsample(buf, n):
    out = []
    for y in range(n):
        row = []
        for x in range(n):
            acc = [0, 0, 0, 0]
            for dy in range(S):
                for dx in range(S):
                    p = buf[y * S + dy][x * S + dx]
                    for i in range(4):
                        acc[i] += p[i]
            row.append(tuple(v // (S * S) for v in acc))
        out.append(row)
    return out


def draw(n):
    """n x n 影视图标：深蓝金属底 + 琥珀色场记板 + 红色播放键"""
    b = new_canvas(n)
    k = n * S
    # 外框与底
    rounded_rect(b, 0, 0, k, k, 0.12 * k, (24, 30, 42, 255))
    rounded_rect(b, 1 * k // 32, 1 * k // 32, 31 * k // 32, 31 * k // 32,
                 4 * k // 32, (35, 44, 60, 255))
    # 顶部高光
    rect(b, 3 * k // 32, 1 * k // 32, 29 * k // 32, 2 * k // 32, (88, 104, 130, 255))
    # 场记板斜条：交替琥珀/深色
    bar_top = 5 * k // 32
    bar_bot = 11 * k // 32
    seg = 5 * k // 32
    amber = (245, 197, 81, 255)
    dark = (20, 24, 32, 255)
    for i, x in enumerate(range(3 * k // 32, 29 * k // 32, seg)):
        polygon(b, [(x, bar_top), (x + seg, bar_top),
                    (x + seg - 2 * k // 32, bar_bot), (x - 2 * k // 32, bar_bot)],
                amber if i % 2 == 0 else dark)
    # 屏幕区
    sy0, sy1 = 13 * k // 32, 28 * k // 32
    rounded_rect(b, 5 * k // 32, sy0, 27 * k // 32, sy1, k // 32, (16, 20, 28, 255))
    rect(b, 6 * k // 32, sy0 + k // 32, 26 * k // 32, sy1 - k // 32, (42, 52, 70, 255))
    # 播放三角（红色，带浅色描边）
    cx, cy = 16 * k // 32, (sy0 + sy1) // 2
    h = 5 * k // 32
    triangle(b, [(cx - h + k // 32, cy - h), (cx + h, cy), (cx - h + k // 32, cy + h)],
             (238, 246, 255, 255))
    triangle(b, [(cx - h + 2 * k // 32, cy - h + k // 64), (cx + h - k // 64, cy),
                 (cx - h + 2 * k // 32, cy + h - k // 64)], (231, 76, 60, 255))
    return downsample(b, n)


def png_bytes(pixels, n):
    def chunk(tag, data):
        return (struct.pack(">I", len(data)) + tag + data +
                struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF))
    raw = b"".join(b"\x00" + b"".join(bytes(px) for px in row) for row in pixels)
    return (b"\x89PNG\r\n\x1a\n" +
            chunk(b"IHDR", struct.pack(">IIBBBBB", n, n, 8, 6, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def main():
    sizes = [16, 32, 48]
    images = [(n, png_bytes(draw(n), n)) for n in sizes]
    header = struct.pack("<HHH", 0, 1, len(images))
    offset = 6 + 16 * len(images)
    entries = b""
    for n, data in images:
        entries += struct.pack("<BBBBHHII", n % 256, n % 256, 0, 0, 1, 32, len(data), offset)
        offset += len(data)
    with open(OUT, "wb") as f:
        f.write(header + entries + b"".join(d for _, d in images))
    print("wrote", OUT, "sizes", sizes)


if __name__ == "__main__":
    main()
