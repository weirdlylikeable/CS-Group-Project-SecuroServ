#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <sstream>
#include <string>
#include <vector>
#include <xgboost/c_api.h>

using namespace std;

const vector<string> CLASS_NAMES = {
    "BENIGN", "DoS_DDoS", "PortScan", "BruteForce", "WebAttack", "Bot"
};

struct TestRow {
    int row_id;
    int actual;
    string origin;
    bool synthetic;
};

static bool check_xgb(int status, const string& action) {
    if (status == 0) return true;
    cerr << action << " failed: " << XGBGetLastError() << endl;
    return false;
}

static vector<string> split_csv(const string& line) {
    vector<string> values;
    string value;
    stringstream stream(line);
    while (getline(stream, value, ',')) values.push_back(value);
    return values;
}

static string json_escape(const string& text) {
    string result;
    for (char ch : text) {
        if (ch == '"' || ch == '\\') result += '\\';
        if (ch == '\n') result += "\\n";
        else if (ch != '\r') result += ch;
    }
    return result;
}

static string read_config(const string& path) {
    ifstream file(path);
    if (!file) throw runtime_error("Cannot open prediction config: " + path);
    return string((istreambuf_iterator<char>(file)), istreambuf_iterator<char>());
}

int main(int argc, char* argv[]) {
    const string model_path = (argc > 1) ? argv[1] : "model.json";
    const string features_path = (argc > 2) ? argv[2] : "Data/test_features.csv";
    const string labels_path = (argc > 3) ? argv[3] : "Data/test_labels.csv";

    // Read known test labels and keep UNLABELED captures marked as unknown.
    vector<TestRow> rows;
    ifstream labels_file(labels_path);
    string line;
    if (!labels_file || !getline(labels_file, line)) {
        cerr << "Could not read test labels." << endl;
        return 1;
    }
    while (getline(labels_file, line)) {
        vector<string> fields = split_csv(line);
        if (fields.size() < 5) {
            cerr << "Malformed test-label row." << endl;
            return 1;
        }
        TestRow row;
        row.row_id = stoi(fields[0]);
        row.actual = (fields[1] == "UNLABELED") ? -1 : stoi(fields[1]);
        row.origin = fields[3];
        row.synthetic = (fields[4] == "1");
        rows.push_back(row);
    }

    // Load the 65 feature values for each test row.
    ifstream features_file(features_path);
    if (!features_file || !getline(features_file, line)) {
        cerr << "Could not read test features." << endl;
        return 1;
    }
    vector<float> features;
    int feature_rows = 0;
    while (getline(features_file, line)) {
        vector<string> fields = split_csv(line);
        if (fields.size() != 65) {
            cerr << "Expected 65 features per test row." << endl;
            return 1;
        }
        for (const string& value : fields) {
            if (value.empty()) features.push_back(numeric_limits<float>::quiet_NaN());
            else features.push_back(strtof(value.c_str(), nullptr));
        }
        ++feature_rows;
    }
    if (feature_rows != static_cast<int>(rows.size())) {
        cerr << "Test feature and label row counts do not match." << endl;
        return 1;
    }
    for (int i = 0; i < feature_rows; ++i) {
        if (rows[i].row_id != i) {
            cerr << "Test labels are not in Row_ID order." << endl;
            return 1;
        }
    }

    string prediction_config;
    try {
        prediction_config = read_config("prediction_config.json");
    } catch (const exception& error) {
        cerr << error.what() << endl;
        return 1;
    }

    // Load the best model saved by model_loader.cpp.
    DMatrixHandle test_matrix = nullptr;
    if (!check_xgb(XGDMatrixCreateFromMat(
            features.data(), feature_rows, 65, numeric_limits<float>::quiet_NaN(), &test_matrix),
            "Create test matrix")) return 1;
    BoosterHandle booster = nullptr;
    if (!check_xgb(XGBoosterCreate(&test_matrix, 1, &booster), "Create booster") ||
        !check_xgb(XGBoosterLoadModel(booster, model_path.c_str()), "Load saved model")) {
        if (booster) XGBoosterFree(booster);
        XGDMatrixFree(test_matrix);
        return 1;
    }

    float const* probabilities = nullptr;
    uint64_t const* shape = nullptr;
    uint64_t dimensions = 0;
    if (!check_xgb(XGBoosterPredictFromDMatrix(
            booster, test_matrix, prediction_config.c_str(), &shape, &dimensions, &probabilities),
            "Predict test rows") || dimensions != 2 || shape[0] != rows.size() || shape[1] != 6) {
        cerr << "Prediction output shape does not match test data." << endl;
        XGBoosterFree(booster);
        XGDMatrixFree(test_matrix);
        return 1;
    }

    // Save one prediction and six class probabilities for every flow.
    vector<vector<long long>> confusion(6, vector<long long>(6, 0));
    vector<long long> predicted_counts(6, 0);
    double loss_sum = 0.0;
    long long labelled_rows = 0;
    ofstream predictions_json("test_predictions.json");
    ofstream predictions_csv("test_predictions.csv");
    if (!predictions_json || !predictions_csv) {
        cerr << "Could not create test prediction outputs." << endl;
        XGBoosterFree(booster);
        XGDMatrixFree(test_matrix);
        return 1;
    }
    predictions_json.precision(10);
    predictions_csv << "Row_ID,Row_Origin,Synthetic_Attack,Actual_Label,Predicted_Class,Predicted_Label,Confidence";
    for (const string& name : CLASS_NAMES) predictions_csv << ',' << name << "_Probability";
    predictions_csv << '\n';
    predictions_json << "{\"model\":\"" << json_escape(model_path)
                     << "\",\"rows\":[";

    for (size_t i = 0; i < rows.size(); ++i) {
        const float* row_probabilities = probabilities + i * 6;
        int predicted = 0;
        for (int c = 1; c < 6; ++c) {
            if (row_probabilities[c] > row_probabilities[predicted]) predicted = c;
        }
        ++predicted_counts[predicted];
        if (i) predictions_json << ',';
        predictions_json << "{\"row_id\":" << rows[i].row_id << ",\"row_origin\":\""
                         << json_escape(rows[i].origin) << "\",\"synthetic_attack\":"
                         << (rows[i].synthetic ? "true" : "false") << ",\"actual_class\":";
        if (rows[i].actual < 0) predictions_json << "null";
        else predictions_json << rows[i].actual;
        predictions_json << ",\"predicted_class\":" << predicted
                         << ",\"predicted_label\":\"" << CLASS_NAMES[predicted]
                         << "\",\"confidence\":" << row_probabilities[predicted]
                         << ",\"probabilities\":{";
        for (int c = 0; c < 6; ++c) {
            if (c) predictions_json << ',';
            predictions_json << '"' << CLASS_NAMES[c] << "\":" << row_probabilities[c];
        }
        predictions_json << "}}";

        predictions_csv << rows[i].row_id << ',' << rows[i].origin << ','
                        << (rows[i].synthetic ? 1 : 0) << ',';
        if (rows[i].actual < 0) predictions_csv << "UNLABELED";
        else predictions_csv << CLASS_NAMES[rows[i].actual];
        predictions_csv << ',' << predicted << ',' << CLASS_NAMES[predicted] << ','
                        << row_probabilities[predicted];
        for (int c = 0; c < 6; ++c) predictions_csv << ',' << row_probabilities[c];
        predictions_csv << '\n';

        if (rows[i].actual >= 0 && rows[i].actual < 6) {
            confusion[rows[i].actual][predicted]++;
            loss_sum -= log(max(static_cast<double>(row_probabilities[rows[i].actual]), 1e-15));
            ++labelled_rows;
        }
    }
    predictions_json << "]}";

    ofstream metrics_json("test_metrics.json");
    if (!metrics_json) {
        cerr << "Could not create test_metrics.json." << endl;
        XGBoosterFree(booster);
        XGDMatrixFree(test_matrix);
        return 1;
    }
    metrics_json.precision(10);
    long long correct = 0;
    double f1_sum = 0.0, weighted_f1_sum = 0.0;
    metrics_json << "{\"model\":\"" << json_escape(model_path)
                 << "\",\"total_feature_rows\":" << rows.size()
                 << ",\"labelled_rows\":" << labelled_rows
                 << ",\"unlabelled_rows\":" << (rows.size() - labelled_rows)
                 << ",\"mlogloss\":" << (labelled_rows ? loss_sum / labelled_rows : 0.0)
                 << ",\"confusion_matrix\":[";
    for (int r = 0; r < 6; ++r) {
        if (r) metrics_json << ',';
        metrics_json << '[';
        for (int c = 0; c < 6; ++c) {
            if (c) metrics_json << ',';
            metrics_json << confusion[r][c];
        }
        metrics_json << ']';
    }
    metrics_json << "],\"classes\":[";
    for (int c = 0; c < 6; ++c) {
        long long tp = confusion[c][c], actual = 0, predicted = 0;
        for (int k = 0; k < 6; ++k) {
            actual += confusion[c][k];
            predicted += confusion[k][c];
        }
        long long fp = predicted - tp, fn = actual - tp;
        long long tn = labelled_rows - tp - fp - fn;
        correct += tp;
        double precision = predicted ? static_cast<double>(tp) / predicted : 0.0;
        double recall = actual ? static_cast<double>(tp) / actual : 0.0;
        double f1 = (precision + recall) ? 2.0 * precision * recall / (precision + recall) : 0.0;
        f1_sum += f1;
        weighted_f1_sum += f1 * actual;
        if (c) metrics_json << ',';
        metrics_json << "{\"id\":" << c << ",\"name\":\"" << CLASS_NAMES[c]
                     << "\",\"support\":" << actual << ",\"tp\":" << tp
                     << ",\"tn\":" << tn << ",\"fp\":" << fp << ",\"fn\":" << fn
                     << ",\"precision\":" << precision << ",\"recall\":" << recall
                     << ",\"f1\":" << f1 << '}';
    }
    metrics_json << "],\"accuracy\":"
                 << (labelled_rows ? static_cast<double>(correct) / labelled_rows : 0.0)
                 << ",\"macro_f1\":" << f1_sum / 6
                 << ",\"weighted_f1\":"
                 << (labelled_rows ? weighted_f1_sum / labelled_rows : 0.0)
                 << ",\"predicted_class_counts_all_rows\":[";
    for (int c = 0; c < 6; ++c) {
        if (c) metrics_json << ',';
        metrics_json << "{\"id\":" << c << ",\"name\":\"" << CLASS_NAMES[c]
                     << "\",\"count\":" << predicted_counts[c] << '}';
    }
    metrics_json << "]}";

    XGBoosterFree(booster);
    XGDMatrixFree(test_matrix);
    return (predictions_json && predictions_csv && metrics_json) ? 0 : 1;
}
