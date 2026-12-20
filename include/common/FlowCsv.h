#pragma once
// FlowCsv: reads a CIC-IDS2017 flow CSV (the GeneratedLabelledFlows / TrafficLabelling files,
// e.g. Wednesday-workingHours.pcap_ISCX.csv) into FlowRecords, and hands over each row's model
// inputs so the app can predict while it reads (no second copy of the 65 values per flow).
//
// Columns are found by name (spaces around names are ignored; for a repeated name the first one
// counts). Needed: Source IP, Destination IP and every model input column. Optional: Destination
// Port, Timestamp, Label. NaN, Infinity and empty values are "missing" (NaN) for the model.
#include "common/FlowRecord.h"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

struct FlowCsvResult {
    std::vector<FlowRecord> flows;
    std::size_t skippedRows = 0;   // wrong number of values, or no IP address (blank rows)
    std::string error;             // empty when the file was read
};

// onFeatures: called once per kept flow, in order, with featureNames.size() values.
// progress (optional): called after each block with the share of the file read (0..1);
// return false from it to stop reading.
FlowCsvResult readFlowCsv(const std::string& path, const std::vector<std::string>& featureNames,
                          const std::function<void(const float* features)>& onFeatures,
                          const std::function<bool(double)>& progress = {});
