#pragma once
// DemoData: a small, made-up data set so the GUI can be built and shown
// before the CSV reader, flow processor and KNN classifier are finished.
//
// When the real modules exist, MainWindow calls them instead:
//   loadFlows()        -> src/data/CsvReader.cpp
//   buildNetworkGraph() -> src/data/FlowProcessor.cpp
//   predictFlows()     -> src/ml/KnnClassifier.cpp

#include "common/FlowRecord.h"
#include "common/GraphData.h"
#include "common/Prediction.h"

#include <vector>

namespace demo {

// About 160 flows between 15 endpoints, labelled like CIC-IDS2017
// (BENIGN, DoS Hulk, PortScan). Same output every run.
std::vector<FlowRecord> makeFlows();

// Fake KNN output (k = 5) with a few deliberate mistakes, so the
// metrics and the "flagged but benign" case can be seen in the GUI.
std::vector<Prediction> makePredictions(const std::vector<FlowRecord>& flows);

// Simple stand-in for FlowProcessor: unique IPs and undirected IP-pair edges.
GraphData buildGraph(const std::vector<FlowRecord>& flows,
                     const std::vector<Prediction>& predictions);

} // namespace demo
