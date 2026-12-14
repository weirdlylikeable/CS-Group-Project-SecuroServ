#pragma once
// ModelInfo: what the GUI shows about the trained model in the overview panel.
// Filled by describeModel() in src/ml/GradientBoosting.cpp (demo values for now).

#include <string>
#include <utility>
#include <vector>

struct ModelInfo {
    std::string name = "Gradient boosting";
    int treeCount{};                  // boosting rounds
    int maxDepth{};                   // depth of each tree
    double learningRate{};
    double threshold = 0.5;           // score at or above this = ATTACK
    // (feature name, share of total split gain 0..1), most important first
    std::vector<std::pair<std::string, double>> featureImportance;
    bool simulated = false;           // true for demo data
};
