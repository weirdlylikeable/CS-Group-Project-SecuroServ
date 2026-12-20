#include "common/BatchPredictor.h"

#include <algorithm>
#include <thread>

BatchPredictor::BatchPredictor(const TreeModel& model, std::size_t batchSize)
    : m_model(model),
      m_batchSize(std::max<std::size_t>(1, batchSize)),
      m_maxRunning(std::max(1u, std::thread::hardware_concurrency()))
{
}

BatchPredictor::~BatchPredictor()
{
    while (!m_running.empty())   // never leave a thread running on freed memory
        waitOldest();
}

void BatchPredictor::add(const float* features)
{
    if (m_batches.empty() || m_batches.back()->done.valid()) {
        auto batch = std::make_unique<Batch>();
        batch->features.reserve(m_batchSize * std::size_t(m_model.featureCount));
        m_batches.push_back(std::move(batch));
    }
    Batch& b = *m_batches.back();
    b.features.insert(b.features.end(), features, features + m_model.featureCount);
    if (++b.count == m_batchSize)
        launch();
}

void BatchPredictor::launch()
{
    Batch* b = m_batches.back().get();
    if (b->done.valid() || b->count == 0)
        return;
    if (m_running.size() >= m_maxRunning)
        waitOldest();
    b->probabilities.resize(b->count * std::size_t(m_model.classCount));
    b->done = std::async(std::launch::async, [this, b] {
        m_model.predictMany(b->features.data(), b->count, b->probabilities.data());
    });
    m_running.push_back(b);
}

void BatchPredictor::waitOldest()
{
    Batch* b = m_running.front();
    m_running.pop_front();
    b->done.wait();
    std::vector<float>().swap(b->features);   // the inputs are not needed any more
}

std::vector<double> BatchPredictor::finish()
{
    if (!m_batches.empty())
        launch();   // the last, partly filled batch
    while (!m_running.empty())
        waitOldest();
    std::vector<double> all;
    for (const auto& b : m_batches)
        all.insert(all.end(), b->probabilities.begin(), b->probabilities.end());
    m_batches.clear();
    return all;
}
