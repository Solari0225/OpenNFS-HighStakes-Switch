#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
《极品飞车 4：孤注一掷》Switch 移植版 — 现场官方质感 256×256 Switch 桌面图标合成器
零版权分离设计：发布套件中不包含任何 EA 原版图片；
构包时直接由用户自己的 nfs4.iso 提取出的 data/feart/title_e.qfs 现场解码并合成无裁切、无 LOADING 的
256×256 Baseline 无 EXIF JPEG 封面图标。支持 Pillow / macOS sips / Windows .NET System.Drawing 三级无依赖保存。
"""

import os
import sys
import base64
import struct
import shutil
import platform
import tempfile
import subprocess
from pathlib import Path


def refpack_decompress(raw: bytes, max_out: int = 16 * 1024 * 1024) -> bytes:
    """纯 Python 解压 EA QFS (RefPack 0x10FB)，含完整输入/输出边界防护"""
    if len(raw) >= 4 and raw[:4] == b"SHPI":
        return raw
    if len(raw) < 5 or raw[0] != 0x10 or raw[1] != 0xFB:
        raise ValueError("不是有效的 EA QFS/SHPI 文件")
    expected_sz = (raw[2] << 16) | (raw[3] << 8) | raw[4]
    if expected_sz > max_out:
        raise ValueError(f"QFS 声明解压体积过大：{expected_sz}")
    out = bytearray()
    i = 5
    n = len(raw)
    while i < n:
        b0 = raw[i]
        i += 1
        if not (b0 & 0x80):
            if i >= n:
                raise ValueError("RefPack 2-byte 命令截断")
            b1 = raw[i]
            i += 1
            num_plain = b0 & 0x03
            if i + num_plain > n:
                raise ValueError("RefPack literal 越界")
            out.extend(raw[i : i + num_plain])
            i += num_plain
            num_copy = ((b0 & 0x1C) >> 2) + 3
            off = ((b0 & 0x60) << 3) + b1 + 1
            if off <= 0 or off > len(out) or len(out) + num_copy > max_out:
                raise ValueError("RefPack 2-byte 回溯偏移或长度越界")
            for _ in range(num_copy):
                out.append(out[-off])
        elif not (b0 & 0x40):
            if i + 2 > n:
                raise ValueError("RefPack 3-byte 命令截断")
            b1, b2 = raw[i], raw[i + 1]
            i += 2
            num_plain = (b1 >> 6) & 0x03
            if i + num_plain > n:
                raise ValueError("RefPack literal 越界")
            out.extend(raw[i : i + num_plain])
            i += num_plain
            num_copy = (b0 & 0x3F) + 4
            off = ((b1 & 0x3F) << 8) + b2 + 1
            if off <= 0 or off > len(out) or len(out) + num_copy > max_out:
                raise ValueError("RefPack 3-byte 回溯偏移或长度越界")
            for _ in range(num_copy):
                out.append(out[-off])
        elif not (b0 & 0x20):
            if i + 3 > n:
                raise ValueError("RefPack 4-byte 命令截断")
            b1, b2, b3 = raw[i], raw[i + 1], raw[i + 2]
            i += 3
            num_plain = b0 & 0x03
            if i + num_plain > n:
                raise ValueError("RefPack literal 越界")
            out.extend(raw[i : i + num_plain])
            i += num_plain
            num_copy = ((b0 & 0x0C) << 6) + b3 + 5
            off = ((b0 & 0x10) << 12) + (b1 << 8) + b2 + 1
            if off <= 0 or off > len(out) or len(out) + num_copy > max_out:
                raise ValueError("RefPack 4-byte 回溯偏移或长度越界")
            for _ in range(num_copy):
                out.append(out[-off])
        else:
            num_plain = ((b0 & 0x1F) << 2) + 4
            if num_plain > 0x70:
                num_plain = b0 & 0x03
                if i + num_plain > n:
                    raise ValueError("RefPack stop literal 越界")
                out.extend(raw[i : i + num_plain])
                i += num_plain
                break
            if i + num_plain > n or len(out) + num_plain > max_out:
                raise ValueError("RefPack literal 块越界")
            out.extend(raw[i : i + num_plain])
            i += num_plain
    return bytes(out)


def decode_title_qfs_rgb(qfs_path: Path):
    """解析 title_e.qfs 中的第一张 SHPI 位图，返回 (w, h, rgb_bytes)"""
    shpi = refpack_decompress(qfs_path.read_bytes())
    if shpi[:4] != b"SHPI":
        raise ValueError("解压后缺少 SHPI 魔数")
    cnt = struct.unpack_from("<I", shpi, 8)[0]
    if cnt < 1:
        raise ValueError("SHPI 不含纹理条目")
    off = struct.unpack_from("<I", shpi, 20)[0]
    code = shpi[off]
    w, h = struct.unpack_from("<HH", shpi, off + 4)
    pix_off = off + 16
    rgb = bytearray(w * h * 3)
    if code == 0x7E:
        # 16-bit ARGB1555 (小端)
        for idx in range(w * h):
            v = shpi[pix_off + idx * 2] | (shpi[pix_off + idx * 2 + 1] << 8)
            r = ((v >> 10) & 0x1F) * 255 // 31
            g = ((v >> 5) & 0x1F) * 255 // 31
            b = (v & 0x1F) * 255 // 31
            o = idx * 3
            rgb[o] = r
            rgb[o + 1] = g
            rgb[o + 2] = b
    elif code == 0x7D:
        # 32-bit BGRA/BGRX
        for idx in range(w * h):
            p = pix_off + idx * 4
            o = idx * 3
            rgb[o] = shpi[p + 2]
            rgb[o + 1] = shpi[p + 1]
            rgb[o + 2] = shpi[p]
    elif code == 0x7F:
        # 24-bit BGR
        for idx in range(w * h):
            p = pix_off + idx * 3
            o = idx * 3
            rgb[o] = shpi[p + 2]
            rgb[o + 1] = shpi[p + 1]
            rgb[o + 2] = shpi[p]
    else:
        raise ValueError(f"不支持的 FSH 像素格式 0x{code:02x}")
    return w, h, bytes(rgb)


def _crop_rgb(rgb: bytes, w: int, h: int, x0: int, y0: int, x1: int, y1: int):
    cw, ch = x1 - x0, y1 - y0
    out = bytearray(cw * ch * 3)
    row_dst = cw * 3
    for y in range(ch):
        src_start = ((y0 + y) * w + x0) * 3
        out[y * row_dst : (y + 1) * row_dst] = rgb[src_start : src_start + row_dst]
    return cw, ch, bytes(out)


def _resize_bilinear(rgb: bytes, sw: int, sh: int, dw: int, dh: int) -> bytes:
    """纯 Python 双线性缩放（无 Pillow 时的零依赖后备）"""
    out = bytearray(dw * dh * 3)
    sx_ratio = (sw - 1) / max(1, dw - 1)
    sy_ratio = (sh - 1) / max(1, dh - 1)
    for dy in range(dh):
        fy = dy * sy_ratio
        y0 = int(fy)
        y1 = min(sh - 1, y0 + 1)
        wy = fy - y0
        wy0 = 1.0 - wy
        row0 = y0 * sw * 3
        row1 = y1 * sw * 3
        dst_row = dy * dw * 3
        for dx in range(dw):
            fx = dx * sx_ratio
            x0 = int(fx)
            x1 = min(sw - 1, x0 + 1)
            wx = fx - x0
            wx0 = 1.0 - wx
            w00 = wx0 * wy0
            w10 = wx * wy0
            w01 = wx0 * wy
            w11 = wx * wy
            p00 = row0 + x0 * 3
            p10 = row0 + x1 * 3
            p01 = row1 + x0 * 3
            p11 = row1 + x1 * 3
            o = dst_row + dx * 3
            for c in range(3):
                val = rgb[p00 + c] * w00 + rgb[p10 + c] * w10 + rgb[p01 + c] * w01 + rgb[p11 + c] * w11
                out[o + c] = int(val + 0.5)
    return bytes(out)


def _screen_blend_paste(dst: bytearray, dw: int, dh: int, src: bytes, sw: int, sh: int, ox: int, oy: int, gain: float = 1.0):
    """Screen 滤色无接缝融合，使深蓝底上的银白发光徽标自然融为一体"""
    for sy in range(sh):
        ty = oy + sy
        if ty < 0 or ty >= dh:
            continue
        for sx in range(sw):
            tx = ox + sx
            if tx < 0 or tx >= dw:
                continue
            si = (sy * sw + sx) * 3
            di = (ty * dw + tx) * 3
            for c in range(3):
                a = dst[di + c]
                b = min(255, int(src[si + c] * gain))
                dst[di + c] = 255 - ((255 - a) * (255 - b)) // 255


def _write_bmp_24(bmp_path: Path, w: int, h: int, rgb: bytes):
    """写出标准 24-bit 无压缩 BMP，供 macOS sips 或 Windows .NET 转为标准 Baseline JPEG"""
    row_stride = (w * 3 + 3) & ~3
    img_sz = row_stride * h
    hdr = struct.pack("<2sIHHI", b"BM", 54 + img_sz, 0, 0, 54)
    dib = struct.pack("<IIIHHIIIIII", 40, w, h, 1, 24, 0, img_sz, 2835, 2835, 0, 0)
    pad = b"\x00" * (row_stride - w * 3)
    with open(bmp_path, "wb") as f:
        f.write(hdr + dib)
        for y in range(h - 1, -1, -1):
            row = bytearray()
            base = y * w * 3
            for x in range(w):
                p = base + x * 3
                row.extend((rgb[p + 2], rgb[p + 1], rgb[p]))
            f.write(row + pad)


def _save_baseline_jpeg(w: int, h: int, rgb: bytes, out_jpg: Path) -> bool:
    """将 256×256 RGB 保存为 Switch HOS 规范的 Baseline 无 EXIF JPEG"""
    out_jpg.parent.mkdir(parents=True, exist_ok=True)
    # 1. 首选 Pillow（质量最高）
    try:
        from PIL import Image
        im = Image.frombytes("RGB", (w, h), rgb)
        im.save(out_jpg, format="JPEG", quality=92, progressive=False, optimize=False, subsampling=0)
        return out_jpg.is_file() and out_jpg.stat().st_size > 1024
    except Exception:
        pass

    # 2. 零依赖系统原生转换（macOS sips / Windows .NET System.Drawing）
    with tempfile.TemporaryDirectory(prefix="nfs4_icon_") as td:
        bmp = Path(td) / "icon.bmp"
        _write_bmp_24(bmp, w, h, rgb)
        sys_name = platform.system().lower()
        if sys_name == "darwin":
            r = subprocess.run(
                ["sips", "-s", "format", "jpeg", "-s", "formatOptions", "92", str(bmp), "--out", str(out_jpg)],
                capture_output=True,
            )
            if r.returncode == 0 and out_jpg.is_file():
                return True
        elif sys_name.startswith("win"):
            ps_bmp = str(bmp).replace("'", "''")
            ps_out = str(out_jpg).replace("'", "''")
            ps_code = (
                "Add-Type -AssemblyName System.Drawing; "
                "$img = $null; $ep = $null; "
                "try { "
                f"$img = [System.Drawing.Image]::FromFile('{ps_bmp}'); "
                "$codec = [System.Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object { $_.MimeType -eq 'image/jpeg' } | Select-Object -First 1; "
                "if ($null -eq $codec) { throw 'JPEG encoder missing' }; "
                "$ep = New-Object System.Drawing.Imaging.EncoderParameters(1); "
                "$ep.Param[0] = New-Object System.Drawing.Imaging.EncoderParameter([System.Drawing.Imaging.Encoder]::Quality, 92L); "
                f"$img.Save('{ps_out}', $codec, $ep); "
                "} finally { "
                "if ($null -ne $ep) { $ep.Dispose() }; "
                "if ($null -ne $img) { $img.Dispose() } "
                "}"
            )
            enc_cmd = base64.b64encode(ps_code.encode("utf-16le")).decode("ascii")
            ps_exe = os.path.join(
                os.environ.get("SystemRoot", r"C:\Windows"),
                "System32", "WindowsPowerShell", "v1.0", "powershell.exe"
            )
            if not os.path.isfile(ps_exe):
                ps_exe = "powershell"
            r = subprocess.run([ps_exe, "-NoProfile", "-EncodedCommand", enc_cmd], capture_output=True)
            if r.returncode == 0 and out_jpg.is_file():
                return True
    return False


def build_official_icon_from_qfs(qfs_path: Path, out_jpg: Path, fallback_icon: Path = None) -> bool:
    """从原版 data/feart/title_e.qfs 现场合成官方质感 256×256 Switch 桌面图标"""
    try:
        w, h, rgb = decode_title_qfs_rgb(qfs_path)
        if w != 640 or h != 480:
            raise ValueError(f"title_e.qfs 尺寸非 640x480 ({w}x{h})")

        # 与 V9 验收版完全一致的官方构图：
        # 1. 取原图纯净深海蓝光晕背景区域（完全避开左下角 LOADING 字样）缩放至 256x256
        bg_w, bg_h, bg_rgb = _crop_rgb(rgb, w, h, 80, 30, 560, 410)
        try:
            from PIL import Image, ImageEnhance
            bg_im = Image.frombytes("RGB", (bg_w, bg_h), bg_rgb).resize((256, 256), Image.Resampling.LANCZOS)
            bg_im = ImageEnhance.Brightness(bg_im).enhance(0.82)
            canvas = bytearray(bg_im.tobytes())

            # 2. 顶部 ELECTRONIC ARTS 标志（x=130..510, y=54..102）
            ea_w, ea_h, ea_rgb = _crop_rgb(rgb, w, h, 130, 54, 510, 102)
            ea_im = Image.frombytes("RGB", (ea_w, ea_h), ea_rgb).resize((216, 28), Image.Resampling.LANCZOS)
            _screen_blend_paste(canvas, 256, 256, ea_im.tobytes(), 216, 28, 20, 26, gain=1.08)

            # 3. 居中完整 NEED FOR SPEED HIGH STAKES 主标志（x=38..602, y=140..286）
            lg_w, lg_h, lg_rgb = _crop_rgb(rgb, w, h, 38, 140, 602, 286)
            lg_im = Image.frombytes("RGB", (lg_w, lg_h), lg_rgb).resize((240, 66), Image.Resampling.LANCZOS)
            _screen_blend_paste(canvas, 256, 256, lg_im.tobytes(), 240, 66, 8, 96, gain=1.12)
        except Exception:
            # 零依赖纯 Python 合成兜底
            bg256 = _resize_bilinear(bg_rgb, bg_w, bg_h, 256, 256)
            canvas = bytearray(int(b * 0.82) for b in bg256)
            ea_w, ea_h, ea_rgb = _crop_rgb(rgb, w, h, 130, 54, 510, 102)
            ea216 = _resize_bilinear(ea_rgb, ea_w, ea_h, 216, 28)
            _screen_blend_paste(canvas, 256, 256, ea216, 216, 28, 20, 26, gain=1.08)
            lg_w, lg_h, lg_rgb = _crop_rgb(rgb, w, h, 38, 140, 602, 286)
            lg240 = _resize_bilinear(lg_rgb, lg_w, lg_h, 240, 66)
            _screen_blend_paste(canvas, 256, 256, lg240, 240, 66, 8, 96, gain=1.12)

        if _save_baseline_jpeg(256, 256, bytes(canvas), out_jpg):
            print(f"[图标] 已从原版 title_e.qfs 现场合成官方质感 256×256 Switch 封面：{out_jpg.name}")
            return True
    except Exception as exc:
        print(f"[图标] 从 title_e.qfs 合成失败（{exc}），将回退默认开源封面。")

    if fallback_icon and fallback_icon.is_file():
        shutil.copy2(fallback_icon, out_jpg)
        print(f"[图标] 已使用默认开源封面：{fallback_icon.name}")
        return True
    return False


if __name__ == "__main__":
    if len(sys.argv) < 3:
        print("用法: python3 gen_icon_from_qfs.py <title_e.qfs> <输出icon.jpg> [默认兜底icon.jpg]")
        sys.exit(1)
    fb = Path(sys.argv[3]) if len(sys.argv) >= 4 else None
    ok = build_official_icon_from_qfs(Path(sys.argv[1]), Path(sys.argv[2]), fb)
    sys.exit(0 if ok else 1)
