说明：Windows 10/11 下无需额外放置 hacbrewpack.exe！
本套件已内置纯 Python + Windows 原生 bcrypt.dll 硬件 AES-NI 加速的零依赖 NSP 封包引擎（scripts/py_nsp_packer.py），
双击 build_nsp_windows.bat 即可全自动离线生成 100% 标准可安装的 3-NCA 一体式 .nsp。

如您手头已有 hacbrewpack.exe（或使用 MSYS2/MinGW 编译了 tools/hacBrewPack-src/），
也可将其放到本目录 tools/windows/hacbrewpack.exe，脚本将自动优先调用。
