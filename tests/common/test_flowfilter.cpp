// Unit tests for the attack class list, timestamp parsing and FlowFilter.
// Plain C++ with no test framework: each CHECK prints the failing line and the test exits 1.

#include "common/AttackClasses.h"
#include "common/FlowFilter.h"

#include <cstdio>

static int failures = 0;
#define CHECK(cond)                                                                \
    do {                                                                           \
        if (!(cond)) {                                                             \
            std::printf("FAILED line %d: %s\n", __LINE__, #cond);                  \
            ++failures;                                                            \
        }                                                                          \
    } while (0)

static FlowRecord flow(const char* label, int protocol, const char* time)
{
    std::vector<FlowRecord> one(1);
    one[0].originalLabel = label;
    one[0].protocol = protocol;
    one[0].timestamp = time;
    prepareFlows(one);   // fills minute and labelClass, as MainWindow does on load
    return one[0];
}

static Prediction predict(int cls)
{
    Prediction p;
    p.probabilities.fill(0.02);
    p.probabilities[std::size_t(cls)] = 0.9;
    p.pickClass();
    return p;
}

int main()
{
    // ---- Class list ------------------------------------------------------
    CHECK(attack::kClassCount == 6);
    CHECK(attack::className(0) == "BENIGN");
    CHECK(attack::className(1) == "DoS_DDoS");
    CHECK(attack::className(5) == "Bot");
    CHECK(attack::className(9) == "Class 9");
    // Original CIC-IDS2017 labels are grouped into the model's six classes
    CHECK(attack::classIndex("DoS_DDoS") == 1);
    CHECK(attack::classIndex("DoS Hulk") == 1);
    CHECK(attack::classIndex("  dos slowhttptest ") == 1);
    CHECK(attack::classIndex("Heartbleed") == 1);
    CHECK(attack::classIndex("PortScan") == 2);
    CHECK(attack::classIndex("SSH-Patator") == 3);
    CHECK(attack::classIndex("Web Attack \x96 XSS") == 4);   // the dataset's odd dash
    CHECK(attack::classIndex("Web Attack - Sql Injection") == 4);
    CHECK(attack::classIndex("Bot") == 5);
    CHECK(attack::classIndex("Infiltration") == -1);
    CHECK(attack::classIndex("") == -1);

    // ---- Prediction ------------------------------------------------------
    Prediction p = predict(3);
    CHECK(p.predictedClass == 3);
    CHECK(p.isAttack());
    CHECK(p.confidence() > 0.89);
    CHECK(!predict(0).isAttack());

    // ---- Timestamps ------------------------------------------------------
    CHECK(minuteOfDay("05/07/2017 09:47:12") == 9 * 60 + 47);
    CHECK(minuteOfDay("5/7/2017 9:47") == 9 * 60 + 47);
    CHECK(minuteOfDay("7/5/2017 3:12:05 PM") == 15 * 60 + 12);
    CHECK(minuteOfDay("7/5/2017 12:05 AM") == 5);
    CHECK(minuteOfDay("no time here") == -1);
    CHECK(minuteOfDay("05/07/2017 25:00") == -1);
    CHECK(clockText(587) == "09:47");

    // ---- FlowFilter ------------------------------------------------------
    const FlowRecord hulk = flow("DoS Hulk", 6, "05/07/2017 10:45:00");
    const FlowRecord dns = flow("BENIGN", 17, "05/07/2017 10:45:00");

    FlowFilter all;
    CHECK(!all.isActive());
    CHECK(all.matches(hulk, predict(1)));
    CHECK(all.describe().empty());

    FlowFilter attacks;
    attacks.predictedClass = FlowFilter::kAnyAttack;
    CHECK(attacks.matches(hulk, predict(1)));
    CHECK(!attacks.matches(dns, predict(0)));

    FlowFilter udp;
    udp.protocol = 17;
    CHECK(udp.matches(dns, predict(0)));
    CHECK(!udp.matches(hulk, predict(1)));

    FlowFilter window;
    window.fromMinute = 10 * 60 + 40;
    window.toMinute = 11 * 60;
    CHECK(window.matches(hulk, predict(1)));
    window.toMinute = 10 * 60 + 45;   // end is exclusive
    CHECK(!window.matches(hulk, predict(1)));
    CHECK(!window.withoutTime().hasTime());

    FlowFilter cell;   // confusion-matrix cell: labelled DoS (Hulk), predicted PortScan
    cell.actualClass = 1;
    cell.predictedClass = 2;
    CHECK(cell.matches(hulk, predict(2)));
    CHECK(!cell.matches(hulk, predict(1)));
    CHECK(!cell.labelOk(dns));                 // the parts the dashboard checks separately
    CHECK(cell.predictedOk(predict(2)) && !cell.predictedOk(predict(0)));
    CHECK(cell.timeOk(dns) && cell.protocolOk(dns));
    CHECK(hulk.minute == 10 * 60 + 45 && hulk.labelClass == 1 && dns.labelClass == 0);

    FlowFilter combo;
    combo.predictedClass = 1;
    combo.protocol = 6;
    combo.fromMinute = 10 * 60 + 40;
    combo.toMinute = 11 * 60;
    CHECK(combo.describe() == "Predicted: DoS_DDoS \u00b7 TCP \u00b7 10:40\u201311:00");

    if (failures == 0)
        std::printf("All flow filter tests passed.\n");
    return failures == 0 ? 0 : 1;
}
