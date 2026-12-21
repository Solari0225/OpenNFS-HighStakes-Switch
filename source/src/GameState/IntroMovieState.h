#pragma once

#include "GameState.h"
#include "MainMenuState.h"
#include "../Input/InputManager.h"
#include "../Media/EaMadPlayer.h"
#include "../UI/UIManager.h"
#include <memory>
#include <string>
#include <vector>

namespace OpenNFS {
    // 1999 原版 EA MAD 全屏过场影院状态（开场 EA Logo + High Stakes CG 及鉴赏馆影院回放）
    class IntroMovieState final : public IState {
      public:
        explicit IntroMovieState(GameContext &context);

        void OnEnter() override;
        void OnUpdate(float deltaTime) override;
        void OnExit() override;
        [[nodiscard]] GameState GetNextState() const override { return m_nextState; }

      private:
        bool _OpenNextInQueue();

        GameContext &m_context;
        InputManager m_inputManager;
        std::unique_ptr<UIManager> m_uiManager;
        EaMadPlayer m_player;
        std::vector<std::filesystem::path> m_playlist;
        std::size_t m_index{0};
        float m_elapsed{0.f};
        bool m_skipHeld{true};
        GameState m_nextState{GameState::IntroMovie};
    };
} // namespace OpenNFS
