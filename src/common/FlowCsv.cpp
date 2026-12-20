#include "common/FlowCsv.h"

#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string_view>

namespace {

std::string_view trim(std::string_view v)
{
    while (!v.empty() && (v.front() == ' ' || v.front() == '\t' || v.front() == '\r'))
        v.remove_prefix(1);
    while (!v.empty() && (v.back() == ' ' || v.back() == '\t' || v.back() == '\r'))
        v.remove_suffix(1);
    return v;
}

void splitLine(std::string_view line, std::vector<std::string_view>& values)
{
    values.clear();
    std::size_t start = 0;
    for (std::size_t i = 0; i < line.size(); ++i)
        if (line[i] == ',') {
            values.push_back(line.substr(start, i - start));
            start = i + 1;
        }
    values.push_back(line.substr(start));
}

// A number, or NaN for empty, "NaN", "Infinity" and anything that is not a number.
float toFloat(std::string_view v)
{
    v = trim(v);
    if (!v.empty() && v.front() == '+')
        v.remove_prefix(1);
    double x = 0;
    const auto [end, ec] = std::from_chars(v.data(), v.data() + v.size(), x);
    if (v.empty() || ec != std::errc() || end != v.data() + v.size() || !std::isfinite(x))
        return std::numeric_limits<float>::quiet_NaN();
    return float(x);
}

double toNumber(std::string_view v)   // for the display fields: missing shows as 0
{
    const float x = toFloat(v);
    return std::isnan(x) ? 0.0 : double(x);
}

} // namespace

FlowCsvResult readFlowCsv(const std::string& path, const std::vector<std::string>& featureNames,
                          const std::function<void(const float*)>& onFeatures,
                          const std::function<bool(double)>& progress)
{
    FlowCsvResult result;
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (!file) {
        result.error = "Cannot open " + path;
        return result;
    }
    std::fseek(file, 0, SEEK_END);
    const double fileSize = double(std::ftell(file));
    std::fseek(file, 0, SEEK_SET);

    // Column positions, found from the header.
    bool haveHeader = false;
    std::size_t columnCount = 0;
    int srcIp = -1, dstIp = -1, srcPort = -1, dstPort = -1, proto = -1, time = -1, label = -1;
    int duration = -1, fwd = -1, back = -1, bytesPerSec = -1, packetsPerSec = -1;
    std::vector<int> featureColumns;
    std::vector<float> features(featureNames.size());
    std::vector<std::string_view> values;

    auto handleLine = [&](std::string_view line) {
        if (!result.error.empty() || trim(line).empty())
            return;
        splitLine(line, values);
        if (!haveHeader) {
            haveHeader = true;
            columnCount = values.size();
            auto find = [&](const std::string& name) {
                for (std::size_t i = 0; i < values.size(); ++i)
                    if (trim(values[i]) == name)
                        return int(i);
                return -1;
            };
            srcIp = find("Source IP");
            dstIp = find("Destination IP");
            srcPort = find("Source Port");
            dstPort = find("Destination Port");
            proto = find("Protocol");
            time = find("Timestamp");
            label = find("Label");
            duration = find("Flow Duration");
            fwd = find("Total Fwd Packets");
            back = find("Total Backward Packets");
            bytesPerSec = find("Flow Bytes/s");
            packetsPerSec = find("Flow Packets/s");
            std::string missing;
            if (srcIp < 0) missing += "\n  Source IP";
            if (dstIp < 0) missing += "\n  Destination IP";
            for (const std::string& name : featureNames) {
                featureColumns.push_back(find(name));
                if (featureColumns.back() < 0)
                    missing += "\n  " + name;
            }
            if (!missing.empty())
                result.error = "This file is missing columns the app needs:" + missing +
                               "\n\nOpen a CIC-IDS2017 file from GeneratedLabelledFlows/TrafficLabelling "
                               "(the MachineLearningCVE files have no IP address columns).";
            return;
        }
        if (values.size() != columnCount || trim(values[std::size_t(srcIp)]).empty()) {
            result.skippedRows++;
            return;
        }
        auto text = [&](int col) { return col < 0 ? std::string() : std::string(trim(values[std::size_t(col)])); };
        auto number = [&](int col) { return col < 0 ? 0.0 : toNumber(values[std::size_t(col)]); };

        FlowRecord f;
        f.id = result.flows.size();
        f.sourceIP = text(srcIp);
        f.destinationIP = text(dstIp);
        f.sourcePort = int(number(srcPort));
        f.destinationPort = int(number(dstPort));
        f.protocol = int(number(proto));
        f.timestamp = text(time);
        f.duration = number(duration);
        f.totalFwdPackets = number(fwd);
        f.totalBackwardPackets = number(back);
        f.flowBytesPerSecond = number(bytesPerSec);
        f.flowPacketsPerSecond = number(packetsPerSec);
        f.originalLabel = text(label);
        for (char& c : f.originalLabel)   // the dataset's "Web Attack – XSS" dash is byte 0x96
            if (static_cast<unsigned char>(c) == 0x96)
                c = '-';
        result.flows.push_back(std::move(f));

        for (std::size_t i = 0; i < featureColumns.size(); ++i)
            features[i] = toFloat(values[std::size_t(featureColumns[i])]);
        if (onFeatures)
            onFeatures(features.data());
    };

    // Read 1 MB blocks; a line cut off at the end of a block is moved to the front ("leftover").
    const std::size_t kBlock = 1 << 20;
    std::vector<char> block(kBlock);
    std::size_t leftover = 0;
    double done = 0;
    while (result.error.empty()) {
        if (block.size() < leftover + kBlock)
            block.resize(leftover + kBlock);
        const std::size_t got = std::fread(block.data() + leftover, 1, kBlock, file);
        const std::size_t filled = leftover + got;
        std::size_t start = 0;
        while (const void* nl = std::memchr(block.data() + start, '\n', filled - start)) {
            const std::size_t end = std::size_t(static_cast<const char*>(nl) - block.data());
            handleLine(std::string_view(block.data() + start, end - start));
            start = end + 1;
        }
        leftover = filled - start;
        if (leftover > 0)
            std::memmove(block.data(), block.data() + start, leftover);
        done += double(got);
        if (got == 0) {
            if (leftover > 0)
                handleLine(std::string_view(block.data(), leftover));   // last line without '\n'
            break;
        }
        if (progress && fileSize > 0 && !progress(done / fileSize))
            result.error = "Cancelled";
    }
    std::fclose(file);
    if (result.error.empty() && !haveHeader)
        result.error = "The file is empty: " + path;
    return result;
}
