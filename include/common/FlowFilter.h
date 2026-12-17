#pragma once
// FlowFilter: which flows the dashboard, graph and table should show.
// Set by clicking charts on the dashboard or the protocol menu above the graph.
// Plain C++ (no Qt) so it can be unit-tested.

#include "common/FlowRecord.h"
#include "common/Prediction.h"

#include <string>

// Minutes since midnight from a flow timestamp, or -1 if there is no time in it.
// Accepts the formats seen in CIC-IDS2017 files and our demo data, for example
// "05/07/2017 09:47:12", "5/7/2017 9:47" and "7/5/2017 3:12:05 PM".
int minuteOfDay(const std::string& timestamp);

// "09:47" for 587.
std::string clockText(int minuteOfDay);

struct FlowFilter {
    static constexpr int kAny = -1;
    static constexpr int kAnyAttack = -2;   // predictedClass only: any class except BENIGN

    int predictedClass = kAny;   // model's class, kAny, or kAnyAttack
    int actualClass = kAny;      // class of the dataset label (labels the model lacks never match)
    int protocol = kAny;         // IANA number
    int fromMinute = kAny;       // time window, minutes since midnight: [fromMinute, toMinute)
    int toMinute = kAny;

    bool isActive() const;
    bool hasTime() const { return fromMinute >= 0 && toMinute > fromMinute; }
    bool matches(const FlowRecord& flow, const Prediction& prediction) const;

    // Short text for the filter bar, e.g. "Predicted DoS Hulk · TCP · 10:40–11:00".
    std::string describe() const;

    // The same filter with one part cleared. A chart is drawn with its own part cleared,
    // so its other bars stay visible and the selected one is highlighted.
    FlowFilter withoutPredicted() const { FlowFilter f = *this; f.predictedClass = kAny; return f; }
    FlowFilter withoutActual() const { FlowFilter f = *this; f.actualClass = kAny; return f; }
    FlowFilter withoutClasses() const { FlowFilter f = *this; f.predictedClass = f.actualClass = kAny; return f; }
    FlowFilter withoutProtocol() const { FlowFilter f = *this; f.protocol = kAny; return f; }
    FlowFilter withoutTime() const { FlowFilter f = *this; f.fromMinute = f.toMinute = kAny; return f; }
};
