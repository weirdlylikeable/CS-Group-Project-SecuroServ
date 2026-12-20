#pragma once
// FlowFilter: which flows the dashboard, graph and table should show.
// Set by clicking charts on the dashboard or the protocol menu above the graph.
// Plain C++ (no Qt) so it can be unit-tested.
//
// It reads FlowRecord::minute and FlowRecord::labelClass, so call prepareFlows() once
// after loading the flows (the graph and dashboard also use the endpoint numbers it fills).

#include "common/FlowRecord.h"
#include "common/Prediction.h"

#include <string>
#include <vector>

// Minutes since midnight from a flow timestamp, or -1 if there is no time in it.
// Accepts the formats seen in CIC-IDS2017 files and our demo data, for example
// "05/07/2017 09:47:12", "5/7/2017 9:47" and "7/5/2017 3:12:05 PM".
int minuteOfDay(const std::string& timestamp);

// "09:47" for 587.
std::string clockText(int minuteOfDay);

// Fill FlowRecord::minute, labelClass, sourceNode and destinationNode for every flow.
// Returns how many different endpoints (IP addresses) there are.
std::size_t prepareFlows(std::vector<FlowRecord>& flows);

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

    // The four parts, separately: the dashboard draws each chart with its own part left out,
    // so its other bars stay visible and the selected one is highlighted ("cross-filtering").
    bool timeOk(const FlowRecord& f) const { return !hasTime() || (f.minute >= fromMinute && f.minute < toMinute); }
    bool predictedOk(const Prediction& p) const
    {
        return predictedClass == kAny || (predictedClass == kAnyAttack ? p.isAttack() : p.predictedClass == predictedClass);
    }
    bool labelOk(const FlowRecord& f) const { return actualClass == kAny || f.labelClass == actualClass; }
    bool protocolOk(const FlowRecord& f) const { return protocol == kAny || f.protocol == protocol; }
    bool matches(const FlowRecord& f, const Prediction& p) const
    {
        return timeOk(f) && predictedOk(p) && labelOk(f) && protocolOk(f);
    }

    // Short text for the filter bar, e.g. "Predicted: DoS Hulk · TCP · 10:40–11:00".
    std::string describe() const;

    FlowFilter withoutTime() const { FlowFilter f = *this; f.fromMinute = f.toMinute = kAny; return f; }
};
