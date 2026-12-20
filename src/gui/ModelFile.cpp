#include "gui/ModelFile.h"

#include "common/AttackClasses.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <map>

namespace {

template <typename T>
std::vector<T> numbers(const QJsonArray& a)
{
    std::vector<T> out;
    out.reserve(std::size_t(a.size()));
    for (const QJsonValue& v : a)
        out.push_back(v.isBool() ? T(v.toBool()) : T(v.toDouble()));
    return out;
}

} // namespace

bool loadModelFile(const QString& path, TreeModel& model, ModelInfo& info, QString& error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        error = "Cannot open the model file " + path;
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (doc.isNull()) {
        error = "The model file is not valid JSON: " + parseError.errorString();
        return false;
    }
    const QJsonObject learner = doc.object()["learner"].toObject();
    const QJsonObject params = learner["learner_model_param"].toObject();
    const QJsonObject booster = learner["gradient_booster"].toObject();
    const QString objective = learner["objective"].toObject()["name"].toString();
    if (booster["name"].toString() != "gbtree" || !objective.startsWith("multi:")) {
        error = "Expected an XGBoost gbtree model with a multi: objective, found " +
                booster["name"].toString() + " / " + objective;
        return false;
    }

    TreeModel m;
    m.classCount = params["num_class"].toString().toInt();
    m.featureCount = params["num_feature"].toString().toInt();
    m.featureNames = modelFeatureNames();
    if (m.classCount != attack::kClassCount || m.featureCount != int(m.featureNames.size())) {
        error = QString("The model has %1 classes and %2 inputs; the app expects %3 classes and %4 inputs.")
                    .arg(m.classCount).arg(m.featureCount).arg(attack::kClassCount).arg(m.featureNames.size());
        return false;
    }
    // base_score: one number for every class (it then cancels out in softmax) or one per class.
    const QString base = params["base_score"].toString();
    if (base.startsWith('[')) {
        for (const QString& part : base.mid(1, base.size() - 2).split(','))
            m.baseMargin.push_back(part.toFloat());
    } else {
        m.baseMargin.assign(std::size_t(m.classCount), base.toFloat());
    }

    const QJsonObject trees = booster["model"].toObject();
    const QJsonArray treeList = trees["trees"].toArray();
    const QJsonArray treeClass = trees["tree_info"].toArray();
    std::map<int, double> gain;   // feature -> total loss reduction of its splits
    int deepest = 0;
    for (int t = 0; t < treeList.size(); ++t) {
        const QJsonObject j = treeList[t].toObject();
        const std::vector<std::int32_t> left = numbers<std::int32_t>(j["left_children"].toArray());
        const std::vector<std::int32_t> right = numbers<std::int32_t>(j["right_children"].toArray());
        const std::vector<std::int32_t> feature = numbers<std::int32_t>(j["split_indices"].toArray());
        const std::vector<float> value = numbers<float>(j["split_conditions"].toArray());   // leaf value on leaves
        const std::vector<std::uint8_t> defaultLeft = numbers<std::uint8_t>(j["default_left"].toArray());
        const std::vector<int> splitType = numbers<int>(j["split_type"].toArray());
        const std::vector<double> loss = numbers<double>(j["loss_changes"].toArray());
        const int cls = treeClass[t].toInt();
        if (std::find(splitType.begin(), splitType.end(), 1) != splitType.end()) {
            error = "The model uses categorical splits, which the app cannot run.";
            return false;
        }
        const std::size_t n = left.size();
        if (n == 0 || right.size() != n || feature.size() != n || value.size() != n ||
            defaultLeft.size() != n || cls < 0 || cls >= m.classCount) {
            error = QString("Tree %1 in the model file is incomplete.").arg(t);
            return false;
        }
        // Check every link and count depth (walk from the root; children always come later).
        const auto offset = std::int32_t(m.nodes.size());
        std::vector<int> depth(n, 0);
        for (std::size_t i = 0; i < n; ++i) {
            TreeNode node;
            node.value = value[i];
            node.left = node.right = offset + std::int32_t(i);   // a leaf points to itself
            if (left[i] != -1) {
                const auto l = std::size_t(left[i]), r = std::size_t(right[i]);
                if (l <= i || r <= i || l >= n || r >= n || feature[i] < 0 || feature[i] >= m.featureCount) {
                    error = QString("Tree %1 in the model file has a broken link.").arg(t);
                    return false;
                }
                node.left = offset + left[i];
                node.right = offset + right[i];
                node.feature = feature[i];
                node.defaultLeft = defaultLeft[i];
                depth[l] = depth[r] = depth[i] + 1;
                deepest = std::max(deepest, depth[i] + 1);
                if (i < loss.size())
                    gain[feature[i]] += loss[i];
            }
            m.nodes.push_back(node);
        }
        m.roots.push_back(offset);
        m.rootClass.push_back(cls);
    }
    if (m.roots.empty()) {
        error = "The model file has no trees.";
        return false;
    }

    ModelInfo mi;
    mi.name = "XGBoost (trained by the ML team)";
    mi.objective = objective.toStdString();
    mi.classCount = m.classCount;
    mi.rounds = int(m.roots.size()) / m.classCount;
    mi.maxDepth = deepest;
    mi.learningRate = 0.1;   // eta from ml/MODEL_RESULTS.md (the JSON file does not store it)
    double total = 0;
    for (const auto& [f, g] : gain)
        total += g;
    std::vector<std::pair<std::string, double>> importance;
    for (const auto& [f, g] : gain)
        importance.push_back({m.featureNames[std::size_t(f)], total > 0 ? g / total : 0.0});
    std::sort(importance.begin(), importance.end(), [](auto& a, auto& b) { return a.second > b.second; });
    importance.resize(std::min<std::size_t>(importance.size(), 5));
    mi.featureImportance = std::move(importance);
    mi.simulated = false;

    m.depth = deepest;
    model = std::move(m);
    info = std::move(mi);
    return true;
}
