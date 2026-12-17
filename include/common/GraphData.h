#pragma once
// GraphData: endpoints (nodes) and endpoint-pair summaries (edges).
// Built by the flow processor; drawn by NetworkGraph.

#include "common/AttackClasses.h"

#include <array>
#include <cstddef>
#include <map>
#include <string>
#include <vector>

struct NodeData {
    std::string ipAddress;
    std::size_t flowCount{};          // Flows where this IP is source or destination
    std::size_t flaggedFlows{};       // Of those, how many the model predicted as an attack class
};

struct EdgeSummary {
    std::string endpointA;            // Normalised pair: endpointA < endpointB
    std::string endpointB;
    std::size_t flowCount{};
    std::size_t flowsAtoB{};          // Direction is kept, even though the edge is drawn undirected
    std::size_t flowsBtoA{};
    double totalBytes{};              // Only if correctly computed from available fields
    std::size_t predictedAttackFlows{};
    std::map<int, std::size_t> protocolFlows;                 // IANA protocol number -> flows
    std::array<std::size_t, attack::kClassCount> classFlows{}; // predicted class -> flows
    std::vector<std::size_t> flowIds; // Underlying FlowRecord ids

    // Protocol with the most flows (or -1 if none).
    int mainProtocol() const
    {
        int best = -1;
        std::size_t most = 0;
        for (const auto& [proto, n] : protocolFlows)
            if (n > most) { most = n; best = proto; }
        return best;
    }
    // Predicted attack class with the most flows (or -1 if no attack predicted).
    int mainAttackClass() const
    {
        int best = -1;
        std::size_t most = 0;
        for (int c = 1; c < attack::kClassCount; ++c)
            if (classFlows[std::size_t(c)] > most) { most = classFlows[std::size_t(c)]; best = c; }
        return best;
    }
};

struct GraphData {
    std::vector<NodeData> nodes;
    std::vector<EdgeSummary> edges;
};
