// Unit test for Confusion (Metrics.h) with a small matrix worked out by hand.
// Plain C++ with no test framework: each CHECK prints the failing line and the test exits 1.

#include "common/Metrics.h"

#include <cmath>
#include <cstdio>

static int failures = 0;
#define CHECK(cond)                                                                \
    do {                                                                           \
        if (!(cond)) {                                                             \
            std::printf("FAILED line %d: %s\n", __LINE__, #cond);                  \
            ++failures;                                                            \
        }                                                                          \
    } while (0)

static bool near(double a, double b) { return std::fabs(a - b) < 0.0005; }

static void addMany(Confusion& c, int actual, int predicted, int times)
{
    for (int i = 0; i < times; ++i)
        c.add(actual, predicted);
}

int main()
{
    // Rows = label, columns = prediction (classes 0, 1, 2 only):
    //            pred0 pred1 pred2
    //   label 0:   8     2     0     (2 false alarms)
    //   label 1:   1     6     3     (1 missed, 3 given the wrong attack type)
    //   label 2:   0     0     4
    Confusion c;
    addMany(c, 0, 0, 8);
    addMany(c, 0, 1, 2);
    addMany(c, 1, 0, 1);
    addMany(c, 1, 1, 6);
    addMany(c, 1, 2, 3);
    addMany(c, 2, 2, 4);

    CHECK(c.total == 24);
    CHECK(c.correct() == 18);
    CHECK(near(c.accuracy(), 0.75));

    CHECK(c.support(1) == 10);
    CHECK(c.predictedCount(1) == 8);
    CHECK(near(c.recall(1), 0.6));
    CHECK(near(c.precision(1), 0.75));
    CHECK(near(c.f1(1), 0.6667));
    CHECK(near(c.recall(2), 1.0));
    CHECK(near(c.precision(2), 4.0 / 7.0));
    CHECK(near(c.macroF1(), 0.7454));   // mean of F1 for classes 0, 1, 2

    CHECK(c.falseAlarms() == 2);
    CHECK(c.missedAttacks() == 1);
    CHECK(c.wrongAttackType() == 3);
    CHECK(c.attacksCaught() == 13);      // 6 + 3 + 4

    // Labels or predictions the model does not know are counted separately, not in the scores.
    c.add(-1, 0);
    c.add(0, 9);
    CHECK(c.unknownLabel == 2);
    CHECK(c.total == 24);

    // A class with no flows scores 0 instead of dividing by zero.
    CHECK(near(c.recall(5), 0.0));
    CHECK(near(c.precision(5), 0.0));
    CHECK(near(c.f1(5), 0.0));
    Confusion empty;
    CHECK(near(empty.accuracy(), 0.0));
    CHECK(near(empty.macroF1(), 0.0));

    if (failures == 0)
        std::printf("All metrics tests passed.\n");
    return failures == 0 ? 0 : 1;
}
