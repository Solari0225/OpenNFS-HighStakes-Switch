#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
《极品飞车 4：孤注一掷》Switch 移植版 — 跨平台原版 ISO / 数据自动提取与规范化工具
支持形态：
  1. 包含 WinRAR/ZIP/7z 自解压安装包的完整版 ISO（如 NFS4_PC.ISO -> SETUP/NFS4_INSTALL.EXE）
  2. 1999 EA 官方原版 CD-ROM ISO（根目录或子目录直接平铺 DATA/）
  3. 用户已手动解压的 data/ 文件夹（input/data/）
全程自动将提取出的 data/ 目录结构与文件名规范为小写（适配大小写敏感的 Switch RomFS），
仅保留游戏必需的 9 大原版数据子目录并进行完整度强制校验。
"""

import os
import sys
import struct
import shutil
import zipfile
import tempfile
import platform
import subprocess
from pathlib import Path

REQUIRED_SUBDIRS = ("audio", "cars", "feart", "gameart", "menus", "movies", "showcase", "text", "tracks")
REQUIRED_FILES = (
    "feart/mmnu.qfs",
    "gameart/hud98.qfs",
    "movies/nfstitle.mad",
    "text/galext18.ffn",
    "text/arial10b.ffn",
)


class Iso9660Reader:
    """零依赖纯 Python ISO 9660 / Joliet 解析器（支持 2048 标准扇区与 2352 RAW 扇区）"""

    def __init__(self, iso_path: Path):
        self.iso_path = Path(iso_path)
        self.fp = open(self.iso_path, "rb")
        self.sec_sz, self.data_off = self._detect_sector_layout()
        self.is_joliet = False
        self.vol_id = ""
        self.files = []  # list of (rel_path, lba, size)
        self.dirs = []   # list of rel_path
        self._parse_tree()

    def close(self):
        if self.fp:
            self.fp.close()
            self.fp = None

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc, tb):
        self.close()

    def _detect_sector_layout(self):
        for sec_sz, data_off in ((2048, 0), (2352, 16), (2352, 24)):
            self.fp.seek(16 * sec_sz + data_off)
            sig = self.fp.read(6)
            if len(sig) == 6 and sig[1:6] == b"CD001":
                return sec_sz, data_off
        raise ValueError(f"无法识别为标准 ISO 9660 光盘镜像：{self.iso_path}")

    def _read_sectors(self, lba: int, nbytes: int) -> bytes:
        if self.sec_sz == 2048 and self.data_off == 0:
            self.fp.seek(lba * 2048)
            return self.fp.read(nbytes)
        out = bytearray()
        rem = nbytes
        cur = lba
        while rem > 0:
            self.fp.seek(cur * self.sec_sz + self.data_off)
            chunk = self.fp.read(min(2048, rem))
            if not chunk:
                break
            out.extend(chunk)
            rem -= len(chunk)
            cur += 1
        return bytes(out)

    def _parse_tree(self):
        pvd = svd = None
        lba = 16
        while lba < 64:
            sec = self._read_sectors(lba, 2048)
            if len(sec) < 2048 or sec[1:6] != b"CD001":
                break
            vtype = sec[0]
            if vtype == 255:
                break
            if vtype == 1 and pvd is None:
                pvd = sec
            elif vtype == 2 and sec[88:91] in (b"%/@", b"%/C", b"%/E"):
                svd = sec
            lba += 1

        desc = svd if svd is not None else pvd
        if desc is None:
            raise ValueError("ISO 镜像缺少 Primary Volume Descriptor")
        self.is_joliet = svd is not None
        enc = "utf-16-be" if self.is_joliet else "ascii"
        self.vol_id = desc[40:72].decode(enc, "replace").strip("\x00 ")

        root_rec = desc[156:190]
        root_lba = struct.unpack_from("<I", root_rec, 2)[0]
        root_len = struct.unpack_from("<I", root_rec, 10)[0]
        self._visited_dirs = set()
        self._walk(root_lba, root_len, "", depth=0)

    def _walk(self, dir_lba: int, dir_len: int, prefix: str, depth: int = 0):
        if depth > 64 or dir_lba in self._visited_dirs or dir_len > 32 * 1024 * 1024:
            return
        self._visited_dirs.add(dir_lba)
        data = self._read_sectors(dir_lba, dir_len)
        pos = 0
        while pos < len(data):
            rec_len = data[pos]
            if rec_len == 0:
                pos = ((pos // 2048) + 1) * 2048
                continue
            if rec_len < 33 or pos + rec_len > len(data):
                break
            ext_lba = struct.unpack_from("<I", data, pos + 2)[0]
            ext_len = struct.unpack_from("<I", data, pos + 10)[0]
            flags = data[pos + 25]
            name_len = data[pos + 32]
            if pos + 33 + name_len > pos + rec_len:
                pos += rec_len
                continue
            raw_name = data[pos + 33 : pos + 33 + name_len]
            pos += rec_len
            if raw_name in (b"\x00", b"\x01"):
                continue
            if self.is_joliet:
                name = raw_name.decode("utf-16-be", "replace")
            else:
                name = raw_name.decode("ascii", "replace")
            if ";" in name:
                name = name.split(";", 1)[0]
            if name.endswith("."):
                name = name[:-1]
            if not name or "/" in name or "\\" in name or name in (".", ".."):
                continue
            rel = f"{prefix}/{name}" if prefix else name
            if flags & 2:
                self.dirs.append(rel)
                self._walk(ext_lba, ext_len, rel, depth=depth + 1)
            else:
                self.files.append((rel, ext_lba, ext_len))

    def copy_file_slice(self, lba: int, size: int, dst_path: Path, skip_bytes: int = 0):
        """流式提取 ISO 内单个文件（支持跳过 PE 自解压壳前缀 skip_bytes）"""
        dst_path.parent.mkdir(parents=True, exist_ok=True)
        rem = max(0, size - skip_bytes)
        with open(dst_path, "wb") as fout:
            if self.sec_sz == 2048 and self.data_off == 0:
                self.fp.seek(lba * 2048 + skip_bytes)
                buf_sz = 4 * 1024 * 1024
                while rem > 0:
                    chunk = self.fp.read(min(buf_sz, rem))
                    if not chunk:
                        break
                    fout.write(chunk)
                    rem -= len(chunk)
            else:
                sec_skip = skip_bytes // 2048
                inner_skip = skip_bytes % 2048
                cur = lba + sec_skip
                while rem > 0:
                    self.fp.seek(cur * self.sec_sz + self.data_off + inner_skip)
                    to_read = min(2048 - inner_skip, rem)
                    chunk = self.fp.read(to_read)
                    if not chunk:
                        break
                    fout.write(chunk)
                    rem -= len(chunk)
                    inner_skip = 0
                    cur += 1


def find_sfx_payload_offset(iso: Iso9660Reader, lba: int, size: int):
    """扫描 PE 安装包前 4 MB，识别内嵌的 RAR4/RAR5/ZIP/7z 自解压流偏移"""
    probe_len = min(size, 4 * 1024 * 1024)
    head = iso._read_sectors(lba, probe_len)
    # 优先精确查找 PE Overlay 起点
    pe_overlay = None
    if len(head) >= 0x40 and head[:2] == b"MZ":
        e_lfanew = struct.unpack_from("<I", head, 0x3C)[0]
        if e_lfanew + 24 < len(head) and head[e_lfanew : e_lfanew + 4] == b"PE\x00\x00":
            n_sec = struct.unpack_from("<H", head, e_lfanew + 6)[0]
            opt_sz = struct.unpack_from("<H", head, e_lfanew + 20)[0]
            sec_off = e_lfanew + 24 + opt_sz
            max_end = 0
            for i in range(n_sec):
                if sec_off + (i + 1) * 40 <= len(head):
                    raw_sz, raw_ptr = struct.unpack_from("<II", head, sec_off + i * 40 + 16)
                    max_end = max(max_end, raw_ptr + raw_sz)
            if 0 < max_end < len(head):
                pe_overlay = max_end

    sigs = (
        (b"Rar!\x1a\x07\x01\x00", "rar5"),
        (b"Rar!\x1a\x07\x00", "rar4"),
        (b"7z\xbc\xaf\x27\x1c", "7z"),
        (b"PK\x03\x04", "zip"),
    )
    # 先查精确 PE overlay 起点
    if pe_overlay is not None:
        tail = head[pe_overlay : pe_overlay + 16]
        for sig, kind in sigs:
            if tail.startswith(sig):
                return kind, pe_overlay
    # 回退全扫描前 4MB
    for sig, kind in sigs:
        idx = head.find(sig)
        if idx != -1:
            return kind, idx
    return None, None


def find_external_extractors(kind: str):
    """按跨平台优先级探测可用的压缩包解压程序"""
    is_win = platform.system().lower().startswith("win")
    candidates = []
    if is_win:
        sysroot = os.environ.get("SystemRoot", r"C:\Windows")
        tar_win = Path(sysroot) / "System32" / "tar.exe"
        if tar_win.is_file():
            candidates.append(("tar", [str(tar_win), "-xf", "{archive}", "-C", "{out}"]))
        for p in (
            shutil.which("7z"),
            shutil.which("7za"),
            r"C:\Program Files\7-Zip\7z.exe",
            r"C:\Program Files (x86)\7-Zip\7z.exe",
        ):
            if p and Path(p).is_file():
                candidates.append(("7z", [str(p), "x", "-y", "-o{out}", "{archive}"]))
                break
        if kind.startswith("rar"):
            for p in (
                shutil.which("unrar"),
                r"C:\Program Files\WinRAR\UnRAR.exe",
                r"C:\Program Files (x86)\WinRAR\UnRAR.exe",
                r"C:\Program Files\WinRAR\WinRAR.exe",
            ):
                if p and Path(p).is_file():
                    candidates.append(("unrar", [str(p), "x", "-y", "-o+", "{archive}", "{out}" + os.sep]))
                    break
    else:
        for tool in ("/usr/bin/bsdtar", shutil.which("bsdtar"), shutil.which("tar")):
            if tool and Path(tool).is_file():
                candidates.append(("bsdtar", [str(tool), "-xf", "{archive}", "-C", "{out}"]))
                break
        for tool in (shutil.which("7zz"), shutil.which("7z")):
            if tool and Path(tool).is_file():
                candidates.append(("7z", [str(tool), "x", "-y", "-o{out}", "{archive}"]))
                break
        if kind.startswith("rar"):
            for tool in (shutil.which("unrar"), shutil.which("unar")):
                if tool and Path(tool).is_file():
                    if Path(tool).name == "unar":
                        candidates.append(("unar", [str(tool), "-f", "-o", "{out}", "{archive}"]))
                    else:
                        candidates.append(("unrar", [str(tool), "x", "-y", "-o+", "{archive}", "{out}/"]))
                    break
    return candidates


def locate_data_root_in_dir(search_root: Path):
    """在目录树中不区分大小写地查找同时包含 tracks/ 与 cars/ 的原版 data 目录"""
    for cur, dirs, _ in os.walk(search_root):
        dlow = {d.lower() for d in dirs}
        if "tracks" in dlow and "cars" in dlow and ("feart" in dlow or "audio" in dlow):
            return Path(cur)
    return None


def copy_and_normalize_data(src_data_dir: Path, dst_data_dir: Path) -> int:
    """仅复制游戏必需的 9 大目录与根文件，并统一将所有子目录和文件名规范为小写"""
    if dst_data_dir.exists():
        shutil.rmtree(dst_data_dir, ignore_errors=True)
    dst_data_dir.mkdir(parents=True, exist_ok=True)
    count = 0
    for item in src_data_dir.iterdir():
        name_low = item.name.lower()
        if item.name.startswith("._") or name_low in (".ds_store", "thumbs.db"):
            continue
        if item.is_dir():
            if name_low not in REQUIRED_SUBDIRS:
                continue
            for r, ds, fs in os.walk(item):
                rel_dir = Path(r).relative_to(src_data_dir)
                low_rel_dir = Path(*[p.lower() for p in rel_dir.parts])
                target_dir = dst_data_dir / low_rel_dir
                target_dir.mkdir(parents=True, exist_ok=True)
                for fn in fs:
                    fn_low = fn.lower()
                    if fn.startswith("._") or fn_low in (".ds_store", "thumbs.db"):
                        continue
                    shutil.copy2(Path(r) / fn, target_dir / fn_low)
                    count += 1
        elif item.is_file():
            shutil.copy2(item, dst_data_dir / name_low)
            count += 1
    return count


def verify_extracted_data(dst_data_dir: Path):
    """强校验提取出的 NFS_4/data 是否完整可用"""
    missing = []
    for sub in REQUIRED_SUBDIRS:
        if not (dst_data_dir / sub).is_dir():
            missing.append(f"缺少目录 data/{sub}")
    for rel in REQUIRED_FILES:
        if not (dst_data_dir / rel).is_file():
            missing.append(f"缺少核心文件 data/{rel}")
    tracks = [p for p in (dst_data_dir / "tracks").iterdir() if p.is_dir()] if (dst_data_dir / "tracks").is_dir() else []
    cars = [p for p in (dst_data_dir / "cars").iterdir() if p.is_dir()] if (dst_data_dir / "cars").is_dir() else []
    if len(tracks) < 10:
        missing.append(f"赛道数量异常（仅找到 {len(tracks)} 条，原版应含 19 条）")
    if len(cars) < 15:
        missing.append(f"车辆目录数量异常（仅找到 {len(cars)} 组，原版应含 24 组）")
    if missing:
        raise RuntimeError("提取后的原版 NFS4 数据校验失败：\n  - " + "\n  - ".join(missing))
    total_bytes = sum(p.stat().st_size for p in dst_data_dir.rglob("*") if p.is_file())
    print(f"[校验通过] 已提取并规范化原版 NFS4 数据：{len(tracks)} 条赛道 / {len(cars)} 组车辆 / 共 {total_bytes / (1024*1024):.1f} MiB")


def extract_from_iso(iso_path: Path, dst_data_dir: Path, work_dir: Path):
    """从 nfs4.iso 提取原版 data/ 到 dst_data_dir"""
    print(f"[ISO] 正在解析光盘镜像：{iso_path}")
    with Iso9660Reader(iso_path) as iso:
        print(f"[ISO] 卷标={iso.vol_id!r} | 格式={'Joliet' if iso.is_joliet else 'ISO9660'} | 文件数={len(iso.files)}")

        # 路径 1：检测 ISO 内是否直接平铺了 DATA/TRACKS 与 DATA/CARS
        data_prefix = None
        for rel, _, _ in iso.files:
            parts = [p.lower() for p in rel.split("/")]
            for i in range(len(parts) - 2):
                if parts[i] == "data" and parts[i + 1] == "tracks":
                    data_prefix = "/".join(parts[: i + 1])
                    break
            if data_prefix is not None:
                break

        if data_prefix is not None:
            print(f"[ISO] 检测到平铺原版光盘结构（前缀 '{data_prefix}/'），开始直接零依赖提取...")
            if dst_data_dir.exists():
                shutil.rmtree(dst_data_dir, ignore_errors=True)
            dst_data_dir.mkdir(parents=True, exist_ok=True)
            prefix_slash = data_prefix + "/"
            extracted = 0
            for rel, lba, sz in iso.files:
                rel_low = rel.lower()
                if not rel_low.startswith(prefix_slash):
                    continue
                sub_rel = rel_low[len(prefix_slash):]
                top = sub_rel.split("/", 1)[0]
                if "/" in sub_rel and top not in REQUIRED_SUBDIRS:
                    continue
                if Path(sub_rel).name.startswith("._"):
                    continue
                iso.copy_file_slice(lba, sz, dst_data_dir / sub_rel)
                extracted += 1
            print(f"[ISO] 直接提取完成：共 {extracted} 个文件。")
            verify_extracted_data(dst_data_dir)
            return

        # 路径 2：扫描体积 > 50 MB 的自解压安装包（如 SETUP/NFS4_INSTALL.EXE）
        big_exes = sorted(
            [(rel, lba, sz) for rel, lba, sz in iso.files if sz >= 50 * 1024 * 1024],
            key=lambda x: x[2],
            reverse=True,
        )
        if not big_exes:
            raise RuntimeError(
                "在 ISO 中未找到平铺的 DATA/ 目录，也未找到大型游戏安装包（>50MB）。\n"
                "请确认放入的是《极品飞车 4：孤注一掷》(Need for Speed: High Stakes) PC 原版镜像！"
            )

        sfx_rel, sfx_lba, sfx_sz = big_exes[0]
        kind, payload_off = find_sfx_payload_offset(iso, sfx_lba, sfx_sz)
        if not kind:
            raise RuntimeError(
                f"在 ISO 中找到大型文件 {sfx_rel} ({sfx_sz/(1024*1024):.1f} MiB)，"
                "但未能识别为 RAR/ZIP/7z 自解压格式。\n"
                "如果您持有 InstallShield 压缩盘，请先在 PC 安装游戏后，直接将安装目录中的 Data 文件夹放入 input/data/ 再运行脚本。"
            )

        print(f"[ISO] 检测到内嵌自解压安装包：{sfx_rel} ({sfx_sz/(1024*1024):.1f} MiB, 格式={kind.upper()}, 偏移=0x{payload_off:x})")
        sfx_stage = work_dir / "sfx_stage"
        shutil.rmtree(sfx_stage, ignore_errors=True)
        sfx_stage.mkdir(parents=True, exist_ok=True)
        payload_file = sfx_stage / f"payload.{kind if kind != 'rar4' and kind != 'rar5' else 'rar'}"
        extract_dir = sfx_stage / "unpacked"
        extract_dir.mkdir(parents=True, exist_ok=True)

        print(f"[ISO] 正在剥离自解压壳并导出归档流...")
        iso.copy_file_slice(sfx_lba, sfx_sz, payload_file, skip_bytes=payload_off)

        if kind == "zip":
            print("[ISO] 使用内置 Python zipfile 解压（带路径穿越安全校验）...")
            base_resolved = extract_dir.resolve()
            with zipfile.ZipFile(payload_file, "r") as zf:
                for member in zf.infolist():
                    target_path = (extract_dir / member.filename).resolve()
                    if target_path != base_resolved and base_resolved not in target_path.parents:
                        raise RuntimeError(f"检测到非法压缩包路径穿越：{member.filename}")
                zf.extractall(extract_dir)
        else:
            extractors = find_external_extractors(kind)
            if not extractors:
                raise RuntimeError(
                    f"需要解压内嵌的 {kind.upper()} 归档，但系统未找到 tar/bsdtar/7z/unrar。\n"
                    "Windows 请安装免费的 7-Zip（https://www.7-zip.org/）后重新运行脚本！"
                )
            ok = False
            last_err = ""
            for tool_name, tpl in extractors:
                cmd = [arg.format(archive=str(payload_file), out=str(extract_dir)) for arg in tpl]
                print(f"[ISO] 正在使用 {tool_name} 解压原版游戏数据（约需 5~15 秒）...")
                res = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace")
                if res.returncode == 0 and locate_data_root_in_dir(extract_dir) is not None:
                    ok = True
                    break
                last_err = (res.stderr or res.stdout or "").strip()[:400]
                print(f"[ISO] {tool_name} 未能完成解压（rc={res.returncode}），尝试下一备选工具...")
                shutil.rmtree(extract_dir, ignore_errors=True)
                extract_dir.mkdir(parents=True, exist_ok=True)
            if not ok:
                raise RuntimeError(
                    f"所有可用工具均未能解压 {sfx_rel} 中的 {kind.upper()} 数据。\n"
                    f"最后报错：{last_err}\n"
                    "Windows 用户若系统自带 tar.exe 版本较旧不支持 RAR4，请安装 7-Zip（7z.exe）或 WinRAR 后重试。"
                )

        src_data = locate_data_root_in_dir(extract_dir)
        if src_data is None:
            raise RuntimeError("解压成功，但在归档内未找到包含 Tracks/Cars 的原版 Data 目录！")
        print(f"[ISO] 定位到原版数据目录：{src_data.relative_to(extract_dir)}，正在精简并全量小写化...")
        cnt = copy_and_normalize_data(src_data, dst_data_dir)
        print(f"[ISO] 规范化完成：共写入 {cnt} 个纯净原版游戏文件。")
        shutil.rmtree(sfx_stage, ignore_errors=True)
        verify_extracted_data(dst_data_dir)


def extract_game_assets(input_dir: Path, dst_data_dir: Path, work_dir: Path, custom_iso: Path = None):
    """统一入口：优先使用指定 ISO / input/nfs4.iso，亦兼容直接放入 input/data/ 文件夹"""
    iso_path = custom_iso
    if iso_path is None:
        preferred = input_dir / "nfs4.iso"
        if preferred.is_file():
            iso_path = preferred
        else:
            # 容错检查大小写或单一 .iso 文件
            isos = [p for p in input_dir.iterdir() if p.is_file() and p.suffix.lower() == ".iso" and not p.name.startswith("._")] if input_dir.is_dir() else []
            if len(isos) == 1:
                iso_path = isos[0]
                print(f"[提示] 未找到 nfs4.iso，已自动识别 input/ 下唯一镜像：{iso_path.name}")

    if iso_path is not None:
        if not iso_path.is_file():
            raise FileNotFoundError(f"找不到指定的 ISO 文件：{iso_path}")
        extract_from_iso(iso_path, dst_data_dir, work_dir)
        return

    # 兼容用户直接将解压后的 Data/ 放入 input/data/
    direct_data = locate_data_root_in_dir(input_dir) if input_dir.is_dir() else None
    if direct_data is not None:
        print(f"[目录直连] 在 input/ 中检测到已解压的原版数据目录：{direct_data}，正在精简并小写化...")
        cnt = copy_and_normalize_data(direct_data, dst_data_dir)
        print(f"[目录直连] 规范化完成：共写入 {cnt} 个文件。")
        verify_extracted_data(dst_data_dir)
        return

    raise FileNotFoundError(
        f"未找到游戏镜像文件！\n"
        f"请将《极品飞车 4：孤注一掷》PC 原版 ISO 镜像重命名为 nfs4.iso，放入：\n"
        f"  {input_dir / 'nfs4.iso'}\n"
        f"（或者直接将原版游戏安装目录中的 Data 文件夹放入 {input_dir / 'data'}）"
    )


if __name__ == "__main__":
    if len(sys.argv) < 3:
        print("用法: python3 extract_nfs4_iso.py <input目录或nfs4.iso路径> <输出data目录>")
        sys.exit(1)
    src = Path(sys.argv[1]).resolve()
    dst = Path(sys.argv[2]).resolve()
    with tempfile.TemporaryDirectory(prefix="nfs4_iso_work_") as td:
        if src.is_file():
            extract_game_assets(src.parent, dst, Path(td), custom_iso=src)
        else:
            extract_game_assets(src, dst, Path(td))
