# OpenNFS-HighStakes-Switch `v1.2.0` Release Notes / 更新说明

> **⚠️ Legal Notice / 合规声明**: This public release contains **zero** copyrighted EA game data, standalone `.nsp` binaries, or Switch `prod.keys`. Build your personal `.nsp` locally from your own legally owned `nfs4.iso` and `prod.keys`.

---

## 🌐 English — What's New in `v1.2.0`

### 1. 3-Level Real-Time Anti-Aliasing for 3D World Only (Zero HUD/Text Blur)
- **Dedicated Offscreen 3D Anti-Aliasing Pipeline (`src/Renderer/SceneAntiAliasTarget.h`)**: Wraps strictly the main 3D race pass (track, deferred sky, cars, headlights/sirens, skid marks, particles, and weather) and resolves back to the default framebuffer **before** drawing the 2D HUD, minimap, pause menu, and fonts — keeping all text and instruments 100% razor-sharp.
- **3 Live-Selectable Tiers (Default: `FXAA`)**:
  - **`Off` (`0`)**: Zero offscreen FBO overhead; draws directly to the default framebuffer (automatically frees offscreen buffers when switched off).
  - **`FXAA` (`1`, Default)**: 1.0× offscreen single-sample FBO with an inline NVIDIA FXAA 3.11-style fullscreen pass — smooths geometry & foliage edges with minimal GPU cost.
  - **`SSAA` (`2`)**: True supersampled rendering (`1706×960` / 1.33× in Handheld 720p, `2304×1296` / 1.20× in Docked 1080p) with a 4-tap Rotated-Grid (RGSS) downsample shader + gentle `0.14` contrast sharpening. Completely avoids the `switch-mesa 20.1 / NV120` offscreen MSAA FBO driver bugs (half-screen squashing / black output) while eliminating aliasing on power lines, guardrails, alpha-cutout trees, and specular car paint edges at locked **60 FPS**.
- **SwitchGL Procs Completed**: Added `glRenderbufferStorageMultisample`, `glTexImage2DMultisample`, and `glBlitFramebuffer` to `SwitchGL` (109 GL procs loaded, `missing=0`), and added `aa=Off|FXAA|SSAA` telemetry to the 3-second `[Perf]` log.

### 2. Live Menu Integration, Persistence & Bilingual Localization
- **Main Menu (`Options`) & In-Race Pause (`Graphics`)**: Added the 3-tier **Anti-Aliasing** selector to both `settings.json` (14 neatly spaced arc items, clean sequential `tabOrder`) and the in-race pause `Graphics` submenu (`RacePauseMenu.h`), taking effect immediately without restarting the race.
- **Settings Persistence & Unified Font Glyphs**: Persists `"antiAliasing"` (`0..2`) in `sdmc:/switch/OpenNFS/settings.json`; added full English/Simplified Chinese labels (`Off / FXAA / SSAA` ↔ `关闭 / FXAA / SSAA 超采样`) and supplemented the unified UTF-8 font glyph table with `抗锯齿` for zero missing characters.

---

## 🇨🇳 简体中文 — `v1.2.0` 核心更新内容

### 一、仅作用于 3D 场景的三档实时抗锯齿（HUD / 小地图 / 文字 100% 锐利零模糊）
- **独立 3D 离屏抗锯齿管线（`src/Renderer/SceneAntiAliasTarget.h`）**：仅包裹主 3D 赛道、延迟天空、车辆、警灯、胎印、粒子与天气渲染，解析输出至默认帧缓冲后才绘制 2D HUD、仪表盘、小地图、暂停菜单与中文字体，彻底杜绝全屏后处理把文字和 UI 糊掉的问题。
- **三档实时切换（默认 `FXAA`）**：
  - **关闭（`Off`）**：零离屏 FBO 开销直绘默认帧缓冲（切回关闭自动释放离屏显存），GPU 负载最低；
  - **`FXAA`（默认）**：1.0× 单采样离屏 FBO + NVIDIA FXAA 3.11 风格边缘抗锯齿，极低性能损耗即可明显平滑几何斜边与树叶边缘；
  - **`SSAA 超采样`（`SSAA`）**：真超分辨率渲染（掌机 720p 内渲 `1706×960` 1.33×，底座 1080p 内渲 `2304×1296` 1.20×）+ 4-tap RGSS 旋转网格高质量下采样与 `0.14` 温和锐化还原。彻底避开 `switch-mesa 20.1 / NV120` 离屏 MSAA FBO 驱动半屏压扁与黑屏缺陷，同时在 720p 与 1080p 下均能消除细电线断点、白色护栏、树叶透明镂空与车身轮廓锯齿，画质锐利通透。
- **底层图形与日志补全**：补齐 `SwitchGL` 离屏多采样与 `glBlitFramebuffer` 共 109 个 GL 函数指针（`missing=0`），并在每 3 秒 `[Perf]` 日志新增 `aa=Off|FXAA|SSAA` 状态监控。

### 二、双入口实时热切、配置持久化与中文全字库补全
- **主菜单「系统选项」+ 赛中暂停「画面设置」双入口**：同步接入 `settings.json`（左侧 14 项均匀弧形排布零重叠）与赛中暂停「画面设置」页（`RacePauseMenu.h`），比赛中按 `+` 即可实时切换三档对比画质与帧率，无需重启比赛。
- **自动记忆与双语零缺字**：设置自动保存至 `sdmc:/switch/OpenNFS/settings.json`，完整支持中英文切换（`关闭 / FXAA / SSAA 超采样` ↔ `Off / FXAA / SSAA`），并将「抗锯齿」补入统一 UTF-8 字库补充表，确保零缺字。

---

## 📦 Included Zero-Copyright Assets / 发行包清单
- `OpenNFS-HighStakes-Switch-BuilderKit-v1.2.0.zip`: Full cross-platform (Windows & macOS) zero-copyright NSP Builder Kit with prebuilt `v1.2.0` Switch binaries and full source code.
- `OpenNFS-HighStakes-Switch-Changes-v1.2.0.diff`: Complete source & script diff from `v1.1.0` to `v1.2.0`.
- `SHA256SUMS.txt`: SHA-256 checksums for verification.
