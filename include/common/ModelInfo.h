#pragma once
// ModelInfo: what the GUI shows about the trained model in the overview panel.
// To be filled from the trained XGBoost model (see ml/model_loader.cpp); demo values for now.

#include <string>
#include <utility>
#include <vector>

struct ModelInfo {
    std::string name = "Gradient boosting (XGBoost)";
    std::string objective = "multi:softprob";   // one probability per class
    int classCount = 6;
    int rounds{};                     // boosting rounds; each round adds one tree per class
    int maxDepth{};                   // depth of each tree
    double learningRate{};
    // (feature name, share of total split gain 0..1), most important first
    std::vector<std::pair<std::string, double>> featureImportance;
    bool simulated = false;           // true for demo data

    int treeCount() const { return rounds * classCount; }
};
