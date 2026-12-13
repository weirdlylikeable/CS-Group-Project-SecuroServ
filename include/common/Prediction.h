#pragma once
// Prediction: the KNN classifier's output for one flow.
// Keep votes as counts ("4 of 5 neighbours"), not as a probability.

#include <cstddef>

struct Prediction {
    std::size_t flowId{};             // Matches FlowRecord::id
    bool predictedAttack{};
    int attackVotes{};
    int neighbourCount{};             // k
};
