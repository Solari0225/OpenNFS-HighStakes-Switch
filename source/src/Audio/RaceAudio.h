#pragma once
#include "NFS3/EnginePlayback.h"
#include "NFS3/RainPlayback.h"
#include "NFS4/EnginePlayback.h"
#include "NFS4/MusicSelection.h"
#include "NFS4/NearbyCars.h"
#include "NFS4/StartingGridEngine.h"
#include "NFS4/TrackPlayback.h"
#include "OneShotBank.h"
#include "PoliceRadio.h"
#include "SirenPlayback.h"
#include "SkidPlayback.h"
#include "StreamingMusic.h"
#include "../Race/RacerManager.h"
#include "../Camera/BaseCamera.h"
#include "../Renderer/WeatherDraw.h"

namespace OpenNFS {
    struct PursuitHudState;

    class RaceAudio {
      public:
        RaceAudio(std::shared_ptr<Track> const &track, std::shared_ptr<PlayerAgent> const &player,
                  RacerManager const &racers, PhysicsManager const &physics);
        ~RaceAudio();
        void UpdatePlayerEngineAudio();
        void UpdateEngineAudio(NFS4::SimulationContext const &context, BaseCamera const &camera,
                               CameraMode cameraMode, unsigned cameraTarget);
        void UpdateMusic();
        void UpdateListener(BaseCamera const &activeCamera, std::uint64_t ticks);
        void UpdateWeather(unsigned intensity, std::span<WeatherEffects::RainDropSound const> sounds);
        void PlayCountdown(unsigned sound);
        void PlayCollision(float intensity, bool carToCar, float pan = 0.f);
        void PlayTireBlowout();
        void PlayFinalLap();
        void UpdatePursuitAudio(PursuitHudState const &ps, float deltaTime);
        void UpdateSiren(float gain, float pitch, float pan);
        void SetPaused(bool paused);
        void ApplyVolumes();
      private:
        void _StartNFS4MusicStream(bool highEnergyPursuit);

        std::shared_ptr<Track> m_track;
        std::shared_ptr<PlayerAgent> m_playerAgent;
        RacerManager const &m_racerManager;
        PhysicsManager const &m_physicsManager;
        std::shared_ptr<std::atomic<unsigned>> m_musicIntensity;
        std::unique_ptr<StreamingMusic> m_music;
        std::filesystem::path m_nfs4MusicDir;
        bool m_pursuitMusicActive{false};
        float m_pursuitMusicHoldTimer{0.f};
        std::unique_ptr<OneShotBank> m_countdownSpeech;
        // Destroy the device before its source, so no callback outlives samples.
        std::unique_ptr<AudioOutput> m_countdownOutput;
        std::unique_ptr<OneShotBank> m_impactBank;
        std::unique_ptr<AudioOutput> m_impactOutput;
        std::unique_ptr<PoliceRadio> m_policeRadio;
        float m_collisionCooldown{0.f};
        std::uint32_t m_sfxRng{0xC0111510u};
        bool m_prevInPursuit{false};
        int m_prevHeatLevel{1};
        int m_prevTickets{0};
        bool m_prevBusted{false};
        bool m_prevSpikeHit{false};
        int m_prevHazardKind{0};
        bool m_prevChopper{false};
        std::unique_ptr<NFS3::RainPlayback> m_rainSounds;
        std::unique_ptr<AudioOutput> m_rainOutput;
        std::unique_ptr<SkidPlayback> m_skidAudio;
        std::unique_ptr<AudioOutput> m_skidOutput;
        std::unique_ptr<SirenPlayback> m_sirenAudio;
        std::unique_ptr<AudioOutput> m_sirenOutput;
        glm::vec3 m_previousAudioCameraPosition{};
        CameraMode m_previousAudioCameraMode{CameraMode::FREE_LOOK};
        bool m_hasAudioCameraPosition{};
        std::vector<NFS4::NearbyCar> m_nearbyAudioCandidates;
        std::array<NFS4::StartingGridEngine, 3> m_startingGridEngines{};
        NFS4::MusicRandom m_engineRandom;
        std::unique_ptr<NFS3::EnginePlayback> m_nfs3EngineAudio;
        std::unique_ptr<AudioOutput> m_nfs3EngineOutput;
        std::unique_ptr<NFS4::EnginePlayback> m_engineAudio;
        std::unique_ptr<NFS4::TrackPlayback> m_trackAudio;
        NFS4::RoadContact m_audioRoadContact;
    };
}
