# OpenNFS-HighStakes-Switch `v1.1.0` Release Notes / 更新说明

> **⚠️ Legal Notice / 合规声明**: This public release contains **zero** copyrighted EA game data, standalone `.nsp` binaries, or Switch `prod.keys`. Build your personal `.nsp` locally from your own legally owned `nfs4.iso` and `prod.keys`.

---

## 🌐 English — What's New in `v1.1.0`

### 1. Real Switch Hardware 60 FPS Optimization & Stutter Elimination
- **Eliminated 6-Second 10 FPS Stutter on Breakable Props**: Replaced the heavy full-track Bullet `StepScenery` simulation (which previously woke up 750+ static triangle-mesh rigid bodies for 6.0 seconds whenever any car knocked over a roadside sign) with a lightweight analytical parabolic rigid-body animation (`StepBrokenProps`, `< 0.005 ms/frame`) and eliminated idle per-frame AABB updates on static NFS4 roadside props.
- **Zero-Hitch Async Dynamic Music Switching**: Added lock-free `StreamingMusic::SwitchSelection()` and pinned the audio streaming worker to Switch **Core 2** alongside `SwitchAudioMixer`, removing main-thread disk I/O and thread-join hitches during Heat 2 pursuit escalation.
- **Native 60 Hz Zero-Flush Rearview Mirror**: Moved the offscreen rearview mirror pass ahead of the main 720p/1080p color+depth pass to eliminate Tegra X1 framebuffer Store/Load flushes, upgraded depth to `GL_DEPTH_COMPONENT16`, added fast track-only pass + traffic/police rendering, achieving native **60 Hz** mirror updates at ~0.11–0.6 ms CPU cost.
- **GPU & Smoke/Shader Optimizations**: Removed expensive `dFdx/dFdy` screen-space derivatives in track shaders, tuned Switch anisotropic filtering to 4× with negative LOD bias, added 45 m far-car LOD + near-to-far front-to-back car sorting for Early-Z, optimized tire smoke overdraw, and added `maxFrame` spike tracking to the 3-second `[Perf]` telemetry log.

### 2. True 3D Spike Strips, Accurate Hitboxes & Gameplay Polish
- **Brand-New 3D Spike Strip Renderer (`PursuitHazardRenderer.h`)**: 12-segment black/yellow steel base, 28 dual-row 3D metallic spikes, tactical launcher box, red/white boundary cones with strobing beacons, and ground chevron gap markers — rendered with proper 3D depth testing in both main view and 60 Hz rearview mirror.
- **Exact Plane-Crossing Spike & 2D SAT OBB Collisions**: Unified world-space coordinates between rendering and hit detection so driving through the safe gap **never** triggers false tire blowouts; tightened NPC civilian traffic and 3D police roadblock hitboxes with exact 2D SAT OBB bounds.
- **Toggleable Vehicle Damage & Full Car/Track Localization**: Added an in-game/menu **Damage On/Off** switch (disabling mid-race immediately repairs damage), fixed missing/misnamed cars in the vehicle roster, and unified full English/Chinese names across all cars and tracks.

### 3. 1:1 Original In-Race HUD, Unified Bilingual Fonts & Polished Menus
- **1:1 Authentic 1999 In-Race HUD**: Rebuilt race gauges, minimap, damage indicator, position panel, and pursuit bars to match the classic 1999 *High Stakes* PC HUD proportions and visual aesthetic.
- **Automatic Nintendo Switch System Language Detection**: Automatically selects Simplified Chinese for `ZHCN / ZHTW / ZHHANS / ZHHANT` Switch system languages and English for all others, while preserving manual overrides.
- **Home Screen `简体中文/English` Toggle & Zero-Overlap Bottom Bar**: Added a direct `简体中文/English` toggle button on the main menu; replaced the overlapping fused `rb01` bottom bar with independent original `mmnu.qfs` (`rb02/rb04`, `rb03/rb05`) buttons spaced cleanly by 10 px across all 7 menu screens with centered labels; enlarged unified 2× supersampled `2048×2048` UTF-8 font atlases (`23 / 13 / 11`), fixed dropdown auto-scrolling, and restored 3D rotating track terrain previews on real hardware.

---

## 🇨🇳 简体中文 — `v1.1.0` 核心更新内容

### 一、Switch 真机 60 帧全链路优化与卡顿根治
- **彻底消除“撞碎路牌后卡顿 6 秒暴跌至 10 FPS”**：在 NFS4 原生物理模式下，以超轻量解析刚体抛物线/自旋/落地弹跳动画（`StepBrokenProps`，耗时 `< 0.005 ms/帧`）替代原版唤醒整条赛道 750+ 静态三角网格刚体的重型 Bullet `StepScenery`，并消除 188 个静止路牌每帧空转更新 AABB 树，真机全程稳锁 **60.0 FPS**。
- **追逐动态切歌零顿挫**：新增 `StreamingMusic::SwitchSelection()` 异步无阻塞切轨，并将音乐解码线程与 `SwitchAudioMixer` 统一绑定至 Switch 音频辅核 **Core 2**，消除 Heat 2 追逐升级切歌瞬间的主线程读盘与线程等待卡顿。
- **60Hz 原生满帧零冲刷后视镜**：将后视镜离屏渲染前置至主 3D 场景写入前执行，彻底消除 Tegra X1 主帧缓冲 Store/Load 冲刷，切换 `GL_DEPTH_COMPONENT16` 与极速赛道通道并同步渲染后方交通车流与警车，后视镜升级为原生 **60Hz** 丝滑刷新。
- **GPU、烟雾与着色器精调**：剔除赛道着色器高耗 `dFdx/dFdy` 凹凸计算、调优 Switch 端 4× AF 与负 LOD 偏置、新增 45m 远车 LOD 与近→远车辆排序吃满 Early-Z、优化胎烟叠加掉帧，并在每 3 秒 `[Perf]` 日志新增单帧峰值 `max=XX.Xms` 监控。

### 二、真 3D 立体钉刺带、精准碰撞箱与玩法完善
- **全新 3D 立体钉刺带渲染器（`PursuitHazardRenderer.h`）**：12 节黑黄钢板底座、前后双排 28 颗金属尖刺、橙黑战术发射箱、缺口红白路锥爆闪灯与贴地翠绿人字缺口指引箭头，主视角与 60Hz 后视镜同步深度渲染。
- **所见即所得的精准判定与碰撞箱**：统一钉刺带渲染与过线横向区间判定真值，走安全缺口 100% 绝不误刺；同步修正 NPC 交通车与 3D 路障警车的 2D SAT 精确 OBB 碰撞箱。
- **新增车损开关与全车辆/赛道名称统一**：菜单与赛中暂停新增车损开关（赛中关闭立即修复车损形变），补全车辆列表、修复错名并统一全车全赛道中英文命名。

### 三、1:1 原版赛内 HUD、统一高清晰双语字库与菜单精修
- **1:1 复刻原版赛内 HUD**：全面对齐 1999 原版《极品飞车 4》PC 赛内仪表、位置榜、车损条、小地图与警匪 HUD 排布与质感。
- **Switch 系统语言自动识别**：接入 `libnx` 系统语言检测，简中/繁中自动默认简体中文，其余系统语言自动默认英文，并完整兼容手动切换记忆。
- **首页 `简体中文/English` 一键切换与右下角零重叠按键**：主菜单左侧新增 `简体中文/English` 一键切换；全部 7 个菜单页右下角废弃旧连体压盖底图，改用 1999 原版 `mmnu.qfs` 独立胶囊贴图并留出 10px 清爽间距、文字绝对居中；全菜单中英文统一至 3 套 `2048×2048` 2× 超采样高清字库并放大主菜单中文字号，修复下拉选项自动下滚问题并恢复真机选赛道 3D 旋转地形模型。
