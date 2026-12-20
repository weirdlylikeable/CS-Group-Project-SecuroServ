# SecuroServ — Network Intrusion Classification

CS101 group project (GIKI, Semester 1). The backend trains and evaluates a six-class XGBoost classifier through the C API. It also loads the selected model to generate predictions for the exploratory test flows.

## Requirements

System requirements are listed in `requirements.txt`. The C++ programs need a C++17 compiler, `pkg-config`, and the XGBoost C API development files (headers and shared library). This project was built and tested with XGBoost 3.0.4.

`xz-utils` provides the `xz` decompressor for `.xz` dataset archives. The programs themselves read CSV files; decompress an archived CSV before running them. Example, when this file is present:

```sh
xz -dk Data/unified_train.csv.xz
```

## Data contract

- Six class IDs: `0 BENIGN`, `1 DoS_DDoS`, `2 PortScan`, `3 BruteForce`, `4 WebAttack`, `5 Bot`.
- Model input is 65 numeric flow features in the order documented in `Data/unified_6class/feature_columns.txt`.
- Training and validation files are headerless; column 0 is the class label and columns 1–65 are features.
- The test feature file has a header and 65 feature columns. Test labels are in the separate `Data/test_labels.csv` file and are aligned by `Row_ID`.

## Build and run

The ML programs are in `ml/`; run these commands there. `pkg-config xgboost` must work before compiling.
(CMake also builds them as `ml_train` and `ml_test` with `-DSECUROSERV_BUILD_ML_TOOLS=ON`.)

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic model_loader.cpp -o model_loader $(pkg-config --cflags --libs xgboost)
./model_loader none 100 5 0.5 model.json Data/unified_train.csv Data/unified_val.csv

g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic model_test.cpp -o model_test $(pkg-config --cflags --libs xgboost)
./model_test model.json Data/test_features.csv Data/test_labels.csv
```

`model_loader` arguments are `weight_mode rounds max_depth alpha model_path [train.csv] [validation.csv]`. Weight modes are `none`, `sqrt`, `balanced`, and `power`; `alpha` is used by `power`. Training defaults to 100 rounds, depth 5 and no class weighting. It saves the checkpoint with the lowest validation multi-class log-loss to `model.json`. The C++ backend writes result files instead of printing report data with `cout`.

## Generated outputs

- `model.json` — best checkpoint selected by validation log-loss.
- `round_class_evaluations.json` — every round's train/validation metrics, confusion matrices, per-class TP/TN/FP/FN, support, and class weights.
- `test_predictions.json` — predicted class and six probabilities for each test flow; unlabeled actual classes are `null`.
- `test_metrics.json` — confusion matrix and summary metrics for rows with known labels.
- `test_predictions.csv` — spreadsheet-friendly predictions and probability columns.
- `prediction_config.json` and `round_class_eval_config.json` — prediction settings used by the programs.
- (The former review copy `model_loader_latest.cpp` is now `ml/model_loader.cpp` itself, 20 Dec 2026.)

## Results from the current 100-round run

The selected model was round 100 (600 trees). Class weights were all 1.0 (`weight_mode=none`).

| Split | Rows | Log-loss | Accuracy | Macro F1 | Weighted F1 |
|---|---:|---:|---:|---:|---:|
| Train | 1,607,867 | 0.004401593 | 0.999153537 | 0.987928855 | 0.999153488 |
| Validation | 404,345 | 0.004598611 | 0.999112144 | 0.986691527 | 0.999111969 |

The validation-minus-training log-loss gap was 0.000197018 and the training-minus-validation macro-F1 gap was 0.001237328. Per-round and per-class results are in `round_class_evaluations.json`.

The exploratory test files contain 580 rows: 174 injected records with labels and 406 captured rows without ground truth. This run predicted the 406 unlabeled rows as BENIGN and the 174 labeled rows as DoS_DDoS. On the 174 labeled rows, accuracy was 0.931034, macro F1 was 0.160714, weighted F1 was 0.897783, and log-loss was 0.624294. The injected examples are reused from project training data, so these test-file values are not an independent generalization score; the captured rows cannot be scored without ground truth.

## Source files

- `model_loader.cpp` — train and select the best validation checkpoint; write per-round evaluation JSON.
- `model_test.cpp` — load `model.json`; write test predictions, metrics and CSV.
- `MODEL_RESULTS.md` — detailed result tables and the test confusion matrix.
