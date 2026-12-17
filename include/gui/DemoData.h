#pragma once
// DemoData: a small, made-up data set so the GUI can be built and shown
// before the CSV reader, flow processor and gradient-boosting classifier are finished.
//
// When the real modules exist, MainWindow calls them instead:
//   loadFlows()        -> src/data/CsvReader.cpp
//   buildNetworkGraph() -> src/data/FlowProcessor.cpp
//   predictFlows()     -> the XGBoost model in ml/ (interface to be agreed)
//   describeModel()    -> the XGBoost model in ml/

#include "common/FlowRecord.h"
#include "common/GraphData.h"
#include "common/ModelInfo.h"
#include "common/Prediction.h"

#include <vector>

namespace demo {

// About 160 flows between 15 endpoints, labelled like CIC-IDS2017
// (BENIGN, DoS Hulk, PortScan). Same output every run.
std::vector<FlowRecord> makeFlows();

// Fake gradient-boosting output (attack scores 0..1, threshold 0.5) with a few
// deliberate mistakes, so the metrics and the "flagged but benign" case show in the GUI.
std::vector<Prediction> makePredictions(const std::vector<FlowRecord>& flows);

// Made-up model settings and feature importance, marked as simulated.
ModelInfo makeModelInfo();

// Simple stand-in for FlowProcessor: unique IPs and undirected IP-pair edges.
GraphData buildGraph(const std::vector<FlowRecord>& flows,
                     const std::vector<Prediction>& predictions);

} // namespace demo
