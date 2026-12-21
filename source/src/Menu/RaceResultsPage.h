#pragma once
#include "../Career/CareerManager.h"
#include "../Race/RaceResults.h"
#include "../UI/UIManager.h"
#include <algorithm>
#include <format>

namespace OpenNFS {
    inline std::string RaceTimeText(int ticks) {
        int const hundredths = std::max(0, ticks) * 100 / 64;
        return std::format("{}:{:02}.{:02}", hundredths / 6000, (hundredths / 100) % 60, hundredths % 100);
    }

    inline void PopulateRaceResults(UIManager &ui, RaceResults const &results) {
        auto racers = results.racers;
        std::stable_sort(racers.begin(), racers.end(), [](auto const &a, auto const &b) {
            return a.standing.position < b.standing.position;
        });
        for (unsigned row = 0; row < 8; ++row) {
            std::string const id = "result" + std::to_string(row);
            for (auto column : {"Position", "Name", "Laps", "Best", "Total"}) ui.SetText(id + column, "");
            if (row >= racers.size()) continue;
            auto const &racer = racers[row];
            auto const &standing = racer.standing;
            ui.SetText(id + "Position", std::to_string(standing.position));
            ui.SetText(id + "Name", racer.player ? "YOU" : racer.name);
            ui.SetText(id + "Laps", std::format("{}/{}", racer.lapTicks.size(), standing.lapCount));
            ui.SetText(id + "Best", standing.bestLapTicks ? RaceTimeText(*standing.bestLapTicks) : "--:--.--");
            ui.SetText(id + "Total", standing.finished ? RaceTimeText(standing.elapsedTicks) : "Unfinished");
            if (racer.player) {
                int const dmgPct = static_cast<int>(std::lround(results.playerDamagePercent * 100.f));
                auto const &settlement = CareerManager::Get().LastSettlement();
                if (results.isCareerRace && settlement.valid) {
                    ui.SetText("resultSummary", settlement.headline);
                    ui.SetText("resultLaps", settlement.detail);
                } else if (results.beTheCop) {
                    std::string const status = results.patrolVictory ? "PATROL COMPLETE!" : "SHIFT ENDED";
                    ui.SetText("resultSummary", std::format("{}   Arrests: {}/{}   Fines: ${}   Damage {}%",
                        status, results.arrestsCount, results.totalSpeeders, results.totalFines, dmgPct));
                    ui.SetText("resultLaps", std::format("Patrol Duration: {:.1f}s   Original Police Intercept Mode",
                        results.pursuitDurationSeconds));
                } else if (results.hotPursuit) {
                    std::string const status = results.busted ? "BUSTED!" : std::format("Pos {}/{}", standing.position, standing.fieldSize);
                    ui.SetText("resultSummary", std::format("{}   Heat {}   Tickets {} (${})   Damage {}%",
                        status, results.maxHeatLevel, results.ticketsIssued, results.totalFines, dmgPct));
                    std::string laps;
                    for (std::size_t i = 0; i < racer.lapTicks.size(); ++i) {
                        if (!laps.empty()) laps += "     ";
                        laps += std::format("Lap {}: {}", i + 1, RaceTimeText(racer.lapTicks[i]));
                    }
                    ui.SetText("resultLaps", laps);
                } else {
                    ui.SetText("resultSummary", std::format("Position {} of {}    Total {}    Damage {}%",
                        standing.position, standing.fieldSize, RaceTimeText(standing.elapsedTicks), dmgPct));
                    std::string laps;
                    for (std::size_t i = 0; i < racer.lapTicks.size(); ++i) {
                        if (!laps.empty()) laps += "     ";
                        laps += std::format("Lap {}: {}", i + 1, RaceTimeText(racer.lapTicks[i]));
                    }
                    ui.SetText("resultLaps", laps);
                }
            }
        }
    }
}
