#pragma once
// Prediction: the XGBoost model's output for one flow.
//
// The model uses objective multi:softprob, so for every flow it returns one probability per
// class (they add up to 1). The predicted class is the one with the highest probability.
// Show the numbers as the model's confidence, not as guaranteed odds: they are only as well
// calibrated as the model.

#include "common/AttackClasses.h"

#include <array>
#include <cstddef>

struct Prediction {
    std::size_t flowId{};                                   // Matches FlowRecord::id
    int predictedClass = attack::kBenign;                   // index of the highest probability
    std::array<double, attack::kClassCount> probabilities{}; // P(class 0..5), sums to 1

    bool isAttack() const { return predictedClass != attack::kBenign; }
    double confidence() const { return probabilities[std::size_t(predictedClass)]; }
    double attackProbability() const { return 1.0 - probabilities[attack::kBenign]; }

    // Fill predictedClass from probabilities (argmax). Call after setting probabilities.
    void pickClass()
    {
        int best = 0;
        for (int i = 1; i < attack::kClassCount; ++i)
            if (probabilities[std::size_t(i)] > probabilities[std::size_t(best)])
                best = i;
        predictedClass = best;
    }
};
