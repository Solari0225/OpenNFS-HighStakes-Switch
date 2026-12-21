#include "PoliceRadio.h"
#include <Shared/Audio/EaSoundBank.h>
#include <format>
#include <g3log/g3log.hpp>

namespace OpenNFS {
    namespace {
        std::uint32_t NextRand(std::uint32_t &state) {
            state = state * 1664525u + 1013904223u;
            return state >> 8;
        }
    } // namespace

    bool PoliceRadio::BankChannel::Load(std::filesystem::path const &path) {
        if (!std::filesystem::is_regular_file(path)) return false;
        try {
            LibOpenNFS::Shared::EaSoundBank raw(path);
            validSlots.clear();
            auto const &sounds = raw.Sounds();
            for (std::size_t i = 0; i < sounds.size(); ++i) {
                if (!sounds[i].empty()) validSlots.push_back(static_cast<unsigned>(i));
            }
            if (validSlots.empty()) return false;
            bank = std::make_unique<OneShotBank>(raw);
            output = std::make_unique<AudioOutput>(*bank, OneShotBank::OutputRate, AudioOutput::Category::Effects);
            return true;
        } catch (std::exception const &error) {
            output.reset();
            bank.reset();
            validSlots.clear();
            LOG(WARNING) << "PoliceRadio failed loading " << path.filename().string() << ": " << error.what();
            return false;
        }
    }

    bool PoliceRadio::BankChannel::PlayRandomFromRange(unsigned minSlot, unsigned maxSlot, std::uint32_t &rng, float gain) {
        if (!bank || validSlots.empty()) return false;
        std::vector<unsigned> candidates;
        for (unsigned s : validSlots) {
            if (s >= minSlot && s <= maxSlot) candidates.push_back(s);
        }
        if (candidates.empty()) candidates = validSlots;
        unsigned const slot = candidates[NextRand(rng) % candidates.size()];
        return bank->Play(slot, gain);
    }

    bool PoliceRadio::BankChannel::PlayAny(std::uint32_t &rng, float gain) {
        if (!bank || validSlots.empty()) return false;
        unsigned const slot = validSlots[NextRand(rng) % validSlots.size()];
        return bank->Play(slot, gain);
    }

    PoliceRadio::PoliceRadio(std::filesystem::path const &speechDir, int originalTrackIndex, bool enablePolice) {
        m_lapSpeech.Load(speechDir / "lapeng.bnk");
        if (!enablePolice) return;

        int loaded = 0;
        if (m_dispatch.Load(speechDir / "dispatch.bnk")) ++loaded;
        if (m_officer.Load(speechDir / "officer1.bnk")) ++loaded;
        if (m_copSpeech.Load(speechDir / "copspch.bnk")) ++loaded;
        if (m_helicopter.Load(speechDir / "helicop.bnk")) ++loaded;
        if (originalTrackIndex >= 0 && originalTrackIndex <= 18) {
            auto const locName = std::format("c1tloc{:02d}.bnk", originalTrackIndex);
            if (!m_trackLoc.Load(speechDir / locName)) {
                auto const altName = std::format("dptloc{:02d}.bnk", originalTrackIndex);
                if (m_trackLoc.Load(speechDir / altName)) ++loaded;
            } else {
                ++loaded;
            }
        }
        LOG(INFO) << "PoliceRadio loaded " << loaded << " original EA speech banks (trackIndex=" << originalTrackIndex << ")";
    }

    PoliceRadio::~PoliceRadio() = default;

    void PoliceRadio::Update(float deltaTime) {
        if (m_radioCooldown > 0.f) m_radioCooldown = std::max(0.f, m_radioCooldown - deltaTime);
        if (m_locationTimer > 0.f) m_locationTimer = std::max(0.f, m_locationTimer - deltaTime);
    }

    void PoliceRadio::OnPursuitStart() {
        if (m_radioCooldown > 0.f) return;
        if (m_officer.PlayRandomFromRange(0, 15, m_rng, 0.92f) ||
            m_copSpeech.PlayRandomFromRange(0, 9, m_rng, 0.92f) ||
            m_dispatch.PlayRandomFromRange(0, 15, m_rng, 0.90f)) {
            m_radioCooldown = 2.6f;
        }
    }

    void PoliceRadio::OnHeatEscalation(int heatLevel) {
        if (m_radioCooldown > 0.f) return;
        unsigned lo = heatLevel >= 3 ? 32 : 16;
        unsigned hi = heatLevel >= 3 ? 63 : 31;
        if (m_dispatch.PlayRandomFromRange(lo, hi, m_rng, 0.95f) ||
            m_officer.PlayRandomFromRange(16, 40, m_rng, 0.92f)) {
            m_radioCooldown = 3.0f;
        }
    }

    void PoliceRadio::OnRoadblockDeployed(bool spikeStrip) {
        if (m_radioCooldown > 0.f) return;
        unsigned lo = spikeStrip ? 48 : 30;
        unsigned hi = spikeStrip ? 85 : 55;
        if (m_dispatch.PlayRandomFromRange(lo, hi, m_rng, 0.95f) ||
            m_copSpeech.PlayRandomFromRange(16, 34, m_rng, 0.92f)) {
            m_radioCooldown = 3.2f;
        }
    }

    void PoliceRadio::OnTicketIssued(int tickets) {
        (void)tickets;
        if (m_officer.PlayRandomFromRange(40, 75, m_rng, 0.95f) ||
            m_copSpeech.PlayAny(m_rng, 0.95f)) {
            m_radioCooldown = 2.8f;
        }
    }

    void PoliceRadio::OnSuspectBusted() {
        if (m_dispatch.PlayRandomFromRange(64, 111, m_rng, 0.98f) ||
            m_officer.PlayAny(m_rng, 0.98f)) {
            m_radioCooldown = 4.0f;
        }
    }

    void PoliceRadio::OnSuspectEvaded() {
        if (m_radioCooldown > 0.f) return;
        if (m_officer.PlayRandomFromRange(16, 35, m_rng, 0.88f) ||
            m_dispatch.PlayRandomFromRange(16, 35, m_rng, 0.88f)) {
            m_radioCooldown = 3.2f;
        }
    }

    void PoliceRadio::OnHelicopterDispatched() {
        if (m_helicopter.PlayAny(m_rng, 0.95f) || m_dispatch.PlayAny(m_rng, 0.92f)) {
            m_radioCooldown = 3.5f;
        }
    }

    void PoliceRadio::OnTrackLocationCallout() {
        if (m_radioCooldown > 0.f || m_locationTimer > 0.f) return;
        if (m_trackLoc.PlayAny(m_rng, 0.86f)) {
            m_radioCooldown = 3.0f;
            m_locationTimer = 18.f;
        }
    }

    void PoliceRadio::OnFinalLap() {
        // lapeng.bnk 末圈语音
        if (m_lapSpeech.PlayRandomFromRange(0, 8, m_rng, 0.92f)) {
            m_radioCooldown = std::max(m_radioCooldown, 1.8f);
        }
    }
} // namespace OpenNFS
