#pragma once
// TreeModel: runs the trained XGBoost model (ml/model_100_rounds.json) inside the app, so the
// desktop app needs no XGBoost library. The model is 600 small decision trees: 100 rounds x 6
// classes. For one flow, every tree is walked from its root to a leaf; the leaf values of each
// class's trees are added up, and softmax turns the six sums into probabilities.
//
// The trees are filled from the JSON file by loadModelFile() (gui/ModelFile.h); this part is
// plain C++ so it can be tested without Qt (tests/common/test_treemodel.cpp).
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// One node of a tree: go to `left` if features[feature] < value, else to `right`; if that
// feature is missing (NaN), go left when defaultLeft is 1. Child numbers point into
// TreeModel::nodes. A leaf points to itself on both sides and keeps its leaf value in `value`,
// so every tree can be walked exactly `depth` steps with no "is this a leaf?" test.
struct TreeNode {
    std::int32_t left = 0, right = 0, feature = 0;
    float value = 0;
    std::uint8_t defaultLeft = 0;
};

struct TreeModel {
    int classCount = 0;
    int featureCount = 0;
    std::vector<float> baseMargin;           // starting sum per class (XGBoost's base_score)
    std::vector<TreeNode> nodes;             // every tree's nodes, one after another
    std::vector<std::int32_t> roots;         // where each tree starts in nodes
    std::vector<int> rootClass;              // which class each tree adds to
    int depth = 0;                           // the deepest tree's depth
    std::vector<std::string> featureNames;   // the CSV columns, in the order the model expects

    bool empty() const { return roots.empty(); }
    // features: featureCount values (NaN = missing). probabilities: classCount values out.
    void predict(const float* features, double* probabilities) const;
    // The same for `count` flows at once (features: count x featureCount, probabilities:
    // count x classCount). Walks eight flows through each tree side by side, which keeps the
    // processor busier than one flow at a time.
    void predictMany(const float* features, std::size_t count, double* probabilities) const;
};

// The 65 input columns of the trained model, in order: data/train.csv's feature columns without
// Source IP and Destination IP (ml/README.md). Checked on 20 Dec 2026: with this order the model
// labels the Wednesday data 99.9% correctly; with the columns shuffled, 63.5%.
const std::vector<std::string>& modelFeatureNames();
