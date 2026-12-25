#include <LibOpenNFS.h>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <iostream>
#endif
#ifdef __SWITCH__
#include <switch.h>
#include <unistd.h>
#include <iostream>
#endif

#include "Config.h"
#include "GameState/GameStateManager.h"
#include "GameState/IntroMovieState.h"
#include "GameState/MainMenuState.h"
#include "GameState/RaceLoadState.h"
#include "GameState/RaceState.h"
#include "GameState/TrackSelectionState.h"
#include "GameState/VehicleSelectionState.h"
#include "Renderer/Renderer.h"
#include "Util/Logger.h"
#include "UI/UIAssets.h"
#include "Audio/AudioOutput.h"
#include "Audio/MenuAudio.h"

using namespace std::filesystem;
using namespace OpenNFS;

#ifdef __APPLE__
namespace {
    void SetBundleWorkingDirectory() {
        uint32_t size = 0;
        _NSGetExecutablePath(nullptr, &size);
        std::vector<char> executable(size);
        if (_NSGetExecutablePath(executable.data(), &size) != 0)
            throw std::runtime_error("Cannot locate the application bundle");
        auto const contents = canonical(executable.data()).parent_path().parent_path();
        auto const resources = contents / "Resources";
        if (!exists(contents / "Info.plist") || !is_directory(resources / "shaders")) return;

        auto const home = std::getenv("HOME");
        if (!home) throw std::runtime_error("HOME is not set");
        path const data = path(home) / "Library/Application Support/OpenNFS";
        create_directories(data / "runtime");
        create_directories(data / "resources");
        // Refresh links after the app moves or updates; keep installed game data outside the bundle.
        auto link = [](path const &source, path const &destination) {
            if (is_symlink(destination)) {
                if (read_symlink(destination) == source) return;
                remove(destination);
            }
            if (!exists(destination)) create_directory_symlink(source, destination);
        };
        link(resources / "shaders", data / "shaders");
        for (auto const directory : {"asset", "misc", "ui"})
            link(resources / "resources" / directory, data / "resources" / directory);
        current_path(data / "runtime");
    }
}
#endif

class OpenNFSEngine {
  public:
    explicit OpenNFSEngine(std::shared_ptr<Logger> const &onfs_logger) : logger(onfs_logger) {
        if (Config::get().renameAssets) {
            OpenNFS::Utils::RenameAssetsToLowercase();
        }
        InitDirectories();
        installedNFS = OpenNFS::Utils::PopulateAssets();

        run();
    }

    void run() const {
        LOG(INFO) << "OpenNFS Version " << ONFS_VERSION;

        std::shared_ptr<GLFWwindow> const window{Renderer::InitOpenGL("OpenNFS v" + ONFS_VERSION)};

        {
            auto const uiAssets = UIAssets::Acquire();
            // Create game context shared between all states
            GameContext context{
                .window = window,
                .logger = logger,
                .installedNFS = installedNFS,
                .loadedAssets = {get_enum(Config::get().carTag), Config::get().car, get_enum(Config::get().trackTag), Config::get().track}};

            CHECK_F(context.loadedAssets.trackTag != NFSVersion::UNKNOWN, "Unknown track type!");
            context.classicMenu = Config::get().classicMenu;
            context.menuMusic = std::make_shared<MenuMusic>(RESOURCE_PATH, Config::get().audio.excludedMenuSongs);
            AudioOutput::SetEffectsVolume(Config::get().audio.effectsVolume);
            MenuAudio::Get().Initialise(RESOURCE_PATH);

            // Create and register game states
            GameStateManager stateManager;
            stateManager.RegisterState(GameState::IntroMovie, std::make_unique<IntroMovieState>(context));
            stateManager.RegisterState(GameState::MainMenu, std::make_unique<MainMenuState>(context));
            stateManager.RegisterState(GameState::Race, std::make_unique<RaceState>(context));
            stateManager.RegisterState(GameState::RaceLoad, std::make_unique<RaceLoadState>(context));
            stateManager.RegisterState(GameState::TrackSelection, std::make_unique<TrackSelectionState>(context));
            stateManager.RegisterState(GameState::VehicleSelection, std::make_unique<VehicleSelectionState>(context));

            // Start with intro movies on Switch when movies exist (press A/B/+ to skip to MainMenu)
            GameState initialState = Config::get().ui ? GameState::MainMenu : GameState::Race;
            if (initialState == GameState::MainMenu &&
                exists(path(RESOURCE_PATH) / "NFS_4/data/movies/nfstitle.mad")) {
                initialState = GameState::IntroMovie;
            }
#ifdef __SWITCH__
            {
                std::error_code ec;
                if (exists("sdmc:/switch/OpenNFS/autorace.txt", ec)) {
                    std::ifstream autoFile("sdmc:/switch/OpenNFS/autorace.txt");
                    std::string tok1, tok2;
                    if (autoFile >> tok1) {
                        if (tok1 == "mainmenu" || tok1 == "en_mainmenu") {
                            initialState = GameState::MainMenu;
                            context.menuPage = "mainMenu";
                            if (tok1 == "en_mainmenu") Config::get().display.chineseLanguage = false;
                        } else if (tok1 == "zh_mainmenu") {
                            initialState = GameState::MainMenu;
                            context.menuPage = "mainMenu";
                            Config::get().display.chineseLanguage = true;
                        } else if (tok1 == "zh_options") {
                            initialState = GameState::MainMenu;
                            context.menuPage = "settings";
                            Config::get().display.chineseLanguage = true;
                        } else if (tok1 == "zh_career") {
                            initialState = GameState::MainMenu;
                            context.menuPage = "career";
                            Config::get().display.chineseLanguage = true;
                        } else if (tok1 == "zh_showcase") {
                            initialState = GameState::MainMenu;
                            context.menuPage = "showcase";
                            Config::get().display.chineseLanguage = true;
                        } else if (tok1 == "zh_raceload" || tok1 == "en_raceload") {
                            initialState = GameState::RaceLoad;
                            Config::get().display.chineseLanguage = (tok1 == "zh_raceload");
                            Config::get().race.nRacers = 2;
                            Config::get().race.physicsModel = PhysicsModel::NFS4_PC;
                            if (autoFile >> tok2 && !tok2.empty()) {
                                context.loadedAssets.track = tok2;
                                Config::get().track = tok2;
                            }
                        } else if (tok1 == "glide3dfx") {
                            initialState = GameState::Race;
                            Config::get().display.chineseLanguage = false;
                            Config::get().display.glide3dfxMode = true;
                            Config::get().display.glideFogStyle = 1;
                            Config::get().display.showFps = true;
                            Config::get().race.nRacers = 2;
                            Config::get().race.trafficEnabled = true;
                            Config::get().race.physicsModel = PhysicsModel::NFS4_PC;
                            if (autoFile >> tok2 && !tok2.empty()) {
                                context.loadedAssets.track = tok2;
                                Config::get().track = tok2;
                            }
                        } else if (tok1 == "zh_pursuit") {
                            initialState = GameState::Race;
                            Config::get().display.chineseLanguage = true;
                            Config::get().display.glide3dfxMode = true;
                            Config::get().display.glideFogStyle = 1;
                            Config::get().display.showFps = true;
                            Config::get().race.nRacers = 2;
                            Config::get().race.hotPursuit = true;
                            Config::get().race.beTheCop = false;
                            Config::get().race.trafficEnabled = true;
                            Config::get().race.forceRoadblockDemo = true;
                            Config::get().race.forceChopperDemo = true;
                            Config::get().race.physicsModel = PhysicsModel::NFS4_PC;
                            if (autoFile >> tok2 && !tok2.empty()) {
                                context.loadedAssets.track = tok2;
                                Config::get().track = tok2;
                            }
                        } else if (tok1 == "modern3d" || tok1 == "modern3d_rain") {
                            initialState = GameState::Race;
                            Config::get().display.chineseLanguage = false;
                            Config::get().display.glide3dfxMode = false;
                            Config::get().display.glideFogStyle = 2; // HD Widescreen
                            Config::get().display.showFps = true;
                            Config::get().race.raceWeather = (tok1 == "modern3d_rain");
                            Config::get().race.raceNight = false;
                            Config::get().race.nRacers = 2;
                            Config::get().race.trafficEnabled = true;
                            Config::get().race.physicsModel = PhysicsModel::NFS4_PC;
                            if (autoFile >> tok2 && !tok2.empty()) {
                                context.loadedAssets.track = tok2;
                                Config::get().track = tok2;
                            }
                        } else if (tok1 == "glide3dfx_night_rain" || tok1 == "modern3d_night_rain") {
                            initialState = GameState::Race;
                            Config::get().display.chineseLanguage = true;
                            Config::get().display.glide3dfxMode = (tok1 == "glide3dfx_night_rain");
                            Config::get().display.glideFogStyle = (tok1 == "glide3dfx_night_rain") ? 1 : 2;
                            Config::get().display.analogHud = true;
                            Config::get().display.showFps = true;
                            Config::get().race.raceNight = true;
                            Config::get().race.raceWeather = true;
                            Config::get().race.nRacers = 2;
                            Config::get().race.trafficEnabled = true;
                            Config::get().race.physicsModel = PhysicsModel::NFS4_PC;
                            if (autoFile >> tok2 && !tok2.empty()) {
                                context.loadedAssets.track = tok2;
                                Config::get().track = tok2;
                            }
                        } else if (tok1 == "zh_pause" || tok1 == "zh_pause_gfx") {
                            initialState = GameState::Race;
                            Config::get().display.chineseLanguage = true;
                            Config::get().display.glide3dfxMode = true;
                            Config::get().display.glideFogStyle = 1;
                            Config::get().race.nRacers = 2;
                            Config::get().race.autoPauseDemo = (tok1 == "zh_pause_gfx") ? 2 : 1;
                            Config::get().race.physicsModel = PhysicsModel::NFS4_PC;
                            context.loadedAssets.track = "hills";
                            Config::get().track = "hills";
                        } else if (tok1 == "zh_replay") {
                            initialState = GameState::Race;
                            Config::get().display.chineseLanguage = true;
                            Config::get().display.glide3dfxMode = true;
                            Config::get().race.nRacers = 3;
                            Config::get().race.autoReplayDemo = true;
                            Config::get().race.physicsModel = PhysicsModel::NFS4_PC;
                            context.loadedAssets.track = "hometown";
                            Config::get().track = "hometown";
                        } else if (tok1 == "zh_night_analog") {
                            initialState = GameState::Race;
                            Config::get().display.chineseLanguage = true;
                            Config::get().display.glide3dfxMode = true;
                            Config::get().display.analogHud = true;
                            Config::get().display.showFps = true;
                            Config::get().race.raceNight = true;
                            Config::get().race.nRacers = 2;
                            Config::get().race.physicsModel = PhysicsModel::NFS4_PC;
                            context.loadedAssets.track = "hills";
                            Config::get().track = "hills";
                        } else if (tok1 == "intro") {
                            initialState = GameState::IntroMovie;
                            if (autoFile >> tok2 && !tok2.empty()) {
                                context.movieQueue = {tok2};
                            } else {
                                context.movieQueue = {"nfstitle.mad"};
                            }
                        } else if (tok1 == "showcase") {
                            initialState = GameState::MainMenu;
                            context.menuPage = "showcase";
                        } else if (tok1 == "career") {
                            initialState = GameState::MainMenu;
                            context.menuPage = "career";
                        } else if (tok1 == "settings") {
                            initialState = GameState::MainMenu;
                            context.menuPage = "settings";
                        } else if (tok1 == "carselect") {
                            initialState = GameState::VehicleSelection;
                        } else if (tok1 == "trackselect") {
                            initialState = GameState::TrackSelection;
                        } else if (tok1 == "mirror") {
                            initialState = GameState::Race;
                            Config::get().race.nRacers = 2;
                            Config::get().race.reverseTrack = true;
                            Config::get().race.mirroredTrack = true;
                            Config::get().race.trafficEnabled = true;
                            Config::get().race.physicsModel = PhysicsModel::NFS4_PC;
                            if (autoFile >> tok2 && !tok2.empty()) {
                                context.loadedAssets.track = tok2;
                                Config::get().track = tok2;
                            }
                        } else if (tok1 == "replay") {
                            initialState = GameState::Race;
                            Config::get().race.nRacers = 3;
                            Config::get().race.trafficEnabled = true;
                            Config::get().race.autoReplayDemo = true;
                            Config::get().race.physicsModel = PhysicsModel::NFS4_PC;
                            if (autoFile >> tok2 && !tok2.empty()) {
                                context.loadedAssets.track = tok2;
                                Config::get().track = tok2;
                            }
                        } else if (tok1 == "pinkslip") {
                            initialState = GameState::Race;
                            Config::get().race.isCareerRace = true;
                            Config::get().race.isHighStakes = true;
                            Config::get().race.careerEventId = "tier2_pinkslip";
                            Config::get().race.careerOpponentCar = "ccor";
                            Config::get().race.playerUpgradeLevel = 2;
                            Config::get().race.nRacers = 1;
                            Config::get().race.hotPursuit = false;
                            Config::get().race.physicsModel = PhysicsModel::NFS4_PC;
                            context.loadedAssets.car = "ccam";
                            context.loadedAssets.track = "hills";
                            Config::get().car = "ccam";
                            Config::get().track = "hills";
                        } else if (tok1 == "cop") {
                            initialState = GameState::Race;
                            Config::get().race.beTheCop = true;
                            Config::get().race.hotPursuit = false;
                            Config::get().race.trafficEnabled = true;
                            Config::get().race.forceChopperDemo = true;
                            Config::get().race.forceRoadblockDemo = true;
                            Config::get().race.physicsModel = PhysicsModel::NFS4_PC;
                            context.loadedAssets.car = "pcor";
                            Config::get().car = "pcor";
                            if (autoFile >> tok2 && !tok2.empty()) {
                                context.loadedAssets.track = tok2;
                                Config::get().track = tok2;
                            }
                        } else if (tok1 == "roadblock") {
                            initialState = GameState::Race;
                            Config::get().race.nRacers = 2;
                            Config::get().race.hotPursuit = true;
                            Config::get().race.beTheCop = false;
                            Config::get().race.trafficEnabled = true;
                            Config::get().race.forceRoadblockDemo = true;
                            Config::get().race.forceChopperDemo = true;
                            Config::get().race.physicsModel = PhysicsModel::NFS4_PC;
                            if (autoFile >> tok2 && !tok2.empty()) {
                                context.loadedAssets.track = tok2;
                                Config::get().track = tok2;
                            }
                        } else if (tok1 == "traffic") {
                            initialState = GameState::Race;
                            Config::get().race.nRacers = 2;
                            Config::get().race.hotPursuit = false;
                            Config::get().race.beTheCop = false;
                            Config::get().race.trafficEnabled = true;
                            Config::get().race.physicsModel = PhysicsModel::NFS4_PC;
                            if (autoFile >> tok2 && !tok2.empty()) {
                                context.loadedAssets.track = tok2;
                                Config::get().track = tok2;
                            }
                        } else if (tok1 == "pursuit") {
                            initialState = GameState::Race;
                            Config::get().race.nRacers = 2;
                            Config::get().race.hotPursuit = true;
                            Config::get().race.physicsModel = PhysicsModel::NFS4_PC;
                            if (autoFile >> tok2 && !tok2.empty()) {
                                context.loadedAssets.track = tok2;
                                Config::get().track = tok2;
                            }
                        } else if (tok1 == "damage") {
                            initialState = GameState::Race;
                            Config::get().race.nRacers = 2;
                            Config::get().race.hotPursuit = true;
                            Config::get().race.playerInitialDamage = 0.88f;
                            Config::get().race.physicsModel = PhysicsModel::NFS4_PC;
                            if (autoFile >> tok2 && !tok2.empty()) {
                                context.loadedAssets.track = tok2;
                                Config::get().track = tok2;
                            }
                        } else {
                            initialState = GameState::Race;
                            Config::get().race.nRacers = 2;
                            Config::get().race.physicsModel = PhysicsModel::NFS4_PC;
                            context.loadedAssets.track = tok1;
                            Config::get().track = tok1;
                        }
                    }
                    LOG(INFO) << "[Switch] autorace.txt detected: mode=" << tok1
                              << " track=" << context.loadedAssets.track
                              << " pursuit=" << Config::get().race.hotPursuit
                              << " upg=" << Config::get().race.playerUpgradeLevel;
                }
            }
#endif
            stateManager.TransitionTo(initialState);

            // Main game loop
            double lastTime = glfwGetTime();
            std::string lastMusicError;
            float preferencesSeconds = 0;

            while (!stateManager.ShouldExit() && !glfwWindowShouldClose(window.get())) {
                // Calculate delta time
                double const currentTime = glfwGetTime();
                auto const deltaTime = static_cast<float>(currentTime - lastTime);
                lastTime = currentTime;

                Renderer::NewFrame();

                // Update current state
                stateManager.Update(deltaTime);
                auto const state = stateManager.GetCurrentState();
                if (state == GameState::VehicleSelection || (state == GameState::MainMenu && context.menuPage == "career")) {
                    context.menuMusic->SetContext(MenuMusicContext::Garage);
                } else if (state == GameState::MainMenu && context.menuPage == "showcase") {
                    context.menuMusic->SetContext(MenuMusicContext::Showcase);
                } else {
                    context.menuMusic->SetContext(MenuMusicContext::Main);
                }
                context.menuMusic->Update(state == GameState::MainMenu || state == GameState::VehicleSelection ||
                                          state == GameState::TrackSelection, Config::get().audio.musicVolume <= 0,
                                          static_cast<float>(Config::get().audio.musicVolume));
                if (context.menuMusic->Error() != lastMusicError) {
                    lastMusicError = context.menuMusic->Error();
                    if (!lastMusicError.empty()) LOG(WARNING) << "Menu music: " << lastMusicError;
                }

                Renderer::EndFrame();

                // One shared save path also covers changes from pause/debug UI.
                // Polling is cheap: unchanged snapshots never touch the filesystem.
                if (ImGui::GetIO().WantSaveIniSettings) {
                    Config::get().debugWindowLayout = ImGui::SaveIniSettingsToMemory();
                    ImGui::GetIO().WantSaveIniSettings = false;
                }
                preferencesSeconds += deltaTime;
                if (preferencesSeconds >= .5f) {
                    Config::get().SavePreferences();
                    preferencesSeconds = 0;
                }

                // Swap buffers
                glfwSwapBuffers(window.get());
                glfwPollEvents();
            }
            LOG(INFO) << "Exiting OpenNFS";
            MenuAudio::Get().Shutdown();
            Config::get().debugWindowLayout = ImGui::SaveIniSettingsToMemory();
            Config::get().SavePreferences();

        } // Destroy states and shared UI assets while the GL context is current.

        Renderer::Shutdown();
    }

  private:
    std::shared_ptr<Logger> logger;
    std::vector<NfsAssetList> installedNFS{};

    static void InitDirectories() {
        std::error_code ec;
        if (!(exists(OpenNFS::CAR_PATH, ec))) {
            create_directories(OpenNFS::CAR_PATH, ec);
        }
        if (!(exists(OpenNFS::TRACK_PATH, ec))) {
            create_directories(OpenNFS::TRACK_PATH, ec);
        }
    }
};

#ifdef __SWITCH__
namespace {
    bool g_romfsMounted = false;

    void SwitchDebugPrint(char const *msg) {
        if (!msg) return;
        std::size_t len = std::strlen(msg);
        svcOutputDebugString(msg, len);
        std::fprintf(stderr, "%s", msg);
        std::fflush(stderr);
    }

    void SetSwitchWorkingDirectory(int argc, char **argv) {
        SwitchDebugPrint("[OpenNFS-NX] main() entered\n");
        std::error_code ec;
        // 1. 优先挂载一体式 NSP 内置 RomFS（零外部 SD 卡散文件依赖）
        Result const rcRomfs = romfsInit();
        if (R_SUCCEEDED(rcRomfs)) {
            g_romfsMounted = true;
        }
        // 2. 独立确保可写存档/配置/日志目录存在（绝不往只读 romfs:/ 写盘）
        create_directories("sdmc:/switch/OpenNFS", ec);

        path base = "sdmc:/switch/OpenNFS";
        bool usingRomfs = false;
        if (g_romfsMounted && exists("romfs:/shaders/ShaderPreamble.h", ec) &&
            exists("romfs:/resources/NFS_4/data/tracks", ec)) {
            base = "romfs:";
            usingRomfs = true;
        } else if (argc > 0 && argv && argv[0] && argv[0][0] != '\0') {
            std::string argMsg = std::string("[OpenNFS-NX] argv[0]=") + argv[0] + "\n";
            SwitchDebugPrint(argMsg.c_str());
            path candidate = path(argv[0]).parent_path();
            if (exists(candidate / "shaders/ShaderPreamble.h", ec)) {
                base = candidate;
            }
        }
        if (!usingRomfs) {
            create_directories(base / "runtime", ec);
            create_directories(base / "resources", ec);
        }
        std::string const runtimeDir = usingRomfs ? std::string("romfs:/runtime") : (base / "runtime").string();
        int const rc = chdir(runtimeDir.c_str());
        std::string msg = "[OpenNFS-NX] mode=" + std::string(usingRomfs ? "NSP-RomFS" : "SD-NRO") +
                          " chdir(" + runtimeDir + ") rc=" + std::to_string(rc) +
                          " shaders=" + (exists("../shaders/ShaderPreamble.h", ec) ? "OK" : "MISSING") +
                          " nfs4=" + (exists("../resources/NFS_4/data/tracks", ec) ? "OK" : "MISSING") + "\n";
        SwitchDebugPrint(msg.c_str());
    }

    void ShutdownSwitchStorage() {
        g3::switch_log::CloseLogFile();
        if (g_romfsMounted) {
            romfsExit();
            g_romfsMounted = false;
        }
    }
} // namespace
#endif

int main(int const argc, char **argv) {
#ifdef __SWITCH__
    try {
        SetSwitchWorkingDirectory(argc, argv);
    } catch (std::exception const &error) {
        std::fprintf(stderr, "[Switch] Failed to set working directory: %s\n", error.what());
        return EXIT_FAILURE;
    }
#endif
#ifdef __APPLE__
    try {
        SetBundleWorkingDirectory();
    } catch (std::exception const &error) {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
#endif
    // Init the logger first, as used everywhere in ONFS
    auto const logger{std::make_shared<Logger>()};
    Config::get().LoadPreferences();
    LOG(INFO) << "[Language] SystemChinese=" << (Config::DetectSystemChinese() ? "true" : "false")
              << " ManualOverride=" << (Config::get().display.languageManualOverride ? "true" : "false")
              << " Active=" << (Config::get().display.chineseLanguage ? "ZH" : "EN");
    Config::get().InitFromCommandLine(argc, argv);

    // Pass through our g3log streams as callbacks to LibOpenNFS. This looks strange, but we define a lambda that
    // returns a std::function (the callback itself) to avoid duplicating broadly identical declarations for each log
    // level
    auto makeLogCallback{[=](auto &g3LogLevel) -> std::function<void(char const *, int, char const *, std::string)> {
        return [g3LogLevel](char const *file, int const line, char const *func, std::string const &logMessage) {
            LogCapture(file, line, func, g3LogLevel).stream() << logMessage;
        };
    }};

    // Map G3log levels to LibOpenNFS levels
    LibOpenNFS::RegisterLogCallback(LibOpenNFS::LogLevel::INFO, makeLogCallback(INFO));
    LibOpenNFS::RegisterLogCallback(LibOpenNFS::LogLevel::WARNING, makeLogCallback(WARNING));
    LibOpenNFS::RegisterLogCallback(LibOpenNFS::LogLevel::DEBUG, makeLogCallback(DEBUG));

    try {
        OpenNFSEngine game(logger);
    } catch (std::runtime_error const &e) {
        LOG(WARNING) << e.what();
#ifdef __SWITCH__
        ShutdownSwitchStorage();
#endif
        return EXIT_FAILURE;
    }
#ifdef __SWITCH__
    ShutdownSwitchStorage();
#endif

    return EXIT_SUCCESS;
}
