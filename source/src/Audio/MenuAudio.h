#pragma once

#include "AudioOutput.h"
#include "OneShotBank.h"
#include <filesystem>
#include <memory>

namespace OpenNFS {
    // 1999 原版 NFS4 前端菜单交互与车行交易音效（源自 audio/sfx/fesfx.bnk）
    class MenuAudio {
      public:
        static MenuAudio &Get();

        void Initialise(std::filesystem::path const &resourceRoot);
        void Shutdown();

        void PlayMove();
        void PlayConfirm();
        void PlayBack();
        void PlayPurchase();
        void PlayError();

        [[nodiscard]] bool Ready() const { return m_bank != nullptr; }

      private:
        MenuAudio() = default;
        ~MenuAudio() { Shutdown(); }

        // 严格保证输出设备先于音源析构
        std::unique_ptr<OneShotBank> m_bank;
        std::unique_ptr<AudioOutput> m_output;
        unsigned m_moveToggle{0};
        unsigned m_confirmToggle{0};
        bool m_attempted{false};
    };
} // namespace OpenNFS
