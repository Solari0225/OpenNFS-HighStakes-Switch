#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
《极品飞车 4：孤注一掷》Switch 移植版 — 资源分离一键构建总控流水线（Win / macOS 双平台）

用法：
  python3 scripts/build_pipeline.py                  # 默认极速模式（无需 devkitPro，复用 V9 终审预编译核心）
  python3 scripts/build_pipeline.py --rebuild        # 开发者模式（需 devkitPro，先从 source/ 全量源码重编再打包）
  python3 scripts/build_pipeline.py --also-nro       # 额外同步产出传统散装 NRO 目录包
  python3 scripts/build_pipeline.py --engine py      # 强制使用内置零依赖 Python 硬件 AES 引擎打包
"""

import os
import sys
import time
import json
import struct
import shutil
import argparse
import tempfile
import platform
import subprocess
from pathlib import Path

SCRIPT_DIR = Path(__file__).resolve().parent
KIT_ROOT = SCRIPT_DIR.parent
sys.path.insert(0, str(SCRIPT_DIR))

from extract_nfs4_iso import extract_game_assets
from gen_icon_from_qfs import build_official_icon_from_qfs
from py_nsp_packer import pack_nsp_pure_python

TITLE_ID = "01004e4653340000"
TITLE_NAME = "Need for Speed: High Stakes"
TITLE_PUBLISHER = "OpenNFS-HighStakes-Switch"
TITLE_VERSION = "1.2.0"
ICON_LANGS = (
    "AmericanEnglish", "BritishEnglish", "SimplifiedChinese", "TraditionalChinese",
    "Japanese", "EuropeanFrench", "German", "Italian", "Spanish", "Korean",
)


def copy_clean_tree(src: Path, dst: Path):
    """干净复制目录，自动排除 ._*、.DS_Store、Thumbs.db 与 .git"""
    if dst.exists():
        shutil.rmtree(dst, ignore_errors=True)
    for r, ds, fs in os.walk(src):
        ds[:] = [d for d in ds if d != ".git" and not d.startswith("._")]
        rel = Path(r).relative_to(src)
        target_dir = dst / rel
        target_dir.mkdir(parents=True, exist_ok=True)
        for fn in fs:
            if fn.startswith("._") or fn in (".DS_Store", "Thumbs.db"):
                continue
            shutil.copy2(Path(r) / fn, target_dir / fn)


def locate_prod_keys(input_dir: Path, custom_keys: Path = None) -> Path:
    candidates = []
    if custom_keys:
        candidates.append(custom_keys)
    candidates.extend([
        input_dir / "prod.keys",
        input_dir / "keys.dat",
        KIT_ROOT / "prod.keys",
        Path.home() / ".switch" / "prod.keys",
    ])
    for c in candidates:
        if c and c.is_file():
            return c
    raise FileNotFoundError(
        "未找到 Switch 密钥文件 prod.keys！\n"
        f"请将您从自有 Switch 导出的 prod.keys 放入：\n"
        f"  {input_dir / 'prod.keys'}\n"
        "（本分离发行套件出于合规要求不包含任何 Switch 密钥文件）"
    )


def find_hacbrewpack_binary() -> Path:
    sys_name = platform.system().lower()
    local_candidates = []
    if sys_name == "darwin":
        local_candidates.append(KIT_ROOT / "tools" / "macos" / "hacbrewpack")
    elif sys_name.startswith("win"):
        local_candidates.append(KIT_ROOT / "tools" / "windows" / "hacbrewpack.exe")
    else:
        local_candidates.append(KIT_ROOT / "tools" / "linux" / "hacbrewpack")
    for p in local_candidates:
        if p.is_file():
            try:
                os.chmod(p, os.stat(p).st_mode | 0o111)
            except Exception:
                pass
            return p
    w = shutil.which("hacbrewpack")
    return Path(w) if w else None


def rebuild_from_source(stage_dir: Path, icon_jpg: Path):
    """完整源码重编路径（需本机安装 devkitPro + switch-portlibs + cmake）"""
    is_win = platform.system().lower().startswith("win")
    dkp = os.environ.get("DEVKITPRO")
    if is_win and dkp and dkp.startswith("/"):
        # 将 MSYS2 风格 /opt/devkitpro 或 /c/devkitPro 自动映射为 Windows 本地路径
        for guess in (r"C:\devkitPro", r"C:\msys64\opt\devkitpro"):
            if Path(guess).is_dir():
                dkp = guess
                break
    if not dkp or not Path(dkp).is_dir():
        for guess in (r"C:\devkitPro", r"C:\msys64\opt\devkitpro", "/opt/devkitpro"):
            if Path(guess).is_dir():
                dkp = guess
                break
    if not dkp or not Path(dkp).is_dir():
        raise RuntimeError(
            "启用了 --rebuild 源码重编模式，但未检测到 DEVKITPRO 环境变量或 devkitPro 安装目录。\n"
            "若只想直接将 nfs4.iso 封装为最新 V9 终审版 NSP（无需编译环境），请去掉 --rebuild 直接运行！"
        )

    src_dir = KIT_ROOT / "source"
    if not (src_dir / "CMakeLists.txt").is_file():
        raise FileNotFoundError(f"找不到源码目录：{src_dir}")

    # 严格 try/finally 保护：确保无论编译成功与否，source/ 内始终还原为零版权默认图标
    sw_icon = src_dir / "src" / "Platform" / "Switch" / "icon.jpg"
    sw_icon_bak = stage_dir / "orig_src_icon.jpg"
    if sw_icon.is_file():
        shutil.copy2(sw_icon, sw_icon_bak)

    env = os.environ.copy()
    env["DEVKITPRO"] = dkp.replace("\\", "/") if is_win else dkp
    path_prepend = [
        str(Path(dkp) / "tools" / "bin"),
        str(Path(dkp) / "devkitA64" / "bin"),
    ]
    if is_win:
        # Windows devkitPro 工具链与 elf2nso/npdmtool 依赖 MSYS2 usr/bin 中的 msys-2.0.dll
        for msys_bin in (
            Path(dkp) / "msys2" / "usr" / "bin",
            Path(r"C:\msys64\usr\bin"),
            Path(r"C:\devkitPro\msys2\mingw64\bin"),
        ):
            if msys_bin.is_dir():
                path_prepend.append(str(msys_bin))
    env["PATH"] = os.pathsep.join(path_prepend + [env.get("PATH", "")])
    env["COPYFILE_DISABLE"] = "1"

    build_dir = KIT_ROOT / "build-switch-local"
    toolchain = Path(dkp) / "cmake" / "Switch.cmake"
    cmake_exe = shutil.which("cmake", path=env["PATH"])
    if not cmake_exe:
        raise RuntimeError("未找到 cmake，请先安装 CMake 并加入 PATH。")

    gen_args = ["-G", "Ninja"] if shutil.which("ninja", path=env["PATH"]) else []
    try:
        shutil.copy2(icon_jpg, sw_icon)
        print(f"[源码重编] [1/3] 正在配置 CMake（DEVKITPRO={dkp}）...")
        cfg_cmd = [
            cmake_exe, "-S", str(src_dir), "-B", str(build_dir),
            *gen_args,
            f"-DCMAKE_TOOLCHAIN_FILE={toolchain}",
            "-DCMAKE_BUILD_TYPE=Release",
            "-DBUILD_TESTS=OFF",
        ]
        subprocess.run(cfg_cmd, env=env, check=True)

        print("[源码重编] [2/3] 正在全量编译 OpenNFS.elf & OpenNFS.nro（-O3）...")
        ncpu = str(os.cpu_count() or 4)
        subprocess.run([cmake_exe, "--build", str(build_dir), "--target", "OpenNFS_nro", "-j", ncpu], env=env, check=True)
    finally:
        if sw_icon_bak.is_file():
            shutil.copy2(sw_icon_bak, sw_icon)

    elf_path = build_dir / "OpenNFS.elf"
    nro_path = build_dir / "OpenNFS.nro"
    exefs_dir = stage_dir / "exefs"
    control_dir = stage_dir / "control"
    exefs_dir.mkdir(parents=True, exist_ok=True)
    control_dir.mkdir(parents=True, exist_ok=True)

    print("[源码重编] [3/3] 正在生成 NSO / 39-bit NPDM / Control NACP...")
    ext = ".exe" if is_win else ""
    elf2nso = shutil.which(f"elf2nso{ext}", path=env["PATH"])
    npdmtool = shutil.which(f"npdmtool{ext}", path=env["PATH"])
    nacptool = shutil.which(f"nacptool{ext}", path=env["PATH"])
    if not all((elf2nso, npdmtool, nacptool)):
        raise RuntimeError("devkitPro tools/bin 中缺少 elf2nso / npdmtool / nacptool。")

    subprocess.run([elf2nso, str(elf_path), str(exefs_dir / "main")], env=env, check=True)
    subprocess.run([npdmtool, str(KIT_ROOT / "prebuilt" / "npdm_template.json"), str(exefs_dir / "main.npdm")], env=env, check=True)
    subprocess.run([
        nacptool, "--create", TITLE_NAME, TITLE_PUBLISHER, TITLE_VERSION,
        str(control_dir / "control.nacp"), f"--titleid={TITLE_ID}"
    ], env=env, check=True)
    return nro_path


def verify_nsp_pfs0(nsp_path: Path):
    """强校验最终生成的 NSP PFS0 头部与 3-NCA 布局"""
    with open(nsp_path, "rb") as f:
        hdr = f.read(4096)
    if len(hdr) < 0x40 or hdr[:4] != b"PFS0":
        raise RuntimeError(f"生成的 NSP 文件头非法：{nsp_path}")
    cnt, strsz, _ = struct.unpack_from("<III", hdr, 4)
    sbase = 0x10 + cnt * 0x18
    entries = []
    for i in range(cnt):
        off, sz, soff, _ = struct.unpack_from("<QQII", hdr, 0x10 + i * 0x18)
        end = hdr.index(b"\x00", sbase + soff)
        name = hdr[sbase + soff : end].decode("ascii", "replace")
        entries.append((name, sz))
    cnmts = [n for n, _ in entries if n.endswith(".cnmt.nca")]
    if cnt != 3 or len(cnmts) != 1 or any(n.startswith("._") for n, _ in entries):
        raise RuntimeError(f"NSP 内部 NCA 结构异常：{entries}")
    print("[校验通过] 最终一体式 NSP 标准 3-NCA PFS0 结构完整：")
    for idx, (nm, sz) in enumerate(entries):
        print(f"  PFS0[{idx}]: {nm} ({sz:,} bytes)")
    print(f"  总大小：{nsp_path.stat().st_size / (1024*1024):.2f} MiB")


def main():
    parser = argparse.ArgumentParser(description="《极品飞车 4》Switch 资源分离一键构包流水线")
    parser.add_argument("--iso", type=str, default="", help="手动指定原版 ISO 路径（默认 input/nfs4.iso）")
    parser.add_argument("--keys", type=str, default="", help="手动指定 prod.keys 路径（默认 input/prod.keys）")
    parser.add_argument("--out", type=str, default="", help="指定输出 NSP 文件路径（默认 output/OpenNFS-HighStakes-Switch-v1.2.0-AllInOne.nsp）")
    parser.add_argument("--rebuild", action="store_true", help="先从 source/ 全量重编 Switch ELF/NSO/NRO（需 devkitPro）")
    parser.add_argument("--also-nro", action="store_true", help="同时在 output/Switch散装NRO版/ 生成传统散装 NRO 包")
    parser.add_argument("--engine", choices=("auto", "hacbrewpack", "py"), default="auto", help="NSP 封包后端选择（默认 auto）")
    args = parser.parse_args()

    t0 = time.time()
    os.environ["COPYFILE_DISABLE"] = "1"
    input_dir = KIT_ROOT / "input"
    output_dir = KIT_ROOT / "output"
    output_dir.mkdir(parents=True, exist_ok=True)

    out_nsp = Path(args.out).resolve() if args.out else (output_dir / "OpenNFS-HighStakes-Switch-v1.2.0-AllInOne.nsp")
    custom_iso = Path(args.iso).resolve() if args.iso else None
    custom_keys = Path(args.keys).resolve() if args.keys else None

    print("=" * 68)
    print("  《极品飞车 4：孤注一掷》Nintendo Switch 资源分离一键构包系统 (v1.2.0)")
    print(f"  运行平台：{platform.system()} ({platform.machine()}) | 模式：{'源码重编' if args.rebuild else '极速预编译'}")
    print("=" * 68)

    # 1. 先检查 prod.keys 与输入 ISO
    keyset_path = locate_prod_keys(input_dir, custom_keys)
    print(f"[密钥] 已找到 Switch 密钥：{keyset_path}")

    # 2. 始终在系统本地高速临时区组装（彻底规避外盘 exFAT 生成 ._ AppleDouble 文件！）
    with tempfile.TemporaryDirectory(prefix="nfs4_switch_stage_") as td:
        stage = Path(td)
        exefs_dir = stage / "exefs"
        control_dir = stage / "control"
        romfs_dir = stage / "romfs"
        exefs_dir.mkdir(parents=True)
        control_dir.mkdir(parents=True)
        (romfs_dir / "runtime").mkdir(parents=True)
        (romfs_dir / "runtime" / ".keep").write_bytes(b"")

        # Step A: 从用户提供的 nfs4.iso 提取全量原版 NFS4 数据并小写规范化
        print("\n>>> [步骤 1/4] 从原版游戏镜像提取并规范化 NFS4 数据...")
        nfs4_data_dst = romfs_dir / "resources" / "NFS_4" / "data"
        extract_game_assets(input_dir, nfs4_data_dst, stage, custom_iso=custom_iso)

        # Step B: 现场从用户 ISO 的 title_e.qfs 合成 256×256 官方质感桌面图标
        print("\n>>> [步骤 2/4] 现场合成 256×256 Switch 官方质感桌面封面图标...")
        icon_jpg = stage / "icon.jpg"
        fallback_icon = KIT_ROOT / "prebuilt" / "control" / "default_icon.jpg"
        build_official_icon_from_qfs(nfs4_data_dst / "feart" / "title_e.qfs", icon_jpg, fallback_icon)

        # Step C: 准备 ExeFS、Control NACP 与开源 Shaders/UI/Misc RomFS
        print("\n>>> [步骤 3/4] 组装 ExeFS、Control 与全量 RomFS 资产树...")
        if args.rebuild:
            nro_src = rebuild_from_source(stage, icon_jpg)
        else:
            prebuilt = KIT_ROOT / "prebuilt"
            shutil.copy2(prebuilt / "exefs" / "main", exefs_dir / "main")
            shutil.copy2(prebuilt / "exefs" / "main.npdm", exefs_dir / "main.npdm")
            shutil.copy2(prebuilt / "control" / "control.nacp", control_dir / "control.nacp")
            nro_src = prebuilt / "OpenNFS.nro"

        for lang in ICON_LANGS:
            shutil.copy2(icon_jpg, control_dir / f"icon_{lang}.dat")

        copy_clean_tree(KIT_ROOT / "source" / "shaders", romfs_dir / "shaders")
        copy_clean_tree(KIT_ROOT / "source" / "resources" / "ui", romfs_dir / "resources" / "ui")
        copy_clean_tree(KIT_ROOT / "source" / "resources" / "misc", romfs_dir / "resources" / "misc")

        # 可选同步生成传统散装 NRO 目录包
        if args.also_nro and nro_src.is_file():
            nro_pkg = output_dir / "Switch散装NRO版" / "switch" / "OpenNFS"
            print(f"[散装包] 正在同步输出传统散装 NRO 包到：{nro_pkg}")
            nro_pkg.mkdir(parents=True, exist_ok=True)
            shutil.copy2(nro_src, nro_pkg / "OpenNFS.nro")
            copy_clean_tree(romfs_dir / "shaders", nro_pkg / "shaders")
            copy_clean_tree(romfs_dir / "resources", nro_pkg / "resources")
            (nro_pkg / "runtime").mkdir(parents=True, exist_ok=True)

        # Step D: 封装 3-NCA 一体式 NSP（优先原生 hacbrewpack，无则无缝切入内置硬件 AES 纯 Python 引擎）
        print("\n>>> [步骤 4/4] 封装 Switch 一体式独立安装包 (.nsp)...")
        hbp = None if args.engine == "py" else find_hacbrewpack_binary()
        if args.engine == "hacbrewpack" and hbp is None:
            raise RuntimeError("已强制指定 --engine hacbrewpack，但未找到对应平台的 hacbrewpack 可执行文件。")

        out_nsp_stage = stage / "built_nsp" / f"{TITLE_ID}.nsp"
        if hbp is not None:
            print(f"[封包] 使用原生高速引擎：{hbp}")
            hbp_nsp = stage / "built_nsp"
            hbp_nca = stage / "hbp_nca"
            hbp_tmp = stage / "hbp_tmp"
            hbp_bak = stage / "hbp_bak"
            for d in (hbp_nsp, hbp_nca, hbp_tmp, hbp_bak):
                d.mkdir(parents=True, exist_ok=True)
            cmd = [
                str(hbp),
                "--keyset", str(keyset_path),
                "--keygeneration", "1",
                "--titleid", TITLE_ID,
                "--exefsdir", str(exefs_dir),
                "--romfsdir", str(romfs_dir),
                "--controldir", str(control_dir),
                "--nosignncasig2",
                "--nopatchnacplogo",
                "--nologo",
                "--nspdir", str(hbp_nsp),
                "--ncadir", str(hbp_nca),
                "--tempdir", str(hbp_tmp),
                "--backupdir", str(hbp_bak),
            ]
            proc = subprocess.Popen(
                cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                text=True, encoding="utf-8", errors="replace", bufsize=1
            )
            for line in proc.stdout:
                if "Writing " in line and str(romfs_dir) in line:
                    continue
                sys.stdout.write(line)
            rc = proc.wait()
            if rc != 0 or not out_nsp_stage.is_file():
                raise RuntimeError(f"hacbrewpack 封装失败（exit={rc}）")
        else:
            pack_nsp_pure_python(
                keyset_path=keyset_path,
                title_id_hex=TITLE_ID,
                exefs_dir=exefs_dir,
                romfs_dir=romfs_dir,
                control_dir=control_dir,
                out_nsp_path=out_nsp_stage,
                work_dir=stage,
            )

        verify_nsp_pfs0(out_nsp_stage)
        out_nsp.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(out_nsp_stage, out_nsp)

    elapsed = time.time() - t0
    print("\n" + "=" * 68)
    print(f"  构建全部完成！总耗时：{elapsed:.1f} 秒")
    print(f"  输出一体式 NSP：{out_nsp}")
    print("  安装提示：在 Switch 大气层实机使用 DBI / Tinfoil / Awoo 直接安装即可游玩！")
    print("=" * 68)


if __name__ == "__main__":
    try:
        main()
    except Exception as exc:
        print(f"\n[构建中止] {exc}", file=sys.stderr)
        sys.exit(1)
