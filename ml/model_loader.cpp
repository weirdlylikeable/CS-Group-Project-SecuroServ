// ml_train: trains the six-class XGBoost model (BENIGN, DoS_DDoS, PortScan, BruteForce, WebAttack, Bot)
// on headerless CSVs: label in column 0, then the 65 features (train.csv's columns without the two IPs).
// Keeps the round with the lowest validation log-loss and saves it as JSON (read by the desktop app).
//
// Usage: ml_train [weights none|sqrt|balanced|power] [rounds] [max_depth] [alpha] [model.json]
//                 [train.csv] [validation.csv]
// Defaults: none 100 5 0.5 model.json Data/unified_train.csv Data/unified_val.csv
// Needs round_class_eval_config.json in the folder it runs in (it is in ml/).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include <xgboost/c_api.h>

using namespace std;

const vector<string> CLASS_NAMES = {
    "BENIGN", "DoS_DDoS", "PortScan", "BruteForce", "WebAttack", "Bot"
};

vector<vector<float>> datahold(std::ifstream &x, std::string n);

static bool check_xgb(int status, const string& operation) {
    if (status == 0) return true;
    cerr << operation << " failed: " << XGBGetLastError() << endl;
    return false;
}

static string read_config(const string& path) {
    ifstream file(path);
    if (!file) throw runtime_error("Cannot open prediction config: " + path);
    string config((istreambuf_iterator<char>(file)), istreambuf_iterator<char>());
    if (config.empty()) throw runtime_error("Prediction config is empty: " + path);
    return config;
}

struct EvalMetrics {
    vector<vector<long long>> confusion;
    vector<double> precision;
    vector<double> recall;
    vector<double> f1;
    vector<long long> support;
    vector<long long> tp, tn, fp, fn;
    double accuracy = 0.0;
    double macro_f1 = 0.0;
    double weighted_f1 = 0.0;
    double mlogloss = 0.0;
    long long total = 0;
};

static vector<float> compute_sample_weights(
    const vector<float>& labels,
    int num_classes,
    const string& mode,
    double alpha,
    vector<double>& class_weights
) {
    vector<long long> counts(num_classes, 0);
    for (float y : labels) {
        int cls = static_cast<int>(y);
        if (cls >= 0 && cls < num_classes) {
            counts[cls]++;
        }
    }

    double total = static_cast<double>(labels.size());
    class_weights.assign(num_classes, 1.0);

    if (mode != "none") {
        for (int c = 0; c < num_classes; c++) {
            if (counts[c] > 0) {
                double inv_freq = total / (static_cast<double>(num_classes) * counts[c]);
                if (mode == "balanced") class_weights[c] = inv_freq;
                else if (mode == "power") class_weights[c] = std::pow(inv_freq, alpha);
                else class_weights[c] = std::sqrt(inv_freq);
            }
        }
        // Normalize so average sample weight across the dataset is 1.0
        double weight_sum = 0.0;
        for (int c = 0; c < num_classes; c++) {
            weight_sum += class_weights[c] * counts[c];
        }
        if (weight_sum > 0.0) {
            double norm = total / weight_sum;
            for (int c = 0; c < num_classes; c++) {
                class_weights[c] *= norm;
            }
        }
    }

    vector<float> sample_weights(labels.size(), 1.0f);
    for (size_t i = 0; i < labels.size(); i++) {
        int cls = static_cast<int>(labels[i]);
        if (cls >= 0 && cls < num_classes) {
            sample_weights[i] = static_cast<float>(class_weights[cls]);
        }
    }
    return sample_weights;
}

static bool evaluate_split(
    BoosterHandle booster,
    DMatrixHandle dmatrix,
    const vector<float>& labels,
    int num_classes,
    const string& pred_config,
    EvalMetrics& out
) {
    float const* out_result = nullptr;
    uint64_t const* out_shape = nullptr;
    uint64_t out_dim = 0;

    if (!check_xgb(XGBoosterPredictFromDMatrix(
            booster, dmatrix, pred_config.c_str(), &out_shape, &out_dim, &out_result),
            "XGBoosterPredictFromDMatrix")) return false;

    if (out_dim != 2 || static_cast<int>(out_shape[1]) != num_classes) {
        cerr << "Unexpected prediction shape: dim=" << out_dim
             << " cols=" << (out_dim >= 2 ? out_shape[1] : 0) << endl;
        return false;
    }

    uint64_t num_rows = out_shape[0];
    if (num_rows != labels.size()) {
        cerr << "Row mismatch: predictions=" << num_rows
             << " vs datahold labels=" << labels.size() << endl;
        return false;
    }

    out.confusion.assign(num_classes, vector<long long>(num_classes, 0));
    out.precision.assign(num_classes, 0.0);
    out.recall.assign(num_classes, 0.0);
    out.f1.assign(num_classes, 0.0);
    out.support.assign(num_classes, 0);
    out.tp.assign(num_classes, 0);
    out.tn.assign(num_classes, 0);
    out.fp.assign(num_classes, 0);
    out.fn.assign(num_classes, 0);
    out.total = static_cast<long long>(num_rows);

    double logloss_sum = 0.0;
    const double eps = 1e-15;

    for (uint64_t j = 0; j < num_rows; j++) {
        // Reset predicted class and find argmax (highest probability)
        int pred_class = 0;
        float max_prob = out_result[j * num_classes + 0];
        for (int k = 1; k < num_classes; k++) {
            float prob = out_result[j * num_classes + k];
            if (prob > max_prob) {
                max_prob = prob;
                pred_class = k;
            }
        }

        int actual_class = static_cast<int>(labels[j]);
        if (actual_class < 0 || actual_class >= num_classes) {
            cerr << "Invalid label " << actual_class << " at row " << j << endl;
            return false;
        }

        // Rows = actual class, Columns = predicted class
        out.confusion[actual_class][pred_class]++;

        double p_true = std::clamp(
            static_cast<double>(out_result[j * num_classes + actual_class]), eps, 1.0);
        logloss_sum += -std::log(p_true);
    }

    out.mlogloss = (out.total > 0) ? (logloss_sum / out.total) : 0.0;

    long long correct = 0;
    double f1_sum = 0.0;
    double weighted_f1_sum = 0.0;

    for (int c = 0; c < num_classes; c++) {
        long long tp = out.confusion[c][c];
        long long row_sum = 0; // actual count (TP + FN)
        long long col_sum = 0; // predicted count (TP + FP)
        for (int k = 0; k < num_classes; k++) {
            row_sum += out.confusion[c][k];
            col_sum += out.confusion[k][c];
        }
        correct += tp;
        out.support[c] = row_sum;

        out.precision[c] = (col_sum > 0) ? (static_cast<double>(tp) / col_sum) : 0.0;
        out.recall[c] = (row_sum > 0) ? (static_cast<double>(tp) / row_sum) : 0.0;
        out.tp[c] = tp;
        out.fp[c] = col_sum - tp;
        out.fn[c] = row_sum - tp;
        out.tn[c] = out.total - tp - out.fp[c] - out.fn[c];
        if (out.precision[c] + out.recall[c] > 0.0) {
            out.f1[c] = 2.0 * out.precision[c] * out.recall[c] /
                        (out.precision[c] + out.recall[c]);
        }
        f1_sum += out.f1[c];
        weighted_f1_sum += out.f1[c] * row_sum;
    }

    out.accuracy = (out.total > 0) ? (static_cast<double>(correct) / out.total) : 0.0;
    out.macro_f1 = f1_sum / num_classes;
    out.weighted_f1 = (out.total > 0) ? (weighted_f1_sum / out.total) : 0.0;
    return true;
}

static void write_metrics_json(ostream& out, const EvalMetrics& m) {
    out << "{\"rows\":" << m.total << ",\"mlogloss\":" << m.mlogloss
        << ",\"accuracy\":" << m.accuracy << ",\"macro_f1\":" << m.macro_f1
        << ",\"weighted_f1\":" << m.weighted_f1 << ",\"confusion_matrix\":[";
    for (size_t r = 0; r < m.confusion.size(); ++r) {
        if (r) out << ',';
        out << '[';
        for (size_t c = 0; c < m.confusion[r].size(); ++c) {
            if (c) out << ',';
            out << m.confusion[r][c];
        }
        out << ']';
    }
    out << "],\"classes\":[";
    for (size_t c = 0; c < CLASS_NAMES.size(); ++c) {
        if (c) out << ',';
        out << "{\"id\":" << c << ",\"name\":\"" << CLASS_NAMES[c]
            << "\",\"support\":" << m.support[c]
            << ",\"tp\":" << m.tp[c] << ",\"tn\":" << m.tn[c]
            << ",\"fp\":" << m.fp[c] << ",\"fn\":" << m.fn[c]
            << ",\"precision\":" << m.precision[c]
            << ",\"recall\":" << m.recall[c] << ",\"f1\":" << m.f1[c] << '}';
    }
    out << "]}";
}
int main(int argc, char* argv[]) {
    const int num_classes = static_cast<int>(CLASS_NAMES.size());
    const string weight_mode = (argc > 1) ? argv[1] : "none";
    const int num_rounds = (argc > 2) ? std::atoi(argv[2]) : 100;
    const string max_depth = (argc > 3) ? argv[3] : "5";
    const double weight_alpha = (argc > 4) ? std::atof(argv[4]) : 0.5;
    const string model_path = (argc > 5) ? argv[5] : "model.json";
    if (num_rounds < 1 || (weight_mode != "none" && weight_mode != "sqrt" &&
        weight_mode != "balanced" && weight_mode != "power")) {
        cerr << "Invalid training arguments." << endl;
        return 1;
    }

    string round_eval_config;
    try {
        round_eval_config = read_config("round_class_eval_config.json");
    } catch (const exception& error) {
        cerr << error.what() << endl;
        return 1;
    }

    // Read the label column so class metrics can be calculated after prediction.
    const string train_path = (argc > 6) ? argv[6] : "Data/unified_train.csv";
    const string val_path = (argc > 7) ? argv[7] : "Data/unified_val.csv";
    ifstream train_file(train_path), val_file(val_path);
    string line_buf;
    vector<float> train_labels = datahold(train_file, line_buf)[1];
    vector<float> val_labels = datahold(val_file, line_buf)[1];
    if (train_labels.empty() || val_labels.empty()) {
        cerr << "Training or validation labels could not be loaded." << endl;
        return 1;
    }

    DMatrixHandle dtrain = nullptr, dvalidation = nullptr;
    const string train_uri = "{\"uri\":\"" + train_path + "?format=csv&label_column=0\",\"silent\":1}";
    const string val_uri = "{\"uri\":\"" + val_path + "?format=csv&label_column=0\",\"silent\":1}";
    if (!check_xgb(XGDMatrixCreateFromURI(train_uri.c_str(), &dtrain), "Load training data") ||
        !check_xgb(XGDMatrixCreateFromURI(val_uri.c_str(), &dvalidation), "Load validation data")) {
        if (dvalidation) XGDMatrixFree(dvalidation);
        if (dtrain) XGDMatrixFree(dtrain);
        return 1;
    }

    // Calculate one sample weight for each class and apply them to training data.
    vector<double> class_weights;
    vector<float> sample_weights = compute_sample_weights(
        train_labels, num_classes, weight_mode, weight_alpha, class_weights);
    vector<long long> train_class_counts(num_classes, 0);
    for (float label : train_labels) ++train_class_counts[static_cast<int>(label)];
    if (weight_mode != "none" && !check_xgb(XGDMatrixSetFloatInfo(
            dtrain, "weight", sample_weights.data(), sample_weights.size()), "Set sample weights")) {
        XGDMatrixFree(dvalidation);
        XGDMatrixFree(dtrain);
        return 1;
    }

    DMatrixHandle cache[2] = {dtrain, dvalidation};
    BoosterHandle booster = nullptr;
    if (!check_xgb(XGBoosterCreate(cache, 2, &booster), "Create booster")) {
        XGDMatrixFree(dvalidation);
        XGDMatrixFree(dtrain);
        return 1;
    }
    const vector<pair<string, string>> params = {
        {"objective", "multi:softprob"}, {"subsample", "0.8"},
        {"colsample_bytree", "0.8"}, {"tree_method", "hist"},
        {"gamma", "1"}, {"max_depth", max_depth}, {"lambda", "2"},
        {"min_child_weight", "3"}, {"eta", "0.1"},
        {"eval_metric", "mlogloss"}, {"num_class", "6"}
    };
    for (const auto& param : params) {
        if (!check_xgb(XGBoosterSetParam(booster, param.first.c_str(), param.second.c_str()),
                       "Set parameter " + param.first)) {
            XGBoosterFree(booster);
            XGDMatrixFree(dvalidation);
            XGDMatrixFree(dtrain);
            return 1;
        }
    }

    // Evaluate every round and keep the checkpoint with the lowest validation loss.
    vector<string> round_json;
    double best_loss = std::numeric_limits<double>::infinity();
    int best_round = 0;
    EvalMetrics best_train_metrics, best_val_metrics;
    for (int round = 0; round < num_rounds; ++round) {
        if (!check_xgb(XGBoosterUpdateOneIter(booster, round, dtrain), "Train boosting round")) {
            XGBoosterFree(booster);
            XGDMatrixFree(dvalidation);
            XGDMatrixFree(dtrain);
            return 1;
        }
        EvalMetrics train_metrics, val_metrics;
        if (!evaluate_split(booster, dtrain, train_labels, num_classes,
                            round_eval_config, train_metrics) ||
            !evaluate_split(booster, dvalidation, val_labels, num_classes,
                            round_eval_config, val_metrics)) {
            XGBoosterFree(booster);
            XGDMatrixFree(dvalidation);
            XGDMatrixFree(dtrain);
            return 1;
        }
        if (val_metrics.mlogloss < best_loss) {
            best_loss = val_metrics.mlogloss;
            best_round = round + 1;
            best_train_metrics = train_metrics;
            best_val_metrics = val_metrics;
            if (!check_xgb(XGBoosterSaveModel(booster, model_path.c_str()), "Save best model")) {
                XGBoosterFree(booster);
                XGDMatrixFree(dvalidation);
                XGDMatrixFree(dtrain);
                return 1;
            }
        }
        ostringstream item;
        item.precision(10);
        item << "{\"round\":" << (round + 1) << ",\"class_weights\":[";
        for (size_t c = 0; c < class_weights.size(); ++c) {
            if (c) item << ',';
            item << "{\"id\":" << c << ",\"name\":\"" << CLASS_NAMES[c]
                 << "\",\"train_count\":" << train_class_counts[c]
                 << ",\"weight\":" << class_weights[c] << '}';
        }
        item << "],\"train\":";
        write_metrics_json(item, train_metrics);
        item << ",\"validation\":";
        write_metrics_json(item, val_metrics);
        item << '}';
        round_json.push_back(item.str());
    }

    // Write round metrics and the selected checkpoint details for the UI.
    ofstream result_file("round_class_evaluations.json");
    if (!result_file) {
        cerr << "Could not write round_class_evaluations.json." << endl;
        XGBoosterFree(booster);
        XGDMatrixFree(dvalidation);
        XGDMatrixFree(dtrain);
        return 1;
    }
    result_file.precision(10);
    result_file << "{\"weight_mode\":\"" << weight_mode << "\",\"weight_alpha\":"
                << weight_alpha << ",\"best_round\":" << best_round
                << ",\"best_validation_mlogloss\":" << best_loss
                << ",\"overfitting_check\":{\"loss_gap_validation_minus_train\":"
                << (best_val_metrics.mlogloss - best_train_metrics.mlogloss)
                << ",\"macro_f1_gap_train_minus_validation\":"
                << (best_train_metrics.macro_f1 - best_val_metrics.macro_f1)
                << ",\"accuracy_gap_train_minus_validation\":"
                << (best_train_metrics.accuracy - best_val_metrics.accuracy)
                << ",\"verdict\":\""
                << ((best_val_metrics.mlogloss - best_train_metrics.mlogloss > 0.05 ||
                     best_train_metrics.macro_f1 - best_val_metrics.macro_f1 > 0.05)
                        ? "potential_overfitting"
                        : ((best_val_metrics.mlogloss > 0.5 && best_train_metrics.mlogloss > 0.5)
                               ? "likely_underfitting" : "close_train_validation_metrics"))
                << "\"},\"rounds\":[";
    for (size_t i = 0; i < round_json.size(); ++i) {
        if (i) result_file << ',';
        result_file << round_json[i];
    }
    result_file << "]}";

    XGBoosterFree(booster);
    XGDMatrixFree(dvalidation);
    XGDMatrixFree(dtrain);
    return result_file ? 0 : 1;
}

// Reads column 0 labels from headerless CSV (label_column=0) for confusion-matrix evaluation.
vector<vector<float>> datahold(std::ifstream &x, std::string n) {
    vector<vector<float>> result(2);
    if (!x.is_open()) {
        cerr << "the file failed to open" << endl;
        return result;
    }

    vector<float> X;
    vector<float> y;

    while (std::getline(x, n)) {
        if (n.empty() || n == "\r") {
            continue;
        }

        stringstream ss(n);
        std::string value;
        int column = 1;

        while (std::getline(ss, value, ',')) {
            if (column == 1) {
                try {
                    y.push_back(std::stof(value));
                } catch (...) {
                    y.push_back(NAN);
                }
                break;
            }
            column++;
        }
    }

    result[0] = X;
    result[1] = y;
    return result;
}
