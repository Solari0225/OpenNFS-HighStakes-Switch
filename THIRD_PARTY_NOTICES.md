# 第三方开源组件与许可声明（Third-Party Notices）

本项目（`OpenNFS-HighStakes-Switch`）严格遵守开源社区与知识产权规范，**不分发任何 Electronic Arts（EA）原版《极品飞车 4：孤注一掷》（Need for Speed: High Stakes）游戏数据、音视频、贴图或 Nintendo Switch 系统密钥**。

以下列出本项目引用或继承的上游开源项目及其对应许可证：

1. **OpenNFS**（v0.4, Commit `7b4bc80`）
   - 项目主页：<https://github.com/OpenNFS/OpenNFS>
   - 许可证：MIT License
   - 用途：本作 Nintendo Switch 移植版的上游引擎基线与核心资产加载/渲染/物理框架。

2. **LibOpenNFS**
   - 项目主页：<https://github.com/OpenNFS/LibOpenNFS>
   - 许可证：MIT License
   - 用途：原版 EA 档案与格式（VIV / FCE / FRD / COL / FSH / QFS / BNK / ASF / FFN 等）解析库。

3. **Bullet Physics SDK (`bullet3`)**
   - 项目主页：<https://github.com/bulletphysics/bullet3>
   - 许可证：zlib License
   - 用途：车辆碰撞检测与刚体物理求解（本套件已精简移除非编译所需的演示模型与文档）。

4. **FreeType2**
   - 项目主页：<https://freetype.org/>
   - 许可证：FreeType License (FTL) / GPLv2
   - 用途：动态字形光栅化与中英文界面矢量字体渲染。

5. **miniaudio**
   - 项目主页：<https://miniaud.io/>
   - 许可证：MIT-0 / Public Domain
   - 用途：跨平台音频解码与混音基础框架。

6. **Dear ImGui / GLM / nlohmann_json / magic_enum / tinyobjloader / argparse / stb**
   - 许可证：MIT License / Happy Bunny License / Public Domain
   - 用途：数学库、JSON 序列化、枚举反射与工具辅助。

7. **devkitPro / devkitA64 / libnx / switch-mesa**
   - 项目主页：<https://devkitpro.org/>
   - 许可证：zlib / ISC / MIT / Mesa MIT License
   - 用途：Nintendo Switch AArch64 交叉编译工具链、系统调用库与 Nouveau EGL/OpenGL 驱动。

8. **hacBrewPack**（v3.05）
   - 许可证：ISC License（完整许可证文本位于 `tools/hacBrewPack-src/LICENSE` 与 `tools/hacBrewPack-src/LICENSES/`）
   - 用途：macOS Universal 通用 NSP 封装二进制与 3-NCA PFS0 协议参考源码。

9. **开源字体**
   - `Roboto-VariableFont_wdth,wght.ttf`：Apache License 2.0
   - `zh_cn.ttf`：开源中文字库，用于 Switch 端 2× 超采样简体中文界面渲染。
