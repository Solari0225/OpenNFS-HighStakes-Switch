# OpenNFS-HighStakes-Switch

**Need for Speed: High Stakes (1999) — Native Nintendo Switch Port & Cross-Platform Asset-Separated NSP Builder Kit**  
**《极品飞车 4：孤注一掷》（1999）— Nintendo Switch 原生移植版与跨平台零版权一键构包套件**

[![Platform](https://img.shields.io/badge/Platform-Nintendo%20Switch%20(AArch64)-E60012?style=flat-square)](https://github.com/OpenNFS/OpenNFS)
[![Upstream](https://img.shields.io/badge/Upstream-OpenNFS%20v0.4%20(7b4bc80)-1F6FEB?style=flat-square)](https://github.com/OpenNFS/OpenNFS)
[![Performance](https://img.shields.io/badge/Performance-720p%20%2F%201080p%2060%20FPS-2EA043?style=flat-square)](#4-verified-performance--visual-benchmarks)
[![License](https://img.shields.io/badge/License-MIT-blue?style=flat-square)](LICENSE)

<p align="center">
  <strong><a href="#-english">English</a></strong> &nbsp;|&nbsp; <strong><a href="#-简体中文">简体中文</a></strong>
</p>

---

### In-Game & Menu Captures / 实机与模拟器实拍预览 (`v1.2.0`)

| Docked 1080p SSAA Supersampling (`2304×1296` RGSS · 60 FPS)<br>底座 1080p SSAA 超采样实拍（内渲 2304×1296 · 60 FPS · HUD 零模糊） | In-Race Pause Graphics Menu (Live 3-Tier AA Toggle)<br>赛中暂停「画面设置」（三档抗锯齿实时热切 · 60 FPS） |
| :---: | :---: |
| ![Docked 1080p SSAA](docs/screenshots/v12_01_ssaa_1080p.png) | ![Pause Graphics AA](docs/screenshots/v12_03_zh_pause_gfx_aa.png) |

| Main Menu — Simplified Chinese (`简体中文/English` + Zero-Overlap Bottom Bar)<br>中文主菜单（首页一键双语切换 + 右下角独立零重叠按键 · 60 FPS） | System Options — 3-Tier Anti-Aliasing (`Off / FXAA / SSAA`)<br>中文「系统选项」（三档抗锯齿 + 14 项均匀排布 · 60 FPS） |
| :---: | :---: |
| ![Main Menu ZH](docs/screenshots/v11_01_zh_mainmenu.png) | ![Settings AA ZH](docs/screenshots/v12_02_zh_settings_aa.png) |

| 1:1 Original In-Race HUD & Hot Pursuit (60 Hz Mirror · 60 FPS)<br>1:1 原版赛内 HUD 与警匪追逐（60Hz 后视镜 · 真机满帧 60 FPS） | Snowy Ridge Race & Classic Instruments (Modern 3D / 3dfx Dual Mode)<br>阿尔卑斯冰雪隘口竞速与原版仪表（Modern 3D / 3dfx 双管线） |
| :---: | :---: |
| ![Hot Pursuit HUD](docs/screenshots/v11_03_zh_pursuit_hud.png) | ![Snowy Race HUD](docs/screenshots/v11_04_zh_race_hud.png) |

---

<a id="-english"></a>
# 🌐 English

> **⚠️ Legal & Open-Source Compliance Notice**  
> This public repository and its release builder kit contain **ZERO** Electronic Arts copyrighted game data, artwork, audio/video assets, pre-built standalone `.nsp` files, or Nintendo Switch system keys (`prod.keys`). You must supply your own legally owned 1999 PC copy of *Need for Speed: High Stakes* (`nfs4.iso`) and `prod.keys` dumped from your own Nintendo Switch to generate a personal all-in-one `.nsp` locally.

## 1. Upstream OpenNFS Baseline vs. What This Port Completes

`OpenNFS-HighStakes-Switch` is forked from [OpenNFS](https://github.com/OpenNFS/OpenNFS) **`v0.4` (Commit `7b4bc80`, MIT License)**. While preserving OpenNFS's core EA format parsers and engine foundations, this port introduces massive Nintendo Switch platform adaptations and completes missing 1999 PC *High Stakes* gameplay, audiovisual, UI, and graphics features (**124 modified upstream files `+7,163 / -3,181` lines**, **27 brand-new C++20 source files totaling `5,744` lines**, plus a full cross-platform Windows/macOS NSP builder toolchain).

> For a detailed module-by-module breakdown, see [docs/ARCHITECTURE_AND_UPSTREAM.md](docs/ARCHITECTURE_AND_UPSTREAM.md). For **`v1.2.0`** highlights (3-tier live 3D-only Anti-Aliasing: `Off / FXAA / SSAA` supersampling with zero HUD blur), see [docs/RELEASE_NOTES_v1.2.0.md](docs/RELEASE_NOTES_v1.2.0.md); for `v1.1.0` highlights (real Switch hardware 60 FPS stutter fixes, 60 Hz rearview mirror, 3D spike strips, 1:1 PC HUD, auto Switch system language & zero-overlap menus), see [docs/RELEASE_NOTES_v1.1.0.md](docs/RELEASE_NOTES_v1.1.0.md).

### Reused from OpenNFS v0.4
- **`LibOpenNFS` Asset Parsers**: Core loaders for EA archives and formats (`.viv`, `car.fce`, `tr.frd`, `tr.col`, `carp.txt`, `fedata.*`, `.qfs`/`.fsh`, `.bnk`, `.asf`, `.ffn` bitmap fonts, `hrz.fsh` sky horizons, and `hud0.pos`).
- **Scene, Physics & Audio Foundations**: `TrackLoader`, `CarLoader`, Bullet3 collision integration, baseline `NFS4Simulation` vehicle physics, `RaceSession` / `GameStateManager`, OpenGL 3.3 base renderers, and `miniaudio` mixing backbone.

### Added, Completed & Enhanced in `OpenNFS-HighStakes-Switch`
1. **Native Nintendo Switch Platform & Storage Layer (`src/Platform/Switch/`, 8 files / 1,508 lines)**:
   - Native `libnx` + `switch-mesa` (Nouveau EGL Desktop OpenGL 3.3 Core) backend (`SwitchGL.cpp`, `SwitchPlatform.cpp`, `ImGuiSwitchBackend.cpp`) with Joy-Con / Pro Controller analog steering, touchscreen support, and live Handheld 720p ↔ Docked 1080p hot-dock viewport resizing.
   - **Read-Only `romfs:/` + Writable SD Card Separation**: All-in-one `.nsp` mounts game data directly from read-only `romfs:/runtime` with zero loose SD files required, while safely writing `settings.json`, `career.json`, extracted caches, and logs to `sdmc:/switch/OpenNFS/` (with automatic fallback for loose `.nro` setups).
2. **Complete Original *High Stakes* Gameplay Restoration (13 new files / 2,660 lines)**:
   - **Full 17-Event Career Mode (`src/Career/`)**: Standard Trophy events, 3 multi-race points Tournaments, 2 eight-round Knockouts, and 1v1 High Stakes Pink Slip wagers; dealership buy/sell, 3-tier performance upgrades wired into physics, persistent FCE damage deformation & paid repairs, repainting, and automatic `career.json` persistence.
   - **Two-Way Civilian Traffic (`src/Race/TrafficManager.*`)**: 6 original NFS4 civilian vehicles cruising both lanes with collision physics and metallic crash SFX.
   - **3D Hot Pursuit & Be The Cop (`src/Race/PursuitManager.*`)**: Heat 2+ angled 3D police roadblocks (`caprice`) + spike strips + safe-gap markers + 3D police helicopter (`hel.fce`) spotlight pursuit; full playable **Be The Cop** mode with siren/lightbar takedowns, 180s arrest timer, and on-demand roadblock/chopper backup calls.
   - **Event Customization & Broadcast Replay (`src/Race/ReplaySystem.*`)**: 4 live physics tuning sliders (Brake Bias / Gear Ratio / Downforce / Suspension), 2/4/8 laps, Forward/Backward & Mirrored tracks, and 20 Hz 90-second multi-camera replays (`TV TRACKSIDE` / `HELI CAM` / `CHASE CAM`, 0.5×/1×/2× speed).
3. **Full Audiovisual, Movies & Showcase Museum (8 new files / 1,576 lines)**:
   - **Zero-Dependency Pure C++20 EA MAD Video/Audio Decoder (`src/Media/EaMadPlayer.*` + `IntroMovieState.*`)**: Decodes `MADk/MADm/MADe` motion compensation, 8×8 separable IDCT, and embedded `SCHl/SCDl` EA ADPCM stereo audio; plays original 1999 intro movies on boot.
   - **3-Category Showcase Museum**: 13 Hero Cars (640×408 photography + 5-angle cockpit interiors + manufacturer badges + original English narrator audio), 16 Tracks (scenery + live MAD video wall + commentary), and 5 Movie Theater titles.
   - **Original Audio & Police Radio (`MenuAudio.*`, `PoliceRadio.*`)**: `fesfx.bnk` menu SFX, `gen.bnk` crash/blowout SFX, single-channel non-overlapping police radio chatter (`dispatch/officer1/copspch/helicop/lapeng/c1tloc`), and dynamic context-switched music playlists.
4. **Authentic 1999 Deep-Blue 16:9 Zero-Stretch Menus, Original In-Race HUD & Live Bilingual UI**:
   - **Live English / Simplified Chinese Hot-Switch (`src/Util/Localization.*`)**: Ships in `English + 3dfx Glide HD` by default; toggle language live in `Options` or the pause menu (original `.ffn` bitmap fonts in English, 2× supersampled `zh_cn.ttf` in Chinese).
   - **Widescreen 16:9 Without Stretch or Cropping (`mode: "expand"` + `RenderResourceSlicedH`)**: Pixel-accurate 3-slice horizontal stretching for `mmbg/gnbg`, showroom frames `PanT/PanB`, and sliders `BkNo/BkHi`; all 9 menus, 4:3 track slides, and 1:1 MAD video walls keep exact aspect ratios.
   - **1:1 Original In-Race HUD (`hud0.pos` / `hud98.qfs`)**: Original 5-panel top dashboard, glowing green night analog dials, 4-part live damage icons, cop badge/ticket/spike-strip/radar bar, cyan-framed `mpfs` minimap, and full original-skinned pause & replay menus.
5. **Visual Upgrades, 3-Tier Live Anti-Aliasing & Locked 60 FPS Optimization**:
   - **3-Tier 3D-Only Anti-Aliasing (`src/Renderer/SceneAntiAliasTarget.h`)**: Switch live in **Options** or in-race **Pause → Graphics** between **`Off`** (zero offscreen overhead), **`FXAA`** (default, 1.0× FXAA 3.11 edge smoothing), and **`SSAA`** (Handheld `1706×960` 1.33× / Docked `2304×1296` 1.20× supersampling with 4-tap RGSS downsample + gentle sharpening) — wraps only the 3D scene so HUD, minimap, and text remain 100% razor-sharp.
   - **Dual Render Modes**: Native **`3dfx Glide HD`** (Voodoo2 64-entry LUT fog with 4 modes, 22-bit warm gamma curve, optional branchless 4×4 Bayer dither) and **`Modern 3D`** (ACES Filmic tone mapping), plus 55°–90° FOV slider and compact FPS badge.
   - **Visual Enhancements**: Hardware 16× Anisotropic Filtering, slope-adaptive soft under-car shadows, per-pixel spherical env-map + Schlick Fresnel clear-coat car paint, dynamic wet-road puddles & halogen headlight reflections, starburst headlights, 1999 holographic twin-ring 3D showroom turntable (UB-free GLSL), real-time alternating red/blue police siren dynamic point lights on road/cars, and 8-bit sky anti-banding dithering.
   - **60 FPS Performance Tuning**: Eliminated all 70+ per-frame `glGet*` pipeline stalls, tightened static track frustum culling & per-viewport light budgets, replaced fragment `pow()` with fast multiplications, filtered high-frequency SD debug logging, and compiled Switch Release with `-O3 -fomit-frame-pointer`.
6. **Cross-Platform Zero-Copyright Builder Kit (Windows & macOS)**:
   - Automatic ISO 9660/Joliet + embedded RAR4/ZIP SFX extractor (`extract_nfs4_iso.py`), live 256×256 Switch icon generator from `title_e.qfs` (`gen_icon_from_qfs.py`), and a zero-pip-dependency hardware-AES 3-NCA Switch NSP packer (`py_nsp_packer.py` using native Windows `bcrypt.dll` / macOS `CommonCrypto`, alongside a Universal macOS `arm64+x86_64` `hacbrewpack`).

## 2. Quick Start: Build Your All-in-One NSP in 3 Steps (No devkitPro Required!)

### Step 1: Place Your Files in `input/`
1. **`input/nfs4.iso`**: Copy your legally owned 1999 PC *Need for Speed: High Stakes* disc image and rename it to `nfs4.iso`.
   - Supports **RAR4/ZIP SFX complete ISOs** (such as `NFS4_PC.ISO` containing `SETUP/NFS4_INSTALL.EXE`),
   - Supports **1999 retail CD-ROM ISOs** with flat `DATA/` directories,
   - Or place an already-extracted `Data/` folder directly at `input/data/`.
2. **`input/prod.keys`**: Copy `prod.keys` dumped from your own Switch into `input/prod.keys` (or `~/.switch/prod.keys`).

### Step 2: Run the Builder Script
- **macOS (Apple Silicon M1–M4 & Intel, 100% offline, zero extra installs)**:
  - Double-click **`build_nsp_macos.command`** in Finder, or run in Terminal:
    ```bash
    ./build_nsp_macos.sh                 # Fast prebuilt mode (~15-24s)
    ./build_nsp_macos.sh --also-nro      # Also output loose .nro folder
    ./build_nsp_macos.sh --rebuild       # Full compile from source/ (requires devkitPro)
    ```
- **Windows 10 / 11 (only requires [Python 3.9+](https://www.python.org/downloads/windows/) in `PATH`; zero `pip` packages and no `hacbrewpack.exe` needed)**:
  - Double-click **`build_nsp_windows.bat`** (or drag-and-drop your `.iso` onto it), or run in PowerShell:
    ```powershell
    .\build_nsp_windows.ps1              # Fast mode via native Windows bcrypt.dll AES-NI
    .\build_nsp_windows.ps1 -AlsoNro     # Also output loose .nro folder
    .\build_nsp_windows.ps1 -Rebuild     # Full compile from source\ (requires C:\devkitPro)
    ```
  - *(Note: If your ISO uses legacy RAR4 SFX and Windows built-in `tar.exe` fails to extract it, install free [7-Zip](https://www.7-zip.org/) and re-run.)*

### Step 3: Install & Play
- Output file: **`output/OpenNFS-HighStakes-Switch-v1.2.0-AllInOne.nsp`** (Title ID: `01004E4653340000`).
- **Real Switch (Atmosphere CFW)**: Install directly via **DBI**, **Tinfoil**, or **Awoo Installer** (with matching Sigpatches / Sys-Patch). Launch straight from the Home Screen with Full RAM—no loose SD files required. Saves and caches live in `sdmc:/switch/OpenNFS/`.
- **Ryujinx / Ryubing Emulator**: Installing Switch Firmware (`Tools → Install Firmware`) is required before booting any `.nsp` (or use `--also-nro` / `-AlsoNro` to run the loose `.nro` without firmware).

## 3. Nintendo Switch Controls

| Context | Input | Action |
|---|---|---|
| **Menus / Intro CG** | `D-Pad / Left Stick` | Navigate focus, cycle dropdowns, adjust sliders |
| | `A` / `B` | Confirm / Back (`A / B / +` skips intro CG) |
| | `L` / `R` | Page-jump long lists / showroom zoom |
| | `Right Stick / Touch` | Rotate 3D showroom / touch selection |
| **Driving / Pursuit** | `ZR` or `A` / `ZL` or `B` | Accelerate / Brake & Reverse |
| | `Left Stick` / `D-Pad L/R` | Analog / digital steering |
| | `Y` | Handbrake |
| | `L` / `R` | Shift down/up (Auto Be The Cop: `L` Roadblock, `R` Chopper) |
| | `L3` / `R3` | Be The Cop: Call **3D Roadblock** / **3D Police Chopper** |
| | `D-Pad Up` / `Down` | Toggle headlights (or Cop siren/lightbar) / Reset car |
| | `X` / `-` / `+` | Cycle camera / Toggle minimap / Original Pause Menu (incl. Replay) |
| | `L3 + R3` | Toggle developer debug overlay |
| **Broadcast Replay** | `A` / `X` / `L & R` / `Y` / `B` | Play-Pause / Switch 3 cams / 0.5×·1×·2× speed / Restart / Exit |

## 4. Verified Performance & Visual Benchmarks

All numbers captured on Ryubing 1.4.0 (VSync ON) running pure read-only 516 MiB RomFS with an **empty virtual SD card**:

| Verified Scenario | Mode / Resolution | Renderer | Measured FPS / Frame Time | GPU FIFO |
|---|---|---|---|---|
| Main Menu (New 3D Holo Turntable) | Docked 1080p | `3dfx Glide HD` | **59.94 FPS** (16.68 ms) | **4.61%** |
| Track Selection (4:3 Slide + 1:1 MAD Wall) | Handheld 720p | `3dfx Glide HD` | **59.94 FPS** (16.68 ms) | **3.27%** |
| Career Center (`career.json` auto-save) | Handheld 720p | `3dfx Glide HD` | **59.98 FPS** (16.67 ms) | **3.84%** |
| Hot Pursuit (3D Roadblock + Dynamic Sirens) | Handheld 720p | `3dfx Glide HD` | **60.02 FPS** (16.66 ms) | **5.24%** |
| **Heaviest Load: Empire City Night + Rain + Traffic** | **Docked 1080p** | **`Modern 3D`** | **59.97 FPS** (16.67 ms) | **4.83%** |

## 5. License & Acknowledgments
Released under the **MIT License** (see [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)). Massive thanks to [OpenNFS](https://github.com/OpenNFS/OpenNFS), [LibOpenNFS](https://github.com/OpenNFS/LibOpenNFS), [devkitPro / libnx](https://devkitpro.org/), and [hacBrewPack](https://github.com/The-4n/hacBrewPack).

---

<a id="-简体中文"></a>
# 🇨🇳 简体中文

> **⚠️ 开源合规声明（重要）**  
> 本公开仓库与发行构建套件 **不包含任何 1999 EA 原版《极品飞车 4》游戏数据、原版图片/音视频资产、直装 `.nsp` 文件或 Nintendo Switch 系统密钥（`prod.keys`）**。用户需自备合法拥有的 PC 原版游戏镜像（`nfs4.iso`）与自有 Switch 导出的 `prod.keys`，使用本套件内置的 Windows / macOS 一键脚本在本机封装仅供个人使用的 `.nsp` 安装包。

## 一、运用的 OpenNFS 上游代码与本移植补全完善概览

本项目（`OpenNFS-HighStakes-Switch`）以 [OpenNFS](https://github.com/OpenNFS/OpenNFS) **`v0.4`（Commit `7b4bc80`，MIT 协议）** 为上游基线，保留并复用了其核心底层资产解析与基础引擎骨架，同时针对 **Nintendo Switch 平台特性** 与 **1999 PC 原版《极品飞车 4》玩法/视听/UI/画质缺口** 进行了大规模补全（共修改既有文件 **124 个、`+7,163 / -3,181` 行**，全新自研 **27 个核心 C++20 文件共 `5,744` 行**，以及全套跨平台 Win/macOS 一键构包工具链）。

> 逐模块的详细源码对照清单请参阅：[docs/ARCHITECTURE_AND_UPSTREAM.md](docs/ARCHITECTURE_AND_UPSTREAM.md)；**`v1.2.0`** 三档 3D 专属实时抗锯齿（`关闭 / FXAA / SSAA 超采样`，HUD 零模糊）详见：[docs/RELEASE_NOTES_v1.2.0.md](docs/RELEASE_NOTES_v1.2.0.md)；`v1.1.0` 真机满帧优化、60Hz 后视镜、真 3D 钉刺带、1:1 原版 HUD、系统语言自动分配与零重叠菜单详见：[docs/RELEASE_NOTES_v1.1.0.md](docs/RELEASE_NOTES_v1.1.0.md)。

### 1. 继承并复用的 OpenNFS v0.4 核心部分
- **`LibOpenNFS` 资产解析库**：复用原版 EA 档案格式（`.viv`、`car.fce`、`tr.frd`、`tr.col`、`carp.txt`、`fedata.*`、`.qfs/.fsh`、`.bnk`、`.asf`、`.ffn` 点阵字体、`hrz.fsh` 天空与 `hud0.pos` 布局）的核心读取能力。
- **基础场景、物理与音频骨架**：复用 `TrackLoader`、`CarLoader`、Bullet3 碰撞检测框架、`NFS4Simulation` 基础车辆动力学接口、基础 `RaceSession` / `GameStateManager`、OpenGL 3.3 基础渲染器及 `miniaudio` 混音框架。

### 2. 针对 OpenNFS 补全、完善与 Switch 深度定制的核心部分
1. **Nintendo Switch 完整原生平台与存储层（新增 `src/Platform/Switch/`，8 文件 / 1,508 行）**：
   - 基于 `libnx` + `switch-mesa`（Nouveau EGL Desktop OpenGL 3.3 Core）实现完整 Switch 图形/窗口/输入后端（`SwitchGL.cpp`、`SwitchPlatform.cpp`、`ImGuiSwitchBackend.cpp`），支持双 Joy-Con / Pro 手柄模拟摇杆与触摸屏操作、真机热插拔底座 720p ↔ 1080p 动态视口重设；
   - **只读 `romfs:/` 与可写 SD 卡双栖分离架构**：一体式 `.nsp` 直接从只读 `romfs:/runtime` 加载全部资源（零外部散文件依赖），所有设置（`settings.json`）、生涯存档（`career.json`）、解包缓存与日志均安全落盘至 `sdmc:/switch/OpenNFS/`；传统散装 `.nro` 运行时自动平滑回退。
2. **完整恢复原版《极品飞车 4》核心玩法与机制（新增 13 文件 / 2,660 行）**：
   - **完整 17 场生涯模式（`src/Career/`）**：常规奖杯赛、3 场多站积分锦标赛、2 场 8 轮末位淘汰赛、1v1 孤注一掷赌车赛（Pink Slip）；车行购卖、3 级性能改装接入物理、持久化真 FCE 车损形变与付费维修、换漆及 `career.json` 断点存档；
   - **双向民用交通车流（`src/Race/TrafficManager.*`）**：同场 6 辆原版民用车辆双向巡航、碰撞减速与金属音效；
   - **真 3D 警匪追逐与扮演警察（`src/Race/PursuitManager.*`）**：热力 2+ 自动部署 2 车斜停 3D 路障警车阵 + 钉刺带 + 安全缺口提示 + 空中 3D 警用直升机追光；支持完整 `Be The Cop`（扮演警察）模式追捕飙车族并随时呼叫路障与直升机支援；
   - **赛事定制与广播级回放（`src/Race/ReplaySystem.*`）**：4 项实时物理调校滑块（刹车分配/齿比/下压力/悬挂）、2/4/8 圈、正反向/镜像赛道、20Hz 90 秒多机位回放（`TV TRACKSIDE / HELI CAM / CHASE CAM` + 0.5×/1×/2× 变速）。
3. **补齐全部缺失视听与原版多媒体（新增 8 文件 / 1,576 行）**：
   - **纯 C++20 零外部依赖 EA MAD 影片播放器（`src/Media/EaMadPlayer.*` + `IntroMovieState.*`）**：完整实现 `MADk/MADm/MADe` 运动补偿、8×8 快速可分离 IDCT 与内嵌 `SCHl/SCDl` EA ADPCM 立体声音轨同步解码，开机自动播放 1999 原版 CG；
   - **三大类 Showcase 鉴赏馆**：13 辆主打跑车（原版 640×408 实车摄影 + 5 角度驾驶舱内饰 + 车厂银蓝标牌 + 原版英语车评语音）+ 16 条赛道风光与 MAD 视频墙解说 + 5 部原版影片影院；
   - **原版音效、警方无线电与动态配乐（`MenuAudio.*`、`PoliceRadio.*`）**：`fesfx.bnk` 菜单音效、`gen.bnk` 碰撞爆胎声、警方无线电英语语音单通道防重叠调度，以及按主菜单/车库/鉴赏/高热追逐动态切轨配乐。
4. **1:1 复刻原版深海金属蓝 16:9 无拉伸全菜单、赛内原版 HUD 与全游戏双语汉化**：
   - **全游戏简中 / 英文实时一键热切换（`src/Util/Localization.*` + `zh_cn.ttf`）**：出厂默认 `English + 3dfx Glide HD`，`Options` 与赛中暂停随时热切；英文 100% 沿用原版 `.ffn` 点阵字库，中文无缝路由至 2× 超采样黑体字库；
   - **原版风 16:9 宽屏零拉伸零裁切（`mode: "expand"` + `RenderResourceSlicedH`）**：像素级三段无损水平切片延展底图 `mmbg/gnbg`、展厅相框 `PanT/PanB` 与金属滑槽 `BkNo/BkHi`，全 9 个菜单页、4:3 赛道大图与 1:1 MAD 视频墙严格保持原始比例；
   - **1:1 对齐原版 `hud0.pos` 赛内 UI**：原版 `hud98.qfs` 五联顶栏仪表、夜间荧光绿夜光指针表盘、4 部位实时着色车损图标、银星警徽罚单/钉刺带/喇叭红灯雷达条、`mpfs` 青边小地图，以及 100% 原版金属蓝皮肤暂停与回放菜单。
5. **画质全面增强、三档实时抗锯齿与双模式 60 FPS 底层性能优化**：
   - **三档 3D 专属实时抗锯齿（`src/Renderer/SceneAntiAliasTarget.h`）**：可在主菜单「系统选项」或赛中暂停「画面设置」中随时切换 **关闭**（零离屏开销）、**`FXAA`**（默认，1.0× FXAA 3.11 边缘抗锯齿）与 **`SSAA 超采样`**（掌机 `1706×960` 1.33× / 底座 `2304×1296` 1.20× 真超采样 + 4-tap RGSS 下采样微锐化）；仅作用于 3D 世界，确保 HUD、小地图与文字 100% 原生像素锐利零模糊；
   - **双渲染管线**：原生 `3dfx Glide HD`（Voodoo2 64 项硬件查表雾 4 档可调 + 22-bit 暖通透 Gamma + 可选无分支 4×4 Bayer 复古抖动）与 `Modern 3D`（ACES Filmic 色调映射），配 55°~90° FOV 滑块与紧凑 FPS 徽章；
   - **画质增强**：AF 16×、坡道自适应贴地车底柔和投影、逐像素球面反射 + Schlick Fresnel 双层清漆车漆、动态湿滑水洼与暖白卤素大灯水渍倒影、星芒车灯、1999 科技蓝双环全息旋转展台（已修复负底数 GLSL UB）、警车实时红蓝动态警灯照路、天空抗色带抖动；
   - **性能优化**：清零全部每帧 70+ 次 `glGet*` 管线同步停顿、收紧静态赛道与车辆视锥剔除与光源预算、零 `pow()` 快速高光近似、禁用高频 SD 卡 `DEBUG` 日志落盘、`AArch64 -O3 -fomit-frame-pointer` 发布编译。
6. **跨平台零版权资源分离构建套件（Windows / macOS 双平台一键出 NSP）**：
   - 支持 **极速预编译模式（无需 `devkitPro`）** 与 **`--rebuild` 完整源码编译模式**；
   - 内置纯 Python ISO 9660/Joliet + RAR4/ZIP SFX 自动提取器、纯 Python QFS 封面合成器，以及零第三方 pip 依赖、直调系统原生硬件 AES（Windows `bcrypt.dll` / macOS `CommonCrypto`）的 3-NCA Switch NSP 封包引擎（macOS 同步内置 `arm64+x86_64` Universal 原生 `hacbrewpack`）。

## 二、快速构建使用说明（3 步从自有 ISO 一键出 NSP，无需 devkitPro！）

### 第 1 步：放入您的原版镜像与密钥至 `input/`
1. **`input/nfs4.iso`**：将您合法持有的 1999 PC 原版《极品飞车 4：孤注一掷》光盘镜像重命名为 `nfs4.iso` 放入 `input/` 目录
   - 自动兼容 **含 `SETUP/NFS4_INSTALL.EXE`（RAR4/ZIP 自解压）的完整版 ISO**；
   - 自动兼容 **根目录或子目录直接平铺 `DATA/` 的官方原盘 CD-ROM ISO**；
   - 亦支持直接将已解压的原版游戏 `Data/` 文件夹放为 `input/data/`。
2. **`input/prod.keys`**：将从您自有 Switch 导出的 `prod.keys` 放入 `input/prod.keys`（或系统默认 `~/.switch/prod.keys`）。

### 第 2 步：运行对应平台脚本
- **macOS（Apple Silicon M1~M4 / Intel 通用，零额外安装、全离线）**：
  - Finder 直接双击 **`build_nsp_macos.command`**，或在终端执行：
    ```bash
    ./build_nsp_macos.sh                 # 默认极速构包（~15-24 秒出 NSP）
    ./build_nsp_macos.sh --also-nro      # 同时生成传统散装 .nro 目录包
    ./build_nsp_macos.sh --rebuild       # 开发者模式：先用 devkitPro 从 source/ 全量编译
    ```
- **Windows 10 / 11（仅需安装 [Python 3.9+](https://www.python.org/downloads/windows/) 并勾选 `Add Python to PATH`，无需任何 pip 包或 `hacbrewpack.exe`）**：
  - 直接双击 **`build_nsp_windows.bat`**（支持直接把 `.iso` 拖放到 `.bat` 图标上），或在 PowerShell 执行：
    ```powershell
    .\build_nsp_windows.ps1              # 默认极速构包（原生 bcrypt.dll 硬件 AES-NI）
    .\build_nsp_windows.ps1 -AlsoNro     # 同时生成传统散装 NRO 目录包
    .\build_nsp_windows.ps1 -Rebuild     # 开发者模式：需安装 C:\devkitPro，从 source\ 重编
    ```
  - *（注：若解压 RAR4 完整镜像时系统自带 `tar.exe` 报错，安装免费开源的 [7-Zip](https://www.7-zip.org/) 后重试即可自动接管。）*

### 第 3 步：安装与畅玩
- **输出路径**：`output/OpenNFS-HighStakes-Switch-v1.2.0-AllInOne.nsp`（Title ID：`01004E4653340000`）。
- **Switch 大气层（Atmosphere）实机**：配备对应签名补丁后，用 **DBI / Tinfoil / Awoo** 直接安装即可从主界面图标满内存运行，无需拷贝任何散装文件；设置、生涯存档与缓存自动保存至 `sdmc:/switch/OpenNFS/`。
- **Ryujinx / Ryubing 模拟器**：启动 `.nsp` 前需先在模拟器中通过 `Tools → Install Firmware` 安装 Switch 固件与 `prod.keys`（或用 `--also-nro` / `-AlsoNro` 导出散装 `.nro` 免固件体验）。
- **语言与渲染切换**：首次启动默认 `English + 3dfx Glide HD`，在 `Options` 或赛中按 `+` 暂停菜单可随时一键热切 **简体中文 / English** 与 **`3dfx Glide HD` / `Modern 3D`**。

## 三、Nintendo Switch 完整手柄按键表

| 场景 | 按键 | 功能说明 |
|---|---|---|
| **菜单 / 开场 CG** | `十字键 / 左摇杆` | 焦点导航、下拉切换、滑块微调 |
| | `A` / `B` | 确认 / 返回（播放开场 CG 时 `A / B / +` 跳过） |
| | `L` / `R` | 长列表翻页 / 展厅缩放 |
| | `右摇杆 / 触摸屏` | 3D 展厅旋转视角 / 触控点选 |
| **赛道驾驶 / 警匪** | `ZR` 或 `A` / `ZL` 或 `B` | 油门加速 / 刹车与停稳自动倒车 |
| | `左摇杆` / `十字键左右` | 模拟摇杆精确比例转向 / 方向键转向 |
| | `Y` | 手刹漂移 |
| | `L` / `R` | 手动降/升档（扮演警察自动挡下：`L` 叫 3D 路障，`R` 叫 3D 直升机） |
| | `L3` / `R3` | 扮演警察模式下随时呼叫 **3D 路障拦截** / **3D 警用直升机** |
| | `十字键上` / `下` | 切换大灯（警车为警灯警笛） / 车辆复位 |
| | `X` / `-` / `+` | 切换视角 / 小地图模式 / 原版暂停菜单（含回放入口） |
| | `L3 + R3` | 切换开发者调试信息层 |
| **多机位回放** | `A` / `X` / `L & R` / `Y` / `B` | 播放暂停 / 切换 3 机位 / 0.5×·1×·2× 变速 / 重播 / 退出 |

## 四、实测性能验收（空 SD 卡裸跑内置 516 MiB RomFS · Ryubing 1.4.0）

| 实测场景 | 形态 / 分辨率 | 渲染模式 | 实测帧率 / 帧耗时 | GPU FIFO |
|---|---|---|---|---|
| 中文主菜单（新版 3D 双环全息展台） | 底座 1080p | `3dfx Glide HD` | **59.94 FPS** (16.68 ms) | **4.61%** |
| 英文选赛道（4:3 大图 + 1:1 MAD 视频墙） | 掌机 720p | `3dfx Glide HD` | **59.94 FPS** (16.68 ms) | **3.27%** |
| 中文生涯中心（3D 展台 + `career.json` 自动保存） | 掌机 720p | `3dfx Glide HD` | **59.98 FPS** (16.67 ms) | **3.84%** |
| 警匪追逐（3D 路障 + 实时红蓝警灯照路） | 掌机 720p | `3dfx Glide HD` | **60.02 FPS** (16.66 ms) | **5.24%** |
| **最重负载：夜雨帝国都市 + 交通车 + 指针表盘** | **底座 1080p** | **`Modern 3D`** | **59.97 FPS** (16.67 ms) | **4.83%** |

## 五、开源许可与致谢
本项目基于 **MIT 协议** 发布，详见 [LICENSE](LICENSE) 与 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。向 [OpenNFS](https://github.com/OpenNFS/OpenNFS)、[LibOpenNFS](https://github.com/OpenNFS/LibOpenNFS)、[devkitPro / libnx](https://devkitpro.org/)、[hacBrewPack](https://github.com/The-4n/hacBrewPack) 及所有开源贡献者致敬。
