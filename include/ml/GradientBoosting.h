#pragma once
// GradientBoosting: gradient-boosted decision trees that classify each flow
// as BENIGN or ATTACK (binary log-loss). Replaces the earlier KNN plan.
//
// DECLARATIONS ONLY: this is the agreed interface. The ML team implements it in
// src/ml/GradientBoosting.cpp; the GUI already uses its outputs (Prediction, ModelInfo).
// See docs/architecture.md section 7 for the algorithm outline.

#include "common/FlowRecord.h"
#include "common/ModelInfo.h"
#include "common/Prediction.h"

#include <array>
#include <cstddef>
#include <vector>

// Numeric features per flow, in this order (FeatureExtractor fills them):
//   0 Flow Duration, 1 Total Fwd Packets, 2 Total Backward Packets,
//   3 Flow Bytes/s, 4 Flow Packets/s
// Trees split on raw values, so no feature scaling is needed.
constexpr std::size_t kFeatureCount = 5;
using FeatureVector = std::array<double, kFeatureCount>;

struct BoostingParams {
    int treeCount = 150;          // boosting rounds
    int maxDepth = 3;             // small trees ("weak learners")
    double learningRate = 0.1;    // shrinks each tree's contribution
    int minSamplesLeaf = 20;      // stops splits on tiny groups
    double threshold = 0.5;       // score >= threshold means ATTACK
    unsigned seed = 42;           // for any random sampling, so runs repeat exactly
};

// One node of a regression tree. A leaf has feature == -1.
struct TreeNode {
    int feature = -1;             // index into FeatureVector
    double split = 0.0;           // go left if x[feature] <= split
    int left = -1;                // child indexes into RegressionTree::nodes
    int right = -1;
    double value = 0.0;           // leaf output (log-odds step)
};

struct RegressionTree {
    std::vector<TreeNode> nodes;  // nodes[0] is the root
    double predict(const FeatureVector& x) const;
};

struct GradientBoostingModel {
    BoostingParams params;
    double baseScore = 0.0;       // log-odds of ATTACK in the training data
    std::vector<RegressionTree> trees;
    std::array<double, kFeatureCount> featureGain{};   // total split gain per feature
};

// labels: 1 = ATTACK, 0 = BENIGN. Training data only, never the test split.
GradientBoostingModel trainGradientBoosting(const std::vector<FeatureVector>& features,
                                            const std::vector<int>& labels,
                                            const BoostingParams& params = BoostingParams());

// sigmoid(baseScore + learningRate * sum of tree outputs), from 0 to 1.
double predictScore(const GradientBoostingModel& model, const FeatureVector& x);

// One Prediction per flow, in the same order; predictions[i].flowId == flows[i].id.
std::vector<Prediction> predictFlows(const GradientBoostingModel& model, const std::vector<FlowRecord>& flows);

// Settings and feature importance for the GUI's model overview.
ModelInfo describeModel(const GradientBoostingModel& model);
