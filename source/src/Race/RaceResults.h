#pragma once
#include "RaceStanding.h"
#include <string>
#include <vector>

namespace OpenNFS {
    struct RacerResult {
        std::string name;
        bool player{};
        RaceStanding standing;
        std::vector<int> lapTicks;
    };
    // Owns its data so it survives race/physics teardown and menu transitions.
    struct RaceResults {
        std::vector<RacerResult> racers;
        // 警车追逐、扮演警察与车损结算字段
        bool hotPursuit{};
        bool beTheCop{};
        int arrestsCount{};
        int totalSpeeders{};
        bool patrolVictory{};
        bool busted{};
        int ticketsIssued{};
        int totalFines{};
        int maxHeatLevel{};
        float playerDamagePercent{};
        float pursuitDurationSeconds{};
        bool spikeHit{};
        // 生涯与赌车结算上下文
        bool isCareerRace{};
        bool isHighStakes{};
        std::string careerEventId{};
        std::string playerCarId{};
        std::string stakeOpponentCarId{};
    };
}
