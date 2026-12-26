#include "Localization.h"
#include "../Config.h"

#include <algorithm>
#include <cctype>
#include <unordered_map>
#include <vector>

namespace OpenNFS::Loc {
    bool IsZH() {
        return Config::get().display.chineseLanguage;
    }

    char const *Tr(char const *en, char const *zh) {
        return IsZH() ? zh : en;
    }

    bool ContainsNonAscii(std::string_view const text) {
        for (unsigned char const c : text) {
            if (c >= 0x80) return true;
        }
        return false;
    }

    namespace {
        bool ContainsAsciiLetter(std::string_view const text) {
            for (unsigned char const c : text) {
                if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) return true;
            }
            return false;
        }

        std::string ReplaceAll(std::string s, std::string_view const from, std::string_view const to) {
            if (from.empty()) return s;
            std::size_t pos = 0;
            while ((pos = s.find(from, pos)) != std::string::npos) {
                s.replace(pos, from.size(), to);
                pos += to.size();
            }
            return s;
        }

        std::unordered_map<std::string, std::string> const &ExactDict() {
            static std::unordered_map<std::string, std::string> const kMap = {
                // 顶级页面标题（原版小写标题与大写标题）
                {"one player", "单人模式"},
                {"hot pursuit", "热力追逐"},
                {"be the cop", "扮演警察"},
                {"player car", "选择座驾"},
                {"garage", "我的车库"},
                {"location", "选择赛道"},
                {"career", "生涯模式"},
                {"showcase", "鉴赏博物馆"},
                {"options", "系统选项"},
                {"race summary", "比赛结算"},
                {"loading", "正在加载"},
                {"exit game", "退出游戏"},
                {"Main Menu  -  High Stakes", "主菜单  -  孤注一掷"},
                {"Car Tuning, Audio & Display", "车辆调校、画质渲染、音效与语言"},
                {"Original 1999 Gallery & Narration", "1999 原版高清写真、内饰与车评解说"},

                // 主菜单按钮与模式
                {"Single Race", "单人竞速"},
                {"Hot Pursuit", "热力追逐"},
                {"Be The Cop", "扮演警察"},
                {"Player Car", "选择座驾"},
                {"Location", "选择赛道"},
                {"Career Play", "生涯模式"},
                {"Showcase", "鉴赏馆"},
                {"Garage", "3D 车库"},
                {"Intro Movie", "重播开场 CG"},
                {"RACE", "开始比赛"},
                {"Options", "选项设置"},
                {"Exit Game", "退出游戏"},
                {"Main Menu", "主菜单"},
                {"MAIN MENU", "返回主菜单"},
                {"Back...", "返回"},
                {"Back", "返回"},
                {"ACCEPT", "确认选择"},
                {"Cancel", "取消"},
                {"Career", "生涯"},
                {"RACE AGAIN", "再来一局"},
                {"Race Again", "再来一局"},
                {"THEATER", "全屏影院"},
                {"START RACE", "开始赛事"},
                {"START EVENT", "开始赛事"},
                {"PINK SLIP", "孤注一掷赌车"},
                {"TOURNAMENT", "锦标赛开赛"},
                {"KNOCKOUT", "淘汰赛开赛"},
                {"Return to Switch Homebrew Menu?", "确定返回 Switch 自制系统菜单？"},

                // 通用下拉与开关
                {"Rivals: Same class", "对手: 同级别"},
                {"Rivals: Mixed", "对手: 混合级别"},
                {"Rivals: Same car", "对手: 同款车型"},
                {"Transmission: Auto", "变速箱: 自动挡"},
                {"Transmission: Manual", "变速箱: 手动挡"},
                {"Trans: Auto", "变速箱: 自动挡"},
                {"Trans: Manual", "变速箱: 手动挡"},
                {"Traffic: On", "民用交通: 开启"},
                {"Traffic: Off", "民用交通: 关闭"},
                {"Damage: On", "车辆损伤: 开启"},
                {"Damage: Off", "车辆损伤: 关闭"},
                {"DAMAGE OFF", "车损: 关"},
                {"Dir: Forward", "方向: 正向"},
                {"Dir: Backward", "方向: 反向"},
                {"Direction: Forward", "方向: 正向"},
                {"Direction: Backward", "方向: 反向"},
                {"Track: Normal", "镜像: 正常"},
                {"Track: Mirrored", "镜像: 水平镜像"},
                {"Weather: Off", "天气: 晴朗"},
                {"Weather: On", "天气: 雨雪"},
                {"Time: Day", "时段: 白天"},
                {"Time: Night", "时段: 夜晚"},
                {"Laps: 2", "圈数: 2 圈"},
                {"Laps: 4", "圈数: 4 圈"},
                {"Laps: 8", "圈数: 8 圈"},
                {"DAMAGE %", "车损 %"},
                {"TICKETS", "罚单"},
                {"BUSTS", "逮捕"},
                {"SPIKES", "钉刺带"},
                {"Game Paused", "游戏已暂停"},
                {"Controllers", "手柄键位"},
                {"Physics: High Stakes", "物理: NFS4 原版"},
                {"Physics: NFS3", "物理: NFS3 原版"},
                {"Physics: Bullet", "物理: Bullet 引擎"},
                {"High Stakes physics for player and opponents.", "已启用 NFS4 孤注一掷原版物理引擎"},
                {"NFS3 physics for player and opponents.", "已启用 NFS3 热力追踪原版物理引擎"},
                {"Bullet physics for player and opponents.", "已启用 Bullet 通用物理引擎"},
                {"Drive Police Interceptor! [UP] Siren, [L/L3] Roadblock, [R/R3] Chopper.", "驾驶拦截警车！[上]警笛 [L/L3]路障 [R/R3]直升机"},
                {"Evade patrol cars, 3D roadblocks, spikes & helicopter! 3 tickets = BUSTED.", "躲避警车、3D 路障、钉刺带与直升机！3 张罚单即被捕"},

                // 选车与选赛道
                {"Select Car", "选择座驾"},
                {"Select Track", "选择赛道"},
                {"Color", "车身漆面"},
                {"Factory colour", "原厂漆面"},
                {"Performance", "性能数据"},
                {"Hide performance", "隐藏性能"},
                {"Car Tuning", "车辆调校"},
                {"VEHICLE PERFORMANCE & SPECS", "车辆性能参数与扭矩曲线"},
                {"TORQUE CURVE (relative to peak)", "发动机扭矩曲线（相对峰值）"},
                {"TRACK SCENERY  &  LIVE EA MAD VIDEO WALL", "原版赛道实景与 EA MAD 动态预告墙"},
                {"3D TRACK", "3D 赛道模型"},
                {"3D ROUTE", "3D 路线模型"},
                {"ROUTE PREVIEW", "路线预览"},
                {"Preview unavailable", "暂无预览图"},
                {"Loading original High Stakes track & physics...", "正在加载 1999 原版赛道、车辆与物理引擎..."},
                {"Loading track", "正在加载赛道地形与贴图..."},
                {"Loading player car", "正在加载玩家座驾与物理参数..."},
                {"Preparing opponents and race", "正在初始化对手车辆与赛事系统..."},
                {"gt1", "极速赛场 1"},
                {"gt2", "极速赛场 2"},
                {"gt3", "极速赛场 3"},
                {"Raceway", "极速赛场 1"},
                {"Raceway 2", "极速赛场 2"},
                {"Raceway 3", "极速赛场 3"},

                // Options 与第三方 3dfx / 增强选项
                {"Language: English", "语言: English"},
                {"Language: 中文", "语言: 简体中文"},
                {"Render: 3dfx Glide HD", "渲染: 3dfx Glide 高清"},
                {"Render: Modern 3D", "渲染: 现代 3D 光照"},
                {"AA: Off", "抗锯齿: 关闭"},
                {"AA: FXAA", "抗锯齿: FXAA"},
                {"AA: SSAA", "抗锯齿: SSAA 超采样"},
                {"Fog: 3dfx Classic", "雾效: 3dfx 原版浓雾"},
                {"Fog: HD Widescreen", "雾效: 高清远景雾"},
                {"Fog: No Clouds", "雾效: 排除云层"},
                {"Fog: Off", "雾效: 关闭"},
                {"3dfx Dither: Off", "3dfx 复古抖动: 关"},
                {"3dfx Dither: On", "3dfx 复古抖动: 开"},
                {"Show FPS: Off", "显示帧率: 关"},
                {"Show FPS: On", "显示帧率: 开"},
                {"HUD: Original Big", "仪表: 原版大表盘"},
                {"HUD: Top Classic", "仪表: 顶部小表盘"},
                {"HUD: Automatic", "仪表盘: 自动适配"},
                {"HUD: NFS3", "仪表: NFS3 风格"},
                {"HUD: NFS4", "仪表: NFS4 风格"},
                {"HUD: Off", "仪表: 关闭"},
                {"Dmg Bar: Original", "车损表: 原版条形"},
                {"Dmg Bar: Icons", "车损表: 原版图标"},
                {"Top Speed", "最高极速"},
                {"Acceleration", "百公里加速"},
                {"Handling", "弯道操控"},
                {"Speed: km/h", "速度单位: km/h"},
                {"Speed: mph", "速度单位: mph"},
                {"Gauges: Digital", "表盘: 数字仪表"},
                {"Gauges: Analog", "表盘: 指针仪表"},
                {"Mirror: On", "后视镜: 开启"},
                {"Mirror: Off", "后视镜: 关闭"},
                {"Map: NFS3", "小地图: 经典路线"},
                {"Map: Legacy", "小地图: 传统雷达"},
                {"Include in playlist", "菜单歌单: 播放此曲"},
                {"Exclude from playlist", "菜单歌单: 跳过此曲"},
                {"Debug tools: Off", "调试工具: 关闭"},
                {"Debug tools: On", "调试工具: 开启"},
                {"CAR TUNING  -  LIVE NFS4 PHYSICS", "车辆实时调校 & 视野（即时生效）"},
                {"AUDIO VOLUME", "背景音乐与音效音量"},
                {"SWITCH CONTROLS (DRIVE / COP / REPLAY)", "Switch 手柄操控指南（驾驶 / 警察 / 回放）"},
                {"ZR/A: Accel   ZL/B: Brake   L-STICK: Steer   Y: Handbrake", "ZR/A 油门   ZL/B 刹车倒车   左摇杆 转向   Y 手刹"},
                {"L/R: Shift   X: Camera   MINUS: Map   DOWN: Reset   +: Pause", "L/R 换挡   X 视角   MINUS 地图   下键 复位   + 暂停"},
                {"BE THE COP: UP Siren  |  L/L3 Roadblock  |  R/R3 Chopper", "扮演警察：上键 警笛 | L/L3 叫路障 | R/R3 叫直升机"},
                {"REPLAY (Pause -> Watch Replay): A Pause | L/R Speed | X Cam", "回放（暂停->观看回放）：A 暂停 | L/R 变速 | X 机位"},

                // 生涯中心
                {"1. EVENTS (TOURN / 8-KO / PINK SLIP)", "1. 生涯赛事（锦标赛 / 8 轮淘汰 / 赌车）"},
                {"2. MY GARAGE (UPGRADE / REPAIR)", "2. 我的车库（3 级改装 / 维修 / 换漆）"},
                {"3. DEALERSHIP (BUY CARS)", "3. 跑车车行（购置新车）"},
                {"Next Paint", "更换车漆"},
                {"Max Lv.3", "已满 3 级"},
                {"Mint 100%", "车况 100%"},
                {"Last Car", "最后一台"},
                {"Ready", "可参赛"},
                {"HIGH RISK!", "高危赌车！"},
                {"Series Active", "系列赛进行中"},
                {"Win trophies, upgrade cars & risk Pink Slips!", "赢取奖杯、改装爱车，挑战孤注一掷赌车赛！"},
                {"Selected car from your garage.", "已切换车库出战座驾"},

                // Showcase 鉴赏馆
                {"Category: Car Showcase (13)", "分类: 跑车鉴赏馆 (13 辆)"},
                {"Category: Track Showcase (16)", "分类: 赛道鉴赏馆 (16 条)"},
                {"Category: Movie Theater (5)", "分类: 原版影院 (5 部影片)"},
                {"Switch to Interior", "切换驾驶舱内饰"},
                {"Switch to Photos", "切换实车写真"},
                {"Show HD Slide", "切换高清实景"},
                {"Play MAD Video", "播放动态预告"},
                {"No MAD Clip", "无预告影片"},
                {"Cinema Mode", "全屏影院模式"},
                {"Next Photo  >", "下一张写真 >"},
                {"Next Angle  >", "下一个视角 >"},
                {"Next Track  >", "下一条赛道 >"},
                {"Next Movie  >", "下一部影片 >"},
                {"Play Narration", "重播英语解说"},
                {"Track Voiceover", "赛道英语解说"},
                {"Watch Fullscreen", "全屏音画播放"},
                {"Play Intro CG", "播放开场 CG"},
                {"ORIGINAL 1999 HIGH-RESOLUTION CAR PHOTOGRAPHY", "1999 原版高清实车摄影集"},
                {"ORIGINAL 1999 INTERIOR COCKPIT PANORAMA", "1999 原版 5 视角驾驶舱内饰全景"},
                {"ORIGINAL 1999 TRACK SCENERY GALLERY", "1999 原版赛道风光鉴赏"},
                {"LIVE EA MAD VIDEO WALL PREVIEW", "EA MAD 动态赛道视频墙实时播放"},
                {"ORIGINAL 1999 EA MAD MOVIE THEATER", "1999 原版 EA MAD 过场影院"},
                {"Live inline preview active. Click Watch Fullscreen for audio.", "内联预览播放中，点击「全屏音画播放」欣赏原声"},
                {"Audio narration file unavailable or muted.", "解说语音不可用或音效已静音"},

                // 赛后结算
                {"OFFICIAL STANDINGS", "官方正式比赛成绩单"},
                {"POS", "名次"},
                {"RACER", "车手"},
                {"LAPS", "圈数"},
                {"BEST", "最快圈"},
                {"TOTAL", "总用时"},

                // 赛中暂停菜单与警匪/回放文字
                {"Paused", "游戏已暂停"},
                {"Graphics", "画面设置"},
                {"Audio", "音频设置"},
                {"Controls", "手柄键位"},
                {"Cameras", "驾驶视角"},
                {"Heads Up Display", "仪表与地图"},
                {"Watch Replay", "观看多机位回放"},
                {"Continue", "继续比赛"},
                {"Restart", "重新开始"},
                {"Quit", "退出比赛"},
                {"Done", "完成"},
                {"Yes", "确认"},
                {"No", "取消"},
                {"Restart this race from the starting grid?", "确定回到发车格重新开始本场比赛？"},
                {"Leave this race and return to the main menu?", "确定离开当前比赛并返回主菜单？"},
                {"A Play/Pause    L / R Speed (0.5x/1x/2x)    X Camera    Y Restart    B / + Exit Replay",
                 "A 播放/暂停    L / R 变速 (0.5x/1x/2x)    X 切换机位    Y 重播    B / + 退出回放"},
                {"HIGH STAKES 1v1  -  PINK SLIP WAGER", "孤注一掷 1v1 赌车赛 — 赢车或失车"},
                {"HEAT LEVEL 2 - ROADBLOCKS & CHOPPER!", "警报升级至 2 级 — 路障与警用直升机出动！"},
                {"HEAT LEVEL 3 - SPIKE STRIPS & CHOPPER!", "最高警报 3 级 — 钉刺带路障与直升机全面围剿！"},
                {"EVADED POLICE!", "成功甩脱警方追捕！"},
                {"POLICE SIREN & LIGHTBAR: ON", "警灯爆闪与警笛：已开启"},
                {"POLICE SIREN & LIGHTBAR: OFF", "警灯爆闪与警笛：已关闭"},
                {"CHOPPER 1 AIRBORNE - TRACKING SPEEDER!", "1 号警用直升机升空 — 已锁定飙车族！"},
                {"SPEEDER HIT ROADBLOCK! MOVE IN TO ARREST!", "飙车族撞上路障减速！立即逼近逮捕！"},
                {"DISPATCH: 3D POLICE ROADBLOCK DEPLOYED AHEAD!", "调度中心：前方已部署 3D 警车路障阵！"},
                {"DISPATCH: SPIKE STRIP ROADBLOCK DEPLOYED AHEAD!", "调度中心：前方已铺设钉刺带路障！"},
                {"3D ROADBLOCK AHEAD - PASS LEFT!", "前方 3D 警车路障 — 请靠左缺口突围！"},
                {"3D ROADBLOCK AHEAD - PASS RIGHT!", "前方 3D 警车路障 — 请靠右缺口突围！"},
                {"SPIKE STRIP ROADBLOCK AHEAD - PASS LEFT!", "前方钉刺带路障 — 靠左缺口闪避！"},
                {"SPIKE STRIP ROADBLOCK AHEAD - PASS RIGHT!", "前方钉刺带路障 — 靠右缺口闪避！"},
                {"TIRES BLOWN BY SPIKE STRIP!", "压中钉刺带！轮胎爆裂大幅减速！"},
                {"ROADBLOCK IMPACT!", "撞击路障警车！车辆受损！"},
                {"SPIKE STRIP EVADED!", "漂亮！成功从缺口闪避钉刺带！"},
                {"ROADBLOCK CLEARED!", "成功突破警方路障！"},
                {"PRESS  A / B / +  TO SKIP", "按  A / B / +  跳过过场影片"},
                {"ELECTRONIC ARTS PRESENTS", "美国艺电 (EA GAMES) 荣誉出品"},
                {"NEED FOR SPEED: HIGH STAKES  -  INTRO MOVIE", "极品飞车 4：孤注一掷  -  开场动画"},
                // 赛中 HUD 与警匪追逐实时词条
                {"FINISH", "终点"},
                {"TIME", "用时"},
                {"DMG", "车损"},
                {"GAP", "安全缺口"},
                {"PLAYER", "玩家"},
                {"ARRESTING SUSPECT - HOLD CLOSE!", "正在逮捕飙车族 — 紧贴保持！"},
                {"BUSTED RISK - ACCELERATE!", "即将被捕 — 全速突围！"},
                {"High Stakes Intro Movie", "孤注一掷原版开场动画"},
                {"Electronic Arts Logo", "EA 经典开场徽标"},
                {"High Stakes Demo Reel 1", "原版演示影片 #1"},
                {"High Stakes Demo Reel 2", "原版演示影片 #2"},
                {"High Stakes Demo Reel 3", "原版演示影片 #3"},
                // 鉴赏博物馆 13 辆跑车详细规格与评语（完整汉化）
                {"CLASS B  |  2.8L Inline-6 DOHC  |  193 HP", "B 级  |  2.8L 直列六缸双顶置凸轮轴  |  193 马力"},
                {"0-100 km/h: 6.7 sec   Top Speed: 225 km/h", "零百加速: 6.7 秒   最高极速: 225 km/h"},
                {"Drivetrain: Front-Engine RWD  |  5-Speed Manual", "驱动布局: 前置后驱  |  5 速手动变速箱"},
                {"Curb Weight: 1,280 kg  |  Roadster Chassis", "整备质量: 1,280 kg  |  经典双座敞篷底盘"},
                {"High Stakes Career Starter Car  ($28,000)", "孤注一掷生涯初始座驾  ($28,000)"},
                {"CLASS B  |  2.3L Supercharged I4  |  193 HP", "B 级  |  2.3L 机械增压直列四缸  |  193 马力"},
                {"0-100 km/h: 7.1 sec   Top Speed: 231 km/h", "零百加速: 7.1 秒   最高极速: 231 km/h"},
                {"Drivetrain: Front-Engine RWD  |  Kompressor", "驱动布局: 前置后驱  |  奔驰 Kompressor 增压"},
                {"Retractable Steel Vario-Roof Convertible", "电动折叠硬顶敞篷跑车结构"},
                {"Balanced Class B Grand Tourer  ($33,000)", "均衡优雅的 B 级敞篷跑车  ($33,000)"},
                {"CLASS A  |  5.7L LS1 V8  |  305 HP", "A 级  |  5.7L LS1 V8 发动机  |  305 马力"},
                {"0-100 km/h: 5.3 sec   Top Speed: 257 km/h", "零百加速: 5.3 秒   最高极速: 257 km/h"},
                {"Drivetrain: Front-Engine RWD  |  6-Speed Manual", "驱动布局: 前置后驱  |  6 速手动变速箱"},
                {"American V8 Muscle & High Torque Acceleration", "纯正美式 V8 肌肉车与狂暴低扭加速"},
                {"Class A Street Icon  ($42,000)", "A 级街头肌肉传奇  ($42,000)"},
                {"CLASS A  |  5.7L Ram Air V8  |  320 HP", "A 级  |  5.7L 冲压进气 V8  |  320 马力"},
                {"0-100 km/h: 5.1 sec   Top Speed: 262 km/h", "零百加速: 5.1 秒   最高极速: 262 km/h"},
                {"Drivetrain: Front-Engine RWD  |  WS6 Package", "驱动布局: 前置后驱  |  WS6 性能套件"},
                {"Ram Air Induction & Aggressive Aerodynamics", "冲压进气系统与凌厉空气动力学外观"},
                {"Class A Muscle Challenger  ($44,000)", "A 级美式肌肉挑战者  ($44,000)"},
                {"CLASS A  |  4.0L Supercharged V8  |  370 HP", "A 级  |  4.0L 机械增压 V8  |  370 马力"},
                {"0-100 km/h: 5.2 sec   Top Speed: 250 km/h", "零百加速: 5.2 秒   最高极速: 250 km/h"},
                {"Drivetrain: Front-Engine RWD  |  CATS Suspension", "驱动布局: 前置后驱  |  CATS 自适应悬挂"},
                {"British Luxury Grand Tourer with V8 Thrust", "英伦豪华 GT 轿跑，澎湃 V8 推进力"},
                {"Class A Refinement  ($65,000)", "A 级英伦绅士超跑  ($65,000)"},
                {"CLASS A  |  5.7L LS1 V8  |  345 HP", "A 级  |  5.7L LS1 V8 发动机  |  345 马力"},
                {"0-100 km/h: 4.8 sec   Top Speed: 277 km/h", "零百加速: 4.8 秒   最高极速: 277 km/h"},
                {"Drivetrain: Front-Engine RWD  |  Transaxle", "驱动布局: 前置后驱  |  后置变速驱动桥"},
                {"50/50 Weight Distribution & Hydroformed Frame", "50:50 黄金配重与液压成型轻量化车架"},
                {"High Stakes Cover Star  ($72,000)", "《孤注一掷》封面明星座驾  ($72,000)"},
                {"CLASS AA  |  4.9L S62 V8  |  400 HP", "AA 级  |  4.9L S62 V8 发动机  |  400 马力"},
                {"0-100 km/h: 4.9 sec   Top Speed: 250+ km/h", "零百加速: 4.9 秒   最高极速: 250+ km/h"},
                {"Drivetrain: Front-Engine RWD  |  6-Speed Getrag", "驱动布局: 前置后驱  |  格特拉克 6 速手排"},
                {"Ultimate Four-Door Executive Sports Sedan", "终极四门高性能行政运动轿车"},
                {"Class AA Precision Machine  ($92,000)", "AA 级德系精准操控机器  ($92,000)"},
                {"CLASS AA  |  3.6L Twin-Turbo Flat-6  |  408 HP", "AA 级  |  3.6L 双涡轮水平对置六缸  |  408 马力"},
                {"0-100 km/h: 4.3 sec   Top Speed: 290 km/h", "零百加速: 4.3 秒   最高极速: 290 km/h"},
                {"Drivetrain: Rear-Engine AWD  |  6-Speed Manual", "驱动布局: 后置四驱  |  6 速手动变速箱"},
                {"Air-Cooled Legend with All-Wheel Traction", "末代风冷 911 传奇与全轮强悍抓地"},
                {"Class AA Autobahn Weapon  ($135,000)", "AA 级不限速高速利器  ($135,000)"},
                {"CLASS AA  |  5.5L Naturally Aspirated V12  |  485 HP", "AA 级  |  5.5L 自然吸气 V12  |  485 马力"},
                {"0-100 km/h: 4.3 sec   Top Speed: 320 km/h", "零百加速: 4.3 秒   最高极速: 320 km/h"},
                {"Drivetrain: Front-Engine RWD  |  6-Speed Gated", "驱动布局: 前置后驱  |  经典金属镂空 6 速"},
                {"Pininfarina Grand Tourer & V12 Symphony", "宾尼法利纳传世 GT 与高亢 V12 交响曲"},
                {"Class AA Maranello Flagship  ($195,000)", "AA 级马拉内罗旗舰超跑  ($195,000)"},
                {"CLASS AA  |  5.7L DOHC V12  |  530 HP", "AA 级  |  5.7L 双顶置凸轮轴 V12  |  530 马力"},
                {"0-100 km/h: 3.9 sec   Top Speed: 330 km/h", "零百加速: 3.9 秒   最高极速: 330 km/h"},
                {"Drivetrain: Mid-Engine RWD  |  5-Speed Manual", "驱动布局: 中置后驱  |  5 速手动变速箱"},
                {"Scissor Doors & Raw Sant'Agata Super Veloce", "标志性剪刀门与狂野圣亚加塔蛮牛血统"},
                {"Class AA Exotic Monster  ($230,000)", "AA 级意式异域猛兽  ($230,000)"},
                {"CLASS AA  |  4.7L F1-Derived V12  |  513 HP", "AA 级  |  4.7L F1 血统 V12  |  513 马力"},
                {"0-100 km/h: 3.7 sec   Top Speed: 325 km/h", "零百加速: 3.7 秒   最高极速: 325 km/h"},
                {"Drivetrain: Mid-Engine RWD  |  Carbon Monocoque", "驱动布局: 中置后驱  |  碳纤维单体壳车架"},
                {"Formula 1 Engine Bolted Straight to Chassis", "F1 赛车引擎直连底盘的街道一级方程式"},
                {"Class AA Collector Hypercar  ($320,000)", "AA 级殿堂收藏超跑  ($320,000)"},
                {"CLASS AAA  |  6.9L AMG V12  |  612 HP", "AAA 级  |  6.9L AMG V12 引擎  |  612 马力"},
                {"0-100 km/h: 3.4 sec   Top Speed: 344 km/h", "零百加速: 3.4 秒   最高极速: 344 km/h"},
                {"Drivetrain: Mid-Engine RWD  |  FIA GT1 Homologation", "驱动布局: 中置后驱  |  FIA GT1 勒芒认证版"},
                {"Extreme Downforce & Race-Bred Carbon Body", "极致空气下压力与纯血赛用碳纤维车身"},
                {"Class AAA Apex Predator  ($550,000)", "AAA 级赛道巅峰掠食者  ($550,000)"},
                {"CLASS AAA  |  6.1L BMW S70/2 V12  |  627 HP", "AAA 级  |  6.1L 宝马 S70/2 V12  |  627 马力"},
                {"0-100 km/h: 3.2 sec   Top Speed: 372 km/h", "零百加速: 3.2 秒   最高极速: 372 km/h"},
                {"Drivetrain: Mid-Engine RWD  |  Central Driving Seat", "驱动布局: 中置后驱  |  标志性中央驾驶席"},
                {"Gold-Foil Engine Bay & Le Mans Winning Heritage", "真金隔热引擎舱与勒芒冠军辉煌血统"},
                {"Class AAA Crown Jewel  ($680,000)", "AAA 级世纪超跑皇冠明珠  ($680,000)"},
                // 赛道与影院鉴赏通用说明
                {"MODES: Single Race / Hot Pursuit / Career / High Stakes", "支持模式: 单人竞速 / 热力追逐 / 生涯 / 孤注一掷"},
                {"WEATHER & NIGHT: Dynamic Sky, Rain/Snow & Headlights", "天气时段: 原版动态天穹、雨雪特效与动态车灯"},
                {"Original 1999 Track Slide + EA MAD Preview Video", "1999 原版高清赛道风光图 + EA MAD 动态预告"},
                {"CODEC: Pure C++ EA Madcow (MADk/MADm/MADe) + EA ADPCM", "解码器: 纯 C++ EA Madcow 视频 + EA ADPCM 原声"},
                {"Click 'Watch Fullscreen' for Full Theater Audio+Video!", "点击「全屏音画播放」开启完整原声影院体验！"},
                {"Press A / B / + anytime during theater playback to skip", "全屏播放期间随时按 A / B / + 键跳过返回"},
                {"Original 1999 Need for Speed: High Stakes Opening CG (320x240, Stereo ADPCM)", "1999 原版《极品飞车 4：孤注一掷》开场 CG（含原声立体声）"},
                {"Classic 1999 EA Games Animated Intro Sequence", "1999 经典 EA Games 旋转徽标开场动画"},
                {"Original 1999 Attract-Mode Gameplay & Action Showcase #1", "1999 原版街机演示实录精选集 #1"},
                {"Original 1999 Attract-Mode Gameplay & Action Showcase #2", "1999 原版街机演示实录精选集 #2"},
                {"Original 1999 Attract-Mode Gameplay & Action Showcase #3", "1999 原版街机演示实录精选集 #3"},
            };
            return kMap;
        }
    } // namespace

    std::string TrackName(std::string const &trackId, std::string const &englishFallback) {
        struct TrackEntry { char const *id; char const *en; char const *zh; int order; };
        static constexpr TrackEntry kTracks[] = {
            // NFS4 原创赛道
            {"hills",    "Celtic Ruins",  "凯尔特遗迹",   1},
            {"germany",  "Landstrasse",   "德意志乡道",   2},
            {"coastal",  "Dolphin Cove",  "海豚湾海岸",   3},
            {"park",     "Kindiak Park",  "金迪亚克公园", 4},
            {"france",   "Route Adonf",   "阿尔卑斯公路", 5},
            {"uk",       "Durham Road",   "达勒姆庄园",   6},
            {"snowy",    "Snowy Ridge",   "暴雪山脊",     7},
            // 极速赛场 1~3
            {"gt1",      "Raceway",       "极速赛场 1",   8},
            {"gt2",      "Raceway 2",     "极速赛场 2",   9},
            {"gt3",      "Raceway 3",     "极速赛场 3",  10},
            {"raceway",  "Raceway",       "极速赛场 1",   8},
            {"raceway2", "Raceway 2",     "极速赛场 2",   9},
            {"raceway3", "Raceway 3",     "极速赛场 3",  10},
            // NFS3 回归经典赛道
            {"hometown", "Hometown",      "故乡小镇",    11},
            {"redrock",  "Redrock Ridge", "红岩峡谷",    12},
            {"atlantic", "Atlantica",     "亚特兰蒂斯",  13},
            {"rockypas", "Rocky Pass",    "乱石险道",    14},
            {"country",  "Country Woods", "幽林乡道",    15},
            {"lostcany", "Lost Canyons",  "失落峡谷",    16},
            {"aquatica", "Aquatica",      "海底隧道",    17},
            {"summit",   "The Summit",    "冰峰之巅",    18},
            {"empire",   "Empire City",   "帝国都市",    19},
        };
        std::string low = trackId;
        std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        for (auto const &t : kTracks) {
            if (low == t.id) return IsZH() ? t.zh : t.en;
        }
        return englishFallback;
    }

    int TrackSortOrder(std::string const &trackId) {
        static std::unordered_map<std::string, int> const kOrder = {
            {"hills", 1}, {"germany", 2}, {"coastal", 3}, {"park", 4}, {"france", 5}, {"uk", 6}, {"snowy", 7},
            {"gt1", 8}, {"gt2", 9}, {"gt3", 10},
            {"hometown", 11}, {"redrock", 12}, {"atlantic", 13}, {"rockypas", 14}, {"country", 15},
            {"lostcany", 16}, {"aquatica", 17}, {"summit", 18}, {"empire", 19},
        };
        std::string low = trackId;
        std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (auto it = kOrder.find(low); it != kOrder.end()) return it->second;
        return 100;
    }

    namespace {
        struct CarMetaEntry {
            char const *id;
            char const *en;
            char const *zh;
            char const *brandEn;
            char const *brandZh;
            int order;
        };

        constexpr CarMetaEntry kCarMeta[] = {
            // B 级入门跑车
            {"bz3r", "BMW Z3 Roadster 2.8",       "宝马 Z3 2.8 敞篷跑车",     "BMW  |  CLASS B",               "宝马  ·  B 级跑车",         1},
            {"mslk", "Mercedes-Benz SLK 230",     "奔驰 SLK 230",             "MERCEDES-BENZ  |  CLASS B",     "奔驰  ·  B 级跑车",         2},
            // A 级肌肉/运动跑车
            {"ccam", "Chevrolet Camaro Z28",      "雪佛兰科迈罗 Z28",         "CHEVROLET  |  CLASS A",         "雪佛兰  ·  A 级肌肉车",     3},
            {"pfir", "Pontiac Firebird T/A",      "庞蒂亚克火鸟 T/A",         "PONTIAC  |  CLASS A",           "庞蒂亚克  ·  A 级肌肉车",   4},
            {"jxkr", "Jaguar XKR Coupe",          "捷豹 XKR 轿跑",            "JAGUAR  |  CLASS A",            "捷豹  ·  A 级跑车",         5},
            {"ccor", "Chevrolet Corvette C5",     "雪佛兰科尔维特 C5",        "CHEVROLET  |  CLASS A",         "雪佛兰  ·  A 级跑车",       6},
            {"bcam", "Bonus Chevrolet Camaro",    "雪佛兰科迈罗 冠军特别版",  "CHEVROLET  |  BONUS CLASS A",   "雪佛兰  ·  冠军特别版",     7},
            // AA 级超级跑车
            {"bmw5", "BMW M5 (E39)",              "宝马 M5 (E39)",            "BMW  |  CLASS AA",              "宝马  ·  AA 级性能轿车",    8},
            {"p911", "Porsche 911 Turbo",         "保时捷 911 Turbo",         "PORSCHE  |  CLASS AA",          "保时捷  ·  AA 级超跑",      9},
            {"fm50", "Ferrari 550 Maranello",     "法拉利 550 Maranello",     "FERRARI  |  CLASS AA",          "法拉利  ·  AA 级超跑",     10},
            {"ldia", "Lamborghini Diablo SV",     "兰博基尼 Diablo SV",       "LAMBORGHINI  |  CLASS AA",      "兰博基尼  ·  AA 级超跑",   11},
            {"ff50", "Ferrari F50",               "法拉利 F50",               "FERRARI  |  CLASS AA",          "法拉利  ·  AA 级超跑",     12},
            {"b911", "Bonus Porsche 911 Turbo",   "保时捷 911 冠军特别版",    "PORSCHE  |  BONUS CLASS AA",    "保时捷  ·  冠军特别版",    13},
            // AAA 级旗舰超跑 & EA 隐藏概念车
            {"mclk", "Mercedes-Benz CLK-GTR",     "奔驰 CLK-GTR",             "MERCEDES-BENZ  |  CLASS AAA",   "奔驰  ·  AAA 级赛道神车",  14},
            {"mcf1", "McLaren F1 GTR",            "迈凯伦 F1 GTR",            "MCLAREN  |  CLASS AAA",         "迈凯伦  ·  AAA 级赛道神车",15},
            {"elni", "La Nina Prototype",         "拉尼娜 概念超跑",          "EA PROTOTYPE  |  CLASS AAA",    "EA 概念车  ·  AAA 级超跑", 16},
            {"knoc", "Phantom Prototype",         "幽灵 概念超跑",            "EA PROTOTYPE  |  CLASS AAA",    "EA 隐藏超跑  ·  AAA 级",   17},
            // 6 款原版警方拦截车
            {"pcam", "Pursuit Camaro",            "科迈罗 拦截警车",          "POLICE INTERCEPTOR",            "警方拦截队  ·  警车",      18},
            {"pcor", "Pursuit Corvette",          "科尔维特 拦截警车",        "POLICE INTERCEPTOR",            "警方拦截队  ·  警车",      19},
            {"pbmw", "Pursuit BMW M5",            "宝马 M5 拦截警车",         "POLICE INTERCEPTOR",            "警方拦截队  ·  警车",      20},
            {"pp91", "Pursuit Porsche 911 Turbo", "保时捷 911 拦截警车",      "POLICE INTERCEPTOR",            "警方拦截队  ·  警车",      21},
            {"pdia", "Pursuit Diablo SV",         "兰博基尼 Diablo 拦截警车", "POLICE INTERCEPTOR",            "警方拦截队  ·  警车",      22},
            {"peln", "Pursuit La Nina",           "拉尼娜 拦截警车",          "POLICE INTERCEPTOR",            "警方拦截队  ·  警车",      23},
            // 额外兼容代号
            {"titn", "Titan Prototype",           "泰坦 概念超跑",            "EA PROTOTYPE",                  "EA 概念车",                24},
            {"la_n", "La Nina Prototype",         "拉尼娜 概念超跑",          "EA PROTOTYPE",                  "EA 概念车",                25},
        };
    }

    std::string CarName(std::string const &carId, std::string const &englishFallback) {
        std::string low = carId;
        std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        for (auto const &c : kCarMeta) {
            if (low == c.id) return IsZH() ? c.zh : c.en;
        }
        return englishFallback;
    }

    std::string CarBrand(std::string const &carId) {
        std::string low = carId;
        std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        for (auto const &c : kCarMeta) {
            if (low == c.id) return IsZH() ? c.brandZh : c.brandEn;
        }
        return IsZH() ? "经典跑车" : "NEED FOR SPEED";
    }

    int CarSortOrder(std::string const &carId) {
        std::string low = carId;
        std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        for (auto const &c : kCarMeta) {
            if (low == c.id) return c.order;
        }
        return 100;
    }

    std::string TranslateUI(std::string const &text) {
        if (!IsZH() || text.empty()) return text;

        if (auto const &dict = ExactDict(); dict.contains(text)) {
            return dict.at(text);
        }
        if (!ContainsAsciiLetter(text)) return text;

        // 动态前缀与复合模板翻译（覆盖滑块、资金栏、赛事列表、车库车行、回放条、警匪 HUD、鉴赏解说）
        std::string out = text;

        // 常见滑块标题（UIRenderer 会拼出 "Brake Bias 50%"）
        struct PrefixRule { char const *en; char const *zh; };
        static constexpr PrefixRule kPrefixRules[] = {
            {"Brake Bias ", "刹车分配 "},
            {"Gear Ratio ", "变速齿比 "},
            {"Downforce ", "空气下压 "},
            {"Suspension ", "悬挂软硬 "},
            {"Camera FOV ", "画面视野 "},
            {"Music Vol ", "音乐音量 "},
            {"SFX/Speech ", "音效语音 "},
            {"Opponents: ", "对手数量: "},
            {"Buy $", "购买 $"},
            {"Upg Lv.", "升级 Lv."},
            {"Fix ", "修车 "},
            {"Sell +$", "出售 +$"},
            {"ROUND ", "第 "},
            {"Playing original 1999 narration: ", "播放 1999 原版解说: "},
            {"GARAGE CAR: ", "当前车库: "},
            {"DEALERSHIP PREVIEW: ", "车行预览: "},
            {"Photo ", "实车写真 "},
            {"Cockpit Panorama Panel ", "驾驶舱内饰全景 "},
            {"Track Scenery: ", "赛道风光: "},
            {"Live Video Loop: ", "动态视频预告: "},
            {"Live Preview: ", "影院预览: "},
            {"LOCATION: ", "所在地区: "},
            {"TRACK ID: ", "赛道编号: "},
            {"ARCHIVE: ", "影片文件: "},
            {"NFS4 - Menu ", "NFS4 菜单曲 #"},
            {"Needs Class ", "需要级别 "},
            {"Needs $", "资金不足，需要 $"},
            {"Purchased ", "已购入 "},
            {"Sold ", "已出售 "},
            {"Repainted car ", "已更换车身漆面 "},
            {"Car fully repaired to 0% damage ", "车辆已彻底修复至 0% 损伤 "},
        };
        for (auto const &rule : kPrefixRules) {
            if (out.starts_with(rule.en)) {
                out.replace(0, std::char_traits<char>::length(rule.en), rule.zh);
                break;
            }
        }

        // 常见子串批量替换（保留数值、$、% 与车型名，确保中文流畅可读）
        static constexpr PrefixRule kSubRules[] = {
            // 全部 17 场生涯赛事名称（必须在通用 "Class " 规则之前匹配！）
            {"Class B Opening Cup", "B 级揭幕杯"},
            {"Country Woods Sprint", "幽林乡道冲刺赛"},
            {"HIGH STAKES: Camaro PinkSlip", "孤注一掷: 科迈罗赌车赛"},
            {"Redrock Canyon Tour (Cops)", "红岩峡谷警匪巡回赛"},
            {"Coastal Pursuit Challenge", "海豚湾警匪追逐挑战"},
            {"HIGH STAKES: Corvette C5", "孤注一掷: 科尔维特赌车赛"},
            {"Atlantica Super GT", "亚特兰蒂斯超级 GT 赛"},
            {"Snowy Ridge Pursuit", "暴雪山脊警匪追逐赛"},
            {"HIGH STAKES: Porsche 911", "孤注一掷: 保时捷 911 赌车"},
            {"Empire City Night GP", "帝国都市夜间大奖赛"},
            {"Aquatica Final Pursuit", "海底隧道终极警匪战"},
            {"FINAL HIGH STAKES: McLaren F1", "终极赌车: 迈凯伦 F1 决战"},
            {"TOURNAMENT: Class B Euro Tour", "锦标赛: B 级欧洲巡回赛"},
            {"TOURNAMENT: World Championship", "锦标赛: 世界冠军联赛"},
            {"TOURNAMENT: High Stakes GP", "锦标赛: 孤注一掷大奖赛"},
            {"KNOCKOUT: Class A 8-Round", "淘汰赛: A 级 8 轮末位淘汰"},
            {"KNOCKOUT: Pro 8-Round", "淘汰赛: 职业 8 轮末位淘汰"},
            {"UNIT 01 COP", "1 号警车"},
            {"UNIT 02 COP", "2 号警车"},
            {"UNIT 03 COP", "3 号警车"},
            {" deg", "°"},
            {"SPD ", "极速 "},
            {"ACC ", "加速 "},
            {"HND ", "操控 "},
            {"L)  ", "圈)  "},
            {"W-", "胜-"},
            {"CASH: $", "资金: $"},
            {"TROPHIES: ", "奖杯: "},
            {"WINS: ", "胜场: "},
            {"PINK SLIPS: ", "赌车: "},
            {"[GOLD] ", "[金杯] "},
            {"[SILV] ", "[银杯] "},
            {"[BRNZ] ", "[铜杯] "},
            {"[PINK SLIP] ", "[赌车] "},
            {"[TOURN] ", "[锦标] "},
            {"[8-KO] ", "[8轮淘汰] "},
            {"[COPS] ", "[警匪] "},
            {"[HOT PURSUIT]", "[热力追逐]"},
            {"[Class ", "["},
            {"Class ", "级别 "},
            {"Track: ", "赛道: "},
            {"Entry: ", "报名: "},
            {"1st Prize: ", "冠军奖: "},
            {"1st: ", "冠军: "},
            {"Next: ", "下站: "},
            {"IN PROGRESS: Round ", "进行中: 第 "},
            {"IN PROGRESS: KO Round ", "进行中: 淘汰第 "},
            {"Your Pts: ", "你的积分: "},
            {"Rival: ", "对手: "},
            {"Cars Remaining", "台车存活"},
            {"-Round Points Championship (10/6/4/3 pts)", " 站累计积分锦标赛"},
            {"-Round Elimination Knockout (8 Cars -> 1 Champion)", " 轮末位淘汰赛(8车决冠)"},
            {"1v1 WAGER: Win ", "1v1 赌车: 胜赢 "},
            {" or LOSE YOUR CAR!", "，败则失去爱车！"},
            {"Upgrade Lv.", "改装 Lv."},
            {"Damage ", "车损 "},
            {"DMG ", "车损 "},
            {"Wins ", "胜 "},
            {"Brake: ", "刹车:"},
            {"Gears: ", "齿比:"},
            {"Downforce: ", "下压:"},
            {"Suspension: ", "悬挂:"},
            {"FOV: ", "视野:"},
            {"LAP ", "圈数 "},
            {"POS ", "名次 "},
            {"GEAR ", "挡位 "},
            {"HEAT ", "热度 "},
            {"COP  BUST ", "警车 逮捕 "},
            {"  COP ", "  警距 "},
            {"  TKT ", "  罚单 "},
            {"  TGT ", "  目标 "},
            {"  AIR", "  空中支援"},
            {"[UP] SIREN:", "[上]警笛:"},
            {"   [L/L3] BLOCK:", "   [L]路障:"},
            {"   [R/R3] CHOPPER:", "   [R]直升机:"},
            {":RDY", ":就绪"},
            {":ON", ":开"},
            {":OFF", ":关"},
            {"BUSTED! ", "已被警方逮捕！"},
            {"TICKET #", "警用罚单 #"},
            {"SPIKE STRIP! TIRES BLOWN!", "压中钉刺带！轮胎爆裂减速！"},
            {"ROADBLOCK HIT!", "撞击路障！"},
            {"SUSPECT BUSTED!", "已逮捕一名飙车族！"},
            {"ALL SPEEDERS BUSTED!", "所有飙车族已全部抓获！"},
            {"REPLAY  TV TRACKSIDE  ", "回放  电视转播机位  "},
            {"REPLAY  HELI CAM  ", "回放  航拍机位  "},
            {"REPLAY  CHASE CAM  ", "回放  追尾机位  "},
            {"REPLAY  PAUSED  ", "回放  已暂停  "},
            {"Click Switch to Interior for Cockpit View", "点击「切换驾驶舱内饰」查看车内全景"},
            {"Class B Opening Cup", "B 级揭幕杯"},
            {"Scotland Highlands", "苏格兰高地"},
            {"German Countryside", "德意志田园乡道"},
            {"Pacific Coast Highway", "太平洋海岸公路"},
            {"Canadian Wilderness", "加拿大旷野森林"},
            {"French Alpine Highway", "法国阿尔卑斯山路"},
            {"English Manor & Bridges", "英格兰庄园古桥"},
            {"Alpine Winter Pass", "阿尔卑斯冰雪隘口"},
            {"Classic Rural Town (NFS3)", "经典田园小镇 (NFS3)"},
            {"Desert Canyon (NFS3)", "红岩荒漠峡谷 (NFS3)"},
            {"Neon Coastal City (NFS3)", "霓虹海滨都市 (NFS3)"},
            {"Mountain Switchbacks (NFS3)", "险峻山道发夹弯 (NFS3)"},
            {"Forest Backroads (NFS3)", "幽静林间乡道 (NFS3)"},
            {"Arid Gorge (NFS3)", "干旱深谷秘境 (NFS3)"},
            {"Underwater Tunnel (NFS3)", "玻璃海底隧道 (NFS3)"},
            {"Snowy Mountain Peak (NFS3)", "雪山险峰之巅 (NFS3)"},
            {"Urban Metropolis (NFS3)", "繁华不夜都市 (NFS3)"},
            {"Celtic Ruins", "凯尔特遗迹"},
            {"Landstrasse", "德意志乡道"},
            {"Dolphin Cove", "海豚湾海岸"},
            {"Kindiak Park", "金迪亚克公园"},
            {"Route Adonf", "阿尔卑斯公路"},
            {"Durham Road", "达勒姆庄园"},
            {"Snowy Ridge", "暴雪山脊"},
            {"Raceway 3", "极速赛场 3"},
            {"Raceway 2", "极速赛场 2"},
            {"Raceway", "极速赛场 1"},
            {"Hometown", "故乡小镇"},
            {"hometown", "故乡小镇"},
            {"Redrock Ridge", "红岩峡谷"},
            {"Atlantica", "亚特兰蒂斯"},
            {"Rocky Pass", "乱石险道"},
            {"Country Woods", "幽林乡道"},
            {"Lost Canyons", "失落峡谷"},
            {"Aquatica", "海底隧道"},
            {"The Summit", "冰峰之巅"},
            {"Empire City", "帝国都市"},
            // 拦截警车、冠军特别版与概念车全名必须排在普通车名之前，防止局部替换出中英缝合怪
            {"Pursuit Porsche 911 Turbo", "保时捷 911 拦截警车"},
            {"Pursuit Diablo SV", "兰博基尼 Diablo 拦截警车"},
            {"Pursuit Corvette", "科尔维特 拦截警车"},
            {"Pursuit Camaro", "科迈罗 拦截警车"},
            {"Pursuit BMW M5", "宝马 M5 拦截警车"},
            {"Pursuit La Niña", "拉尼娜 拦截警车"},
            {"Pursuit La Nina", "拉尼娜 拦截警车"},
            {"Bonus Chevrolet Camaro", "雪佛兰科迈罗 冠军特别版"},
            {"Bonus Porsche 911 Turbo", "保时捷 911 冠军特别版"},
            {"Bonus Porsche 911", "保时捷 911 冠军特别版"},
            {"Bonus Porsche", "保时捷 911 冠军特别版"},
            {"Phantom Prototype", "幽灵 概念超跑"},
            {"Knockout", "幽灵 概念超跑"},
            {"La Nina Prototype", "拉尼娜 概念超跑"},
            {"La Niña", "拉尼娜 概念超跑"},
            {"La Nina", "拉尼娜 概念超跑"},
            {"BMW Z3 Roadster 2.8", "宝马 Z3 2.8 敞篷跑车"},
            {"BMW Z3 Roadster", "宝马 Z3 2.8 敞篷跑车"},
            {"BMW Z3", "宝马 Z3 2.8 敞篷跑车"},
            {"Mercedes-Benz SLK 230", "奔驰 SLK 230"},
            {"Mercedes SLK 230", "奔驰 SLK 230"},
            {"Chevrolet Camaro Z28", "雪佛兰科迈罗 Z28"},
            {"Chevrolet Camaro", "雪佛兰科迈罗 Z28"},
            {"Chevrolet Corvette C5", "雪佛兰科尔维特 C5"},
            {"Chevrolet Corvette", "雪佛兰科尔维特 C5"},
            {"Pontiac Firebird T/A", "庞蒂亚克火鸟 T/A"},
            {"Pontiac Firebird", "庞蒂亚克火鸟 T/A"},
            {"Jaguar XKR Coupe", "捷豹 XKR 轿跑"},
            {"Jaguar XKR", "捷豹 XKR 轿跑"},
            {"BMW M5 (E39)", "宝马 M5 (E39)"},
            {"BMW M5", "宝马 M5 (E39)"},
            {"Porsche 911 Turbo (993)", "保时捷 911 Turbo"},
            {"Porsche 911 Turbo", "保时捷 911 Turbo"},
            {"Ferrari 550 Maranello", "法拉利 550 Maranello"},
            {"Lamborghini Diablo SV", "兰博基尼 Diablo SV"},
            {"Ferrari F50", "法拉利 F50"},
            {"Mercedes-Benz CLK-GTR", "奔驰 CLK-GTR"},
            {"Mercedes CLK-GTR", "奔驰 CLK-GTR"},
            {"McLaren F1 GTR", "迈凯伦 F1 GTR"},
        };
        for (auto const &rule : kSubRules) {
            if (out.find(rule.en) != std::string::npos) {
                out = ReplaceAll(std::move(out), rule.en, rule.zh);
            }
        }
        return out;
    }

    char const *ProjectGlyphSupplement() {
        return "抗锯齿°±·×—…→、。《》「」【】勤疑捕一三上下不与专且世业丢严个中串为主久之乐乘乡买乱事于云互亚亢交产亮人仅从他代以仪仰件任优会传伤伦估伸但位低体何余佛作你使例供依侧便保修俯倒值倾偏做停像允充先光克免入全公六兰共关其具典兼兽内再冒写军冠冰冲决况冷准凌减凑几凯凸凹出击刀分切列则创初删判利别到制刹刺刻前剔剪剿力功加动励勋勒包化匪匹区千升半华卑单卖南博占卡印危即厂厅历厉压原去参及友双反发取受变叠口古只叫叭可台右号各合同名后向否含启吸呈告命和品响售喇喷器囊四回园围固国图圆圈圣在地场均坏坐块坡垂型域基堂塔填境墙增士声壳处备复外多夜大天太央失头夹夺奇奏奔奖套好如姆始姿娜子字存孤学安完官定宝实家容宽宾密察寸对导封射将小少尔尝就尺尼尾局层居屏展属山岩岸峡峰峻嵌巅巡工左已市布帝带帧席常幅幕干平并幻幽广庄序库应底庞度座廓延建开异弃式引张弦弧弯弹强归当录形影彻往径待循微德徽心必志快念态性总恢悍悬情意戏成我或战截所手托扣扭扮批承技把抓投抖折护报抬拉拍拖拟拦择拼拿持挂指按挑挡挪捕损换据捷掌排掠探接控推掷提插揭援摄摆摇摸撞播操擎支收改放政故效敏敞散数整文斑斜断斯新方旋族旗无日旧旱时旷明易星映是显晋晕晚普景晰晴暂暗暴曲更替最月有朗朝期未末本术机杀杂权杆杜束条来杯板极构析林枝架柄染柔查栅标栏校样核格框桌档桥械检森椭概槽模横橙次欣欧款歌正此步死段殿母每比民气水永汉池汰沉没油沿法波注洋洲活流测浓海消涡涯液淘深混清渗渡渲游湃湾源滑滚满滤滨漂漆演漠漫澎激火灭灯灰灵点烁烈烟热焦然煌照熄爆爱片版牌牛物特状狂独猛献率玩环现玻珠理璃生用甩田由电画畅界留略疏白百的皇盏盖盘目直相省看真着瞬矩石码破础硬确碰碳示神离种科秒秘积称移程稳穹空突窗窜立站竞章端笛符第等策简算管箭箱篷类精系素紧累繁红纤约级纪纯纳纵纹线组绅细终经结绕绘绝统继绩绪续维绿缀缉缓编缘缝缩缸缺网罗罚罩置署美翻翼考者职联聚肉肌背胎胜胶能脆脊脏脱自至致舒航舰舱色艺节芒苏若英范荒荣荧获菜落蒂蓝蔽藏虹蛮血行衔街衡补表衰被裁裂装要覆见观规视览觉角解触言誉警计认让记许论设证评识词译试询详语误说请读调谷豚豪豹负贡败质购贯贴费资赌赏赖赛赢走起超越足跌跑距跟跨路跳踪身躲车轨转轮软轴轻载轿辆辉输辨边达过迈迎运近返进远违连迪迹追退送适逃选透逐通速造逮逸逻逼遇遍道遗遮避那邻部都配醒采里重野量金鉴针钉钮铜银铺销锁锐错锥锦键锯镂镇镜长门闪闭间阈防阳阴阵阶阻阿附降限院除险陷随隐隔隘障隧雅集雨雪零雷雾需霓青静非靠面音页顶项顺须顾顿预频题颜额风飙飞食饰馆首马驰驱驶驾验骤高鸟黄黑默齐齿！（），：；？";
    }
} // namespace OpenNFS::Loc
