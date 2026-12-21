#pragma once

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <memory>
#include <deque>

#include "../Input/InputManager.h"
#include "../UI/UIManager.h"
#include "../Util/Logger.h"
#include "GameState.h"
#include "../Audio/AudioOutput.h"
#include "../Audio/MenuMusic.h"
#include "../Audio/OneShotBank.h"
#include "../Media/EaMadPlayer.h"
#include "../Race/OpponentRoster.h"
#include "../Race/RaceResults.h"

namespace OpenNFS {
    class Car;
    class RaceSession;
    class VehicleSelection;
    class TrackPreviewCache;
    // Context shared between all states
    struct GameContext {
        std::shared_ptr<GLFWwindow> window;
        std::shared_ptr<Logger> logger;
        std::vector<NfsAssetList> installedNFS;
        AssetData loadedAssets;
        std::string menuPage{"mainMenu"};
        bool showroomOnly{false};
        bool classicMenu{false};
        bool hotPursuit{false};
        std::shared_ptr<Car> menuCar;
        std::string menuCarKey;
        // Small render-thread cache; revisiting recent cars avoids disk and GPU uploads.
        std::deque<std::pair<std::string, std::shared_ptr<Car>>> recentMenuCars;
        std::shared_ptr<TrackPreviewCache> trackPreviews;
        std::shared_ptr<MenuMusic> menuMusic;
        std::shared_ptr<RaceSession> preparedRace;
        std::optional<RaceResults> raceResults;
        std::vector<std::string> movieQueue;
        std::shared_ptr<Car> LoadMenuCar();
        std::string MenuLayoutPath(std::string const &page) const {
            if (page == "career") return "../resources/ui/menu/layout/career.json";
            if (page == "showcase") return "../resources/ui/menu/layout/showcase.json";
            auto const layout = page == "mainMenu" ? "raceSetup" : page;
            return "../resources/ui/menu/layout/" + layout + ".json";
        }
    };

    class MainMenuState : public IState {
      public:
        explicit MainMenuState(GameContext &context);

        void OnEnter() override;
        void OnUpdate(float deltaTime) override;
        void OnExit() override;
        GameState GetNextState() const override;

        // Callback for starting race
        void OnStartRaceClicked();

      private:
        GameContext &m_context;
        InputManager m_inputManager;
        std::unique_ptr<UIManager> m_uiManager;
        GameState m_nextState{GameState::MainMenu};
        std::string m_pendingPage;
        std::shared_ptr<VehicleSelection> m_showroom;
        float m_sirenTime{0};
        int m_musicSelection{};
        NFSVersion m_opponentCatalogVersion{NFSVersion::UNKNOWN};
        OpponentCatalog m_opponentCatalog;
        std::vector<std::string> m_opponentChoices;
        UILayoutLoader::CallbackRegistry m_callbacks;
        int m_careerEventIdx{0};
        int m_careerDealerIdx{0};
        bool m_previewDealerCar{false};
        std::string m_careerFeedback{"Win trophies, upgrade cars & risk Pink Slips!"};

        // Showcase 鉴赏馆状态（实车摄影 / 内饰全景 / 赛道预告 / 过场影院 + 英语语音解说）
        int m_scCategory{0}; // 0=Cars, 1=Tracks, 2=Movies
        int m_scItemIdx{0};
        int m_scViewMode{0}; // Cars: 0=Photos(1..6), 1=Interior(0..4); Tracks: 0=Slide, 1=MAD Video
        int m_scSlideIdx{0};
        float m_scSlideTimer{0.f};
        EaMadPlayer m_scVideo;
        // 严格保持 output 先于 bank 析构
        std::unique_ptr<OneShotBank> m_scVoiceBank;
        std::unique_ptr<AudioOutput> m_scVoiceOut;

        void ShowPage(std::string const &page);
        void RefreshSummary();
        void RefreshCareerPage();
        void SyncCareerShowroom();
        void RefreshShowcasePage(bool playNarration = false);
        void StopShowcaseMedia();
        void PlayShowcaseNarration(std::filesystem::path const &bankPath, unsigned slot = 0);
    };
} // namespace OpenNFS
