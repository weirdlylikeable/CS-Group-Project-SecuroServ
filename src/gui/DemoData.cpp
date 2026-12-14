#include "gui/DemoData.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <random>
#include <string>
#include <unordered_map>
#include <utility>

namespace demo {

std::vector<FlowRecord> makeFlows()
{
    std::mt19937 rng(2017);
    auto pick = [&rng](int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); };
    auto real = [&rng](double lo, double hi) { return std::uniform_real_distribution<double>(lo, hi)(rng); };

    const std::vector<std::string> internal = {
        "192.168.10.5", "192.168.10.8", "192.168.10.9", "192.168.10.12", "192.168.10.14",
        "192.168.10.15", "192.168.10.19", "192.168.10.25"};
    const std::string dnsServer = "192.168.10.3";
    const std::string webServer = "192.168.10.50";
    const std::string fileServer = "192.168.10.51";
    const std::vector<std::string> external = {"8.8.8.8", "23.15.4.24", "72.21.91.29", "104.16.207.165"};
    const std::string attacker = "205.174.165.73";

    std::vector<FlowRecord> flows;
    auto add = [&](const std::string& src, const std::string& dst, int dport, int proto,
                   const std::string& label, double duration, double fwd, double back) {
        FlowRecord f;
        f.sourceIP = src;
        f.destinationIP = dst;
        f.sourcePort = pick(49152, 65535);
        f.destinationPort = dport;
        f.protocol = proto;
        f.duration = duration;
        f.totalFwdPackets = fwd;
        f.totalBackwardPackets = back;
        const double seconds = std::max(duration / 1e6, 1e-6);
        f.flowPacketsPerSecond = (fwd + back) / seconds;
        f.flowBytesPerSecond = f.flowPacketsPerSecond * real(60, 900);
        f.originalLabel = label;
        flows.push_back(f);
    };

    // Ordinary traffic: web browsing, DNS, intranet and file shares.
    for (int i = 0; i < 70; ++i) {
        const auto& host = internal[pick(0, int(internal.size()) - 1)];
        const auto& site = external[pick(0, int(external.size()) - 1)];
        add(host, site, pick(0, 3) ? 443 : 80, 6, "BENIGN", real(2e4, 4e6), pick(4, 40), pick(3, 60));
    }
    for (int i = 0; i < 24; ++i)
        add(internal[pick(0, int(internal.size()) - 1)], dnsServer, 53, 17, "BENIGN", real(200, 9e4), 1, 1);
    for (int i = 0; i < 16; ++i)
        add(internal[pick(0, int(internal.size()) - 1)], webServer, 80, 6, "BENIGN", real(5e4, 2e6), pick(5, 25), pick(4, 30));
    for (int i = 0; i < 10; ++i)
        add(internal[pick(0, int(internal.size()) - 1)], fileServer, 445, 6, "BENIGN", real(1e5, 8e6), pick(10, 80), pick(10, 90));
    for (int i = 0; i < 4; ++i)
        add(webServer, external[1], 443, 6, "BENIGN", real(1e5, 1e6), pick(6, 20), pick(6, 20));

    // Attack traffic from one outside address (CIC-IDS2017 used 205.174.165.73).
    for (int i = 0; i < 30; ++i)
        add(attacker, webServer, 80, 6, "DoS Hulk", real(1e3, 9e4), pick(2, 6), pick(0, 2));
    const int scanPorts[] = {21, 22, 23, 25, 53, 110, 135, 139, 143, 443, 445, 993, 1433, 3306, 3389, 5432, 5900, 8080};
    for (int port : scanPorts)
        add(attacker, fileServer, port, 6, "PortScan", real(20, 400), 1, pick(0, 1));

    // Shuffle so attacks are interleaved with normal traffic, then number and timestamp.
    std::shuffle(flows.begin(), flows.end(), rng);
    int clock = 9 * 3600 + 2 * 60;  // 09:02:00
    for (std::size_t i = 0; i < flows.size(); ++i) {
        flows[i].id = i;
        clock += pick(1, 14);
        char buf[32];
        std::snprintf(buf, sizeof buf, "05/07/2017 %02d:%02d:%02d", clock / 3600, (clock / 60) % 60, clock % 60);
        flows[i].timestamp = buf;
    }
    return flows;
}

std::vector<Prediction> makePredictions(const std::vector<FlowRecord>& flows)
{
    std::mt19937 rng(5);
    std::uniform_real_distribution<double> chance(0.0, 1.0);
    const double threshold = 0.5;
    // Map a 0..1 random number into [lo, hi]
    auto within = [](double u, double lo, double hi) { return lo + u * (hi - lo); };

    std::vector<Prediction> predictions;
    predictions.reserve(flows.size());
    for (const FlowRecord& f : flows) {
        Prediction p;
        p.flowId = f.id;
        const bool reallyAttack = f.originalLabel != "BENIGN";
        bool flagged;
        if (reallyAttack) {
            flagged = chance(rng) < 0.92;                          // most attacks caught
            p.attackScore = flagged ? within(chance(rng), 0.72, 0.99) : within(chance(rng), 0.18, 0.46);
        } else {
            flagged = chance(rng) < 0.02;                          // a few false alarms
            p.attackScore = flagged ? within(chance(rng), 0.51, 0.68) : within(chance(rng), 0.01, 0.24);
        }
        p.predictedAttack = p.attackScore >= threshold;
        predictions.push_back(p);
    }
    return predictions;
}

ModelInfo makeModelInfo()
{
    ModelInfo m;
    m.treeCount = 150;
    m.maxDepth = 3;
    m.learningRate = 0.1;
    m.threshold = 0.5;
    m.featureImportance = {{"Flow Packets/s", 0.34}, {"Flow Duration", 0.27}, {"Total Fwd Packets", 0.18},
                           {"Flow Bytes/s", 0.13}, {"Total Backward Packets", 0.08}};
    m.simulated = true;
    return m;
}

GraphData buildGraph(const std::vector<FlowRecord>& flows, const std::vector<Prediction>& predictions)
{
    GraphData graph;
    std::unordered_map<std::string, std::size_t> nodeIndex;
    std::map<std::pair<std::string, std::string>, std::size_t> edgeIndex;

    auto nodeFor = [&](const std::string& ip) -> NodeData& {
        auto it = nodeIndex.find(ip);
        if (it == nodeIndex.end()) {
            nodeIndex[ip] = graph.nodes.size();
            graph.nodes.push_back(NodeData{ip, 0, 0});
            return graph.nodes.back();
        }
        return graph.nodes[it->second];
    };

    for (const FlowRecord& f : flows) {
        const bool flagged = f.id < predictions.size() && predictions[f.id].predictedAttack;

        NodeData& src = nodeFor(f.sourceIP);
        src.flowCount++;
        if (flagged) src.flaggedFlows++;
        NodeData& dst = nodeFor(f.destinationIP);
        dst.flowCount++;
        if (flagged) dst.flaggedFlows++;

        const bool forward = f.sourceIP < f.destinationIP;
        const auto key = forward ? std::make_pair(f.sourceIP, f.destinationIP)
                                 : std::make_pair(f.destinationIP, f.sourceIP);
        auto it = edgeIndex.find(key);
        if (it == edgeIndex.end()) {
            it = edgeIndex.emplace(key, graph.edges.size()).first;
            EdgeSummary e;
            e.endpointA = key.first;
            e.endpointB = key.second;
            graph.edges.push_back(e);
        }
        EdgeSummary& e = graph.edges[it->second];
        e.flowCount++;
        (forward ? e.flowsAtoB : e.flowsBtoA)++;
        if (flagged) e.predictedAttackFlows++;
        e.flowIds.push_back(f.id);
    }

    // Sorted IPs give a stable circular layout.
    std::sort(graph.nodes.begin(), graph.nodes.end(),
              [](const NodeData& a, const NodeData& b) { return a.ipAddress < b.ipAddress; });
    return graph;
}

} // namespace demo
