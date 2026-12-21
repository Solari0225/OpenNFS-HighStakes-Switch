#include "MenuAudio.h"
#include <Shared/Audio/EaSoundBank.h>
#include <g3log/g3log.hpp>

namespace OpenNFS {
    MenuAudio &MenuAudio::Get() {
        static MenuAudio instance;
        return instance;
    }

    void MenuAudio::Initialise(std::filesystem::path const &resourceRoot) {
        if (m_attempted) return;
        m_attempted = true;
        auto const bankPath = resourceRoot / "NFS_4/data/audio/sfx/fesfx.bnk";
        if (!std::filesystem::is_regular_file(bankPath)) {
            LOG(WARNING) << "MenuAudio: fesfx.bnk not found at " << bankPath.string();
            return;
        }
        try {
            LibOpenNFS::Shared::EaSoundBank bank(bankPath);
            m_bank = std::make_unique<OneShotBank>(bank);
            m_output = std::make_unique<AudioOutput>(*m_bank, OneShotBank::OutputRate, AudioOutput::Category::Effects);
            LOG(INFO) << "MenuAudio initialised from " << bankPath.string();
        } catch (std::exception const &error) {
            m_output.reset();
            m_bank.reset();
            LOG(WARNING) << "MenuAudio unavailable: " << error.what();
        }
    }

    void MenuAudio::Shutdown() {
        m_output.reset();
        m_bank.reset();
    }

    void MenuAudio::PlayMove() {
        if (!m_bank) return;
        // fesfx.bnk: slot 32 (0.06s) / slot 33 (0.07s) 清脆导航点击音
        constexpr unsigned slots[2]{32, 33};
        unsigned const slot = slots[m_moveToggle++ & 1u];
        if (!m_bank->Play(slot, 0.55f)) (void)m_bank->Play(0, 0.55f);
    }

    void MenuAudio::PlayConfirm() {
        if (!m_bank) return;
        // fesfx.bnk: slot 34 (0.09s) / slot 35 (0.12s) 科技确认音
        constexpr unsigned slots[2]{34, 35};
        unsigned const slot = slots[m_confirmToggle++ & 1u];
        if (!m_bank->Play(slot, 0.72f)) (void)m_bank->Play(1, 0.72f);
    }

    void MenuAudio::PlayBack() {
        if (!m_bank) return;
        // fesfx.bnk: slot 36 (0.22s) / slot 37 (0.12s) 返回退出音
        if (!m_bank->Play(37, 0.68f)) (void)m_bank->Play(36, 0.65f);
    }

    void MenuAudio::PlayPurchase() {
        if (!m_bank) return;
        // fesfx.bnk: slot 3 (0.48s) / slot 17 (0.56s) 交易/改装确认提示音
        if (!m_bank->Play(17, 0.80f)) (void)m_bank->Play(3, 0.80f);
    }

    void MenuAudio::PlayError() {
        if (!m_bank) return;
        // fesfx.bnk: slot 2 (0.03s) / slot 36 低沉提示音
        if (!m_bank->Play(36, 0.60f)) (void)m_bank->Play(2, 0.60f);
    }
} // namespace OpenNFS
