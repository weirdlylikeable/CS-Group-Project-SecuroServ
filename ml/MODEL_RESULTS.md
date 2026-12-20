# SecuroServ model results

## Run details

- Model: XGBoost multiclass `multi:softprob`, six classes, 65 numeric input features.
- Training: 1,607,867 rows; validation: 404,345 rows.
- Training settings: 100 maximum boosting rounds, `max_depth=5`, `eta=0.1`, `lambda=2`, `gamma=1`, `min_child_weight=3`, `subsample=0.8`, `colsample_bytree=0.8`, `tree_method=hist`, `eval_metric=mlogloss`.
- Class weighting: mode `none`; each class weight was 1.0.
- Selected checkpoint: round 100, the lowest validation multi-class log-loss among the 100 evaluated rounds. The model is saved in `model.json` (600 class trees).

## Train and validation at selected round

| Split | Rows | Log-loss | Accuracy | Macro F1 | Weighted F1 |
|---|---:|---:|---:|---:|---:|
| Train | 1,607,867 | 0.004401593 | 0.999153537 | 0.987928855 | 0.999153488 |
| Validation | 404,345 | 0.004598611 | 0.999112144 | 0.986691527 | 0.999111969 |

Validation-minus-train log-loss gap: 0.000197018. Train-minus-validation macro-F1 gap: 0.001237328. These values are close on this split; they do not establish performance on a different capture.

### Validation per-class results

| Class | Support | Precision | Recall | F1 |
|---|---:|---:|---:|---:|
| BENIGN | 292,855 | 0.999495 | 0.999317 | 0.999406 |
| DoS_DDoS | 76,109 | 0.997559 | 0.998712 | 0.998135 |
| PortScan | 31,779 | 1.000000 | 0.999528 | 0.999764 |
| BruteForce | 2,767 | 1.000000 | 0.996747 | 0.998371 |
| WebAttack | 436 | 0.990499 | 0.956422 | 0.973162 |
| Bot | 399 | 0.947761 | 0.954887 | 0.951311 |

## Exploratory test-file run

`model_test.cpp` loaded `model.json` and predicted all 580 rows in `Data/test_features.csv`.

- 174 rows have injected labels; 406 captured rows are unlabeled.
- Predictions: 406 BENIGN, 174 DoS_DDoS, and 0 for each other class.
- On the 174 labeled rows only: accuracy 0.931034, macro F1 0.160714, weighted F1 0.897783, log-loss 0.624294.

The labeled rows are injected samples reused from the project training data; the 406 captured rows have no known ground truth. These test-file figures are not an independent generalization score. The result is highly imbalanced: all 174 labeled samples were predicted DoS_DDoS, including the 12 PortScan/BruteForce/WebAttack examples.

Test confusion matrix (rows = actual, columns = predicted; class order shown below):

| Actual \\ Predicted | BENIGN | DoS_DDoS | PortScan | BruteForce | WebAttack | Bot |
|---|---:|---:|---:|---:|---:|---:|
| BENIGN | 0 | 0 | 0 | 0 | 0 | 0 |
| DoS_DDoS | 0 | 162 | 0 | 0 | 0 | 0 |
| PortScan | 0 | 9 | 0 | 0 | 0 | 0 |
| BruteForce | 0 | 1 | 0 | 0 | 0 | 0 |
| WebAttack | 0 | 2 | 0 | 0 | 0 | 0 |
| Bot | 0 | 0 | 0 | 0 | 0 | 0 |

## Output files

- `model.json` — selected best validation checkpoint.
- `model_loader.cpp` — C++ XGBoost training/evaluation driver (built as `ml_train`; the former
  review copy `model_loader_latest.cpp` became this file on 20 Dec 2026).
- `model_100_rounds.json` — the saved model (the app has it built in).
- `round_class_evaluations.json` — every round's train/validation loss, accuracy, F1, confusion matrix, per-class TP/TN/FP/FN, support, and class weights.
- `test_predictions.json` — one prediction and six probabilities for each test flow; unlabeled actual classes are `null`.
- `test_metrics.json` — test-file summary and metrics over labeled rows only.
- `test_predictions.csv` — spreadsheet-friendly test predictions and probabilities.
- `prediction_config.json` and `round_class_eval_config.json` — XGBoost prediction settings used by the C++ programs.

Build/run from the project root with XGBoost C API installed:

```sh
g++ -std=c++17 -O2 model_loader.cpp -o model_loader $(pkg-config --cflags --libs xgboost)
./model_loader none 100 5 0.5 model.json Data/unified_train.csv Data/unified_val.csv
g++ -std=c++17 -O2 model_test.cpp -o model_test $(pkg-config --cflags --libs xgboost)
./model_test model.json Data/test_features.csv Data/test_labels.csv
```
