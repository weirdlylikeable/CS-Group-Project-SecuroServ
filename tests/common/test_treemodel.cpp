// Tests for the CSV reader (FlowCsv) and the in-app model runner (TreeModel, BatchPredictor).
// The check that the app's predictions equal XGBoost's on real data was done separately:
// all 692,703 Wednesday flows got the same class (probabilities within 0.000001).
#include "common/BatchPredictor.h"
#include "common/FlowCsv.h"
#include "common/FlowFilter.h"
#include "common/TreeModel.h"
#include "common/WebExport.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

static int failures = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::printf("FAIL line %d: %s\n", __LINE__, #cond);         \
            ++failures;                                                 \
        }                                                               \
    } while (0)

// Two classes, two features, two trees of depth 1:
//   tree 0 (class 0): feature 0 < 5 ? +1 : -1   (missing goes left)
//   tree 1 (class 1): feature 1 < 2 ? -1 : +1   (missing goes right)
static TreeModel tinyModel()
{
    TreeModel m;
    m.classCount = 2;
    m.featureCount = 2;
    m.baseMargin = {0.5f, 0.5f};
    m.depth = 1;
    auto split = [](int left, int right, int feature, float value, bool missingLeft) {
        TreeNode n;
        n.left = left; n.right = right; n.feature = feature; n.value = value; n.defaultLeft = missingLeft;
        return n;
    };
    auto leaf = [](int self, float value) {
        TreeNode n;
        n.left = n.right = self; n.value = value;
        return n;
    };
    m.nodes = {split(1, 2, 0, 5.0f, true), leaf(1, 1.0f), leaf(2, -1.0f),
               split(4, 5, 1, 2.0f, false), leaf(4, -1.0f), leaf(5, 1.0f)};
    m.roots = {0, 3};
    m.rootClass = {0, 1};
    return m;
}

int main()
{
    const TreeModel m = tinyModel();
    const float nan = std::nanf("");
    double p[2];

    m.predict(std::array<float, 2>{1, 3}.data(), p);   // class 0 gets +1, class 1 gets +1
    CHECK(std::fabs(p[0] - 0.5) < 1e-12 && std::fabs(p[0] + p[1] - 1) < 1e-12);
    m.predict(std::array<float, 2>{9, 0}.data(), p);   // -1 and -1
    CHECK(std::fabs(p[0] - 0.5) < 1e-12);
    m.predict(std::array<float, 2>{1, 0}.data(), p);   // +1 and -1: softmax(1, -1)
    CHECK(std::fabs(p[0] - 1 / (1 + std::exp(-2.0))) < 1e-12);
    m.predict(std::array<float, 2>{nan, nan}.data(), p);   // missing: left (+1) and right (+1)
    CHECK(std::fabs(p[0] - 0.5) < 1e-12);
    m.predict(std::array<float, 2>{5, 2}.data(), p);   // equal to the split goes right: -1, +1
    CHECK(p[1] > p[0]);

    // BatchPredictor gives the same answers, in order, across several batches and threads.
    BatchPredictor batch(m, 3);
    const float rows[5][2] = {{1, 3}, {9, 0}, {1, 0}, {nan, nan}, {5, 2}};
    for (const auto& r : rows)
        batch.add(r);
    const std::vector<double> all = batch.finish();
    CHECK(all.size() == 10);
    for (int i = 0; i < 5; ++i) {
        m.predict(rows[i], p);
        CHECK(std::fabs(all[std::size_t(i) * 2] - p[0]) < 1e-15);
    }

    // FlowCsv: header names with spaces, Infinity/NaN/empty as missing, the odd dash, a short
    // row and a blank row skipped, last line without a newline.
    const char* path = "test_flows.csv";
    {
        std::ofstream f(path, std::ios::binary);
        f << " Source IP, Source Port, Destination IP, Destination Port, Protocol, Timestamp,"
             " Flow Duration, Flow Bytes/s, Label\n"
             "192.168.10.5,51000,8.8.8.8,53,17,5/7/2017 9:47,120,5000.5,BENIGN\n"
             "172.16.0.1,40000,192.168.10.50,80,6,5/7/2017 10:43,99,Infinity,Web Attack \x96 XSS\n"
             "1,2,3\n"
             ",,,,,,,,\n"
             "172.16.0.1,40001,192.168.10.50,80,6,5/7/2017 10:44,,NaN,DoS Hulk";
    }
    std::vector<float> seen;
    const FlowCsvResult r = readFlowCsv(path, {"Flow Duration", "Flow Bytes/s"},
                                        [&](const float* x) { seen.insert(seen.end(), x, x + 2); });
    CHECK(r.error.empty());
    CHECK(r.flows.size() == 3 && r.skippedRows == 2);
    CHECK(r.flows[0].sourceIP == "192.168.10.5" && r.flows[0].destinationPort == 53 && r.flows[0].protocol == 17);
    CHECK(r.flows[1].originalLabel == "Web Attack - XSS");
    CHECK(r.flows[2].timestamp == "5/7/2017 10:44" && r.flows[2].id == 2);
    CHECK(seen.size() == 6 && seen[0] == 120.0f && seen[1] == 5000.5f);
    CHECK(std::isnan(seen[3]) && std::isnan(seen[4]) && std::isnan(seen[5]));

    const FlowCsvResult bad = readFlowCsv(path, {"No Such Column"}, {});
    CHECK(!bad.error.empty() && bad.flows.empty());
    CHECK(!readFlowCsv("does_not_exist.csv", {}, {}).error.empty());
    std::remove(path);

    // WebExport: the file the website loads. Two TCP flows and one with another protocol (left out);
    // the web-attack label is grouped into its class name, and the file's own label is kept too.
    {
        std::vector<FlowRecord> flows(3);
        const char* labels[3] = {"BENIGN", "Web Attack - XSS", "BENIGN"};
        for (std::size_t i = 0; i < 3; ++i) {
            flows[i].id = i;
            flows[i].sourceIP = "172.16.0.1";
            flows[i].destinationIP = "192.168.10.50";
            flows[i].destinationPort = 80;
            flows[i].protocol = i == 2 ? 0 : 6;
            flows[i].timestamp = "6/7/2017 10:43";
            flows[i].originalLabel = labels[i];
        }
        prepareFlows(flows);
        std::vector<Prediction> preds(3);
        for (std::size_t i = 0; i < 3; ++i) {
            preds[i].flowId = i;
            preds[i].probabilities[i == 1 ? 4 : attack::kBenign] = 1.0;   // 4 = WebAttack
            preds[i].pickClass();
        }
        const char* out = "test_real_data.js";
        const WebExportResult w = writeWebData(out, flows, preds, "test.csv");
        CHECK(w.error.empty() && w.written == 2 && w.skipped == 1);
        std::ifstream in(out, std::ios::binary);
        std::stringstream text;
        text << in.rdbuf();
        const std::string js = text.str();
        CHECK(js.find("window.SS_REAL = {") != std::string::npos);
        CHECK(js.find("\"WebAttack\"") != std::string::npos);
        CHECK(js.find("\"Web Attack - XSS\"") != std::string::npos);
        CHECK(js.find("accuracy: 1.00000") != std::string::npos);
        in.close();
        std::remove(out);
        CHECK(!writeWebData("no_such_folder/x.js", flows, preds, "test.csv").error.empty());
    }

    if (failures == 0)
        std::printf("All model, CSV reader and website export tests passed.\n");
    return failures == 0 ? 0 : 1;
}
