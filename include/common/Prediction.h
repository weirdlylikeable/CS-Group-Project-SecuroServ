#pragma once
// Prediction: the gradient-boosting classifier's output for one flow.
//
// attackScore is sigmoid(base score + learning rate x sum of tree outputs),
// a number from 0 to 1. Show it as a score ("0.93"), not as a guaranteed
// probability: it is only roughly calibrated unless the ML team calibrates it.

#include <cstddef>

struct Prediction {
    std::size_t flowId{};             // Matches FlowRecord::id
    bool predictedAttack{};           // attackScore >= ModelInfo::threshold
    double attackScore{};             // 0.0 (benign) .. 1.0 (attack)
};
