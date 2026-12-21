#include "IntroMovieState.h"
#include "../Audio/MenuAudio.h"
#include "../Config.h"
#include <g3log/g3log.hpp>

namespace OpenNFS {
    IntroMovieState::IntroMovieState(GameContext &context)
        : m_context(context), m_inputManager(context.window) {}

    bool IntroMovieState::_OpenNextInQueue() {
        while (m_index < m_playlist.size()) {
            auto const &path = m_playlist[m_index++];
            if (m_player.Open(path, false, true)) {
                auto const stem = path.stem().string();
                std::string label = "NOW PLAYING: " + stem;
                if (stem == "eatumble") label = "ELECTRONIC ARTS PRESENTS";
                else if (stem == "nfstitle") label = "NEED FOR SPEED: HIGH STAKES  -  INTRO MOVIE";
                else if (stem.starts_with("demoav")) label = "HIGH STAKES DEMO REEL  (" + stem + ")";
                if (m_uiManager) {
                    m_uiManager->SetText("movieTitle", label);
                    m_uiManager->SetTextureResource("movieFrame", m_player.TextureResource());
                }
                return true;
            }
        }
        return false;
    }

    void IntroMovieState::OnEnter() {
        glfwSetWindowUserPointer(m_context.window.get(), &m_inputManager);
        m_nextState = GameState::IntroMovie;
        m_elapsed = 0.f;
        m_skipHeld = true;
        m_index = 0;
        m_playlist.clear();

        auto const movieDir = std::filesystem::path(RESOURCE_PATH) / "NFS_4/data/movies";
        if (!m_context.movieQueue.empty()) {
            for (auto const &name : m_context.movieQueue) {
                auto const p = movieDir / name;
                if (std::filesystem::is_regular_file(p)) m_playlist.push_back(p);
            }
            m_context.movieQueue.clear();
        } else {
            for (char const *f : {"eatumble.mad", "nfstitle.mad"}) {
                auto const p = movieDir / f;
                if (std::filesystem::is_regular_file(p)) m_playlist.push_back(p);
            }
        }

        m_uiManager = std::make_unique<UIManager>("../resources/ui/menu/layout/introMovie.json", UILayoutLoader::CallbackRegistry{});
        if (!_OpenNextInQueue()) {
            LOG(WARNING) << "IntroMovieState: no valid .mad movies found, entering MainMenu";
            m_nextState = GameState::MainMenu;
        }
    }

    void IntroMovieState::OnUpdate(float const deltaTime) {
        m_inputManager.Scan(false);
        m_elapsed += deltaTime;

        auto *win = m_context.window.get();
        bool const anySkip = m_inputManager.escape || m_inputManager.mouseLeft ||
                             (win && (glfwGetKey(win, GLFW_KEY_ENTER) == GLFW_PRESS ||
                                      glfwGetKey(win, GLFW_KEY_SPACE) == GLFW_PRESS));
        if (anySkip && !m_skipHeld && m_elapsed > 0.35f) {
            MenuAudio::Get().PlayConfirm();
            m_player.Close();
            m_nextState = GameState::MainMenu;
            return;
        }
        m_skipHeld = anySkip;

        if (!m_player.Update(deltaTime)) {
            if (!_OpenNextInQueue()) {
                m_nextState = GameState::MainMenu;
                return;
            }
        }
        if (m_uiManager) {
            m_uiManager->ResizeToWindow();
            m_uiManager->SetTextureResource("movieFrame", m_player.TextureResource());
            m_uiManager->Render();
        }
    }

    void IntroMovieState::OnExit() {
        m_player.Close();
        m_uiManager.reset();
    }
} // namespace OpenNFS
