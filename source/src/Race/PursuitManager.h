#pragma once

#include "../Physics/Car.h"
#include "../Scene/Track.h"
#include "Agents/CarAgent.h"
#include "NFS4/AIRaceSimulation.h"
#include <glm/glm.hpp>
#include <memory>
#include <string>
#include <vector>

namespace OpenNFS {
    enum class PursuitHazardKind : uint8_t {
        None = 0,
        Roadblock = 1,
        SpikeStrip = 2
    };

    struct PursuitHudState {
        bool active{false};
        bool beTheCop{false};
        bool inPursuit{false};
        int heatLevel{1};
        int maxHeatLevel{1};
        int ticketsIssued{0};
        int maxTickets{3};
        int totalFines{0};
        float arrestProgress{0.f};  // 0..1
        float evadeProgress{0.f};   // 0..1
        float nearestCopDist{999.f};
        bool nearestCopInFront{false};
        int activeCopCount{0};
        float pursuitDuration{0.f};
        bool busted{false};
        bool spikeHit{false};

        // 扮演警察（Be The Cop）专属状态
        int arrestsCount{0};
        int totalSpeeders{0};
        float patrolTimeLeft{180.f};
        bool patrolVictory{false};
        bool playerSirenOn{true};
        std::string targetSpeederName{};
        float targetSpeederDist{999.f};
        float targetSpeederKph{0.f};
        float roadblockCooldown{0.f};
        float chopperCooldown{0.f};

        // 3D 路障/钉刺带唯一真值世界坐标（渲染与物理碰撞 100% 共用）
        PursuitHazardKind hazardKind{PursuitHazardKind::None};
        float hazardDist{999.f};
        bool hazardGapLeft{true};
        glm::vec3 hazardCenterWorld{};
        glm::vec3 hazardFwdDir{0.f, 0.f, 1.f};
        glm::vec3 hazardRightDir{1.f, 0.f, 0.f};
        glm::vec3 hazardUpDir{0.f, 1.f, 0.f};
        glm::vec3 hazardLeftWorld{};
        glm::vec3 hazardRightWorld{};
        glm::vec3 spikeStartWorld{};
        glm::vec3 spikeEndWorld{};
        glm::vec3 gapStartWorld{};
        glm::vec3 gapEndWorld{};
        glm::vec3 hazardGapCenterWorld{};
        float spikeLatMin{0.f};
        float spikeLatMax{0.f};
        float gapLatMin{0.f};
        float gapLatMax{0.f};

        // 3D 警用直升机追光状态
        bool chopperActive{false};
        glm::vec3 chopperWorldPos{};
        glm::vec3 chopperGroundPos{};

        std::string bannerText{};
        float bannerTimer{0.f};
        bool bannerUrgent{false};

        // 实时警笛音频驱动参数
        float sirenGain{0.f};
        float sirenPitch{1.f};
        float sirenPan{0.f};
    };

    // 《极品飞车 4：孤注一掷》Hot Pursuit + Be The Cop 双模式追逐与支援调度器
    // 支持真 3D 路障警车阵列、真 3D 空中警用直升机与扮演警察逮捕机制
    class PursuitManager {
      public:
        PursuitManager(std::shared_ptr<Track> const &track,
                       std::vector<std::shared_ptr<CarAgent>> const &racers,
                       std::vector<std::size_t> policeIndices,
                       bool enabled,
                       bool beTheCop = false);

        [[nodiscard]] bool Active() const { return m_state.active; }
        [[nodiscard]] bool IsBeTheCop() const { return m_state.beTheCop; }
        [[nodiscard]] PursuitHudState const &State() const { return m_state; }
        [[nodiscard]] bool ShouldEndRaceAsBusted() const { return m_bustedFinishTimer >= 2.2f; }
        [[nodiscard]] bool ShouldEndPatrol() const { return m_patrolFinishTimer >= 2.2f; }
        [[nodiscard]] std::vector<std::shared_ptr<Car>> const &ExtraRenderCars() const { return m_extraRenderCars; }

        // 生成注入 NFS4::AIRaceSimulation 的警车/飙车族 AI 策略
        [[nodiscard]] NFS4::AIRaceSimulation::DecisionPolicy BuildDecisionPolicy();

        // 扮演警察模式战术按键响应
        void TogglePlayerSiren();
        void RequestCopRoadblock(bool spikeStrip = false);
        void RequestCopChopper();

        // 每渲染帧更新追捕态、通缉热度、逮捕/罚单、真 3D 路障阵、3D 直升机与警笛参数
        void Update(float deltaTime, glm::vec3 const &cameraPos, glm::vec3 const &cameraRight);

      private:
        struct CopUnit {
            std::size_t racerIndex{};
            bool engaged{false};
            float redeployCooldown{0.f};
        };

        struct SpeederUnit {
            std::size_t racerIndex{};
            bool arrested{false};
            float arrestProgress{0.f};
        };

        void _LoadSupportModels();
        void _TriggerBanner(std::string text, float duration, bool urgent);
        void _SpawnHazard(unsigned anchorRow, PursuitHazardKind kind, int rowsAheadOverride = -1);
        void _PoseRoadblockCars(float deltaTime);
        void _UpdateHazard(float deltaTime, unsigned playerRow);
        void _UpdateChopper(float deltaTime, glm::vec3 const &targetPos, glm::vec3 const &targetForward);
        void _UpdateBeTheCop(float deltaTime, glm::vec3 const &cameraPos, glm::vec3 const &cameraRight);
        void _RebuildExtraRenderList();
        void _RedeployCopAhead(CopUnit &cop, unsigned playerRow, int rowsAhead);
        [[nodiscard]] float _SignedRowDeltaMetres(unsigned fromRow, unsigned toRow) const;

        std::shared_ptr<Track> m_track;
        std::vector<std::shared_ptr<CarAgent>> const &m_racers;
        std::vector<CopUnit> m_cops;
        std::vector<SpeederUnit> m_speeders;
        PursuitHudState m_state{};

        // 真 3D 支援模型（2 辆原版路障警车 + 1 架原版警用直升机）
        std::array<std::shared_ptr<Car>, 2> m_roadblockCars;
        std::shared_ptr<Car> m_chopperCar;
        std::vector<std::shared_ptr<Car>> m_extraRenderCars;
        float m_chopperOrbitAngle{0.f};
        float m_chopperTimer{0.f};
        glm::vec3 m_chopperPos{0.f};
        bool m_chopperPosInit{false};

        unsigned m_hazardRow{0};
        bool m_hazardTriggered{false};
        bool m_prevHazardLongInit{false};
        float m_prevHazardLongDist{0.f};
        float m_roadblockHitCooldown{0.f};
        float m_hazardCooldown{14.f};
        float m_ticketImmunity{0.f};
        float m_evadeSeconds{0.f};
        float m_bustedFinishTimer{0.f};
        float m_patrolFinishTimer{0.f};
        float m_avgRowLength{8.f};
        std::uint32_t m_rng{0x911C0944u};
    };
} // namespace OpenNFS
