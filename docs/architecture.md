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
        |                                      clean/select/scale features
        v                                              |
GraphData (nodes + edges)                              v
        |                                        C++ KNN classifier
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
    bool predictedAttack{};
    int attackVotes{};
    int neighbourCount{};
};
```

Do not store a neighbour vote proportion as a calibrated probability. If 4 of 5 neighbours vote ATTACK, call it a 4/5 vote, not an 80% probability of an attack.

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
- Exclude IP addresses, row IDs, flow IDs, timestamps and labels from distance features.
- Consider excluding destination port in the first model or explicitly evaluating it separately; it may create shortcut learning tied to the dataset's service/attack setup.
- Handle missing and non-finite values.
- Fit scaling parameters on training data only.
- Apply the same parameters to test and future records.
- Implement KNN distance and voting in C++.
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
│   ├── FeatureScaler.h
│   ├── KnnClassifier.h
│   ├── ModelEvaluator.h
│   └── NetworkGraph.h
├── src/
│   ├── main.cpp
│   ├── MainWindow.cpp
│   ├── CsvReader.cpp
│   ├── FlowProcessor.cpp
│   ├── FeatureScaler.cpp
│   ├── KnnClassifier.cpp
│   ├── ModelEvaluator.cpp
│   └── NetworkGraph.cpp
├── data/                 # Small sample only; do not commit large restricted files
├── tests/
│   ├── test_csv.cpp
│   ├── test_flows.cpp
│   ├── test_knn.cpp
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
| `std::sort` / `std::partial_sort` / `std::nth_element` | Selecting nearest neighbours |
| Lambdas | Comparators and filtering |
| CMake | Multi-file cross-platform builds |
| Qt signals/slots | Responding to user interaction |

Start with structs and free functions. A `KnnClassifier` and `FeatureScaler` class are reasonable later. Advanced inheritance and template metaprogramming are unnecessary.

## 7. KNN implementation outline

Represent each example as a feature vector plus a label. For each test flow:

1. Transform features using training-set scaling parameters.
2. Calculate Euclidean distance to each training example.
3. Select the nearest `k` examples (start with `k=5`; compare `k=3,5,7`).
4. Vote on BENIGN versus ATTACK.
5. Return the predicted label and vote counts.

Euclidean distance:

`d(x,y) = sqrt(sum_i((x[i] - y[i])^2))`

For large training samples, a naïve implementation that sorts every training example for each prediction can be slow. Use `partial_sort` or `nth_element` if needed. Begin with a manageable subset and benchmark.

## 8. Evaluation design

- Use a held-out test set.
- Start with a stratified 80/20 split if appropriate, but inspect the capture-day structure and duplicates first.
- Avoid fitting preprocessing parameters on test data.
- Avoid duplicate or near-duplicate records crossing the split where feasible.
- Consider a grouped or capture-day holdout experiment as a more demanding generalization check; interpret it carefully because days/scenarios may have different class composition.
- Compare against a majority-class baseline.
- Report confusion matrix, precision, recall and F1; accuracy is supplementary.
- Be transparent that CIC-IDS2017 is historical and model performance on it does not establish modern threat-detection capability.

## 9. Tests required

- CSV: valid row, malformed row, missing field, non-finite numeric feature, empty file.
- Aggregation: repeated same-direction flow, reverse-direction flow, two protocols, isolated endpoint, edge-to-flow references.
- KNN: obvious simple case, tie case, correct neighbour selection, fixed random seed.
- Scaling: zero-variance feature, missing data handling, training-only fit.
- Metrics: known small confusion matrix with hand-checked results.
- Integration: load a small sample CSV and render a graph with predictions.
