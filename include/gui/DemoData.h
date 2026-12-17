#pragma once
// DemoData: a small, made-up data set so the GUI can be built and shown
// before the CSV reader, flow processor and model hookup are finished.
//
// When the real modules exist, MainWindow calls them instead:
//   loadFlows()         -> CSV reader (to be written)
//   buildNetworkGraph() -> flow processor (to be written; demo::buildGraph shows what it must fill)
//   predictFlows()      -> the XGBoost model in ml/ (one probability per class, see Prediction.h)
//   describeModel()     -> the XGBoost model in ml/

#include "common/FlowRecord.h"
#include "common/GraphData.h"
#include "common/ModelInfo.h"
#include "common/Prediction.h"

#include <vector>

namespace demo {

// About 560 flows on Wednesday 5 July 2017, 09:00-16:00, between 17 endpoints. Ordinary
// TCP, UDP and ICMP traffic plus the five Wednesday attacks of CIC-IDS2017 at their
// published times (slowloris, Slowhttptest, Hulk, GoldenEye, Heartbleed). Same output every run.
std::vector<FlowRecord> makeFlows();

// Fake six-class model output (one probability per class, see AttackClasses.h) with
// realistic mistakes: the two slow DoS attacks get mixed up, a few benign flows are flagged.
std::vector<Prediction> makePredictions(const std::vector<FlowRecord>& flows);

// The real training settings from ml/model_loader.cpp; feature importance is made up.
ModelInfo makeModelInfo();

// Stand-in for the flow processor: unique IPs and undirected IP-pair edges, with
// protocol and predicted-class counts per edge, for the flows listed in ids
// (positions in flows and predictions). Nodes come out sorted by IP.
GraphData buildGraph(const std::vector<FlowRecord>& flows, const std::vector<Prediction>& predictions,
                     const std::vector<std::size_t>& ids);

} // namespace demo
