#include "gui/DemoData.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <random>
#include <string>
#include <unordered_map>
#include <utility>

namespace demo {

namespace {
constexpr int kTCP = 6, kUDP = 17, kICMP = 1, kOther = 0;
}

std::vector<FlowRecord> makeFlows()
{
    std::mt19937 rng(2017);
    auto pick = [&rng](int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); };
    auto real = [&rng](double lo, double hi) { return std::uniform_real_distribution<double>(lo, hi)(rng); };

    const std::vector<std::string> internal = {
        "192.168.10.5", "192.168.10.8", "192.168.10.9", "192.168.10.12", "192.168.10.14",
        "192.168.10.15", "192.168.10.19", "192.168.10.25"};
    const std::string gateway = "192.168.10.1";
    const std::string dnsServer = "192.168.10.3";
    const std::string webServer = "192.168.10.50";
    const std::string appServer = "192.168.10.51";
    const std::vector<std::string> external = {"8.8.8.8", "23.15.4.24", "72.21.91.29", "104.16.207.165"};
    const std::string attacker = "205.174.165.73";   // CIC-IDS2017's outside attacker

    auto host = [&] { return internal[std::size_t(pick(0, int(internal.size()) - 1))]; };
    // Each workstation has its own habits (a favourite site or two), as in a real office.
    auto someOf = [&](int count) {   // the first `count` workstations
        return internal[std::size_t(pick(0, count - 1))];
    };
    auto officeTime = [&] {   // 09:00-16:00 in seconds, quieter over lunch
        for (;;) {
            const double t = real(9 * 3600, 16 * 3600);
            if (t < 12.5 * 3600 || t > 13.5 * 3600 || real(0, 1) < 0.4)
                return t;
        }
    };
    auto during = [&](int h1, int m1, int h2, int m2) { return real(h1 * 3600 + m1 * 60, h2 * 3600 + m2 * 60); };

    std::vector<std::pair<double, FlowRecord>> timed;
    auto add = [&](double when, const std::string& src, const std::string& dst, int dport, int proto,
                   const std::string& label, double duration, double fwd, double back) {
        FlowRecord f;
        f.sourceIP = src;
        f.destinationIP = dst;
        f.sourcePort = proto == kICMP ? 0 : pick(49152, 65535);
        f.destinationPort = dport;
        f.protocol = proto;
        f.duration = duration;
        f.totalFwdPackets = fwd;
        f.totalBackwardPackets = back;
        const double seconds = std::max(duration / 1e6, 1e-6);
        f.flowPacketsPerSecond = (fwd + back) / seconds;
        f.flowBytesPerSecond = f.flowPacketsPerSecond * real(60, 900);
        f.originalLabel = label;
        timed.emplace_back(when, f);
    };

    // ---- Ordinary traffic ------------------------------------------------
    for (int i = 0; i < 180; ++i) {
        const int h = pick(0, int(internal.size()) - 1);
        const int site = (h % 3 == 0 && pick(0, 2) == 0) ? (h + 1) % 4 : h % 4;
        add(officeTime(), internal[std::size_t(h)], external[std::size_t(site)], pick(0, 3) ? 443 : 80, kTCP,
            "BENIGN", real(2e4, 4e6), pick(4, 40), pick(3, 60));
    }
    for (int i = 0; i < 70; ++i)
        add(officeTime(), host(), dnsServer, 53, kUDP, "BENIGN", real(200, 9e4), 1, 1);
    for (int i = 0; i < 12; ++i)
        add(officeTime(), dnsServer, "8.8.8.8", 53, kUDP, "BENIGN", real(5e3, 1.2e5), 1, 1);
    for (int i = 0; i < 30; ++i)
        add(officeTime(), host(), dnsServer, 389, kTCP, "BENIGN", real(2e4, 6e5), pick(4, 12), pick(4, 12));
    for (int i = 0; i < 26; ++i)
        add(officeTime(), someOf(4), gateway, 0, kICMP, "BENIGN", real(1e3, 4e3), pick(1, 4), pick(1, 4));
    for (int i = 0; i < 12; ++i)
        add(officeTime(), someOf(4), gateway, 123, kUDP, "BENIGN", real(500, 3e4), 1, 1);
    for (int i = 0; i < 4; ++i)
        add(officeTime(), "192.168.10.19", gateway, 0, kOther, "BENIGN", real(1e5, 2e6), pick(2, 6), 0);
    for (int i = 0; i < 40; ++i)
        add(officeTime(), someOf(5), webServer, 80, kTCP, "BENIGN", real(5e4, 2e6), pick(5, 25), pick(4, 30));
    for (int i = 0; i < 26; ++i)
        add(officeTime(), internal[std::size_t(pick(3, 7))], appServer, 445, kTCP, "BENIGN", real(1e5, 8e6), pick(10, 80), pick(10, 90));
    for (int i = 0; i < 8; ++i)
        add(officeTime(), webServer, external[1], 443, kTCP, "BENIGN", real(1e5, 1e6), pick(6, 20), pick(6, 20));

    // ---- Wednesday attacks, at the CIC-IDS2017 times ---------------------
    for (int i = 0; i < 30; ++i)
        add(during(9, 47, 10, 10), attacker, webServer, 80, kTCP, "DoS slowloris", real(5e7, 1.2e8), pick(3, 8), pick(1, 3));
    for (int i = 0; i < 28; ++i)
        add(during(10, 14, 10, 35), attacker, webServer, 80, kTCP, "DoS Slowhttptest", real(3e7, 1e8), pick(3, 9), pick(1, 4));
    for (int i = 0; i < 64; ++i)
        add(during(10, 43, 11, 0), attacker, webServer, 80, kTCP, "DoS Hulk", real(1e3, 9e5), pick(2, 7), pick(0, 3));
    for (int i = 0; i < 30; ++i)
        add(during(11, 10, 11, 23), attacker, webServer, 80, kTCP, "DoS GoldenEye", real(1e5, 9e6), pick(3, 9), pick(1, 6));
    for (int i = 0; i < 3; ++i)
        add(during(15, 12, 15, 32), attacker, appServer, 444, kTCP, "Heartbleed", real(1e8, 1.2e8), pick(2000, 4000), pick(2000, 4500));
    // A few flows of the other classes the model knows (from other days of CIC-IDS2017), so every
    // class shows up in the demo: a port scan, SSH password guessing, a web attack and a bot.
    for (int i = 0; i < 24; ++i)
        add(during(13, 55, 14, 5), attacker, appServer, pick(1, 1024), kTCP, "PortScan", real(30, 200), 1, 1);
    for (int i = 0; i < 12; ++i)
        add(during(14, 20, 14, 40), attacker, appServer, 22, kTCP, "SSH-Patator", real(2e6, 1e7), pick(15, 30), pick(20, 35));
    for (int i = 0; i < 6; ++i)
        add(during(14, 50, 15, 0), attacker, webServer, 80, kTCP, "Web Attack - XSS", real(5e6, 6e6), pick(3, 6), pick(1, 3));
    for (int i = 0; i < 5; ++i)
        add(during(12, 0, 16, 0), internal[1], attacker, 8080, kTCP, "Bot", real(1e4, 9e4), pick(3, 6), pick(2, 4));

    // In time order, then number and timestamp.
    std::sort(timed.begin(), timed.end(), [](auto& a, auto& b) { return a.first < b.first; });
    std::vector<FlowRecord> flows;
    flows.reserve(timed.size());
    for (auto& [when, f] : timed) {
        const int s = int(when);
        char buf[32];
        std::snprintf(buf, sizeof buf, "05/07/2017 %02d:%02d:%02d", s / 3600, (s / 60) % 60, s % 60);
        f.timestamp = buf;
        f.id = flows.size();
        flows.push_back(f);
    }
    return flows;
}

std::vector<Prediction> makePredictions(const std::vector<FlowRecord>& flows)
{
    std::mt19937 rng(5);
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    auto between = [&](double lo, double hi) { return lo + unit(rng) * (hi - lo); };

    // How often the simulated model predicts each class, by true class (rows add up to 1).
    //                       BENIGN  DoS    Scan   Brute  Web    Bot
    const double confusion[attack::kClassCount][attack::kClassCount] = {
        /* BENIGN       */ {0.985, 0.008, 0.003, 0.001, 0.002, 0.001},
        /* DoS_DDoS     */ {0.040, 0.950, 0.005, 0.000, 0.005, 0.000},
        /* PortScan     */ {0.040, 0.000, 0.960, 0.000, 0.000, 0.000},
        /* BruteForce   */ {0.000, 0.000, 0.000, 1.000, 0.000, 0.000},
        /* WebAttack    */ {0.170, 0.000, 0.000, 0.000, 0.830, 0.000},
        /* Bot          */ {0.200, 0.000, 0.000, 0.000, 0.000, 0.800},
    };

    std::vector<Prediction> predictions;
    predictions.reserve(flows.size());
    for (const FlowRecord& f : flows) {
        const int truth = std::max(0, attack::classIndex(f.originalLabel));   // before prepareFlows

        // 1. Which class does the model pick?
        int chosen = attack::kClassCount - 1;
        double u = unit(rng);
        for (int c = 0; c < attack::kClassCount; ++c) {
            u -= confusion[truth][c];
            if (u <= 0) { chosen = c; break; }
        }

        // 2. Probabilities: confident when right, unsure when wrong; the true class comes second.
        Prediction p;
        p.flowId = f.id;
        // Right answers are usually very sure, wrong ones less so, but the two overlap.
        const double top = chosen == truth ? 0.995 - std::pow(unit(rng), 2.5) * 0.5 : between(0.44, 0.94);
        int second = truth;
        if (second == chosen)
            do second = int(between(0, attack::kClassCount)) % attack::kClassCount; while (second == chosen);
        const double rest = 1.0 - top;
        const double secondShare = std::min(rest * between(0.55, 0.9), top - 0.03);
        double weights[attack::kClassCount] = {};
        double weightSum = 0;
        for (int c = 0; c < attack::kClassCount; ++c)
            if (c != chosen && c != second) { weights[c] = between(0.1, 1.0); weightSum += weights[c]; }
        for (int c = 0; c < attack::kClassCount; ++c) {
            double v = weights[c] / weightSum * (rest - secondShare);
            if (c == chosen) v = top;
            if (c == second) v = secondShare;
            p.probabilities[std::size_t(c)] = v;
        }
        p.pickClass();
        predictions.push_back(p);
    }
    return predictions;
}

ModelInfo makeModelInfo()
{
    ModelInfo m;
    m.rounds = 100;         // the trained model (ml/MODEL_RESULTS.md): 100 rounds,
    m.maxDepth = 5;         //   max_depth = 5,
    m.learningRate = 0.1;   //   eta = 0.1
    m.classCount = attack::kClassCount;
    m.featureImportance = {{"Flow IAT Max", 0.24}, {"Bwd Packet Length Mean", 0.19}, {"Flow Duration", 0.16},
                           {"Fwd Packet Length Max", 0.12}, {"Flow Packets/s", 0.09}};
    m.simulated = true;
    return m;
}

GraphData buildGraph(const std::vector<FlowRecord>& flows, const std::vector<Prediction>& predictions,
                     const std::vector<std::size_t>& ids)
{
    // Each flow already has endpoint numbers (prepareFlows); key edges by the two numbers.
    GraphData graph;
    std::vector<std::int64_t> nodeIndex;   // endpoint number -> position in graph.nodes, -1 = not yet
    std::unordered_map<std::uint64_t, std::size_t> edgeIndex;
    auto nodeFor = [&](std::uint32_t endpoint, const std::string& ip) -> std::uint32_t {
        if (endpoint >= nodeIndex.size())
            nodeIndex.resize(std::size_t(endpoint) + 1, -1);
        if (nodeIndex[endpoint] < 0) {
            nodeIndex[endpoint] = std::int64_t(graph.nodes.size());
            graph.nodes.push_back(NodeData{ip, 0, 0});
        }
        return std::uint32_t(nodeIndex[endpoint]);
    };

    for (std::size_t id : ids) {
        const FlowRecord& f = flows[id];
        const Prediction& p = predictions[id];
        const bool flagged = p.isAttack();
        const std::uint32_t s = nodeFor(f.sourceNode, f.sourceIP), d = nodeFor(f.destinationNode, f.destinationIP);
        for (std::uint32_t n : {s, d}) {
            graph.nodes[n].flowCount++;
            if (flagged) graph.nodes[n].flaggedFlows++;
        }

        const bool forward = f.sourceIP < f.destinationIP;   // endpointA is the smaller IP
        const std::uint32_t a = forward ? s : d, b = forward ? d : s;
        auto [it, added] = edgeIndex.try_emplace((std::uint64_t(a) << 32) | b, graph.edges.size());
        if (added) {
            EdgeSummary e;
            e.endpointA = graph.nodes[a].ipAddress;
            e.endpointB = graph.nodes[b].ipAddress;
            graph.edges.push_back(std::move(e));
        }
        EdgeSummary& e = graph.edges[it->second];
        e.flowCount++;
        (forward ? e.flowsAtoB : e.flowsBtoA)++;
        if (flagged) e.predictedAttackFlows++;
        e.protocolFlows[f.protocol]++;
        e.classFlows[std::size_t(p.predictedClass)]++;
        e.flowIds.push_back(id);
    }

    // Sorted IPs give a stable circular layout. Compare number by number so that
    // 192.168.10.5 comes before 192.168.10.12 (plain text order would put .12 first).
    auto octets = [](const std::string& ip) {
        std::array<int, 4> o{};
        std::size_t part = 0;
        for (char c : ip) {
            if (c == '.') { if (++part == 4) break; }
            else if (c >= '0' && c <= '9' && o[part] < 100000) o[part] = o[part] * 10 + (c - '0');
        }
        return o;
    };
    // Work out each address's four numbers once, then sort by them.
    std::vector<std::pair<std::array<int, 4>, std::size_t>> order(graph.nodes.size());
    for (std::size_t i = 0; i < order.size(); ++i)
        order[i] = {octets(graph.nodes[i].ipAddress), i};
    std::sort(order.begin(), order.end(), [&](const auto& a, const auto& b) {
        if (a.first != b.first)
            return a.first < b.first;
        return graph.nodes[a.second].ipAddress < graph.nodes[b.second].ipAddress;
    });
    std::vector<NodeData> sorted;
    sorted.reserve(order.size());
    for (const auto& entry : order)
        sorted.push_back(std::move(graph.nodes[entry.second]));
    graph.nodes = std::move(sorted);
    return graph;
}

} // namespace demo
