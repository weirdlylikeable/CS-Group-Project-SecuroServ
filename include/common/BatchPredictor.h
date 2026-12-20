#pragma once
// BatchPredictor: runs the model on flows while the CSV is still being read. Inputs are
// collected in batches of a few thousand flows; each full batch is predicted on its own thread,
// so the file reading and the predicting happen at the same time and use every processor core.
//
//   BatchPredictor predictor(model);
//   readFlowCsv(path, model.featureNames, [&](const float* x) { predictor.add(x); });
//   std::vector<double> probabilities = predictor.finish();   // classCount values per flow
#include "common/TreeModel.h"

#include <cstddef>
#include <deque>
#include <future>
#include <memory>
#include <vector>

class BatchPredictor {
public:
    explicit BatchPredictor(const TreeModel& model, std::size_t batchSize = 4096);
    ~BatchPredictor();

    void add(const float* features);     // one flow's featureCount inputs, in file order
    std::vector<double> finish();        // waits; classCount probabilities per flow, in order

private:
    struct Batch {
        std::vector<float> features;
        std::vector<double> probabilities;
        std::size_t count = 0;
        std::future<void> done;
    };
    void launch();       // start predicting the current batch
    void waitOldest();   // wait for the oldest running batch

    const TreeModel& m_model;
    std::size_t m_batchSize;
    std::size_t m_maxRunning;
    std::vector<std::unique_ptr<Batch>> m_batches;
    std::deque<Batch*> m_running;
};
