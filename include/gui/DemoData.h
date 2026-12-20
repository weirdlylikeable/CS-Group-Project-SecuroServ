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

// About 610 flows on Wednesday 5 July 2017, 09:00-16:00, between 17 endpoints. Ordinary
// TCP, UDP and ICMP traffic, the five Wednesday attacks of CIC-IDS2017 at their published times
// (slowloris, Slowhttptest, Hulk, GoldenEye, Heartbleed) and a few flows of the other classes
// (port scan, SSH-Patator, web attack, bot). Same output every run.
std::vector<FlowRecord> makeFlows();

// Fake six-class model output (one probability per class, see AttackClasses.h) with
// realistic mistakes: some attacks are missed, a few benign flows are flagged.
std::vector<Prediction> makePredictions(const std::vector<FlowRecord>& flows);

// The trained model's settings (ml/MODEL_RESULTS.md); feature importance is made up.
ModelInfo makeModelInfo();

// Stand-in for the flow processor: unique IPs and undirected IP-pair edges, with
// protocol and predicted-class counts per edge, for the flows listed in ids
// (positions in flows and predictions). Nodes come out sorted by IP.
GraphData buildGraph(const std::vector<FlowRecord>& flows, const std::vector<Prediction>& predictions,
                     const std::vector<std::size_t>& ids);

} // namespace demo
