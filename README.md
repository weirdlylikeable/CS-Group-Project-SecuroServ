# CS-Group-Project-SecuroServ
CS101 Group Project GIKI Semester 1 SecuroServ
# CIC-IDS2017 Multi-Class Intrusion Detection

A C++ machine-learning project that uses **XGBoost** to classify network-flow records from the **CIC-IDS2017** dataset into four selected classes. The project is being developed with two connected parts:

1. **Machine-learning engine:** train and run a multi-class XGBoost model through the XGBoost C API, then evaluate its predictions.
2. **User interface:** provide a clear dashboard for submitting traffic features, viewing predicted classes and probabilities, and inspecting model-performance metrics.

> **Project status:** This is an in-progress project. The README describes the current ML direction and the intended UI integration. The exact four class names, the final UI framework, and the UI-to-C++ communication method should be filled in once those implementation decisions are finalized. No model-performance results are claimed here.

---

## Project at a glance

- **Dataset:** CIC-IDS2017 labeled network-flow records.
- **Language:** C++.
- **ML library:** XGBoost through its C API (`xgboost/c_api.h`).
- **Task:** four-class, single-label classification.
- **Prediction objective:** `multi:softprob`.
- **Tree construction:** histogram-based training with `tree_method=hist` in the current project direction.
- **Evaluation:** confusion matrix and class-wise / aggregate classification metrics.
- **UI:** a separate presentation layer that communicates with the C++ prediction engine.

## System architecture

The model-training process and the prediction/UI process are kept separate. Training produces a saved Booster and the feature/label schema needed to use that model consistently later. The UI does not need to implement XGBoost itself; it sends inputs to the C++ inference layer and displays the returned result.

![System architecture: CIC-IDS2017 data, C++ XGBoost training, C++ inference, and the UI](assets/system-architecture.svg)

### 1. Dataset and feature preparation

CIC-IDS2017 contains labeled network traffic and flow-level CSV data. The project uses a prepared feature table as input to the model.

The preprocessing stage must:

- Select the same input features for training, validation, testing, and later prediction.
- Keep the feature order identical wherever the model is used.
- Encode the four target classes as integer labels `0`, `1`, `2`, and `3`.
- Handle invalid values such as `NaN` and infinity consistently.
- Keep the label-to-class mapping with the saved model so that a prediction such as `2` can be displayed with the correct class name.

**Important:** CIC-IDS2017 contains more labels than a four-class experiment necessarily uses. This project must explicitly document which original labels are grouped into each of its four target classes. Do not assume that an integer label has the same meaning unless the mapping is defined and saved.

### 2. XGBoost multi-class training

The project uses XGBoost's gradient-boosted decision-tree model. Rather than treating the task as a binary decision, the model learns to distinguish four target classes.

The key configuration is:

```text
objective  = multi:softprob
num_class  = 4
tree_method = hist
```

- **`multi:softprob`** asks XGBoost to return a probability for every class for every observation.
- **`num_class=4`** tells the model that the target contains four classes.
- **`tree_method=hist`** selects XGBoost's histogram-based tree construction method, which is useful for training on larger tabular datasets.

Other parameters—such as `max_depth`, `eta`, `gamma`, and `min_child_weight`—control model complexity and learning behaviour. They should be tuned using training/validation data, not selected by repeatedly checking the held-out test set.

### 3. Turning probabilities into a class prediction

For each input observation, `multi:softprob` returns four probability values. Conceptually, one prediction looks like this:

```text
[ P(class 0), P(class 1), P(class 2), P(class 3) ]
```

The predicted class is the index with the largest probability:

```cpp
predicted_class = argmax(probabilities);
```

The UI should receive **both** the predicted class and the complete probability vector. Showing all four probabilities is more informative than displaying only a class label.

![Four-class XGBoost prediction flow from input features to class probabilities](assets/multiclass-prediction.svg)

At inference time, the C++ application loads the saved Booster, prepares an XGBoost `DMatrix` using the same feature schema, and calls `XGBoosterPredictFromDMatrix`. With strict output shape enabled for this multi-class probability prediction, the expected result is an `N × 4` probability matrix for `N` input observations.

### 4. Evaluation engine

The evaluator compares the model's predicted labels with the true labels from a held-out test set. For each class, it calculates one-vs-rest counts:

- **TP:** correctly predicted members of that class.
- **FP:** other classes incorrectly predicted as that class.
- **FN:** members of that class predicted as something else.
- **TN:** all remaining observations correctly treated as not belonging to that class.

The intended report includes:

| Metric | What it tells us |
|---|---|
| Confusion matrix | Which classes the model confuses with one another |
| Accuracy | Fraction of all predictions that are correct |
| Per-class precision | How reliable predictions of each class are |
| Per-class recall | How many actual observations of each class are detected |
| Per-class specificity | How well each class is rejected when it is not the true class |
| Per-class F1-score | Balance between precision and recall for each class |
| Macro averages | Gives each class equal weight |
| Weighted averages | Weights each class by its support in the test set |
| Balanced accuracy | Average recall across the classes |
| Multiclass MCC | Overall correlation between actual and predicted labels |
| Multiclass log loss | Evaluates the quality of the predicted probabilities |
| Top-2 accuracy | Checks whether the true class is among the two highest-probability classes |

![Four-class confusion matrix and evaluation metrics](assets/evaluation-metrics.svg)

**Why class-wise metrics matter:** intrusion datasets can be imbalanced. A model may have high overall accuracy while performing poorly on a less common class. Macro F1, balanced accuracy, and per-class recall help expose that problem. The final test set should retain a distribution appropriate to the intended evaluation; any balanced diagnostic test should be reported separately.

ROC-AUC is a separate ranking-based metric. It is not calculated from the confusion matrix alone and should be added as a distinct one-vs-rest probability evaluation if required.

---

## UI design and integration

The UI is designed as a presentation layer over the C++ machine-learning engine. This separation keeps model loading, feature validation, preprocessing, and prediction in one place rather than duplicating ML logic in the frontend.

### Intended user flow

1. The user opens the dashboard and chooses a single flow or a batch of records.
2. The UI checks that the submitted data has the expected fields and format.
3. The input adapter passes the records to the C++ inference component.
4. The C++ component applies the same feature preparation used during training, creates a `DMatrix`, and runs the saved Booster.
5. The prediction result is returned to the UI as a class index/name and four class probabilities.
6. The dashboard displays the predicted class, probability breakdown, and—when labeled test data is supplied—the evaluation report.

### Main dashboard sections

| UI section | Purpose |
|---|---|
| Overview | Show the application purpose, loaded-model state, and dataset/model information |
| Predict | Submit one flow or a batch and display the predicted class and probabilities |
| Performance | Display accuracy, macro/weighted scores, per-class precision/recall/F1, and other implemented metrics |
| Confusion matrix | Visualize actual-versus-predicted class counts for labeled evaluation data |
| About / Model information | Explain the four-class mapping, feature schema, and model configuration |

### UI-to-model boundary

The UI should not calculate XGBoost predictions itself. A thin adapter around the C++ inference function should expose a small, stable input/output contract. For example, the logical response for one observation could look like this:

```json
{
  "predicted_class": 2,
  "probabilities": [0.04, 0.11, 0.78, 0.07]
}
```

This is an **illustrative response shape**, not a claim that a live API endpoint has already been implemented. The communication method—such as a local HTTP service or a desktop-application bridge—and the frontend framework are still implementation choices.

A single unlabeled flow can receive a prediction, but it cannot contribute to a confusion matrix or supervised accuracy/recall calculation until its true label is known. Those evaluation views should use labeled validation/test data.

---

## Development principles

- **Consistent preprocessing:** training and inference must use the same feature names, order, value handling, and label mapping.
- **No data leakage:** fit any data-dependent preprocessing using training data only; use validation data for tuning and reserve the test set for final evaluation.
- **Class imbalance awareness:** report per-class results and macro metrics, not accuracy alone.
- **Reproducibility:** record the dataset version, selected features, label mapping, model parameters, and split strategy.
- **Honest reporting:** distinguish measured test results from illustrative diagrams or example probability values.

## Suggested repository layout

This is a suggested organization; adapt it to the source files that exist in the repository.

```text
project-root/
├── README.md
├── assets/
│   ├── system-architecture.svg
│   ├── multiclass-prediction.svg
│   └── evaluation-metrics.svg
├── data/                   # local datasets; normally excluded from Git
├── include/                # shared C++ declarations
├── src/
│   ├── training/            # XGBoost training code
│   ├── inference/           # Booster loading and prediction
│   ├── evaluation/          # confusion matrix and metric calculations
│   └── ui_adapter/          # interface between UI and C++ inference
├── models/                 # generated model files; normally excluded from Git
└── tests/                  # preprocessing, prediction, and metric tests
```

## Build and run

The precise build command depends on where XGBoost is installed and how the source files are organized. The C++ code must be compiled against the XGBoost headers and linked against the XGBoost library.

A typical compiler invocation has this shape:

```bash
g++ -std=c++17 -O2 your_sources.cpp \
  -I"$XGBOOST_INCLUDE" \
  -L"$XGBOOST_LIB" \
  -Wl,-rpath,"$XGBOOST_LIB" \
  -lxgboost \
  -o cic_ids_app
```

Set `XGBOOST_INCLUDE` and `XGBOOST_LIB` to the actual include and library directories on your machine. Replace `your_sources.cpp` with the source files used by your project. The model file and preprocessing/label configuration must be available to the inference application at runtime.

## Data and model files

Do not commit the full CIC-IDS2017 CSV/PCAP files or large generated model files to the repository by default. Keep local data/model paths configurable and provide a small, safe sample file for demonstrations where appropriate. Check the dataset terms and cite the original dataset paper when publishing work based on CIC-IDS2017.

## References

- [CIC-IDS2017 — Canadian Institute for Cybersecurity](https://www.unb.ca/cic/datasets/ids-2017.html)
- [XGBoost parameters — official documentation](https://xgboost.readthedocs.io/en/stable/parameter.html)
- [XGBoost C API — official documentation](https://xgboost.readthedocs.io/en/stable/c.html)
- [XGBoost C API tutorial](https://xgboost.readthedocs.io/en/stable/tutorials/c_api_tutorial.html)

### Dataset paper

Iman Sharafaldin, Arash Habibi Lashkari, and Ali A. Ghorbani, “Toward Generating a New Intrusion Detection Dataset and Intrusion Traffic Characterization,” *Proceedings of the 4th International Conference on Information Systems Security and Privacy (ICISSP)*, 2018.
