#pragma once

#include "AudioOutput.h"
#include "OneShotBank.h"
#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>

namespace OpenNFS {
    // 1999 原版 NFS4 警方无线电调度与赛道圈数语音系统
    // 集成 dispatch.bnk、officer1.bnk、copspch.bnk、helicop.bnk、lapeng.bnk 与赛道专属 c1tlocXX.bnk
    class PoliceRadio {
      public:
        PoliceRadio(std::filesystem::path const &speechDir, int originalTrackIndex, bool enablePolice);
        ~PoliceRadio();

        void Update(float deltaTime);

        void OnPursuitStart();
        void OnHeatEscalation(int heatLevel);
        void OnRoadblockDeployed(bool spikeStrip);
        void OnTicketIssued(int tickets);
        void OnSuspectBusted();
        void OnSuspectEvaded();
        void OnHelicopterDispatched();
        void OnTrackLocationCallout();
        void OnFinalLap();

      private:
        struct BankChannel {
            std::unique_ptr<OneShotBank> bank;
            std::unique_ptr<AudioOutput> output;
            std::vector<unsigned> validSlots;

            ~BankChannel() {
                output.reset();
                bank.reset();
            }
            bool Load(std::filesystem::path const &path);
            bool PlayRandomFromRange(unsigned minSlot, unsigned maxSlot, std::uint32_t &rng, float gain);
            bool PlayAny(std::uint32_t &rng, float gain);
        };

        std::uint32_t m_rng{0x4E465334u};
        float m_radioCooldown{0.f};
        float m_locationTimer{14.f};

        BankChannel m_dispatch;
        BankChannel m_officer;
        BankChannel m_copSpeech;
        BankChannel m_helicopter;
        BankChannel m_trackLoc;
        BankChannel m_lapSpeech;
    };
} // namespace OpenNFS
