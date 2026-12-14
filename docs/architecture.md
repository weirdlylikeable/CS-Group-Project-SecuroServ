# NetCanvas — Architecture and Implementation Notes

## 1. Overall pipeline

```text
CIC-IDS2017 flow CSV
        |
        v
CSV reader + validation (C++)
        |
        v
FlowRecord collection -------------------------------+
        |                                              |
        v                                              v
Network flow processor                         ML feature pipeline
        |                                      clean/select features
        v                                              |
GraphData (nodes + edges)                              v
        |                                   C++ gradient boosting classifier
        |                                              |
        |                                         Predictions
        +----------------------+-----------------------+
                               |
                               v
                       Qt desktop application
                 graph + flow table + details + metrics
```

## 2. Shared data contracts

These are illustrative starting points. Adjust them after inspecting the actual CSV and agree them across the team before parallel development.

```cpp
struct FlowRecord {
    std::size_t id{};                 // Stable row identifier within loaded file
    std::string sourceIP;
    std::string destinationIP;
    int sourcePort{};
    int destinationPort{};
    int protocol{};
    std::string timestamp;

    double duration{};
    double totalFwdPackets{};
    double totalBackwardPackets{};
    double flowBytesPerSecond{};
    double flowPacketsPerSecond{};

    std::string originalLabel;
};
```

Do not assume every dataset variant contains all these columns. Keep optional fields optional or define validity flags. Preserve the original label separately from model predictions.

```cpp
struct Prediction {
    std::size_t flowId{};
    bool predictedAttack{};   // attackScore >= ModelInfo::threshold
    double attackScore{};     // 0..1
};

struct ModelInfo {            // shown in the GUI's model overview
    std::string name = "Gradient boosting";
    int treeCount{};
    int maxDepth{};
    double learningRate{};
    double threshold = 0.5;
    std::vector<std::pair<std::string, double>> featureImportance;   // most important first
    bool simulated = false;
};
```

`attackScore` is `sigmoid(baseScore + learningRate × sum of tree outputs)`. Call it an attack score, not a guaranteed probability: boosted trees are only roughly calibrated unless calibration is added and checked. Choose the threshold on validation data, never on the test set.

```cpp
struct NodeData {
    std::string ipAddress;
    std::size_t flowCount{};
};

struct EdgeSummary {
    std::string endpointA;
    std::string endpointB;
    std::size_t flowCount{};
    double totalBytes{};              // Only if correctly computed from available fields
    std::size_t predictedAttackFlows{};
    std::vector<std::size_t> flowIds;
};

struct GraphData {
    std::vector<NodeData> nodes;
    std::vector<EdgeSummary> edges;
};
```

Keep original direction at the flow-record level. The first graph can use an undirected IP-pair edge for readability, but retain directional counts or the original flow IDs so that direction is not lost. Decide whether protocol is part of the visual edge grouping; for the first version, IP-pair aggregation is acceptable, with protocol counts shown in details.

## 3. Suggested module interfaces

```cpp
std::vector<FlowRecord> loadFlows(const std::string& filePath);
GraphData buildNetworkGraph(const std::vector<FlowRecord>& flows);
std::vector<Prediction> predictFlows(const std::vector<FlowRecord>& flows);
void displayNetwork(const GraphData& graph,
                    const std::vector<Prediction>& predictions);
```

These are proposed contracts, not functions supplied by Qt or an existing library. In the actual application, prefer returning structured error results rather than letting parse failures crash the GUI.

## 4. Module responsibilities

### A. CSV reader and validation

- Open CSV and parse its header.
- Map named columns rather than relying on hard-coded positions.
- Parse numbers carefully.
- Handle blank fields, malformed lines, NaN and infinity.
- Keep a stable ID for each accepted flow.
- Preserve original labels and identifiers where available.
- Produce a useful error report (rows read, accepted, rejected and why).

A naïve `getline` plus split-on-comma parser may fail on quoted CSV fields. Either select a small, suitable CSV parser or implement and test quoted-field handling.

### B. Flow processor

- Collect unique IP endpoints (`unordered_set<string>`).
- Build IP-pair edge summaries (`map`/`unordered_map` with a normalized pair key).
- Preserve direction separately.
- Count flows and, where the data supports it, sum transferred bytes.
- Maintain original flow IDs for edge inspection.
- Do not interpret IP addresses as guaranteed physical device identities.

### C. ML preprocessing and classifier

- Select a small number of numerical features initially.
- Exclude IP addresses, row IDs, flow IDs, timestamps and labels from model features.
- Consider excluding destination port in the first model or explicitly evaluating it separately; it may create shortcut learning tied to the dataset's service/attack setup.
- Handle missing and non-finite values.
- Trees split on raw values, so feature scaling is not needed (`FeatureScaler` is optional).
- Any preprocessing that learns from data (e.g. a fill value for missing data) is fitted on training data only and reused for test and future records.
- Implement gradient-boosted decision trees in C++ (see section 7).
- Classes are imbalanced: compare against a majority-class baseline and watch recall on the ATTACK class.
- Use a simple, reproducible train/test procedure.

Candidate initial features (verify exact headers and value quality):

1. `Flow Duration`
2. `Total Fwd Packets`
3. `Total Backward Packets`
4. `Flow Bytes/s`
5. `Flow Packets/s`

The features are not guaranteed to be the best predictors. Compare a simple baseline and inspect feature distributions before locking them in.

### D. Qt graphics

Use Qt Graphics View:

- `QGraphicsScene`: owns/manages graphical items.
- `QGraphicsView`: displays the scene.
- Ellipse items or a small custom node item: IP endpoints.
- Line items or a custom edge item: communication.
- Text items: endpoint labels.

Start with a circular layout:

```text
angle = 2 * PI * i / N
x = centerX + radius * cos(angle)
y = centerY + radius * sin(angle)
```

Add an interaction only after the static graph works. Clicking an edge should show its aggregate statistics and underlying flow rows. Red should mean “one or more constituent flows were classified as ATTACK,” not “confirmed malicious.”

### E. GUI and integration

- File-open action to select a CSV.
- Progress indicator or clear waiting state for data loading.
- Summary counters.
- Graph view.
- Selected-node/edge details panel.
- Flow table with predicted label and original ground-truth label where used for evaluation.
- Model metrics panel.

For a 26-day prototype, keep the GUI simple and responsive. Avoid complicated asynchronous architecture unless loading time makes it necessary.

## 5. Suggested folder structure

```text
NetCanvas/
├── CMakeLists.txt
├── include/
│   ├── FlowRecord.h
│   ├── Prediction.h
│   ├── GraphData.h
│   ├── CsvReader.h
│   ├── FlowProcessor.h
│   ├── FeatureExtractor.h
│   ├── GradientBoosting.h
│   ├── ModelEvaluator.h
│   └── NetworkGraph.h
├── src/
│   ├── main.cpp
│   ├── MainWindow.cpp
│   ├── CsvReader.cpp
│   ├── FlowProcessor.cpp
│   ├── FeatureExtractor.cpp
│   ├── GradientBoosting.cpp
│   ├── ModelEvaluator.cpp
│   └── NetworkGraph.cpp
├── data/                 # Small sample only; do not commit large restricted files
├── tests/
│   ├── test_csv.cpp
│   ├── test_flows.cpp
│   ├── test_gradient_boosting.cpp
│   └── test_metrics.cpp
└── docs/
    ├── architecture.md
    └── dataset_notes.md
```

Do not create every file on Day 1. Add files as the corresponding modules are implemented.

## 6. C++ concepts to learn in context

| Concept | Where it is used |
|---|---|
| `struct` and classes | Flow records, classifier, CSV reader, GUI classes |
| `std::vector` | Flow collections, features, nodes and edges |
| `std::unordered_set` | Unique endpoints |
| `std::map` / `std::unordered_map` | Edge aggregation and lookup |
| `std::array` | Fixed-size feature vector |
| `const` references | Passing large records without copying |
| Constructors | Initializing objects |
| RAII | File and resource lifetime |
| `std::sort` / `std::nth_element` | Sorting a feature's values to find candidate split points |
| `std::exp` / `std::log` | Sigmoid and log-odds in gradient boosting |
| Lambdas | Comparators and filtering |
| CMake | Multi-file cross-platform builds |
| Qt signals/slots | Responding to user interaction |

Start with structs and free functions. A `GradientBoostingModel` struct with free functions (`trainGradientBoosting`, `predictScore`) is enough; a class is reasonable later. Advanced inheritance and template metaprogramming are unnecessary.

## 7. Gradient boosting implementation outline

The interface is in `include/ml/GradientBoosting.h`. Represent each example as a `FeatureVector` plus a label `y` (1 = ATTACK, 0 = BENIGN).

Training (binary log-loss):

1. **Start:** `F(x) = baseScore = log(p / (1 - p))`, where `p` is the share of ATTACK rows in the training data.
2. **For each round m = 1 … treeCount:**
   1. For every row, `prob = sigmoid(F(x))` and the residual `r = y - prob` (the negative gradient).
   2. Fit a small regression tree (depth ≤ `maxDepth`) to the residuals. For each node, try every feature and candidate split value; keep the split with the largest drop in squared error, and stop when a side would have fewer than `minSamplesLeaf` rows.
   3. Set each leaf's value with a Newton step: `sum(r) / sum(prob × (1 - prob))` over the rows in that leaf.
   4. Update `F(x) += learningRate × tree(x)` for every row. Record each split's gain against its feature for importance.
3. **Score:** `attackScore = sigmoid(F(x))`, with `sigmoid(z) = 1 / (1 + exp(-z))`. Predict ATTACK when `attackScore >= threshold`.

Starting settings: 150 trees, depth 3, learning rate 0.1, `minSamplesLeaf` 20, threshold 0.5. Tune tree count, depth and learning rate on a validation split (or stop early when validation loss stops improving), then report once on the test set.

Speed: trying every value as a split is slow on large files. Sort each feature once, or bucket each feature into about 64 quantile bins and only test bin edges. Start with a manageable sample (for example 20,000 rows) and benchmark.

Feature importance: total split gain per feature divided by the total gain of all splits. Show it in the model overview, and treat it as a hint rather than proof of cause.

## 8. Evaluation design

- Use a held-out test set.
- Start with a stratified 80/20 split if appropriate, but inspect the capture-day structure and duplicates first.
- Avoid fitting preprocessing parameters or tuning tree settings on test data; use a validation split.
- Avoid duplicate or near-duplicate records crossing the split where feasible.
- Consider a grouped or capture-day holdout experiment as a more demanding generalization check; interpret it carefully because days/scenarios may have different class composition.
- Compare against a majority-class baseline.
- Report confusion matrix, precision, recall and F1; accuracy is supplementary.
- Be transparent that CIC-IDS2017 is historical and model performance on it does not establish modern threat-detection capability.

## 9. Tests required

- CSV: valid row, malformed row, missing field, non-finite numeric feature, empty file.
- Aggregation: repeated same-direction flow, reverse-direction flow, two protocols, isolated endpoint, edge-to-flow references.
- Gradient boosting: a single split separates a toy dataset perfectly; base score equals the training log-odds; leaf values match a hand-worked example; training loss falls each round; same seed gives identical trees; `minSamplesLeaf` and `maxDepth` are respected; scores stay between 0 and 1.
- Features: missing and non-finite values handled; constant feature never chosen for a split.
- Metrics: known small confusion matrix with hand-checked results.
- Integration: load a small sample CSV and render a graph with predictions.
