#pragma once

#include <Entities/TrackVRoad.h>
#include <glm/gtc/quaternion.hpp>
#include <algorithm>
#include <span>
#include <stdexcept>
#include <vector>

namespace OpenNFS {
    struct GridPosition {
        glm::vec3 position;
        glm::quat orientation;
        unsigned roadRow;
    };

    // Host grid layout, separate from recovery and the original driving models.
    // Slot zero is pole; the field follows the incoming road behind row zero.
    inline std::vector<GridPosition> BuildStartingGrid(std::span<LibOpenNFS::TrackVRoad const> road,
                                                       unsigned count, float carWidth, float carLength,
                                                       bool reversed = false) {
        if (road.size() < 2 || carWidth <= 0 || carLength <= 0)
            throw std::invalid_argument("Starting grid needs a road and positive vehicle dimensions");
        constexpr float sideGap = 1.f, rowGap = 2.f, lineClearance = 2.f, vergeClearance = .5f;
        float const columnOffset = (carWidth + sideGap) * .5f;
        bool twoColumns = count > 1;
        float const gridLength = lineClearance + carLength * .5f + count * (carLength + rowGap);
        float inspected = 0;
        int const step = reversed ? 1 : -1;
        size_t const n = road.size();
        for (size_t row = reversed ? 1 : n - 1; inspected < gridLength; row = (row + n + step) % n) {
            auto const &point = road[row];
            float const requiredWidth = columnOffset + carWidth * .5f + vergeClearance;
            if ((glm::length(point.leftWall) > 0 && glm::length(point.leftWall) < requiredWidth) ||
                (glm::length(point.rightWall) > 0 && glm::length(point.rightWall) < requiredWidth)) twoColumns = false;
            inspected += glm::distance(point.position, road[(row + 1) % n].position);
            if (row == 0) break;
        }
        std::vector<GridPosition> result;
        for (unsigned slot = 0; slot < count; ++slot) {
            float remaining = lineClearance + carLength * .5f + (slot / (twoColumns ? 2 : 1)) * (carLength + rowGap);
            size_t next = 0, row = reversed ? 1 : n - 1;
            float length = 0;
            for (size_t visited = 0; visited < n; ++visited) {
                length = glm::distance(road[row].position, road[next].position);
                if (length > 0 && remaining <= length) break;
                remaining -= length;
                next = row;
                row = (row + n + step) % n;
            }
            if (length <= 0 || remaining > length) throw std::runtime_error("Starting grid exceeds circuit length");
            float const fraction = 1.f - remaining / length;
            glm::vec3 forward = glm::normalize(glm::mix(road[row].forward, road[next].forward, fraction));
            if (reversed) forward = -forward;
            auto const up = glm::normalize(glm::mix(road[row].normal, road[next].normal, fraction));
            auto const right = glm::normalize(glm::cross(up, forward));
            glm::mat3 const basis(right, glm::normalize(glm::cross(forward, right)), forward);
            auto position = glm::mix(road[row].position + road[row].respawn, road[next].position + road[next].respawn, fraction);
            position -= up * .1f;
            if (twoColumns) position += right * (slot % 2 ? columnOffset : -columnOffset);
            result.push_back({position, glm::quat_cast(basis), static_cast<unsigned>(fraction < .5f ? row : next)});
        }
        return result;
    }
}
