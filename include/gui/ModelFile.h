#pragma once
// ModelFile: reads an XGBoost model saved as JSON (XGBoosterSaveModel; the team's model is
// ml/model_100_rounds.json, built into the app as the resource ":/model.json") into a TreeModel
// the app can run, plus a ModelInfo for the model overview panel.
#include "common/ModelInfo.h"
#include "common/TreeModel.h"

#include <QString>

bool loadModelFile(const QString& path, TreeModel& model, ModelInfo& info, QString& error);
