#!/usr/bin/env python3

import os
import struct
import sys
import zlib

PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
ICO_SIZES = (16, 32, 48, 256)


def png_chunk(kind, payload):
    return (
        struct.pack(">I", len(payload))
        + kind
        + payload
        + struct.pack(">I", zlib.crc32(kind + payload) & 0xFFFFFFFF)
    )


def read_png(path):
    with open(path, "rb") as handle:
        data = handle.read()

    if data[:8] != PNG_SIGNATURE:
        raise ValueError("not a PNG file: %s" % path)

    pos = 8
    width = height = bit_depth = color_type = None
    palette = b""
    transparency = b""
    compressed = b""

    while pos + 8 <= len(data):
        length = struct.unpack(">I", data[pos:pos + 4])[0]
        kind = data[pos + 4:pos + 8]
        payload = data[pos + 8:pos + 8 + length]
        pos += 12 + length

        if kind == b"IHDR":
            width, height, bit_depth, color_type, comp, filt, interlace = struct.unpack(
                ">IIBBBBB", payload
            )
            if interlace:
                raise ValueError("interlaced PNG is not supported: %s" % path)
            if bit_depth != 8:
                raise ValueError("only 8-bit PNGs are supported: %s" % path)
            if color_type not in (0, 2, 3, 4, 6):
                raise ValueError("unsupported PNG color type %d" % color_type)
        elif kind == b"PLTE":
            palette = payload
        elif kind == b"tRNS":
            transparency = payload
        elif kind == b"IDAT":
            compressed += payload
        elif kind == b"IEND":
            break

    if width is None:
        raise ValueError("PNG has no IHDR: %s" % path)

    channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[color_type]
    stride = width * channels
    raw = zlib.decompress(compressed)
    pixels = bytearray(width * height * 4)
    previous = bytearray(stride)
    offset = 0

    for y in range(height):
        filter_type = raw[offset]
        offset += 1
        line = bytearray(raw[offset:offset + stride])
        offset += stride

        for x in range(stride):
            left = line[x - channels] if x >= channels else 0
            above = previous[x]
            upper_left = previous[x - channels] if x >= channels else 0
            if filter_type == 1:
                line[x] = (line[x] + left) & 0xFF
            elif filter_type == 2:
                line[x] = (line[x] + above) & 0xFF
            elif filter_type == 3:
                line[x] = (line[x] + ((left + above) >> 1)) & 0xFF
            elif filter_type == 4:
                estimate = left + above - upper_left
                pa = abs(estimate - left)
                pb = abs(estimate - above)
                pc = abs(estimate - upper_left)
                predictor = left if (pa <= pb and pa <= pc) else (above if pb <= pc else upper_left)
                line[x] = (line[x] + predictor) & 0xFF
            elif filter_type != 0:
                raise ValueError("bad PNG filter %d" % filter_type)

        previous = line
        out = y * width * 4
        for x in range(width):
            index = x * channels
            alpha = 255
            if color_type == 0:
                value = line[index]
                red = green = blue = value
            elif color_type == 2:
                red, green, blue = line[index:index + 3]
            elif color_type == 3:
                palette_index = line[index]
                red = palette[palette_index * 3]
                green = palette[palette_index * 3 + 1]
                blue = palette[palette_index * 3 + 2]
                if palette_index < len(transparency):
                    alpha = transparency[palette_index]
            elif color_type == 4:
                value = line[index]
                red = green = blue = value
                alpha = line[index + 1]
            else:
                red, green, blue, alpha = line[index:index + 4]

            pixels[out + x * 4:out + x * 4 + 4] = bytes((red, green, blue, alpha))

    return width, height, pixels


def square_canvas(width, height, rgba):
    side = max(width, height)
    canvas = bytearray(side * side * 4)
    off_x = (side - width) // 2
    off_y = (side - height) // 2
    for y in range(height):
        src = y * width * 4
        dst = ((y + off_y) * side + off_x) * 4
        canvas[dst:dst + width * 4] = rgba[src:src + width * 4]
    return side, canvas


def resize(rgba, width, height, new_width, new_height):
    if new_width == width and new_height == height:
        return bytearray(rgba)

    out = bytearray(new_width * new_height * 4)

    if new_width >= width and new_height >= height:
        for y in range(new_height):
            src_y = min(height - 1, y * height // new_height)
            for x in range(new_width):
                src_x = min(width - 1, x * width // new_width)
                src = (src_y * width + src_x) * 4
                dst = (y * new_width + x) * 4
                out[dst:dst + 4] = rgba[src:src + 4]
        return out

    for y in range(new_height):
        y0 = y * height // new_height
        y1 = max(y0 + 1, (y + 1) * height // new_height)
        for x in range(new_width):
            x0 = x * width // new_width
            x1 = max(x0 + 1, (x + 1) * width // new_width)
            red = green = blue = alpha = count = 0
            for sy in range(y0, min(y1, height)):
                for sx in range(x0, min(x1, width)):
                    src = (sy * width + sx) * 4
                    r, g, b, a = rgba[src:src + 4]
                    red += r * a
                    green += g * a
                    blue += b * a
                    alpha += a
                    count += 1
            dst = (y * new_width + x) * 4
            if alpha:
                out[dst:dst + 4] = bytes((
                    red // alpha,
                    green // alpha,
                    blue // alpha,
                    alpha // count,
                ))
    return out


def encode_png(width, height, rgba):
    raw = bytearray()
    for y in range(height):
        raw.append(0)
        raw += rgba[y * width * 4:(y + 1) * width * 4]

    return (
        PNG_SIGNATURE
        + png_chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
        + png_chunk(b"IDAT", zlib.compress(bytes(raw), 9))
        + png_chunk(b"IEND", b"")
    )


def ico_bitmap(size, rgba):
    header = struct.pack(
        "<IiiHHIIiiII",
        40,          # biSize
        size,        # biWidth
        size * 2,    # biHeight (XOR + AND mask)
        1,           # biPlanes
        32,          # biBitCount
        0,           # biCompression
        size * size * 4,
        0, 0, 0, 0,
    )

    body = bytearray()
    for y in range(size - 1, -1, -1):
        row = y * size * 4
        for x in range(size):
            red, green, blue, alpha = rgba[row + x * 4:row + x * 4 + 4]
            body += bytes((blue, green, red, alpha))

    mask_stride = ((size + 31) // 32) * 4
    body += b"\x00" * (mask_stride * size)
    return header + bytes(body)


def build_ico(square_side, square_rgba):
    images = []
    for size in ICO_SIZES:
        scaled = resize(square_rgba, square_side, square_side, size, size)
        if size == 256:
            payload = encode_png(size, size, scaled)
        else:
            payload = ico_bitmap(size, scaled)
        images.append((size, payload))

    header = struct.pack("<HHH", 0, 1, len(images))
    offset = 6 + 16 * len(images)
    directory = bytearray()
    for size, payload in images:
        directory += struct.pack(
            "<BBBBHHII",
            size & 0xFF,
            size & 0xFF,
            0,
            0,
            1,
            32,
            len(payload),
            offset,
        )
        offset += len(payload)

    return header + bytes(directory) + b"".join(payload for _size, payload in images)


def main():
    if len(sys.argv) != 3:
        print("usage: gen_icons.py <icon.png> <output-dir>", file=sys.stderr)
        return 2

    icon_path = os.path.abspath(sys.argv[1])
    out_dir = os.path.abspath(sys.argv[2])
    if not os.path.isfile(icon_path):
        print("error: icon not found: %s" % icon_path, file=sys.stderr)
        return 1

    width, height, rgba = read_png(icon_path)
    side, square = square_canvas(width, height, rgba)

    os.makedirs(out_dir, exist_ok=True)
    with open(os.path.join(out_dir, "icon.ico"), "wb") as handle:
        handle.write(build_ico(side, square))

    with open(os.path.join(out_dir, "icon.rc"), "w", encoding="utf-8") as handle:
        handle.write('1 ICON "icon.ico"\n')

    desktop_png = resize(square, side, side, 256, 256)
    with open(os.path.join(out_dir, "handshake.png"), "wb") as handle:
        handle.write(encode_png(256, 256, desktop_png))

    print("generated icon.ico and handshake.png from %s (%dx%d)" % (icon_path, width, height))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
