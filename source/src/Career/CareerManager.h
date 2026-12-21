#pragma once

#include "../Race/RaceResults.h"
#include <array>
#include <string>
#include <vector>

namespace OpenNFS {
    enum class CarClass : int {
        B = 0,   // NFS4 fedata class 3
        A = 1,   // NFS4 fedata class 2
        AA = 2,  // NFS4 fedata class 1
        AAA = 3  // NFS4 fedata class 0
    };

    struct DealershipCar {
        std::string id;
        std::string name;
        CarClass carClass{CarClass::B};
        int price{30000};
        int baseSpeed{60};
        int baseAccel{60};
        int baseHandling{60};
    };

    struct OwnedCar {
        int uid{1};
        std::string carId{"bz3r"};
        int colourIndex{0};
        int upgradeLevel{0}; // 0=Stock, 1=Lv1, 2=Lv2, 3=Lv3
        float damage{0.f};   // 0..1 持久车损
        int wins{0};
        int racesRun{0};
        bool wonByPinkSlip{false};
    };

    enum class SeriesType : int {
        Single = 0,
        Tournament = 1, // 多站累计积分锦标赛（10 / 6 / 4 / 3 / 2 / 1 分制）
        Knockout = 2    // 8 轮末位淘汰赛（每站淘汰最后一名）
    };

    struct CareerEvent {
        std::string id;
        std::string name;
        std::string trackId;
        CarClass minClass{CarClass::B};
        int laps{2};
        int opponents{3};
        int entryFee{0};
        int firstPrize{18000};
        bool hotPursuit{false};
        bool isHighStakes{false};
        std::string stakeCarId; // 赌车赛或 8 轮 Knockout 夺冠奖励车
        bool night{false};
        bool weather{false};
        SeriesType seriesType{SeriesType::Single};
        std::vector<std::string> roundTracks{}; // 锦标赛 / 8 轮 Knockout 赛道巡回表
    };

    struct ActiveSeriesState {
        bool active{false};
        std::string eventId;
        SeriesType type{SeriesType::Single};
        int roundIndex{0};       // 当前待赛轮次（0-based）
        int totalRounds{1};
        int playerPoints{0};     // 锦标赛玩家累计积分
        int rivalTopPoints{0};   // 锦标赛头号 AI 累计积分
        int remainingRacers{8};  // Knockout 当前在赛总人数（含玩家）
    };

    struct EventProgress {
        int bestPosition{0}; // 0=未参赛, 1=金杯, 2=银杯, 3=铜杯
        int completions{0};
    };

    struct CareerSettlement {
        bool valid{false};
        std::string eventName;
        int position{0};
        int prizeEarned{0};
        int finesDeducted{0};
        float newDamage{0.f};
        bool busted{false};
        bool pinkSlipWon{false};
        bool pinkSlipLost{false};
        std::string pinkSlipCarName;
        std::string headline;
        std::string detail;
    };

    // 《极品飞车 4：孤注一掷》生涯模式、车行购卖、3级性能改装、车损修车与孤注一掷赌车管理器
    class CareerManager {
      public:
        static CareerManager &Get();

        void Load();
        bool Save() const;
        void ResetCareer();

        [[nodiscard]] int Cash() const { return m_cash; }
        [[nodiscard]] int TotalWins() const { return m_totalWins; }
        [[nodiscard]] int TotalRaces() const { return m_totalRaces; }
        [[nodiscard]] int PinkSlipsWon() const { return m_pinkSlipsWon; }
        [[nodiscard]] int PinkSlipsLost() const { return m_pinkSlipsLost; }
        [[nodiscard]] int GoldTrophies() const;

        [[nodiscard]] std::vector<DealershipCar> const &Catalog() const { return m_catalog; }
        [[nodiscard]] DealershipCar const *FindCatalogCar(std::string const &carId) const;
        [[nodiscard]] std::vector<OwnedCar> const &Garage() const { return m_garage; }
        [[nodiscard]] int SelectedGarageIndex() const { return m_selectedGarageIdx; }
        [[nodiscard]] OwnedCar const &SelectedCar() const;
        void SelectGarageIndex(int index);

        [[nodiscard]] std::vector<CareerEvent> const &Events() const { return m_events; }
        [[nodiscard]] CareerEvent const *FindEvent(std::string const &eventId) const;
        [[nodiscard]] EventProgress GetEventProgress(std::string const &eventId) const;
        [[nodiscard]] bool IsEventEligible(CareerEvent const &ev, std::string *reasonOut = nullptr) const;
        [[nodiscard]] ActiveSeriesState const &ActiveSeries() const { return m_activeSeries; }
        [[nodiscard]] std::string CurrentTrackForEvent(CareerEvent const &ev) const;
        [[nodiscard]] int CurrentOpponentsForEvent(CareerEvent const &ev) const;
        [[nodiscard]] std::string SeriesStatusText(CareerEvent const &ev) const;
        void AbandonActiveSeries();

        // 费用与性能查询
        [[nodiscard]] int UpgradeCost(OwnedCar const &car) const;
        [[nodiscard]] int RepairCost(OwnedCar const &car) const;
        [[nodiscard]] int SellValue(OwnedCar const &car) const;
        [[nodiscard]] std::array<int, 3> EffectiveStats(OwnedCar const &car) const; // {Speed, Accel, Handling}

        // 车库与车行操作（自动落盘）
        bool BuyCar(std::string const &carId, std::string &feedbackOut);
        bool SellSelectedCar(std::string &feedbackOut);
        bool UpgradeSelectedCar(std::string &feedbackOut);
        bool RepairSelectedCar(std::string &feedbackOut);
        bool CycleSelectedCarPaint(int maxColours, std::string &feedbackOut);

        // 开赛报名与赛后闭环结算
        bool BeginEvent(std::string const &eventId, std::string &feedbackOut);
        CareerSettlement SettleRace(RaceResults const &results);

        [[nodiscard]] CareerSettlement const &LastSettlement() const { return m_lastSettlement; }
        void ClearLastSettlement() { m_lastSettlement = {}; }

        static char const *ClassLabel(CarClass c);

      private:
        CareerManager();
        void _InitCatalogAndEvents();
        void _EnsureStarterCar();
        [[nodiscard]] std::string _SavePath() const;

        bool m_loaded{false};
        int m_cash{35000};
        int m_nextUid{1};
        int m_selectedGarageIdx{0};
        int m_totalWins{0};
        int m_totalRaces{0};
        int m_pinkSlipsWon{0};
        int m_pinkSlipsLost{0};
        std::vector<DealershipCar> m_catalog;
        std::vector<CareerEvent> m_events;
        std::vector<OwnedCar> m_garage;
        std::vector<std::pair<std::string, EventProgress>> m_progress;
        ActiveSeriesState m_activeSeries{};
        CareerSettlement m_lastSettlement{};
    };
} // namespace OpenNFS
