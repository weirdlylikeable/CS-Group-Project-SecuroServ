#include "common/TreeModel.h"

#include <algorithm>
#include <cmath>

namespace {

void softmax(const double* sum, int classCount, double* probabilities)
{
    // Probabilities that add up to 1 (subtract the largest sum first so exp() can't overflow).
    const double biggest = *std::max_element(sum, sum + classCount);
    double total = 0;
    for (int c = 0; c < classCount; ++c) {
        probabilities[c] = std::exp(sum[c] - biggest);
        total += probabilities[c];
    }
    for (int c = 0; c < classCount; ++c)
        probabilities[c] /= total;
}

} // namespace

namespace {

// One step down a tree: left when the value is below the split (or missing and missing goes left).
inline const TreeNode* step(const TreeNode* all, const TreeNode* n, const float* features)
{
    const float x = features[n->feature];
    const bool goLeft = (x < n->value) || (std::isnan(x) && n->defaultLeft);
    return all + (goLeft ? n->left : n->right);
}

} // namespace

void TreeModel::predict(const float* features, double* probabilities) const
{
    predictMany(features, 1, probabilities);
}

void TreeModel::predictMany(const float* features, std::size_t count, double* probabilities) const
{
    constexpr std::size_t kGroup = 8;
    const TreeNode* all = nodes.data();
    const std::size_t width = std::size_t(featureCount);
    for (std::size_t row = 0; row < count; row += kGroup) {
        const std::size_t k = std::min(kGroup, count - row);   // flows in this group (8, or fewer at the end)
        double sum[kGroup][64] = {};   // more than 64 classes is not supported (the model has 6)
        for (std::size_t i = 0; i < k; ++i)
            for (int c = 0; c < classCount && c < 64; ++c)
                sum[i][c] = c < int(baseMargin.size()) ? baseMargin[std::size_t(c)] : 0.0;
        for (std::size_t t = 0; t < roots.size(); ++t) {
            const TreeNode* n[kGroup];
            for (std::size_t i = 0; i < k; ++i)
                n[i] = all + roots[t];
            for (int d = 0; d < depth; ++d)
                for (std::size_t i = 0; i < k; ++i)
                    n[i] = step(all, n[i], features + (row + i) * width);
            for (std::size_t i = 0; i < k; ++i)
                sum[i][rootClass[t]] += n[i]->value;
        }
        for (std::size_t i = 0; i < k; ++i)
            softmax(sum[i], classCount, probabilities + (row + i) * std::size_t(classCount));
    }
}

const std::vector<std::string>& modelFeatureNames()
{
    static const std::vector<std::string> names = {
        "Source Port", "Protocol", "Flow Duration", "Total Fwd Packets",
        "Total Backward Packets", "Total Length of Fwd Packets", "Total Length of Bwd Packets",
        "Fwd Packet Length Max", "Fwd Packet Length Min", "Fwd Packet Length Mean",
        "Fwd Packet Length Std", "Bwd Packet Length Max", "Bwd Packet Length Min",
        "Bwd Packet Length Mean", "Bwd Packet Length Std", "Flow Bytes/s", "Flow Packets/s",
        "Flow IAT Mean", "Flow IAT Std", "Flow IAT Max", "Flow IAT Min", "Fwd IAT Total",
        "Fwd IAT Mean", "Fwd IAT Std", "Fwd IAT Max", "Fwd IAT Min", "Bwd IAT Total",
        "Bwd IAT Mean", "Bwd IAT Std", "Bwd IAT Max", "Bwd PSH Flags", "Fwd Header Length",
        "Bwd Header Length", "Fwd Packets/s", "Bwd Packets/s", "Min Packet Length",
        "Max Packet Length", "Packet Length Mean", "Packet Length Std", "Packet Length Variance",
        "SYN Flag Count", "PSH Flag Count", "ACK Flag Count", "ECE Flag Count", "Down/Up Ratio",
        "Average Packet Size", "Avg Fwd Segment Size", "Avg Bwd Segment Size",
        "Bwd Avg Bulk Rate", "Subflow Fwd Packets", "Subflow Fwd Bytes", "Subflow Bwd Packets",
        "Subflow Bwd Bytes", "Init_Win_bytes_forward", "Init_Win_bytes_backward",
        "act_data_pkt_fwd", "min_seg_size_forward", "Active Mean", "Active Std", "Active Max",
        "Active Min", "Idle Mean", "Idle Std", "Idle Max", "Idle Min",
    };
    return names;
}
