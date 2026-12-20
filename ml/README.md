# SecuroServ — Network Intrusion Classification

> **Update 20 Dec 2026.** The trained model is `model_100_rounds.json` and its results are in
> [`MODEL_RESULTS.md`](MODEL_RESULTS.md). `model_loader.cpp` is now the corrected training program
> (argmax, real validation set, best round kept); the "implementation status" warnings below describe
> the old version. The desktop app runs this model itself (no XGBoost needed) on CIC-IDS2017 CSVs:
> the 65 inputs are `data/train.csv`'s feature columns without Source IP and Destination IP, which
> gives 99.9% on the Wednesday data. Personal `/home/...` paths are gone; data paths are arguments.

CS101 group project (GIKI, Semester 1). The ML component uses XGBoost through its C API to classify CIC-IDS2017 network-flow records into six classes.

## Model and data contract

- Objective: `multi:softprob`; each input row should produce six class probabilities.
- Class IDs: `0 BENIGN`, `1 DoS_DDoS`, `2 PortScan`, `3 BruteForce`, `4 WebAttack`, `5 Bot`.
- Input: 65 numeric flow features in the exact order listed in `Data/unified_6class/feature_columns.txt`. `Source Port` is retained; source and destination IP are omitted.
- Training/validation CSVs are headerless, with the label in column 0 and features in columns 1–65. XGBoost C API URI format: `?format=csv&label_column=0`.
- Current loader parameters in `model_loader.cpp`: `subsample=0.8`, `tree_method=hist`, `gamma=1`, `max_depth=3`, `lamda=2`, `min_child_weight=3`, `eta=0.1`, `eval_metric=mlogloss`, `num_class=6`. The source currently runs three boosting iterations.

Dataset split counts, class counts, feature notes and provenance are documented in `Data/unified_6class/unified_dataset_manifest.txt`. The test feature/label separation and important caveats are documented in `Data/test_dataset_manifest.txt`.

## What the current loader outputs

A local run of the checked-in `model_loader` executable printed six probabilities for a sample, a selected class, and XGBoost training/validation log-loss for each boosting round. The first displayed probability vector was approximately:

```text
[0.221603, 0.155551, 0.155486, 0.155444, 0.155451, 0.156465]
```

The first displayed round reported `dtrain-mlogloss: 1.531136` and `dvalidation-mlogloss: 1.531003`. These are observed diagnostic values from the current executable, not a final held-out test score or a claim of production quality. The executable run was interrupted by a time limit while printing many sample-level lines, so these should not be treated as a complete evaluation.

**Important implementation status:** the current `model_loader.cpp` is still experimental. Its prediction loop currently predicts on the training matrix, and its confusion-matrix code is not yet a valid accumulated evaluation (it creates the matrix inside the per-row loop and uses incorrect class/label indexing). The source also contains an `argmin`-style comparison where a class prediction should use `argmax`. Do not present its current selected-class output as trustworthy until these issues are fixed and tested against validation labels.

## Expected model result contract for the UI

For each record, the intended inference result is:

```json
{
  "predicted_class": 1,
  "predicted_label": "DoS_DDoS",
  "probabilities": {
    "BENIGN": 0.08,
    "DoS_DDoS": 0.72,
    "PortScan": 0.06,
    "BruteForce": 0.05,
    "WebAttack": 0.04,
    "Bot": 0.05
  }
}
```

This is an illustrative UI contract, not output from a verified API. The six probability values should sum to approximately 1. Select `predicted_class` by the highest probability (`argmax`). Include the actual model result and confidence/probability breakdown; do not hard-code the illustrative values above.

### Recommended UI presentation

1. **Prediction card:** predicted class name, class ID, and a clear “model prediction” label.
2. **Probability chart:** six horizontal bars, one per class, sorted by probability; show the exact percentage on each bar. This makes uncertainty and close alternatives visible.
3. **Evaluation page:** confusion-matrix heatmap with actual labels on rows and predicted labels on columns; include counts and optionally row-normalized percentages. Pair it with per-class precision, recall, F1, support, overall accuracy, macro F1, and weighted F1 when those metrics are computed from correctly labeled validation/test rows.
4. **Model information:** show class mapping, feature-schema version, model file/version and evaluation split. Keep dataset-level scores separate from a single-row prediction.
5. **Uncertainty handling:** if the top probabilities are close, show the runner-up and avoid presenting the prediction as certain. A probability is a model score, not proof that traffic is malicious.

A confusion matrix requires known true labels. Do not calculate or display one for unlabeled live traffic. `Data/test_features.csv` has corresponding labels in `Data/test_labels.csv`, but the manifest warns that some labels are injected/reused training records and the passive capture has no established benign ground truth; this file is schema-aligned exploratory data, not an independent benchmark for generalization.

## Current project caveats

- The available class distribution is strongly imbalanced; show per-class metrics and macro averages rather than accuracy alone.
- The retained `Source Port` feature may introduce leakage or shortcut learning; evaluate it deliberately.
- Identical feature-vector groups were kept within one split according to the dataset manifest, but that does not by itself prove robustness on genuinely new captures.
- Feature-column alignment is necessary but does not guarantee equivalent feature semantics for the exploratory PCAP-derived test rows.
- No final test accuracy, confusion matrix, or production readiness claim is made here.

## Files of interest

- `model_loader.cpp` — experimental C++ XGBoost training/evaluation driver.
- `Data/unified_6class/feature_columns.txt` — feature names and order.
- `Data/unified_6class/unified_dataset_manifest.txt` — six-class mapping, splits, counts and feature notes.
- `Data/test_dataset_manifest.txt` — exploratory test-data provenance and limitations.
- `Data/test_features.csv` and `Data/test_labels.csv` — separate test features and labels.

## Running

The executable and C++ source depend on XGBoost headers and library being installed. The current source uses absolute paths under the original developer's home directory, so those paths must be changed/configured for another machine before running. The prebuilt `model_loader` binary is platform-specific and should not be treated as a portable release artifact.
