#pragma once
// WebExport: links the desktop app's results to the project website. It writes web/real_data.js,
// which the website's pages load before data.js; when it is there, the pages show these real
// flows and the trained model's predictions instead of their made-up sample. (The website is
// plain HTML opened from disk, so it cannot run the C++ programs itself; a .js file written next
// to it is something it can load.) Delete real_data.js to go back to the sample.
//
// Big files are sampled so the pages stay fast: about maxFlows flows, evenly spread over each
// label, and every label keeps at least min(its flows, 100) so rare attacks still show.
#include "common/FlowRecord.h"
#include "common/Prediction.h"

#include <cstddef>
#include <string>
#include <vector>

struct WebExportResult {
    std::size_t written = 0;   // flows in the file
    std::size_t skipped = 0;   // flows left out because their protocol is not TCP, UDP or ICMP
    std::string error;         // empty when the file was written
};

// flows must have been through prepareFlows() (labelClass, minute); predictions[i] is for flows[i].
WebExportResult writeWebData(const std::string& path, const std::vector<FlowRecord>& flows,
                             const std::vector<Prediction>& predictions, const std::string& sourceName,
                             std::size_t maxFlows = 20000);
