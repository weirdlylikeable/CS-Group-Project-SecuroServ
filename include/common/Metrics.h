#pragma once
// Confusion: compares the model's predicted class with the dataset's label, flow by flow,
// and works out the usual multi-class scores. Plain C++ so it can be unit-tested.
// Flows whose label is not one of the model's classes are counted in unknownLabel and skipped.

#include "common/AttackClasses.h"

#include <array>
#include <cstddef>

struct Confusion {
    using Row = std::array<std::size_t, attack::kClassCount>;
    std::array<Row, attack::kClassCount> cells{};   // cells[actual][predicted]
    std::size_t total = 0;                          // flows counted in cells
    std::size_t unknownLabel = 0;                   // flows whose label the model does not know

    void add(int actual, int predicted)
    {
        if (actual < 0 || actual >= attack::kClassCount || predicted < 0 || predicted >= attack::kClassCount) {
            ++unknownLabel;
            return;
        }
        ++cells[std::size_t(actual)][std::size_t(predicted)];
        ++total;
    }

    std::size_t support(int actual) const          // flows labelled with this class
    {
        std::size_t n = 0;
        for (std::size_t v : cells[std::size_t(actual)]) n += v;
        return n;
    }
    std::size_t predictedCount(int predicted) const
    {
        std::size_t n = 0;
        for (const Row& r : cells) n += r[std::size_t(predicted)];
        return n;
    }
    std::size_t correct() const
    {
        std::size_t n = 0;
        for (int c = 0; c < attack::kClassCount; ++c) n += cells[std::size_t(c)][std::size_t(c)];
        return n;
    }

    double accuracy() const { return total ? double(correct()) / double(total) : 0.0; }
    double recall(int c) const       // of the flows labelled c, how many were predicted c
    {
        const std::size_t s = support(c);
        return s ? double(cells[std::size_t(c)][std::size_t(c)]) / double(s) : 0.0;
    }
    double precision(int c) const    // of the flows predicted c, how many really were c
    {
        const std::size_t p = predictedCount(c);
        return p ? double(cells[std::size_t(c)][std::size_t(c)]) / double(p) : 0.0;
    }
    double f1(int c) const
    {
        const double p = precision(c), r = recall(c);
        return (p + r) > 0 ? 2 * p * r / (p + r) : 0.0;
    }
    double macroF1() const           // average F1 over the classes present in the labels
    {
        double sum = 0;
        int n = 0;
        for (int c = 0; c < attack::kClassCount; ++c)
            if (support(c) > 0) { sum += f1(c); ++n; }
        return n ? sum / n : 0.0;
    }

    // Benign flows predicted as any attack.
    std::size_t falseAlarms() const { return support(attack::kBenign) - cells[0][0]; }
    // Attack flows predicted BENIGN.
    std::size_t missedAttacks() const
    {
        std::size_t n = 0;
        for (int c = 1; c < attack::kClassCount; ++c) n += cells[std::size_t(c)][0];
        return n;
    }
    // Attack flows predicted as a different attack (caught, but named wrongly).
    std::size_t wrongAttackType() const
    {
        std::size_t n = 0;
        for (int a = 1; a < attack::kClassCount; ++a)
            for (int p = 1; p < attack::kClassCount; ++p)
                if (a != p) n += cells[std::size_t(a)][std::size_t(p)];
        return n;
    }
    // Attack flows predicted as some attack (any type).
    std::size_t attacksCaught() const
    {
        std::size_t n = 0;
        for (int a = 1; a < attack::kClassCount; ++a)
            for (int p = 1; p < attack::kClassCount; ++p)
                n += cells[std::size_t(a)][std::size_t(p)];
        return n;
    }
};
