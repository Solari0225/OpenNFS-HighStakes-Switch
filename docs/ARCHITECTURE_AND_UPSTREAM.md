# 架构说明：OpenNFS 上游代码复用清单与 Switch 移植全量补全记录

本文档用于精确记录本项目（`OpenNFS-HighStakes-Switch`）对上游 [OpenNFS](https://github.com/OpenNFS/OpenNFS) 代码的继承边界，以及在 Nintendo Switch 移植与 1999 PC 原版《极品飞车 4：孤注一掷》还原过程中所做的全部架构改造、功能补全、画质/性能优化与工程排错。

---

## 一、上游 OpenNFS 基线与复用清单

- **上游仓库**：`https://github.com/OpenNFS/OpenNFS.git`
- **精确基线**：Tag **`v0.4`**，Commit **`7b4bc80`**（MIT License）
- **改动规模统计**：
  - 既有文件修改：**124 个文件**（`+7,163` 行新增 / `-3,181` 行重构）；
  - 全新自研 C++20 核心文件：**27 个文件，共 `5,744` 行**；
  - 跨平台零版权资源分离一键构建与硬件 AES 封包工具链：**8 个核心脚本/引擎，约 `1,650+` 行**。

### 直接复用的 OpenNFS v0.4 核心模块

| 上游模块 / 路径 | 复用内容 | 说明 |
|---|---|---|
| `lib/LibOpenNFS/` | EA `.viv` 档案解包、NFS4 `car.fce` / `tr.frd` / `tr.col` / `carp.txt` / `fedata.*` / `.qfs` & `.fsh` / `.bnk` / `.asf` / `.ffn` 点阵字体解析 | 作为底层原版数据读取基石；保留零版权依赖设计 |
| `lib/bullet3/`、`lib/freetype2/`、`lib/miniaudio/`、`include/` | Bullet3 物理碰撞引擎、FreeType2 矢量字体渲染、miniaudio 音频后端、GLM / ImGui / nlohmann_json / magic_enum | 精简移除 305 MB 无关 `bullet3` 示例数据后用于 Switch AArch64 交叉编译 |
| `src/Loaders/` | `CarLoader`、`TrackLoader`、`MusicLoader`、`MenuTextLoader` | 复用基础加载管线，扩展适配只读 RomFS 与可写 SD 卡分离路径 |
| `src/Physics/` | `Car`、`PhysicsManager`、`NFS4Simulation` | 复用原版基础车辆物理架构，注入 4 项实时调校参数、3 级改装倍率与镜像转向 |
| `src/Scene/` & `src/Camera/` | `Track`、`Entity`、`GlobalLight`、`BaseCamera`、`CarCamera`、`RaceCameras` | 复用基础赛道几何批次与相机框架，大幅优化剔除与视角切换 |
| `src/Renderer/` | `TrackRenderer`、`CarRenderer`、`SkyRenderer`、`SkidMarkRenderer`、`WeatherRenderer`、`VehicleLampRenderer`、`RaceHudRenderer`、`UIRenderer` | 复用基础 GL 3.3 渲染管线框架，全面重构着色器、清除同步停顿并新增双渲染模式 |
| `src/GameState/` & `src/UI/` | `GameStateManager`、`MainMenuState`、`RaceState`、`VehicleSelectionState`、`TrackSelectionState`、`UIManager`、`UILayoutLoader` | 复用核心状态机与 JSON UI 驱动架构，全面扩展至 9 大宽屏页面与新状态 |

---

## 二、针对 OpenNFS 补全、完善与 Switch 适配明细

### 1. Nintendo Switch 原生平台与存储架构（新增 `src/Platform/Switch/`，8 文件 / 1,508 行）
- **EGL / Mesa Nouveau Desktop OpenGL 3.3 后端**：实现 `SwitchGL.cpp`、`SwitchPlatform.cpp`、`ImGuiSwitchBackend.cpp` 及 `compat/` 兼容层，免除桌面 GLFW/GLEW/G3Log 依赖，完整支持 Joy-Con / Pro 手柄模拟摇杆与电容触摸屏。
- **底座热插拔分辨率自适配**：修复 `Renderer::WindowSizeCallback` 在 720p ↔ 1080p 热切换时未同步更新 `Config::get().resX/resY` 与 `glViewport` 导致的缩角 Bug。
- **只读 `romfs:/` 与可写 SD 卡双栖隔离**：
  - `main.cpp` 自动调用 `romfsInit()`，检测到内嵌 `romfs:/shaders/ShaderPreamble.h` 与 `romfs:/resources/NFS_4/data/tracks` 时切入 `chdir("romfs:/runtime")`，无 RomFS 时自动回退 `sdmc:/switch/OpenNFS/runtime`；
  - `Config.h` 将 Switch 端 `LOG_FILE_PATH`、`ASSET_PATH`、`CAR_PATH`、`TRACK_PATH` 全部固定落盘至可写目录 `sdmc:/switch/OpenNFS/`，与 `settings.json` / `career.json` 彻底统一，避免只读 RomFS 写缓存崩溃；
  - 剔除高频 `DEBUG` 日志落盘，仅 `INFO` 以上写入、`WARNING` 以上实时 `fflush`。

### 2. 原版玩法与机制全量补齐（新增 13 文件 / 2,660 行）
- **完整生涯模式（`src/Career/CareerManager.h/.cpp`，915 行）**：
  - 补全 17 场原版风格赛事（常规奖杯赛、3 场多站积分锦标赛、2 场 8 轮末位淘汰赛、1v1 孤注一掷赌车赛 Pink Slip）；
  - 实现车行购卖、3 级性能改装（真实倍率接入 `NFS4Simulation` 极速/加速/抓地）、持久化真 FCE 车损形变与付费维修、换漆及 `career.json` 断点存档。
- **双向民用交通系统（`src/Race/TrafficManager.h/.cpp`，218 行）**：
  - 同场生成 6 辆原版民用车辆（`sedan4/suv/pickup/wagon/hatchbk/minivan`）双向巡航、四轮贴地、碰撞减速与车损交互，主菜单自由开关。
- **警匪追逐、真 3D 路障/直升机与扮演警察（`src/Race/PursuitManager.h/.cpp` + `PoliceRadio` + `SirenPlayback`，1,166 行）**：
  - 热力 2+ 动态生成 2 辆斜停爆闪原版 3D 警车阵（`traffic/pursuit/caprice`）+ 金属钉刺带 + 绿色安全缺口提示 + 空中真 3D 警用直升机（`hel.fce`）探照灯追光；
  - 实现完整 `Be The Cop`（扮演警察）模式：换乘警车、开警笛逼停逮捕 3 名超速车手、180 秒倒计时、起跑防误抓保护、按 `L/R` 或 `L3/R3` 随时呼叫路障与直升机支援。
- **赛事定制与广播级回放（`src/Race/ReplaySystem.h/.cpp`，361 行）**：
  - 新增 4 项实时物理调校滑块（刹车分配 / 齿比 / 下压力 / 悬挂）、2/4/8 圈选择、反向发车与反向计时、水平镜像赛道（3D 世界与转向同步镜像、HUD 保持正向可读）；
  - 实现 20Hz 90 秒环形缓冲区回放系统，支持 `TV TRACKSIDE / HELI CAM / CHASE CAM` 三机位、0.5×/1.0×/2.0× 变速与原版广播控制条。

### 3. 视听、多媒体与鉴赏馆补齐（新增 8 文件 / 1,576 行）
- **纯 C++20 零外部依赖 EA MAD 影片播放器（`src/Media/EaMadPlayer.h/.cpp` + `IntroMovieState.*`，822 行）**：
  - 完整实现 `MADk / MADm / MADe` 帧间运动补偿、8×8 快速可分离 IDCT 与内嵌 `SCHl/SCDl` EA ADPCM 音画同步解码；开机自动播放 `eatumble.mad` → `nfstitle.mad`。
- **三大类 Showcase 鉴赏馆（`MainMenuState.cpp` + `showcase.json`）**：
  - 13 辆原版跑车高清实车摄影（`sl*.qfs`）+ 5 角度驾驶舱内饰（`in_*.qfs`）+ 车厂金属标牌 + 英语车评语音（`*cdes.bnk`）；16 条赛道实景与 MAD 视频墙 + 解说（`track*.bnk`）；5 部原版影片影院。
- **完整原版音效、警方无线电与动态配乐（`MenuAudio.*` + `PoliceRadio.*`）**：
  - 接入 `fesfx.bnk` 菜单音效、`gen.bnk` 碰撞与爆胎声效、`dispatch/officer1/copspch/helicop/lapeng/c1tloc` 警方无线电单通道防重叠调度，以及按主菜单/车库/鉴赏/高热追逐动态切轨原声音乐。

### 4. UI 重构、16:9 原版风无拉伸宽屏与全面双语汉化
- **全游戏简中 / 英文实时热切换（`src/Util/Localization.h/.cpp` + `UIFontAtlas.cpp`）**：
  - 出厂默认 `English + 3dfx Glide HD`；英文模式 100% 保留原版点阵字库，中文模式自动无缝路由至 2× 超采样 `zh_cn.ttf` 动态字体图集，零方框、清晰锐利。
- **原版风 16:9 宽屏零拉伸零裁切（`UIRenderer` + `UILayoutLoader` + 全套 9 页布局 JSON）**：
  - 升级全局画布为 `mode: "expand"`（16:9 逻辑坐标 `853.3 × 480`，零黑边，4:3 自动兼容）；
  - 实现像素级三段水平无损切片 `UIRenderer::RenderResourceSlicedH` 与等比零裁切 `fit: "contain"`，保证底图 `mmbg/gnbg`、3D 展厅大框 `PanT/PanB`、金属滑槽 `BkNo/BkHi`、双弧胶囊按钮 `ndn1/ndh1`、4:3 赛道大图与 1:1 MAD 视频墙全部 0 拉伸 0 裁切。
- **1:1 对齐原版 `hud0.pos` 赛内 HUD 与全原版皮肤暂停/回放菜单**：
  - 复用 `hud98.qfs`/`mmnu.qfs` 原版五联顶栏仪表、夜间荧光绿夜光指针表盘、4 部位实时着色车损图标、银星警徽罚单与钉刺带、喇叭红灯警用雷达条、`mpfs` 青边小地图，彻底移除现代灰色 ImGui 控件。

### 5. 画质升级与双模式 60 FPS 底层性能优化
- **画质增强**：
  - 原生 Switch `3dfx Glide HD`（Voodoo2 64 项硬件查表雾 + 4 档雾效 + 22-bit Gamma 暖通透曲线 + 无分支 4×4 Bayer 复古抖动）与 `Modern 3D`（ACES Filmic 色调映射）双管线；
  - 开启硬件最高 16× 各向异性过滤（AF 16×）；
  - 坡道自适应贴地双层椭圆车底投影（零 FBO/零纹理开销）；
  - `CarShader` 升级逐像素球面环境映射 + Schlick Fresnel 双层清漆高光 + 半球环境补光（移除顶点 `inverse(viewMatrix)`）；
  - `TrackShader` 联动晴/夜/雨动态湿润水洼、暖白卤素车灯水渍倒影、微颗粒柏油与 `Modern 3D` 隐式微凹凸浮雕；
  - `ShowroomFloor.frag` 升级 1999 科技蓝双环全息旋转展台 + 接触投影（纯乘法消除负底数 `pow()` GLSL UB + 防除零 NaN）；
  - `Renderer.cpp` 为附近开启警灯的警车与路障注入 2 盏红蓝交替动态点光源实时照路；`TrackSky.frag` 加入极微 8-bit 抗色带三角抖动；星芒车灯辉光与全场景雾距统一。
- **性能优化**：
  - 清零全渲染管线残余每帧 70+ 次 `glGetIntegerv / glGetBooleanv / glIsEnabled / glGetUniformLocation` 同步停顿；
  - 静态赛道批次保底剔除收紧至 `85m`、车辆相机后方/远距快速剔除、Switch 主视口/后视镜光源预算分级控制、禁用每帧 SD 卡热重载 `stat()`；
  - 以纯平方累乘替代高成本片元 `pow()`；开启 Switch Release `-O3 -fomit-frame-pointer`；底座 1080p 最重夜雨帝国都市 GPU FIFO 从 V7 时的 8.2% 降至 **4.83%**，稳锁 **59.97 FPS**。

### 6. 跨平台零版权资源分离构建与硬件 AES NSP 封包套件
- 纯 Python ISO 9660/Joliet + RAR4/ZIP SFX 自动提取与小写规范化（`extract_nfs4_iso.py`）；
- 纯 Python QFS/FSH 现场 256×256 官方质感封面合成（`gen_icon_from_qfs.py`）；
- 零第三方 pip 依赖、直调 Windows `bcrypt.dll` / macOS `CommonCrypto` 硬件 AES 的 3-NCA Switch NSP 封包引擎（`py_nsp_packer.py`，与 `hacBrewPack v3.05` Control NCA 100% SHA-256 比特一致、540 MB 加密 RomFS 逐字节一致）；
- Windows（UTF-8 BOM + CRLF `.ps1` / ASCII + CRLF `.bat`）与 macOS（Universal `hacbrewpack` + `.sh` / `.command`）双平台一键入口，支持极速预编译与 `--rebuild` 完整源码编译双模式。
