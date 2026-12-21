#pragma once

#include "AudioOutput.h"
#include "SampleVoice.h"
#include <Shared/Audio/EaSoundBank.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <optional>

namespace OpenNFS {
    // 基于原版 NFS4 audio/sfx/siren.bnk 的实时循环警笛播放器
    // 音频线程无锁读取距离衰减音量、多普勒音高与左右声像，直接接入 libnx audout 48kHz 混音器
    class SirenPlayback final : public AudioSource {
      public:
        static constexpr unsigned OutputRate = 22050;

        explicit SirenPlayback(std::filesystem::path const &sirenBankPath) {
            LibOpenNFS::Shared::EaSoundBank bank(sirenBankPath);
            for (std::size_t slot = 0; slot < bank.Sounds().size(); ++slot) {
                if (bank.Sounds()[slot].empty()) continue;
                try {
                    auto sample = PcmSample::FromBank(bank, slot, 0);
                    if (sample.Format().sampleFrames >= 4000) {
                        m_sample.emplace(std::move(sample));
                        break;
                    }
                } catch (...) {}
            }
            if (!m_sample) {
                for (std::size_t slot = 0; slot < bank.Sounds().size(); ++slot) {
                    if (bank.Sounds()[slot].empty()) continue;
                    try {
                        m_sample.emplace(PcmSample::FromBank(bank, slot, 0));
                        break;
                    } catch (...) {}
                }
            }
        }

        [[nodiscard]] bool Ready() const { return m_sample.has_value(); }

        void SetState(float gain, float pitch, float pan) noexcept {
            m_targetGain.store(std::clamp(gain, 0.f, 1.f), std::memory_order_relaxed);
            m_targetPitch.store(std::clamp(pitch, 0.78f, 1.32f), std::memory_order_relaxed);
            m_targetPan.store(std::clamp(pan, -1.f, 1.f), std::memory_order_relaxed);
        }

        void Render(std::span<float> stereo) noexcept override {
            std::fill(stereo.begin(), stereo.end(), 0.f);
            if (!m_sample) return;
            auto const &fmt = m_sample->Format();
            std::uint32_t const totalFrames = fmt.sampleFrames;
            if (totalFrames < 2) return;

            float const targetGain = m_targetGain.load(std::memory_order_relaxed);
            float const targetPitch = m_targetPitch.load(std::memory_order_relaxed);
            float const pan = m_targetPan.load(std::memory_order_relaxed);
            if (targetGain <= 0.002f && m_currentGain <= 0.002f) {
                m_currentGain = 0.f;
                return;
            }

            float const leftPan = std::clamp(1.f - std::max(0.f, pan) * 0.55f, 0.25f, 1.f);
            float const rightPan = std::clamp(1.f + std::min(0.f, pan) * 0.55f, 0.25f, 1.f);
            std::uint32_t const loopStart = m_sample->LoopEnd() ? m_sample->LoopStart() : 0u;
            std::uint32_t const loopEnd = m_sample->LoopEnd() ? m_sample->LoopEnd() : totalFrames;
            double const loopLen = static_cast<double>(std::max(1u, loopEnd - loopStart));
            double const step = (static_cast<double>(fmt.sampleRate) / static_cast<double>(OutputRate)) * static_cast<double>(targetPitch);
            std::size_t const frameCount = stereo.size() / 2;

            for (std::size_t i = 0; i < frameCount; ++i) {
                m_currentGain += (targetGain - m_currentGain) * 0.004f;
                std::uint32_t const idx0 = static_cast<std::uint32_t>(m_cursor);
                std::uint32_t const idx1 = (idx0 + 1 < loopEnd) ? (idx0 + 1) : loopStart;
                float const frac = static_cast<float>(m_cursor - std::floor(m_cursor));
                float const s0 = m_sample->At(idx0, 0);
                float const s1 = m_sample->At(idx1, 0);
                float const val = (s0 + (s1 - s0) * frac) * m_currentGain * 0.55f;
                stereo[i * 2 + 0] = val * leftPan;
                stereo[i * 2 + 1] = val * rightPan;
                m_cursor += step;
                if (m_cursor >= static_cast<double>(loopEnd)) {
                    m_cursor = static_cast<double>(loopStart) + std::fmod(m_cursor - static_cast<double>(loopStart), loopLen);
                }
            }
        }

      private:
        std::optional<PcmSample> m_sample;
        double m_cursor{0.0};
        float m_currentGain{0.f};
        std::atomic<float> m_targetGain{0.f};
        std::atomic<float> m_targetPitch{1.f};
        std::atomic<float> m_targetPan{0.f};
    };
} // namespace OpenNFS
