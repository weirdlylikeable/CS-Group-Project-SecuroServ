#include "common/WebExport.h"

#include "common/AttackClasses.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

namespace {

// Text as a JavaScript string literal.
std::string quote(const std::string& s)
{
    std::string out = "\"";
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += char(c);
        } else if (c < 0x20 || c == '<') {   // control characters, and "<" so "</script>" can't appear
            char buf[8];
            std::snprintf(buf, sizeof buf, "\\u%04x", c);
            out += buf;
        } else {
            out += char(c);
        }
    }
    return out + "\"";
}

std::string number(double x, int decimals)
{
    if (!std::isfinite(x))
        x = 0;
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.*f", decimals, x);
    return buf;
}

// The label the website uses: the model class ("DoS_DDoS") when the file's label has one,
// otherwise the file's own label ("Infiltration"), or "Unlabelled".
std::string webLabel(const FlowRecord& f)
{
    if (f.labelClass >= 0)
        return attack::className(f.labelClass);
    return f.originalLabel.empty() ? "Unlabelled" : f.originalLabel;
}

// Day of the CIC-IDS2017 capture week (0 = Monday 3 July 2017 ... 4 = Friday 7 July), from
// "d/m/yyyy ..." timestamps; 0 for anything else.
int captureDay(const std::string& timestamp)
{
    int d = 0, m = 0, y = 0;
    if (std::sscanf(timestamp.c_str(), "%d/%d/%d", &d, &m, &y) == 3 && m == 7 && y == 2017 && d >= 3 && d <= 7)
        return d - 3;
    return 0;
}

const char* webProtocol(int p)
{
    return p == 6 ? "TCP" : p == 17 ? "UDP" : p == 1 ? "ICMP" : nullptr;
}

} // namespace

WebExportResult writeWebData(const std::string& path, const std::vector<FlowRecord>& flows,
                             const std::vector<Prediction>& predictions, const std::string& sourceName,
                             std::size_t maxFlows)
{
    WebExportResult result;
    const std::size_t n = std::min(flows.size(), predictions.size());
    if (n == 0) {
        result.error = "There are no flows to export.";
        return result;
    }

    // How many flows of each label to keep (see WebExport.h), and accuracy over all flows.
    std::map<std::string, std::size_t> perLabel;
    std::size_t scored = 0, right = 0;
    for (std::size_t i = 0; i < n; ++i) {
        perLabel[webLabel(flows[i])]++;
        if (flows[i].labelClass >= 0) {
            ++scored;
            if (predictions[i].predictedClass == flows[i].labelClass)
                ++right;
        }
    }
    std::map<std::string, std::size_t> keep;
    for (const auto& [label, count] : perLabel) {
        const double share = double(count) / double(n) * double(maxFlows);
        keep[label] = std::min(count, std::max<std::size_t>(std::size_t(std::llround(share)),
                                                           std::min<std::size_t>(count, 100)));
    }

    std::string text;   // the flow rows (about 4 MB for 20,000 flows)
    text.reserve(maxFlows * 200);
    std::map<std::string, std::size_t> seen;
    bool first = true;
    for (std::size_t i = 0; i < n; ++i) {
        const FlowRecord& f = flows[i];
        const Prediction& p = predictions[i];
        const std::string label = webLabel(f);
        // Keep flow number k of this label when it is one of keep[label] evenly spaced picks.
        const std::size_t k = seen[label]++, total = perLabel[label], want = keep[label];
        if ((k * want) / total == ((k + 1) * want) / total)
            continue;
        const char* proto = webProtocol(f.protocol);
        if (!proto) {
            ++result.skipped;
            continue;
        }
        // The three most likely classes, highest first.
        std::vector<int> order(attack::kClassCount);
        for (int c = 0; c < attack::kClassCount; ++c)
            order[std::size_t(c)] = c;
        std::sort(order.begin(), order.end(), [&p](int a, int b) {
            return p.probabilities[std::size_t(a)] > p.probabilities[std::size_t(b)];
        });
        const double bytes = f.flowBytesPerSecond * f.duration / 1e6;   // Flow Duration is in microseconds
        std::string row = first ? "\n[" : ",\n[";
        first = false;
        row += std::to_string(captureDay(f.timestamp)) + "," + number(std::max(0, f.minute), 0) + "," +
               quote(f.sourceIP) + "," + quote(f.destinationIP) + "," + std::to_string(f.sourcePort) + "," +
               std::to_string(f.destinationPort) + "," + quote(proto) + "," +
               number(f.totalFwdPackets, 0) + "," + number(f.totalBackwardPackets, 0) + "," +
               number(bytes, 0) + "," + number(f.duration / 1000.0, 0) + "," + quote(label) + "," +
               quote(attack::className(p.predictedClass)) + "," + number(p.confidence(), 3) + "," +
               number(1.0 - p.probabilities[attack::kBenign], 3);
        for (int r = 0; r < 3; ++r) {
            const int c = order[std::size_t(r)];
            row += "," + quote(attack::className(c)) + "," + number(p.probabilities[std::size_t(c)], 3);
        }
        row += "," + quote(f.originalLabel) + "]";
        text += row;
        ++result.written;
    }

    std::string head = "/* Written by the SecuroServ desktop app (File > Export results for the website).\n"
                       "   Delete this file to go back to the website's made-up sample data. */\n"
                       "window.SS_REAL = {\n  source: " + quote(sourceName) +
                       ",\n  totalFlows: " + std::to_string(n) +
                       ",\n  scoredFlows: " + std::to_string(scored) +
                       ",\n  accuracy: " + number(scored ? double(right) / double(scored) : 0, 5) +
                       ",\n  model: \"XGBoost, 100 rounds, depth 5, six classes (ml/model_100_rounds.json)\"" +
                       ",\n  columns: [\"day\",\"t\",\"src\",\"dst\",\"sport\",\"dport\",\"proto\",\"fwd\",\"bwd\",\"bytes\",\"dur\","
                       "\"label\",\"predLabel\",\"conf\",\"score\",\"c1\",\"p1\",\"c2\",\"p2\",\"c3\",\"p3\",\"orig\"]" +
                       ",\n  flows: [";
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (!file) {
        result.error = "Cannot write " + path;
        return result;
    }
    std::fwrite(head.data(), 1, head.size(), file);
    std::fwrite(text.data(), 1, text.size(), file);
    const std::string tail = "\n]};\n";
    std::fwrite(tail.data(), 1, tail.size(), file);
    if (std::fclose(file) != 0)
        result.error = "Writing " + path + " failed";
    return result;
}
