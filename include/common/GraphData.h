#pragma once
// GraphData: endpoints (nodes) and endpoint-pair summaries (edges).
// Built by the flow processor; drawn by NetworkGraph.

#include <cstddef>
#include <string>
#include <vector>

struct NodeData {
    std::string ipAddress;
    std::size_t flowCount{};          // Flows where this IP is source or destination
    std::size_t flaggedFlows{};       // Of those, how many the model flagged (GUI addition)
};

struct EdgeSummary {
    std::string endpointA;            // Normalised pair: endpointA < endpointB
    std::string endpointB;
    std::size_t flowCount{};
    std::size_t flowsAtoB{};          // Direction is kept, even though the edge is drawn undirected
    std::size_t flowsBtoA{};
    double totalBytes{};              // Only if correctly computed from available fields
    std::size_t predictedAttackFlows{};
    std::vector<std::size_t> flowIds; // Underlying FlowRecord ids
};

struct GraphData {
    std::vector<NodeData> nodes;
    std::vector<EdgeSummary> edges;
};
