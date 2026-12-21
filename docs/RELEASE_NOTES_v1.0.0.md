# Need for Speed: High Stakes — Nintendo Switch Port (`v1.0.0` 资源分离构建套件)

> **本 Release 仅包含零版权开源代码、预编译 Switch 核心与 Windows / macOS 一键构建套件，不包含任何 EA 原版游戏资产、直装 `.nsp` 或 Switch `prod.keys`。**

## 核心亮点

- **全量原版玩法还原**：17 场生涯模式（锦标赛 / 8 轮淘汰赛 / 1v1 孤注一掷赌车）、车行购卖/3 级改装/真 FCE 车损维修、双向 6 车民用交通、3D 路障警车阵 + 钉刺带 + 3D 警用直升机、扮演警察（`Be The Cop`）、4 项物理调校、2/4/8 圈、正反向与镜像赛道、20Hz 多机位广播级回放。
- **全量原版视听 + 双语热切**：内置纯 C++20 EA MAD 影片/ADPCM 解码器（自动播放开机原版 CG）、三大类 Showcase 鉴赏馆（13 辆实车/内饰/车评 + 16 赛道 + 5 影片）、原版菜单音效与警方无线电语音、动态切轨配乐；默认 `English + 3dfx Glide HD`，支持随时一键热切 **简体中文 / English**。
- **16:9 原版风零拉伸菜单 & 1:1 原版赛内 HUD**：全部 9 个菜单页零黑边、零拉伸、零裁切；赛内仪表、夜间荧光绿指针表盘、4 部位车损、警匪雷达与暂停/回放菜单 100% 复用原版 `hud98.qfs`/`mmnu.qfs`。
- **V9 画质增强与双模式满帧 60 FPS**：原生 `3dfx Glide HD` / `Modern 3D (ACES Filmic)` 双管线、AF 16×、坡道自适应车底投影、双层清漆车漆、湿滑路面卤素大灯倒影、1999 科技蓝双环全息旋转展台、警车实时红蓝动态警灯照路、天空抗色带抖动，掌机 720p 与底座 1080p（含夜雨帝国都市）全线稳定 **60 FPS**（GPU FIFO 3.27% ~ 5.24%）。
- **Win / macOS 零门槛一键出 NSP**：内置跨平台 ISO/SFX 自动解包、QFS 官方质感封面现场合成，以及零第三方 pip 依赖的硬件 AES 3-NCA 封包引擎（macOS 自带 Universal 通用 `hacbrewpack`，Windows 直调原生 `bcrypt.dll` 硬件 AES-NI），支持极速模式（无需 `devkitPro`）与 `--rebuild` 完整源码重编。

## 使用方法（3 步出包）

1. 下载附件 `OpenNFS-HighStakes-Switch-BuilderKit-v1.0.0.zip` 并解压；
2. 将您自有 1999 PC 原版《极品飞车 4》光盘镜像重命名为 `nfs4.iso` 放入 `input/nfs4.iso`，将自有 Switch `prod.keys` 放入 `input/prod.keys`；
3. **macOS** 双击 `build_nsp_macos.command`（或终端运行 `./build_nsp_macos.sh`）；**Windows 10/11** 双击 `build_nsp_windows.bat`（仅需安装 Python 3，无需任何 pip 包），等待约 15~25 秒即可在 `output/OpenNFS-HighStakes-Switch-v1.0.0-AllInOne.nsp` 生成一体式安装包！

## 附件清单与校验

详见附带的 `SHA256SUMS.txt` 与完整源码差异补丁 `OpenNFS-HighStakes-Switch-Changes.diff`。
