#include "MainMenuState.h"
#include "../Career/CareerManager.h"
#include "../Physics/PhysicsCompatibility.h"
#include "../Loaders/CarLoader.h"
#include <algorithm>
#include <utility>
#include "../Menu/MenuCatalog.h"
#include "../Menu/RaceResultsPage.h"
#include "../Race/VehicleSelection.h"
#include "../UI/UIShape.h"
#include "../Audio/AudioOutput.h"
#include "../Audio/MenuAudio.h"
#include "../Scene/NFS4TrackIdentity.h"
#include "../Util/Localization.h"
#include <Shared/Audio/EaSoundBank.h>
#include <cmath>
#include <filesystem>
#include <format>

namespace OpenNFS {
    namespace {
        struct ShowcaseCarEntry {
            char const *id;
            char const *name;
            char const *brandArt;
            char const *specs[5];
        };

        constexpr ShowcaseCarEntry kShowcaseCars[] = {
            {"bz3r", "BMW Z3 Roadster 2.8", "bmw",
             {"CLASS B  |  2.8L Inline-6 DOHC  |  193 HP",
              "0-100 km/h: 6.7 sec   Top Speed: 225 km/h",
              "Drivetrain: Front-Engine RWD  |  5-Speed Manual",
              "Curb Weight: 1,280 kg  |  Roadster Chassis",
              "High Stakes Career Starter Car  ($28,000)"}},
            {"mslk", "Mercedes-Benz SLK 230", "merc",
             {"CLASS B  |  2.3L Supercharged I4  |  193 HP",
              "0-100 km/h: 7.1 sec   Top Speed: 231 km/h",
              "Drivetrain: Front-Engine RWD  |  Kompressor",
              "Retractable Steel Vario-Roof Convertible",
              "Balanced Class B Grand Tourer  ($33,000)"}},
            {"ccam", "Chevrolet Camaro Z28", "chev",
             {"CLASS A  |  5.7L LS1 V8  |  305 HP",
              "0-100 km/h: 5.3 sec   Top Speed: 257 km/h",
              "Drivetrain: Front-Engine RWD  |  6-Speed Manual",
              "American V8 Muscle & High Torque Acceleration",
              "Class A Street Icon  ($42,000)"}},
            {"pfir", "Pontiac Firebird T/A", "pont",
             {"CLASS A  |  5.7L Ram Air V8  |  320 HP",
              "0-100 km/h: 5.1 sec   Top Speed: 262 km/h",
              "Drivetrain: Front-Engine RWD  |  WS6 Package",
              "Ram Air Induction & Aggressive Aerodynamics",
              "Class A Muscle Challenger  ($44,000)"}},
            {"jxkr", "Jaguar XKR Coupe", "jagu",
             {"CLASS A  |  4.0L Supercharged V8  |  370 HP",
              "0-100 km/h: 5.2 sec   Top Speed: 250 km/h",
              "Drivetrain: Front-Engine RWD  |  CATS Suspension",
              "British Luxury Grand Tourer with V8 Thrust",
              "Class A Refinement  ($65,000)"}},
            {"ccor", "Chevrolet Corvette C5", "chev",
             {"CLASS A  |  5.7L LS1 V8  |  345 HP",
              "0-100 km/h: 4.8 sec   Top Speed: 277 km/h",
              "Drivetrain: Front-Engine RWD  |  Transaxle",
              "50/50 Weight Distribution & Hydroformed Frame",
              "High Stakes Cover Star  ($72,000)"}},
            {"bmw5", "BMW M5 (E39)", "bmw",
             {"CLASS AA  |  4.9L S62 V8  |  400 HP",
              "0-100 km/h: 4.9 sec   Top Speed: 250+ km/h",
              "Drivetrain: Front-Engine RWD  |  6-Speed Getrag",
              "Ultimate Four-Door Executive Sports Sedan",
              "Class AA Precision Machine  ($92,000)"}},
            {"p911", "Porsche 911 Turbo (993)", "pors",
             {"CLASS AA  |  3.6L Twin-Turbo Flat-6  |  408 HP",
              "0-100 km/h: 4.3 sec   Top Speed: 290 km/h",
              "Drivetrain: Rear-Engine AWD  |  6-Speed Manual",
              "Air-Cooled Legend with All-Wheel Traction",
              "Class AA Autobahn Weapon  ($135,000)"}},
            {"fm50", "Ferrari 550 Maranello", "ferr",
             {"CLASS AA  |  5.5L Naturally Aspirated V12  |  485 HP",
              "0-100 km/h: 4.3 sec   Top Speed: 320 km/h",
              "Drivetrain: Front-Engine RWD  |  6-Speed Gated",
              "Pininfarina Grand Tourer & V12 Symphony",
              "Class AA Maranello Flagship  ($195,000)"}},
            {"ldia", "Lamborghini Diablo SV", "lamb",
             {"CLASS AA  |  5.7L DOHC V12  |  530 HP",
              "0-100 km/h: 3.9 sec   Top Speed: 330 km/h",
              "Drivetrain: Mid-Engine RWD  |  5-Speed Manual",
              "Scissor Doors & Raw Sant'Agata Super Veloce",
              "Class AA Exotic Monster  ($230,000)"}},
            {"ff50", "Ferrari F50", "ferr",
             {"CLASS AA  |  4.7L F1-Derived V12  |  513 HP",
              "0-100 km/h: 3.7 sec   Top Speed: 325 km/h",
              "Drivetrain: Mid-Engine RWD  |  Carbon Monocoque",
              "Formula 1 Engine Bolted Straight to Chassis",
              "Class AA Collector Hypercar  ($320,000)"}},
            {"mclk", "Mercedes-Benz CLK-GTR", "merc",
             {"CLASS AAA  |  6.9L AMG V12  |  612 HP",
              "0-100 km/h: 3.4 sec   Top Speed: 344 km/h",
              "Drivetrain: Mid-Engine RWD  |  FIA GT1 Homologation",
              "Extreme Downforce & Race-Bred Carbon Body",
              "Class AAA Apex Predator  ($550,000)"}},
            {"mcf1", "McLaren F1 GTR", "mcla",
             {"CLASS AAA  |  6.1L BMW S70/2 V12  |  627 HP",
              "0-100 km/h: 3.2 sec   Top Speed: 372 km/h",
              "Drivetrain: Mid-Engine RWD  |  Central Driving Seat",
              "Gold-Foil Engine Bay & Le Mans Winning Heritage",
              "Class AAA Crown Jewel  ($680,000)"}},
        };

        struct ShowcaseTrackEntry {
            int origIdx;
            char const *id;
            char const *name;
            char const *region;
        };

        constexpr ShowcaseTrackEntry kShowcaseTracks[] = {
            {0, "hills", "Celtic Ruins", "Scotland Highlands"},
            {1, "germany", "Landstrasse", "German Countryside"},
            {2, "coastal", "Dolphin Cove", "Pacific Coast Highway"},
            {3, "park", "Kindiak Park", "Canadian Wilderness"},
            {4, "france", "Route Adonf", "French Alpine Highway"},
            {5, "uk", "Durham Road", "English Manor & Bridges"},
            {6, "snowy", "Snowy Ridge", "Alpine Winter Pass"},
            {10, "hometown", "Hometown", "Classic Rural Town (NFS3)"},
            {11, "redrock", "Redrock Ridge", "Desert Canyon (NFS3)"},
            {12, "atlantic", "Atlantica", "Neon Coastal City (NFS3)"},
            {13, "rockypas", "Rocky Pass", "Mountain Switchbacks (NFS3)"},
            {14, "country", "Country Woods", "Forest Backroads (NFS3)"},
            {15, "lostcany", "Lost Canyons", "Arid Gorge (NFS3)"},
            {16, "aquatica", "Aquatica", "Underwater Tunnel (NFS3)"},
            {17, "summit", "The Summit", "Snowy Mountain Peak (NFS3)"},
            {18, "empire", "Empire City", "Urban Metropolis (NFS3)"},
        };

        struct ShowcaseMovieEntry {
            char const *file;
            char const *title;
            char const *desc;
        };

        constexpr ShowcaseMovieEntry kShowcaseMovies[] = {
            {"nfstitle.mad", "High Stakes Intro Movie", "Original 1999 Need for Speed: High Stakes Opening CG (320x240, Stereo ADPCM)"},
            {"eatumble.mad", "Electronic Arts Logo", "Classic 1999 EA Games Animated Intro Sequence"},
            {"demoav1.mad", "High Stakes Demo Reel 1", "Original 1999 Attract-Mode Gameplay & Action Showcase #1"},
            {"demoav2.mad", "High Stakes Demo Reel 2", "Original 1999 Attract-Mode Gameplay & Action Showcase #2"},
            {"demoav3.mad", "High Stakes Demo Reel 3", "Original 1999 Attract-Mode Gameplay & Action Showcase #3"},
        };
    } // namespace
    std::shared_ptr<Car> GameContext::LoadMenuCar() {
        auto const key = std::string(magic_enum::enum_name(loadedAssets.carTag)) + "/" + loadedAssets.car;
        if (!menuCar || menuCarKey != key) {
            auto found = std::find_if(recentMenuCars.begin(), recentMenuCars.end(),
                                      [&](auto const &entry) { return entry.first == key; });
            auto car = found == recentMenuCars.end() ? CarLoader::LoadCar(loadedAssets.carTag, loadedAssets.car) : found->second;
            if (found != recentMenuCars.end()) recentMenuCars.erase(found);
            recentMenuCars.emplace_front(key, car);
            constexpr size_t maxCachedMenuCars = 4;
            if (recentMenuCars.size() > maxCachedMenuCars) recentMenuCars.pop_back();
            menuCar = std::move(car);
            menuCarKey = key;
        }
        auto const &colours = menuCar->assetData.metadata.colours;
        if (!colours.empty()) {
            loadedAssets.colour = std::clamp(loadedAssets.colour, 0, static_cast<int>(colours.size()) - 1);
            menuCar->SetColour(colours[loadedAssets.colour]);
        } else loadedAssets.colour = -1;
        return menuCar;
    }
    MainMenuState::MainMenuState(GameContext &context) : m_context(context), m_inputManager(context.window) {}

    void MainMenuState::OnEnter() {
        glfwSetWindowUserPointer(m_context.window.get(), &m_inputManager);
        m_nextState = GameState::MainMenu;
        m_pendingPage.clear();
        m_callbacks = {
            {"onPlay", [this] {
                Config::get().race.isCareerRace = false;
                Config::get().race.isHighStakes = false;
                Config::get().race.playerUpgradeLevel = 0;
                Config::get().race.playerInitialDamage = 0.f;
                m_pendingPage = "mainMenu";
            }},
            {"onCareer", [this] {
                m_previewDealerCar = false;
                m_pendingPage = "career";
            }},
            {"onShowcase", [this] {
                m_pendingPage = "showcase";
            }},
            {"onShowcaseCategory", [this] {
                m_scCategory = m_uiManager->GetSelection("scCategory");
                m_scItemIdx = 0;
                m_scViewMode = 0;
                m_scSlideIdx = 0;
                RefreshShowcasePage(true);
            }},
            {"onShowcaseItem", [this] {
                m_scItemIdx = m_uiManager->GetSelection("scItem");
                m_scSlideIdx = 0;
                RefreshShowcasePage(true);
            }},
            {"onShowcaseViewMode", [this] {
                if (m_scCategory == 0 || m_scCategory == 1) {
                    m_scViewMode = 1 - m_scViewMode;
                    m_scSlideIdx = 0;
                    RefreshShowcasePage(false);
                }
            }},
            {"onShowcaseNextSlide", [this] {
                if (m_scCategory == 0) {
                    int const count = m_scViewMode == 0 ? 6 : 5;
                    m_scSlideIdx = (m_scSlideIdx + 1) % count;
                    RefreshShowcasePage(false);
                } else if (m_scCategory == 1) {
                    m_scItemIdx = (m_scItemIdx + 1) % static_cast<int>(std::size(kShowcaseTracks));
                    RefreshShowcasePage(true);
                } else {
                    m_scItemIdx = (m_scItemIdx + 1) % static_cast<int>(std::size(kShowcaseMovies));
                    RefreshShowcasePage(false);
                }
            }},
            {"onShowcaseVoice", [this] {
                if (m_scCategory == 2) {
                    int const idx = std::clamp(m_scItemIdx, 0, static_cast<int>(std::size(kShowcaseMovies)) - 1);
                    StopShowcaseMedia();
                    m_context.movieQueue = {kShowcaseMovies[idx].file};
                    m_nextState = GameState::IntroMovie;
                } else {
                    RefreshShowcasePage(true);
                }
            }},
            {"onShowcaseCinema", [this] {
                StopShowcaseMedia();
                m_context.movieQueue = {"eatumble.mad", "nfstitle.mad"};
                m_nextState = GameState::IntroMovie;
            }},
            {"onCareerEvent", [this] {
                m_careerEventIdx = m_uiManager->GetSelection("careerEvent");
                m_previewDealerCar = false;
                RefreshCareerPage();
            }},
            {"onCareerGarage", [this] {
                auto &career = CareerManager::Get();
                career.SelectGarageIndex(m_uiManager->GetSelection("careerGarageCar"));
                m_previewDealerCar = false;
                m_careerFeedback = "Selected car from your garage.";
                RefreshCareerPage();
                SyncCareerShowroom();
            }},
            {"onCareerUpgrade", [this] {
                auto &career = CareerManager::Get();
                if (career.UpgradeSelectedCar(m_careerFeedback)) MenuAudio::Get().PlayPurchase();
                else MenuAudio::Get().PlayError();
                m_previewDealerCar = false;
                RefreshCareerPage();
            }},
            {"onCareerRepair", [this] {
                auto &career = CareerManager::Get();
                if (career.RepairSelectedCar(m_careerFeedback)) MenuAudio::Get().PlayPurchase();
                else MenuAudio::Get().PlayError();
                m_previewDealerCar = false;
                RefreshCareerPage();
                SyncCareerShowroom();
            }},
            {"onCareerPaint", [this] {
                auto &career = CareerManager::Get();
                int colours = 8;
                if (m_context.menuCar && !m_context.menuCar->assetData.metadata.colours.empty()) {
                    colours = static_cast<int>(m_context.menuCar->assetData.metadata.colours.size());
                }
                career.CycleSelectedCarPaint(colours, m_careerFeedback);
                MenuAudio::Get().PlayPurchase();
                m_previewDealerCar = false;
                RefreshCareerPage();
                SyncCareerShowroom();
            }},
            {"onCareerSell", [this] {
                auto &career = CareerManager::Get();
                if (career.SellSelectedCar(m_careerFeedback)) MenuAudio::Get().PlayPurchase();
                else MenuAudio::Get().PlayError();
                m_previewDealerCar = false;
                RefreshCareerPage();
                SyncCareerShowroom();
            }},
            {"onCareerDealer", [this] {
                m_careerDealerIdx = m_uiManager->GetSelection("careerDealerCar");
                m_previewDealerCar = true;
                RefreshCareerPage();
                SyncCareerShowroom();
            }},
            {"onCareerBuy", [this] {
                auto &career = CareerManager::Get();
                auto const &catalog = career.Catalog();
                if (m_careerDealerIdx >= 0 && m_careerDealerIdx < static_cast<int>(catalog.size())) {
                    if (career.BuyCar(catalog[m_careerDealerIdx].id, m_careerFeedback)) {
                        MenuAudio::Get().PlayPurchase();
                        m_previewDealerCar = false;
                    } else {
                        MenuAudio::Get().PlayError();
                    }
                    RefreshCareerPage();
                    SyncCareerShowroom();
                }
            }},
            {"onCareerStart", [this] {
                auto &career = CareerManager::Get();
                auto const &events = career.Events();
                if (m_careerEventIdx < 0 || m_careerEventIdx >= static_cast<int>(events.size())) return;
                auto const &ev = events[m_careerEventIdx];
                if (!career.BeginEvent(ev.id, m_careerFeedback)) {
                    MenuAudio::Get().PlayError();
                    RefreshCareerPage();
                    return;
                }
                auto const &owned = career.SelectedCar();
                m_context.loadedAssets.carTag = NFSVersion::NFS_4;
                m_context.loadedAssets.car = owned.carId;
                m_context.loadedAssets.colour = owned.colourIndex;
                m_context.loadedAssets.trackTag = NFSVersion::NFS_4;
                m_context.loadedAssets.track = career.CurrentTrackForEvent(ev);
                m_context.hotPursuit = ev.hotPursuit;
                auto &race = Config::get().race;
                race.isCareerRace = true;
                race.isHighStakes = ev.isHighStakes;
                race.beTheCop = false;
                race.reverseTrack = false;
                race.mirroredTrack = false;
                race.careerEventId = ev.id;
                race.careerOpponentCar = ev.stakeCarId;
                race.careerLaps = ev.laps;
                race.nRacers = static_cast<std::uint32_t>(career.CurrentOpponentsForEvent(ev));
                race.hotPursuit = ev.hotPursuit;
                race.raceNight = ev.night;
                race.raceWeather = ev.weather;
                race.playerUpgradeLevel = owned.upgradeLevel;
                race.playerInitialDamage = owned.damage;
                race.preferOriginalPhysics = true;
                race.physicsModel = PhysicsModel::NFS4_PC;
                m_nextState = GameState::RaceLoad;
            }},
            {"onRaceAgain", [this] { m_nextState = GameState::RaceLoad; }},
            {"onRaceMode", [this] {
                int const mode = m_uiManager->GetSelection("raceMode");
                m_context.hotPursuit = (mode == 1);
                Config::get().race.hotPursuit = (mode == 1);
                Config::get().race.beTheCop = (mode == 2);
                if (mode == 2 && m_context.loadedAssets.carTag == NFSVersion::NFS_4) {
                    // 扮演警察模式自动切为原版警车（若玩家当前不是警车）
                    auto const &c = m_context.loadedAssets.car;
                    bool const isCopCar = (c == "pcor" || c == "pp91" || c == "pdia" || c == "pbmw" || c == "pcam" || c == "peln");
                    if (!isCopCar) {
                        m_context.loadedAssets.car = "pcor";
                        Config::get().car = "pcor";
                        m_showroom = std::make_shared<VehicleSelection>(m_context.window, m_context.installedNFS, m_context.LoadMenuCar(), true);
                        glfwSetWindowUserPointer(m_context.window.get(), &m_inputManager);
                    }
                }
                RefreshSummary();
            }},
            {"onTraffic", [this] {
                Config::get().race.trafficEnabled = (m_uiManager->GetSelection("traffic") == 1);
                Config::get().SavePreferences();
            }},
            {"onDamage", [this] {
                Config::get().race.damageEnabled = (m_uiManager->GetSelection("damageEnabled") == 1);
                Config::get().SavePreferences();
            }},
            {"onDirection", [this] {
                Config::get().race.reverseTrack = (m_uiManager->GetSelection("direction") == 1);
            }},
            {"onMirror", [this] {
                Config::get().race.mirroredTrack = (m_uiManager->GetSelection("mirror") == 1);
            }},
            {"onTuneBrake", [this] {
                auto &r = Config::get().race;
                r.tuneBrakeBalance = m_uiManager->GetValue("tuneBrake");
                m_uiManager->SetText("tuningSummary", std::format(
                    "Brake: {}%F  |  Gears: {}%  |  Downforce: {}%  |  Suspension: {}%  |  FOV: {} deg",
                    int(std::lround(r.tuneBrakeBalance * 100.f)), int(std::lround(r.tuneGearRatio * 100.f)),
                    int(std::lround(r.tuneDownforce * 100.f)), int(std::lround(r.tuneSuspension * 100.f)),
                    int(std::lround(Config::get().display.cameraFov))));
            }},
            {"onTuneGear", [this] {
                auto &r = Config::get().race;
                r.tuneGearRatio = m_uiManager->GetValue("tuneGear");
                m_uiManager->SetText("tuningSummary", std::format(
                    "Brake: {}%F  |  Gears: {}%  |  Downforce: {}%  |  Suspension: {}%  |  FOV: {} deg",
                    int(std::lround(r.tuneBrakeBalance * 100.f)), int(std::lround(r.tuneGearRatio * 100.f)),
                    int(std::lround(r.tuneDownforce * 100.f)), int(std::lround(r.tuneSuspension * 100.f)),
                    int(std::lround(Config::get().display.cameraFov))));
            }},
            {"onTuneDownforce", [this] {
                auto &r = Config::get().race;
                r.tuneDownforce = m_uiManager->GetValue("tuneDownforce");
                m_uiManager->SetText("tuningSummary", std::format(
                    "Brake: {}%F  |  Gears: {}%  |  Downforce: {}%  |  Suspension: {}%  |  FOV: {} deg",
                    int(std::lround(r.tuneBrakeBalance * 100.f)), int(std::lround(r.tuneGearRatio * 100.f)),
                    int(std::lround(r.tuneDownforce * 100.f)), int(std::lround(r.tuneSuspension * 100.f)),
                    int(std::lround(Config::get().display.cameraFov))));
            }},
            {"onTuneSuspension", [this] {
                auto &r = Config::get().race;
                r.tuneSuspension = m_uiManager->GetValue("tuneSuspension");
                m_uiManager->SetText("tuningSummary", std::format(
                    "Brake: {}%F  |  Gears: {}%  |  Downforce: {}%  |  Suspension: {}%  |  FOV: {} deg",
                    int(std::lround(r.tuneBrakeBalance * 100.f)), int(std::lround(r.tuneGearRatio * 100.f)),
                    int(std::lround(r.tuneDownforce * 100.f)), int(std::lround(r.tuneSuspension * 100.f)),
                    int(std::lround(Config::get().display.cameraFov))));
            }},
            {"onLanguage", [this] {
                Config::get().SetChineseLanguage(m_uiManager->GetSelection("language") == 1);
                RefreshSummary();
            }},
            {"onToggleLanguage", [this] {
                Config::get().SetChineseLanguage(!Config::get().display.chineseLanguage);
                RefreshSummary();
            }},
            {"onRenderMode", [this] {
                Config::get().display.glide3dfxMode = (m_uiManager->GetSelection("renderMode") == 0);
                Config::get().SavePreferences();
            }},
            {"onAntiAliasing", [this] {
                Config::get().display.antiAliasing = std::clamp(m_uiManager->GetSelection("antiAliasing"), 0, 2);
                Config::get().SavePreferences();
            }},
            {"onGlideFog", [this] {
                Config::get().display.glideFogStyle = std::clamp(m_uiManager->GetSelection("glideFog"), 0, 3);
                Config::get().SavePreferences();
            }},
            {"onGlideDither", [this] {
                Config::get().display.glideDither = (m_uiManager->GetSelection("glideDither") == 1);
                Config::get().SavePreferences();
            }},
            {"onShowFps", [this] {
                Config::get().display.showFps = (m_uiManager->GetSelection("showFps") == 1);
                Config::get().SavePreferences();
            }},
            {"onCameraFov", [this] {
                auto &cfg = Config::get();
                cfg.display.cameraFov = std::clamp(55.f + m_uiManager->GetValue("cameraFov") * 35.f, 55.f, 90.f);
                cfg.fov = cfg.display.cameraFov;
                cfg.SavePreferences();
                auto const &r = cfg.race;
                m_uiManager->SetText("tuningSummary", std::format(
                    "Brake: {}%F  |  Gears: {}%  |  Downforce: {}%  |  Suspension: {}%  |  FOV: {} deg",
                    int(std::lround(r.tuneBrakeBalance * 100.f)), int(std::lround(r.tuneGearRatio * 100.f)),
                    int(std::lround(r.tuneDownforce * 100.f)), int(std::lround(r.tuneSuspension * 100.f)),
                    int(std::lround(cfg.display.cameraFov))));
            }},
            {"onQuickRace", [this] { m_pendingPage = "raceSetup"; }},
            {"onOnePlayer", [this] { m_pendingPage = "raceSetup"; }},
            {"onMultiplayer", [this] { m_pendingPage = "multiplayer"; }},
            {"onTheme", [this] {
                m_context.classicMenu = m_uiManager->GetSelection("theme") == 1;
                Config::get().classicMenu = m_context.classicMenu;
                if (m_context.classicMenu) m_context.hotPursuit = false;
                m_pendingPage = "settings";
            }},
            {"onMusicVolume", [this] { Config::get().audio.musicVolume = m_uiManager->GetValue("musicVolume"); }},
            {"onEffectsVolume", [this] {
                Config::get().audio.effectsVolume = m_uiManager->GetValue("effectsVolume");
                AudioOutput::SetEffectsVolume(Config::get().audio.effectsVolume);
            }},
            {"onSettings", [this] { m_pendingPage = "settings"; }},
            {"onWeather", [this] { Config::get().race.raceWeather = m_uiManager->GetSelection("weather") == 1; }},
            {"onNight", [this] { Config::get().race.raceNight = m_uiManager->GetSelection("night") == 1; }},
            {"onLaps", [this] {
                constexpr int kLapChoices[]{2, 4, 8};
                int const idx = std::clamp(m_uiManager->GetSelection("laps"), 0, 2);
                Config::get().race.quickRaceLaps = kLapChoices[idx];
                Config::get().SavePreferences();
            }},
            {"onPhysics", [this] {
                auto &config = Config::get();
                bool const original = m_uiManager->GetSelection("physics") == 1;
                config.race.preferOriginalPhysics = original;
                config.race.physicsModel = !original ? PhysicsModel::BULLET :
                    m_context.loadedAssets.carTag == NFSVersion::NFS_3 ? PhysicsModel::NFS3_PC : PhysicsModel::NFS4_PC;
                RefreshSummary();
            }},
            {"onTransmission", [this] {
                auto &config = Config::get();
                config.race.automaticTransmission = m_uiManager->GetSelection("transmission") == 1;
                config.SavePreferences();
            }},
            {"onRaceHud", [this] {
                int const choice = m_uiManager->GetSelection("raceHud");
                auto &d = Config::get().display;
                if (choice == 0) { d.raceHud = true; d.hudTheme = HudTheme::HighStakes; d.hudLayout = 1; }
                else if (choice == 1) { d.raceHud = true; d.hudTheme = HudTheme::HighStakes; d.hudLayout = 0; }
                else if (choice == 2) { d.raceHud = true; d.hudTheme = HudTheme::HotPursuit; }
                else { d.raceHud = false; }
                Config::get().SavePreferences();
            }},
            {"onDamageStyle", [this] {
                Config::get().display.damageHudStyle = (m_uiManager->GetSelection("damageStyle") == 1) ? 1 : 0;
                Config::get().SavePreferences();
            }},
            {"onDebugTools", [this] { Config::get().display.debugOverlay = m_uiManager->GetSelection("debugTools") == 1; }},
            {"onRearView", [this] { Config::get().display.rearViewMirror = m_uiManager->GetSelection("rearView") == 0; }},
            {"onMinimap", [this] { Config::get().display.legacyMinimap = m_uiManager->GetSelection("minimap") == 1; }},
            {"onHudInstruments", [this] { Config::get().display.analogHud = m_uiManager->GetSelection("hudInstruments") == 1; }},
            {"onHudUnits", [this] { Config::get().display.metricHud = m_uiManager->GetSelection("hudUnits") == 0; }},
            {"onMusicSong", [this] { m_musicSelection = m_uiManager->GetSelection("musicSong"); RefreshSummary(); }},
            {"onMusicEligible", [this] {
                if (m_context.menuMusic) m_context.menuMusic->SetEligible(m_musicSelection, m_uiManager->GetSelection("musicEligible") == 0);
                RefreshSummary();
            }},
            {"onQuit", [this] { m_pendingPage = "quit"; }},
            {"onExit", [this] { m_nextState = GameState::Exit; }},
            {"onBack", [this] {
                if (m_context.menuPage == "raceResults" && m_context.raceResults && m_context.raceResults->isCareerRace) {
                    m_pendingPage = "career";
                } else {
                    m_pendingPage = "mainMenu";
                }
            }},
            {"onVehicleSelect", [this] { m_context.showroomOnly = false; m_nextState = GameState::VehicleSelection; }},
            {"onCollection", [this] { m_context.showroomOnly = true; m_nextState = GameState::VehicleSelection; }},
            {"onTrackSelect", [this] { m_nextState = GameState::TrackSelection; }},
            {"onStartRace", [this] { OnStartRaceClicked(); }},
            {"onOpponents", [this] { Config::get().race.nRacers = m_uiManager->GetSelection("opponents"); RefreshSummary(); }},
            {"onOpponentCars", [this] {
                int const choice = m_uiManager->GetSelection("opponentCars");
                if (choice < 0 || choice >= static_cast<int>(m_opponentChoices.size())) return;
                auto &settings = Config::get().race.opponents;
                settings.mode = choice < 3 ? static_cast<OpponentMode>(choice) : OpponentMode::SpecificCar;
                settings.car = m_opponentChoices[choice];
            }}
        };
        m_uiManager = std::make_unique<UIManager>(m_context.MenuLayoutPath(m_context.menuPage), m_callbacks);
        RefreshSummary();
        glfwSetInputMode(m_context.window.get(), GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    }

    void MainMenuState::ShowPage(std::string const &page) {
        if (m_context.menuPage == "showcase" && page != "showcase") {
            StopShowcaseMedia();
        }
        m_context.menuPage = page;
        m_uiManager->LoadLayout(m_context.MenuLayoutPath(page), m_callbacks);
        RefreshSummary();
    }

    void MainMenuState::StopShowcaseMedia() {
        m_scVideo.Close();
        m_scVoiceOut.reset();
        m_scVoiceBank.reset();
    }

    void MainMenuState::PlayShowcaseNarration(std::filesystem::path const &bankPath, unsigned slot) {
        m_scVoiceOut.reset();
        m_scVoiceBank.reset();
        if (Config::get().audio.effectsVolume <= 0 || !std::filesystem::is_regular_file(bankPath)) {
            if (m_uiManager) m_uiManager->SetText("scVoiceStatus", "Audio narration file unavailable or muted.");
            return;
        }
        try {
            LibOpenNFS::Shared::EaSoundBank bank(bankPath);
            m_scVoiceBank = std::make_unique<OneShotBank>(bank);
            m_scVoiceOut = std::make_unique<AudioOutput>(*m_scVoiceBank, OneShotBank::OutputRate, AudioOutput::Category::Effects);
            if (!m_scVoiceBank->Play(slot, 0.95f)) {
                for (unsigned i = 0; i < bank.Sounds().size(); ++i) {
                    if (!bank.Sounds()[i].empty() && m_scVoiceBank->Play(i, 0.95f)) break;
                }
            }
            if (m_uiManager) {
                m_uiManager->SetText("scVoiceStatus", "Playing original 1999 narration: " + bankPath.filename().string());
            }
        } catch (std::exception const &error) {
            m_scVoiceOut.reset();
            m_scVoiceBank.reset();
            LOG(WARNING) << "Showcase narration failed: " << error.what();
        }
    }

    void MainMenuState::RefreshShowcasePage(bool playNarration) {
        if (m_context.menuPage != "showcase" || !m_uiManager) return;
        m_scSlideTimer = 0.f;
        m_scCategory = std::clamp(m_scCategory, 0, 2);
        m_uiManager->SetOptions("scCategory",
                                {"Category: Car Showcase (13)", "Category: Track Showcase (16)", "Category: Movie Theater (5)"},
                                m_scCategory);

        auto const artRoot = std::filesystem::path(RESOURCE_PATH) / "NFS_4/data/showcase/art";
        auto const audRoot = std::filesystem::path(RESOURCE_PATH) / "NFS_4/data/showcase/audio/english";
        auto const movRoot = std::filesystem::path(RESOURCE_PATH) / "NFS_4/data/movies";
        auto const slideRoot = std::filesystem::path(RESOURCE_PATH) / "NFS_4/data/feart/slides";

        if (m_scCategory == 0) {
            m_scVideo.Close();
            std::vector<std::string> items;
            for (auto const &c : kShowcaseCars) items.emplace_back(Loc::CarName(c.id, c.name));
            m_scItemIdx = std::clamp(m_scItemIdx, 0, static_cast<int>(items.size()) - 1);
            m_uiManager->SetOptions("scItem", std::move(items), m_scItemIdx);

            auto const &car = kShowcaseCars[m_scItemIdx];
            std::string const displayCarName = Loc::CarName(car.id, car.name);
            m_uiManager->SetText("scStageTitle", displayCarName);
            m_uiManager->SetArchiveImage("scBrandBadge", (artRoot / (std::string(car.brandArt) + ".qfs")).string(), "name");
            for (int i = 0; i < 5; ++i) {
                m_uiManager->SetText("scSpec" + std::to_string(i), car.specs[i]);
            }
            m_uiManager->SetEnabled("scViewMode", true);
            m_uiManager->SetText("scReplayVoice", "Play Narration");
            m_uiManager->SetText("scNextSlide", m_scViewMode == 0 ? "Next Photo  >" : "Next Angle  >");

            if (m_scViewMode == 0) {
                m_scSlideIdx = std::clamp(m_scSlideIdx, 0, 5);
                auto const slidePath = artRoot / std::format("sl{}{:02d}.qfs", car.id, m_scSlideIdx + 1);
                m_uiManager->SetArchiveImage("scMainVisual", slidePath.string(), "");
                m_uiManager->SetText("scViewMode", "Switch to Interior");
                m_uiManager->SetText("scStageSub", "ORIGINAL 1999 HIGH-RESOLUTION CAR PHOTOGRAPHY");
                m_uiManager->SetText("scCaption", std::format("Photo {} / 6  -  {}   |   Click Switch to Interior for Cockpit View",
                                                              m_scSlideIdx + 1, displayCarName));
            } else {
                m_scSlideIdx = std::clamp(m_scSlideIdx, 0, 4);
                auto const intPath = artRoot / std::format("in_{}.qfs", car.id);
                if (std::filesystem::is_regular_file(intPath)) {
                    m_uiManager->SetArchiveImage("scMainVisual", intPath.string(), std::format("{:04d}", m_scSlideIdx));
                    m_uiManager->SetText("scCaption", std::format("Cockpit Panorama Panel {} / 5  -  {}", m_scSlideIdx + 1, displayCarName));
                } else {
                    auto const fallback = artRoot / std::format("sl{}01.qfs", car.id);
                    m_uiManager->SetArchiveImage("scMainVisual", fallback.string(), "");
                    m_uiManager->SetText("scCaption", std::format("Interior panorama not bundled for {} (showing studio photo)", displayCarName));
                }
                m_uiManager->SetText("scViewMode", "Switch to Photos");
                m_uiManager->SetText("scStageSub", "ORIGINAL 1999 INTERIOR COCKPIT PANORAMA");
            }

            if (playNarration) {
                PlayShowcaseNarration(audRoot / std::format("{}cdes.bnk", car.id), 0);
            }
        } else if (m_scCategory == 1) {
            std::vector<std::string> items;
            for (auto const &t : kShowcaseTracks) items.emplace_back(Loc::TrackName(t.id, t.name));
            m_scItemIdx = std::clamp(m_scItemIdx, 0, static_cast<int>(items.size()) - 1);
            m_uiManager->SetOptions("scItem", std::move(items), m_scItemIdx);

            auto const &trk = kShowcaseTracks[m_scItemIdx];
            std::string const displayTrackName = Loc::TrackName(trk.id, trk.name);
            m_uiManager->SetText("scStageTitle", displayTrackName);
            m_uiManager->SetImage("scBrandBadge", "nfs4Logo");
            m_uiManager->SetText("scSpec0", std::string("LOCATION: ") + trk.region);
            m_uiManager->SetText("scSpec1", std::format("TRACK ID: {}  (Original Index #{:02d})", trk.id, trk.origIdx));
            m_uiManager->SetText("scSpec2", "MODES: Single Race / Hot Pursuit / Career / High Stakes");
            m_uiManager->SetText("scSpec3", "WEATHER & NIGHT: Dynamic Sky, Rain/Snow & Headlights");
            m_uiManager->SetText("scSpec4", "Original 1999 Track Slide + EA MAD Preview Video");
            m_uiManager->SetText("scReplayVoice", "Track Voiceover");
            m_uiManager->SetText("scNextSlide", "Next Track  >");

            auto const madPath = movRoot / std::format("t{}_00.mad", trk.origIdx);
            bool const hasMad = std::filesystem::is_regular_file(madPath);
            m_uiManager->SetEnabled("scViewMode", hasMad);
            if (!hasMad) m_scViewMode = 0;

            if (m_scViewMode == 1 && hasMad) {
                m_scVideo.Open(madPath, true, false);
                m_uiManager->SetTextureResource("scMainVisual", m_scVideo.TextureResource());
                m_uiManager->SetText("scViewMode", "Show HD Slide");
                m_uiManager->SetText("scStageSub", "LIVE EA MAD VIDEO WALL PREVIEW");
                m_uiManager->SetText("scCaption", std::format("Live Video Loop: {}   (Original 1999 Track Preview)", madPath.filename().string()));
            } else {
                m_scVideo.Close();
                auto const slidePath = slideRoot / std::format("t{}_00.qfs", trk.origIdx);
                m_uiManager->SetArchiveImage("scMainVisual", slidePath.string(), "back");
                m_uiManager->SetText("scViewMode", hasMad ? "Play MAD Video" : "No MAD Clip");
                m_uiManager->SetText("scStageSub", "ORIGINAL 1999 TRACK SCENERY GALLERY");
                m_uiManager->SetText("scCaption", std::format("Track Scenery: {} ({})", displayTrackName, trk.region));
            }

            if (playNarration) {
                PlayShowcaseNarration(audRoot / std::format("track{:02d}.bnk", trk.origIdx), 0);
            }
        } else {
            m_scVoiceOut.reset();
            m_scVoiceBank.reset();
            std::vector<std::string> items;
            for (auto const &m : kShowcaseMovies) items.emplace_back(m.title);
            m_scItemIdx = std::clamp(m_scItemIdx, 0, static_cast<int>(items.size()) - 1);
            m_uiManager->SetOptions("scItem", std::move(items), m_scItemIdx);

            auto const &mov = kShowcaseMovies[m_scItemIdx];
            auto const movPath = movRoot / mov.file;
            m_uiManager->SetText("scStageTitle", mov.title);
            m_uiManager->SetImage("scBrandBadge", "nfs4Logo");
            m_uiManager->SetText("scStageSub", "ORIGINAL 1999 EA MAD MOVIE THEATER");
            m_uiManager->SetText("scSpec0", std::string("ARCHIVE: ") + mov.file);
            m_uiManager->SetText("scSpec1", mov.desc);
            m_uiManager->SetText("scSpec2", "CODEC: Pure C++ EA Madcow (MADk/MADm/MADe) + EA ADPCM");
            m_uiManager->SetText("scSpec3", "Click 'Watch Fullscreen' for Full Theater Audio+Video!");
            m_uiManager->SetText("scSpec4", "Press A / B / + anytime during theater playback to skip");
            m_uiManager->SetEnabled("scViewMode", false);
            m_uiManager->SetText("scViewMode", "Cinema Mode");
            m_uiManager->SetText("scReplayVoice", "Watch Fullscreen");
            m_uiManager->SetText("scNextSlide", "Next Movie  >");
            m_uiManager->SetText("scVoiceStatus", "Live inline preview active. Click Watch Fullscreen for audio.");

            if (m_scVideo.Open(movPath, true, false)) {
                m_uiManager->SetTextureResource("scMainVisual", m_scVideo.TextureResource());
                m_uiManager->SetText("scCaption", std::format("Live Preview: {} ({}x{})", mov.file, m_scVideo.Width(), m_scVideo.Height()));
            } else {
                m_uiManager->SetImage("scMainVisual", "nfs4BgTitle");
                m_uiManager->SetText("scCaption", std::string("Movie unavailable: ") + mov.file);
            }
        }
    }

    void MainMenuState::SyncCareerShowroom() {
        auto &career = CareerManager::Get();
        auto const &owned = career.SelectedCar();
        auto const &catalog = career.Catalog();
        if (m_previewDealerCar && m_careerDealerIdx >= 0 && m_careerDealerIdx < static_cast<int>(catalog.size())) {
            m_context.loadedAssets.carTag = NFSVersion::NFS_4;
            m_context.loadedAssets.car = catalog[m_careerDealerIdx].id;
            m_context.loadedAssets.colour = 0;
        } else {
            m_context.loadedAssets.carTag = NFSVersion::NFS_4;
            m_context.loadedAssets.car = owned.carId;
            m_context.loadedAssets.colour = owned.colourIndex;
        }
        auto car = m_context.LoadMenuCar();
        if (car) {
            // 在 3D 展厅直观呈现当前车损形变（车行新车则重置为 0% 无损外观）
            float const showDmg = m_previewDealerCar ? 0.f : owned.damage;
            if (showDmg > 0.01f) {
                std::array<float, 6> zones{};
                zones.fill(showDmg);
                glm::vec3 half = car->assetData.metadata.nfs4ModelHalfSize;
                if (half.x < 0.2f || half.z < 0.5f) half = glm::vec3(0.95f, 0.65f, 2.2f);
                car->carBodyModel.ApplyDamageDeformation(zones, half);
            } else {
                car->carBodyModel.ResetDamageDeformation();
            }
            m_showroom = std::make_shared<VehicleSelection>(m_context.window, m_context.installedNFS, car, true);
            glfwSetWindowUserPointer(m_context.window.get(), &m_inputManager);
        }
    }

    void MainMenuState::RefreshCareerPage() {
        if (m_context.menuPage != "career") return;
        auto &career = CareerManager::Get();
        auto const &events = career.Events();
        auto const &garage = career.Garage();
        auto const &catalog = career.Catalog();
        if (career.LastSettlement().valid) {
            m_careerFeedback = career.LastSettlement().headline + " | " + career.LastSettlement().detail;
            career.ClearLastSettlement();
        }

        m_uiManager->SetText("careerFinance",
            Loc::IsZH()
                ? std::format("资金: ${}    奖杯: {}/{}    胜场: {}/{}    赌车: {}胜 {}负",
                              career.Cash(), career.GoldTrophies(), events.size(),
                              career.TotalWins(), career.TotalRaces(),
                              career.PinkSlipsWon(), career.PinkSlipsLost())
                : std::format("CASH: ${}    TROPHIES: {}/{}    WINS: {}/{}    PINK SLIPS: {}W-{}L",
                              career.Cash(), career.GoldTrophies(), events.size(),
                              career.TotalWins(), career.TotalRaces(),
                              career.PinkSlipsWon(), career.PinkSlipsLost()));

        // 1. 赛事列表与详情
        m_careerEventIdx = std::clamp(m_careerEventIdx, 0, static_cast<int>(events.size()) - 1);
        std::vector<std::string> eventOptions;
        eventOptions.reserve(events.size());
        for (auto const &ev : events) {
            auto const prog = career.GetEventProgress(ev.id);
            std::string medal = prog.bestPosition == 1 ? "[GOLD] "
                              : (prog.bestPosition == 2 ? "[SILV] "
                              : (prog.bestPosition == 3 ? "[BRNZ] " : ""));
            std::string tag = ev.isHighStakes ? "[PINK SLIP] "
                            : (ev.seriesType == SeriesType::Tournament ? "[TOURN] "
                            : (ev.seriesType == SeriesType::Knockout ? "[8-KO] "
                            : (ev.hotPursuit ? "[COPS] " : "")));
            eventOptions.push_back(std::format("{}{}{} (Class {}+)", medal, tag, ev.name, CareerManager::ClassLabel(ev.minClass)));
        }
        m_uiManager->SetOptions("careerEvent", std::move(eventOptions), m_careerEventIdx);

        auto const &selEv = events[m_careerEventIdx];
        std::string const curTrackId = career.CurrentTrackForEvent(selEv);
        std::string const curTrackDisplay = Loc::TrackName(curTrackId, curTrackId);
        auto const &activeSeries = career.ActiveSeries();
        bool const isContinuingSeries = (selEv.seriesType != SeriesType::Single && activeSeries.active && activeSeries.eventId == selEv.id);
        std::string evInfo;
        if (selEv.isHighStakes) {
            auto const *stakeSpec = career.FindCatalogCar(selEv.stakeCarId);
            evInfo = std::format("Track: {} ({}L)  1v1 WAGER: Win {} (${}) or LOSE YOUR CAR!",
                                 curTrackDisplay, selEv.laps,
                                 Loc::CarName(selEv.stakeCarId, stakeSpec ? stakeSpec->name : selEv.stakeCarId),
                                 stakeSpec ? stakeSpec->price : 50000);
        } else if (selEv.seriesType != SeriesType::Single) {
            evInfo = std::format("{}  |  Next: {}  |  1st: ${}",
                                 career.SeriesStatusText(selEv), curTrackDisplay, selEv.firstPrize);
        } else {
            evInfo = std::format("Track: {} ({}L)  Entry: ${}  1st Prize: ${}{}",
                                 curTrackDisplay, selEv.laps, selEv.entryFee, selEv.firstPrize,
                                 selEv.hotPursuit ? "  [HOT PURSUIT]" : "");
        }
        m_uiManager->SetText("careerEventInfo", evInfo);

        // 动态加载当前赛事的原版奖杯勋章与原版赛道实景卡片图
        {
            auto const evProg = career.GetEventProgress(selEv.id);
            if (evProg.bestPosition == 1) m_uiManager->SetImage("careerTrophyIcon", "nfs4TrophyGold");
            else if (evProg.bestPosition == 2) m_uiManager->SetImage("careerTrophyIcon", "nfs4TrophySilver");
            else if (evProg.bestPosition == 3) m_uiManager->SetImage("careerTrophyIcon", "nfs4TrophyBronze");
            else if (selEv.isHighStakes) m_uiManager->SetImage("careerTrophyIcon", "nfs4IconHighStakes");
            else if (selEv.seriesType == SeriesType::Knockout) m_uiManager->SetImage("careerTrophyIcon", "nfs4IconKnockout");
            else m_uiManager->SetImage("careerTrophyIcon", "nfs4TrophySlot");

            try {
                int const tIdx = NFS4::OriginalTrackIndex(curTrackId);
                auto const thumbPath = std::string(RESOURCE_PATH) + std::format("NFS_4/data/feart/vidwall/t{:02d}.qfs", tIdx);
                m_uiManager->SetArchiveImage("careerTrackThumb", thumbPath, "shp1");
            } catch (...) {}
        }

        std::string reason;
        bool const eligible = isContinuingSeries || career.IsEventEligible(selEv, &reason);
        m_uiManager->SetEnabled("careerStart", eligible);
        if (isContinuingSeries) {
            m_uiManager->SetText("careerStart", std::format("ROUND {}/{}", activeSeries.roundIndex + 1, activeSeries.totalRounds));
        } else if (selEv.isHighStakes) {
            m_uiManager->SetText("careerStart", "PINK SLIP");
        } else if (selEv.seriesType == SeriesType::Tournament) {
            m_uiManager->SetText("careerStart", "TOURNAMENT");
        } else if (selEv.seriesType == SeriesType::Knockout) {
            m_uiManager->SetText("careerStart", "KNOCKOUT");
        } else {
            m_uiManager->SetText("careerStart", "START RACE");
        }
        m_uiManager->SetText("careerStartHint", eligible ? (selEv.isHighStakes ? "HIGH RISK!" : (isContinuingSeries ? "Series Active" : "Ready")) : reason);

        // 2. 玩家车库列表与改装/修车/卖车按钮
        std::vector<std::string> garageOptions;
        garageOptions.reserve(garage.size());
        for (std::size_t i = 0; i < garage.size(); ++i) {
            auto const &c = garage[i];
            auto const *spec = career.FindCatalogCar(c.carId);
            int const dmgPct = static_cast<int>(std::lround(c.damage * 100.f));
            garageOptions.push_back(std::format("[{}/{}] {}  Class {}  Lv.{}  DMG {}%{}",
                i + 1, garage.size(),
                Loc::CarName(c.carId, spec ? spec->name : c.carId),
                spec ? CareerManager::ClassLabel(spec->carClass) : "B",
                c.upgradeLevel, dmgPct, c.wonByPinkSlip ? " *" : ""));
        }
        m_uiManager->SetOptions("careerGarageCar", std::move(garageOptions), career.SelectedGarageIndex());

        auto const &owned = career.SelectedCar();
        auto const *ownedSpec = career.FindCatalogCar(owned.carId);
        auto const stats = career.EffectiveStats(owned);
        int const dmgPct = static_cast<int>(std::lround(owned.damage * 100.f));
        m_uiManager->SetText("careerCarStats",
            std::format("SPD {}   ACC {}   HND {}   |   Upgrade Lv.{}/3   Damage {}%   Wins {}",
                        stats[0], stats[1], stats[2], owned.upgradeLevel, dmgPct, owned.wins));

        int const upgCost = career.UpgradeCost(owned);
        m_uiManager->SetText("careerUpgrade", owned.upgradeLevel >= 3 ? "Max Lv.3"
                                                                      : std::format("Upg Lv.{} ${}", owned.upgradeLevel + 1, upgCost));
        m_uiManager->SetEnabled("careerUpgrade", owned.upgradeLevel < 3 && career.Cash() >= upgCost);

        int const repCost = career.RepairCost(owned);
        m_uiManager->SetText("careerRepair", repCost <= 0 ? "Mint 100%" : std::format("Fix {}% ${}", dmgPct, repCost));
        m_uiManager->SetEnabled("careerRepair", repCost > 0 && career.Cash() >= repCost);

        int const sellVal = career.SellValue(owned);
        m_uiManager->SetText("careerSell", garage.size() > 1 ? std::format("Sell +${}", sellVal) : "Last Car");
        m_uiManager->SetEnabled("careerSell", garage.size() > 1);

        // 3. 车行购车列表
        m_careerDealerIdx = std::clamp(m_careerDealerIdx, 0, static_cast<int>(catalog.size()) - 1);
        std::vector<std::string> dealerOptions;
        dealerOptions.reserve(catalog.size());
        for (auto const &c : catalog) {
            dealerOptions.push_back(std::format("[Class {}] {} - ${}", CareerManager::ClassLabel(c.carClass), Loc::CarName(c.id, c.name), c.price));
        }
        m_uiManager->SetOptions("careerDealerCar", std::move(dealerOptions), m_careerDealerIdx);
        auto const &dealCar = catalog[m_careerDealerIdx];
        m_uiManager->SetText("careerBuy", std::format("Buy ${}", dealCar.price));
        m_uiManager->SetEnabled("careerBuy", career.Cash() >= dealCar.price && garage.size() < 12);

        m_uiManager->SetText("careerFeedback", m_careerFeedback);
        if (m_previewDealerCar) {
            m_uiManager->SetText("careerShowcaseCaption",
                std::format("DEALERSHIP PREVIEW: {} (Class {} | ${})   SPD {} ACC {} HND {}",
                            Loc::CarName(dealCar.id, dealCar.name), CareerManager::ClassLabel(dealCar.carClass), dealCar.price,
                            dealCar.baseSpeed, dealCar.baseAccel, dealCar.baseHandling));
        } else {
            m_uiManager->SetText("careerShowcaseCaption",
                std::format("GARAGE CAR: {} (Class {} | Lv.{}/3 | DMG {}%)",
                            Loc::CarName(owned.carId, ownedSpec ? ownedSpec->name : owned.carId),
                            ownedSpec ? CareerManager::ClassLabel(ownedSpec->carClass) : "B",
                            owned.upgradeLevel, dmgPct));
        }
    }

    void MainMenuState::RefreshSummary() {
        if (m_context.menuPage == "career") {
            RefreshCareerPage();
            SyncCareerShowroom();
            return;
        }
        if (m_context.menuPage == "showcase") {
            m_showroom.reset();
            RefreshShowcasePage(true);
            return;
        }
        if (m_context.menuPage == "raceResults" && m_context.raceResults)
            PopulateRaceResults(*m_uiManager, *m_context.raceResults);
        m_uiManager->SetValue("musicVolume", static_cast<float>(Config::get().audio.musicVolume));
        m_uiManager->SetValue("effectsVolume", Config::get().audio.effectsVolume);
        {
            auto const &r = Config::get().race;
            auto const &d = Config::get().display;
            m_uiManager->SetValue("tuneBrake", r.tuneBrakeBalance);
            m_uiManager->SetValue("tuneGear", r.tuneGearRatio);
            m_uiManager->SetValue("tuneDownforce", r.tuneDownforce);
            m_uiManager->SetValue("tuneSuspension", r.tuneSuspension);
            m_uiManager->SetValue("cameraFov", std::clamp((d.cameraFov - 55.f) / 35.f, 0.f, 1.f));
            m_uiManager->SetText("tuningSummary", std::format(
                "Brake: {}%F  |  Gears: {}%  |  Downforce: {}%  |  Suspension: {}%  |  FOV: {} deg",
                int(std::lround(r.tuneBrakeBalance * 100.f)), int(std::lround(r.tuneGearRatio * 100.f)),
                int(std::lround(r.tuneDownforce * 100.f)), int(std::lround(r.tuneSuspension * 100.f)),
                int(std::lround(d.cameraFov))));
            m_uiManager->SetOptions("language", {"Language: English", "Language: 中文"}, d.chineseLanguage ? 1 : 0);
            m_uiManager->SetText("mainLangToggle", "简体中文/English");
            m_uiManager->SetOptions("renderMode", {"Render: 3dfx Glide HD", "Render: Modern 3D"}, d.glide3dfxMode ? 0 : 1);
            m_uiManager->SetOptions("antiAliasing", {"AA: Off", "AA: FXAA", "AA: SSAA"},
                                    std::clamp(d.antiAliasing, 0, 2));
            m_uiManager->SetOptions("glideFog", {"Fog: Off", "Fog: 3dfx Classic", "Fog: HD Widescreen", "Fog: No Clouds"},
                                    std::clamp(d.glideFogStyle, 0, 3));
            m_uiManager->SetOptions("glideDither", {"3dfx Dither: Off", "3dfx Dither: On"}, d.glideDither ? 1 : 0);
            m_uiManager->SetOptions("damageEnabled", {"Damage: Off", "Damage: On"}, r.damageEnabled ? 1 : 0);
            m_uiManager->SetOptions("showFps", {"Show FPS: Off", "Show FPS: On"}, d.showFps ? 1 : 0);
        }
        m_uiManager->SetOptions("weather", {"Weather: Off", "Weather: On"}, Config::get().race.raceWeather ? 1 : 0);
        m_uiManager->SetOptions("night", {"Time: Day", "Time: Night"}, Config::get().race.raceNight ? 1 : 0);
        {
            int const curLaps = Config::get().race.quickRaceLaps;
            int const lapIdx = curLaps >= 8 ? 2 : (curLaps >= 4 ? 1 : 0);
            m_uiManager->SetOptions("laps", {"Laps: 2", "Laps: 4", "Laps: 8"}, lapIdx);
        }
        bool const trackConditions = m_context.loadedAssets.trackTag == NFSVersion::NFS_3 ||
                                     m_context.loadedAssets.trackTag == NFSVersion::NFS_4;
        m_uiManager->SetEnabled("weather", trackConditions);
        m_uiManager->SetEnabled("night", trackConditions);
        m_uiManager->SetOptions("transmission", {"Transmission: Manual", "Transmission: Auto"}, Config::get().race.automaticTransmission ? 1 : 0);
        {
            auto const &d = Config::get().display;
            int const hudIdx = !d.raceHud ? 3 : (d.hudTheme == HudTheme::HotPursuit ? 2 : (d.hudLayout == 1 ? 0 : 1));
            m_uiManager->SetOptions("raceHud", {"HUD: Original Big", "HUD: Top Classic", "HUD: NFS3", "HUD: Off"}, hudIdx);
            m_uiManager->SetOptions("damageStyle", {"Dmg Bar: Original", "Dmg Bar: Icons"}, d.damageHudStyle == 1 ? 1 : 0);
        }
        m_uiManager->SetOptions("hudInstruments", {"Gauges: Digital", "Gauges: Analog"}, Config::get().display.analogHud ? 1 : 0);
        m_uiManager->SetOptions("minimap", {"Map: NFS3", "Map: Legacy"}, Config::get().display.legacyMinimap ? 1 : 0);
        m_uiManager->SetOptions("debugTools", {"Debug tools: Off", "Debug tools: On"}, Config::get().display.debugOverlay ? 1 : 0);
        m_uiManager->SetOptions("rearView", {"Mirror: On", "Mirror: Off"}, Config::get().display.rearViewMirror ? 0 : 1);
        m_uiManager->SetOptions("hudUnits", {"Speed: km/h", "Speed: mph"}, Config::get().display.metricHud ? 0 : 1);
        if (m_context.menuMusic) {
            auto const &songs = m_context.menuMusic->Songs();
            std::vector<std::string> titles;
            for (auto const &song : songs) titles.push_back(song.title);
            m_uiManager->SetOptions("musicSong", std::move(titles), m_musicSelection);
            bool const valid = m_musicSelection >= 0 && m_musicSelection < static_cast<int>(songs.size());
            m_uiManager->SetOptions("musicEligible", {"Include in playlist", "Exclude from playlist"},
                                    valid && !songs[m_musicSelection].eligible ? 1 : 0);
            m_uiManager->SetEnabled("musicEligible", valid);
            m_uiManager->SetEnabled("musicSong", !songs.empty());
        }
        auto const &selection = m_context.loadedAssets;
        auto &config = Config::get();
        bool const nfs3Pair = CheckPhysicsCompatibility(PhysicsModel::NFS3_PC, selection.carTag, selection.trackTag).supported;
        bool const nfs4Pair = CheckPhysicsCompatibility(PhysicsModel::NFS4_PC, selection.carTag, selection.trackTag).supported;
        // Changing the car or track must not leave an incompatible simulation selected.
        config.race.ResolvePhysics(selection.carTag, selection.trackTag);
        std::vector<std::string> physicsOptions{"Physics: Bullet"};
        if (nfs3Pair) physicsOptions.push_back("Physics: NFS3");
        if (nfs4Pair) physicsOptions.push_back("Physics: High Stakes");
        m_uiManager->SetOptions("physics", std::move(physicsOptions), config.race.physicsModel != PhysicsModel::BULLET ? 1 : 0);
        m_uiManager->SetEnabled("physics", nfs3Pair || nfs4Pair);

        m_uiManager->SetEnabled("transmission", true);
        if (m_context.menuPage == "mainMenu" || m_context.menuPage == "raceSetup") {
            auto const &r = config.race;
            m_uiManager->SetText("physicsNotice", std::format(
                "{} {}  |  {}  |  {}  |  {}  |  {}  |  {}",
                r.quickRaceLaps, Loc::Tr("Laps", "圈"),
                r.raceNight ? Loc::Tr("Night", "夜间") : Loc::Tr("Day", "白天"),
                r.raceWeather ? Loc::Tr("Weather On", "雨雪天") : Loc::Tr("Clear", "晴朗"),
                r.trafficEnabled ? Loc::Tr("Traffic On", "交通:开") : Loc::Tr("Traffic Off", "交通:关"),
                r.damageEnabled ? Loc::Tr("Damage On", "车损:开") : Loc::Tr("Damage Off", "车损:关"),
                r.automaticTransmission ? Loc::Tr("Auto", "自动挡") : Loc::Tr("Manual", "手动挡")));
        } else {
            m_uiManager->SetText("physicsNotice", config.race.physicsModel == PhysicsModel::NFS3_PC ? "NFS3 physics for player and opponents." :
                config.race.physicsModel == PhysicsModel::NFS4_PC ? "High Stakes physics for player and opponents." :
                nfs3Pair || nfs4Pair ? "Bullet physics for player and opponents." :
                "Original physics needs a matching car and track. Using Bullet.");
        }
        if (m_uiManager->GetElementWithID("opponentCars")) {
            if (m_opponentCatalogVersion != selection.carTag) {
                m_opponentCatalog = LoadOpponentCatalog(selection.carTag);
                m_opponentCatalogVersion = selection.carTag;
            }
            std::vector<std::string> names{"Rivals: Same class", "Rivals: Mixed", "Rivals: Same car"};
            m_opponentChoices.assign(3, "");
            auto const &settings = Config::get().race.opponents;
            int selected = settings.mode == OpponentMode::SpecificCar ? 0 : static_cast<int>(settings.mode);
            for (auto const &car : m_opponentCatalog) {
                auto const roster = SelectOpponentRoster(m_opponentCatalog, selection.car,
                                                         {OpponentMode::SpecificCar, car->id}, 1);
                if (roster.front() != car->id) continue;
                if (settings.mode == OpponentMode::SpecificCar && settings.car == car->id) selected = static_cast<int>(names.size());
                names.push_back(Loc::CarName(car->id, car->carName));
                m_opponentChoices.push_back(car->id);
            }
            m_uiManager->SetOptions("opponentCars", std::move(names), selected);
            if (selected == 0 && settings.mode == OpponentMode::SpecificCar) {
                Config::get().race.opponents.mode = OpponentMode::SameClass;
                Config::get().race.opponents.car.clear();
            }
        }
        std::string carName = selection.car;
        bool carFound = false, trackFound = false;
        for (auto const &assets : m_context.installedNFS) {
            if (assets.tag == selection.carTag && HasMenuAssetLoader(assets.tag))
                carFound = std::find(assets.cars.begin(), assets.cars.end(), selection.car) != assets.cars.end();
            if (assets.tag == selection.trackTag && HasMenuAssetLoader(assets.tag))
                trackFound = std::find(assets.tracks.begin(), assets.tracks.end(), selection.track) != assets.tracks.end();
        }
        if (carFound && (selection.carTag == NFSVersion::NFS_3 || selection.carTag == NFSVersion::NFS_4 || selection.carTag == NFSVersion::MCO)) {
            auto data = CarLoader::LoadCarMenuData(selection.carTag, selection.car);
            carFound = bool(data);
            if (data && !data->carName.empty()) carName = data->carName;
        }
        m_uiManager->SetOptions("theme", {"Style: Modern", "Style: Classic"}, m_context.classicMenu ? 1 : 0);
        int const curMode = Config::get().race.beTheCop ? 2 : (m_context.hotPursuit ? 1 : 0);
        m_uiManager->SetOptions("raceMode", {"Single Race", "Hot Pursuit", "Be The Cop"}, curMode);
        m_uiManager->SetOptions("traffic", {"Traffic: Off", "Traffic: On"}, Config::get().race.trafficEnabled ? 1 : 0);
        m_uiManager->SetOptions("direction", {"Direction: Forward", "Direction: Backward"}, Config::get().race.reverseTrack ? 1 : 0);
        m_uiManager->SetOptions("mirror", {"Track: Normal", "Track: Mirrored"}, Config::get().race.mirroredTrack ? 1 : 0);
        Config::get().race.hotPursuit = (curMode == 1);
        Config::get().race.beTheCop = (curMode == 2);
        if (m_context.menuPage == "mainMenu" || m_context.menuPage == "raceSetup")
            m_uiManager->SetText("title", curMode == 2 ? "be the cop" : (curMode == 1 ? "hot pursuit" : "one player"));
        m_uiManager->SetText("modeHint", curMode == 2
            ? "Drive Police Interceptor! [UP] Siren, [L/L3] Roadblock, [R/R3] Chopper."
            : (curMode == 1 ? "Evade patrol cars, 3D roadblocks, spikes & helicopter! 3 tickets = BUSTED." : ""));
        std::vector<std::string> opponents;
        for (int i = 0; i < 8; ++i) opponents.push_back("Opponents: " + std::to_string(i));
        m_uiManager->SetOptions("opponents", std::move(opponents), Config::get().race.nRacers);
        m_uiManager->SetText("theme", m_context.classicMenu ? "Style: Classic" : "Style: Modern");
        m_uiManager->SetText("carName", carFound ? Loc::CarName(selection.car, carName) : Loc::Tr("Select a car", "请选择座驾"));
        m_uiManager->SetText("trackName", trackFound ? TrackMenuValue(selection.trackTag, selection.track, "name", selection.track) : Loc::Tr("Select a track", "请选择赛道"));
        if (trackFound && selection.trackTag == NFSVersion::NFS_4 && m_uiManager->GetElementWithID("mainTrackThumb")) {
            try {
                int const tIdx = NFS4::OriginalTrackIndex(selection.track);
                auto const thumbPath = std::string(RESOURCE_PATH) + std::format("NFS_4/data/feart/vidwall/t{:02d}.qfs", tIdx);
                m_uiManager->SetArchiveImage("mainTrackThumb", thumbPath, "shp1");
            } catch (...) {}
        }
        m_uiManager->SetText("opponents", "Opponents: " + std::to_string(Config::get().race.nRacers));
        m_uiManager->SetEnabled("race", carFound && trackFound);
        if (carFound && !m_showroom && m_uiManager->GetElementWithID("showroomViewport")) {
            m_showroom = std::make_shared<VehicleSelection>(m_context.window, m_context.installedNFS, m_context.LoadMenuCar(), true);
            glfwSetWindowUserPointer(m_context.window.get(), &m_inputManager);
        }
    }

    void MainMenuState::OnUpdate(float const deltaTime) {
        m_inputManager.Scan(false);
        glfwSetInputMode(m_context.window.get(), GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        m_uiManager->HandleInput(m_inputManager);
        if (m_uiManager->BackRequested())
            m_pendingPage = m_context.menuPage == "mainMenu" ? "quit" : "mainMenu";
        // Switching layouts is deferred until all callbacks have returned.
        if (!m_pendingPage.empty()) {
            auto const page = std::exchange(m_pendingPage, {});
            ShowPage(page);
        }
        if (m_context.menuPage == "showcase") {
            if (m_scVideo.IsOpen()) {
                m_scVideo.Update(deltaTime);
                m_uiManager->SetTextureResource("scMainVisual", m_scVideo.TextureResource());
            } else if (m_scCategory == 0) {
                // 实车摄影模式下每 5.5 秒自动轮播下一张高清图
                m_scSlideTimer += deltaTime;
                if (m_scSlideTimer >= 5.5f) {
                    m_scSlideTimer = 0.f;
                    int const count = m_scViewMode == 0 ? 6 : 5;
                    m_scSlideIdx = (m_scSlideIdx + 1) % count;
                    RefreshShowcasePage(false);
                }
            }
        }
        m_sirenTime = std::fmod(m_sirenTime + deltaTime, 2.4f);
        for (int side = 0; side < 2; ++side) {
            auto glow = std::dynamic_pointer_cast<UIShape>(m_uiManager->GetElementWithID(side ? "sirenBlue" : "sirenRed"));
            if (glow) {
                float const wave = std::max(0.0f, std::sin(m_sirenTime * glm::two_pi<float>() / 2.4f + side * glm::pi<float>()));
                glow->colour.a = m_context.hotPursuit ? 0.85f * wave * wave * wave : 0.0f;
            }
        }
        m_uiManager->Render(100, 200);
        auto preview = std::dynamic_pointer_cast<UIShape>(m_uiManager->GetElementWithID("showroomViewport"));
        if (m_showroom && preview) {
            GLint viewport[4]; glGetIntegerv(GL_VIEWPORT, viewport);
            glViewport(int(preview->location.x), int(preview->location.y), int(preview->width * preview->scale), int(preview->height * preview->scale));
            m_showroom->Update(deltaTime, preview->width / preview->height, false, 0, true);
            glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        }
        m_uiManager->Render(0, 99);
    }

    void MainMenuState::OnExit() { StopShowcaseMedia(); m_showroom.reset(); m_uiManager.reset(); }
    GameState MainMenuState::GetNextState() const { return m_nextState; }
    void MainMenuState::OnStartRaceClicked() {
        auto button = m_uiManager->GetElementWithID("race");
        if (button && button->enabled) {
            Config::get().race.isCareerRace = false;
            Config::get().race.isHighStakes = false;
            Config::get().race.playerUpgradeLevel = 0;
            Config::get().race.playerInitialDamage = 0.f;
            m_nextState = GameState::RaceLoad;
        }
    }
} // namespace OpenNFS
