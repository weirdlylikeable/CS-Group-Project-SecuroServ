# SecuroServ — Architecture and Implementation Notes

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

    int minute = -1;          // filled once by prepareFlows(): minutes since midnight
    int labelClass = -1;      // filled once by prepareFlows(): model class of originalLabel, or -1
};
```

Do not assume every dataset variant contains all these columns. Keep optional fields optional or define validity flags. Preserve the original label separately from model predictions.

The model's classes are listed once, in `include/common/AttackClasses.h`, in the trained model's
output order (`ml/MODEL_RESULTS.md`). The CIC-IDS2017 labels are grouped into them:

| Number | Class | Original labels |
|---|---|---|
| 0 | BENIGN | BENIGN |
| 1 | DoS_DDoS | DoS Hulk, DoS GoldenEye, DoS slowloris, DoS Slowhttptest, DDoS, Heartbleed |
| 2 | PortScan | PortScan |
| 3 | BruteForce | FTP-Patator, SSH-Patator |
| 4 | WebAttack | Web Attack – Brute Force, XSS, Sql Injection |
| 5 | Bot | Bot |

Infiltration has no class; such flows are left out of the scores. If the ML team changes the classes,
change `AttackClasses.h` to match.

```cpp
struct Prediction {
    std::size_t flowId{};
    int predictedClass = 0;                       // index of the highest probability
    std::array<double, 6> probabilities{};        // P(class 0..5), from multi:softprob, sum to 1
    bool isAttack() const;                        // predictedClass != BENIGN
    double confidence() const;                    // probabilities[predictedClass]
    double attackProbability() const;             // 1 - P(BENIGN)
};

struct ModelInfo {            // shown in the GUI's model overview
    std::string name = "Gradient boosting (XGBoost)";
    std::string objective = "multi:softprob";
    int classCount = 6;
    int rounds{};             // each round adds one tree per class
    int maxDepth{};
    double learningRate{};
    std::vector<std::pair<std::string, double>> featureImportance;   // most important first
    bool simulated = false;
};
```

With `multi:softprob`, XGBoost returns one probability per class for each flow (softmax of the
per-class tree sums). Call them the model's confidence, not guaranteed odds: boosted trees are only
roughly calibrated unless calibration is added and checked on validation data.

```cpp
struct NodeData {
    std::string ipAddress;
    std::size_t flowCount{};
};

struct EdgeSummary {
    std::string endpointA;
    std::string endpointB;
    std::size_t flowCount{};
    std::size_t flowsAtoB{}, flowsBtoA{};
    std::size_t predictedAttackFlows{};
    std::map<int, std::size_t> protocolFlows;     // protocol number -> flows (6 TCP, 17 UDP, 1 ICMP)
    std::array<std::size_t, 6> classFlows{};      // predicted class -> flows
    std::vector<std::size_t> flowIds;
};

struct GraphData {
    std::vector<NodeData> nodes;
    std::vector<EdgeSummary> edges;
};
```

Keep original direction at the flow-record level. The first graph can use an undirected IP-pair edge for readability, but retain directional counts or the original flow IDs so that direction is not lost. Edges are grouped by IP pair; the protocols used are counted per edge (`protocolFlows`), drawn as the line style (TCP solid, UDP dashed, ICMP dotted) and listed under "Connected over" in the details panel.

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
- Classes are imbalanced: compare against a majority-class baseline and watch recall on each attack class (especially WebAttack and Bot, which have only a few hundred rows).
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

For a short semester prototype, keep the GUI simple and responsive. Avoid complicated asynchronous architecture unless loading time makes it necessary.

## 5. Folder structure

```text
SecuroServ/
├── CMakeLists.txt          # app, data tools, tests, optional ML tools (SECUROSERV_BUILD_ML_TOOLS)
├── include/
│   ├── auth/               # sign-in rules and user store
│   ├── common/             # AttackClasses.h, FlowRecord.h, Prediction.h, GraphData.h, ModelInfo.h,
│   │                       # FlowFilter.h, Metrics.h, WebExport.h (plain C++, no Qt)
│   └── gui/                # Qt widgets (HeaderBar, DashboardPage, Charts, NetworkGraph, ...)
├── src/
│   ├── main.cpp
│   ├── auth/
│   ├── common/             # FlowFilter, FlowCsv (CSV reader), TreeModel + BatchPredictor (runs the model),
│   │                       # WebExport (writes web/real_data.js for the website)
│   ├── gui/                # Qt windows; ModelFile.cpp reads the model JSON; MainWindow's Tools menu runs Day1-3
│   └── Day1-3Folder/       # csv_check, datatype, CleanData (separate command-line programs)
├── ml/                     # model_100_rounds.json (trained model), model_loader.cpp (ml_train),
│                           # model_test.cpp, MODEL_RESULTS.md, README.md
├── data/                   # train.csv.gz (Wednesday, cleaned by CleanData)
├── resources/              # Qt resources: styles/theme.qss
├── tests/                  # test_auth, test_flowfilter, test_metrics, test_treemodel (ctest)
├── web/                    # project website; reads real_data.js when the app has exported one
└── docs/                   # architecture.md, frontend.md
```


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

Start with structs and free functions; wrap the XGBoost handles (`DMatrixHandle`, `BoosterHandle`) in small RAII helpers so they are always freed. Advanced inheritance and template metaprogramming are unnecessary.

## 7. Model: XGBoost gradient boosting

The ML team trains gradient-boosted decision trees with the **XGBoost C API** (`ml/model_loader.cpp`),
as a multi-class model (`objective = multi:softprob`, `tree_method = hist`). For each flow it returns one
probability per class; the predicted class is the one with the highest probability. Details, settings
and the evaluation plan are in [`ml/README.md`](../ml/README.md).

The trained model (`ml/model_100_rounds.json`, 100 rounds, depth 5, 65 inputs) is built into the
desktop app, which walks its trees itself (`TreeModel`), so the app needs no XGBoost library. Each
`Prediction` carries the six probabilities and the most likely class.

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
- Model: trains on a tiny toy dataset; every prediction has one probability per class and they sum to 1; the saved class mapping reloads correctly; validation rows are not also in the training file.
- Features: missing and non-finite values handled; the same feature order is used for training and prediction.
- Metrics: known small confusion matrix with hand-checked results.
- Integration: load a small sample CSV and render a graph with predictions.
