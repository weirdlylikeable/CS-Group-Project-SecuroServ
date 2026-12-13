#pragma once
// FlowRecord: one row of the network-flow CSV.
// Agreed contract from docs/architecture.md. The data team fills these in
// (CsvReader / DataValidator); the GUI only reads them.

#include <cstddef>
#include <string>

struct FlowRecord {
    std::size_t id{};                 // Stable row identifier within loaded file
    std::string sourceIP;
    std::string destinationIP;
    int sourcePort{};
    int destinationPort{};
    int protocol{};                   // IANA number: 6 = TCP, 17 = UDP, 1 = ICMP
    std::string timestamp;

    double duration{};                // CIC-IDS2017 "Flow Duration" (microseconds)
    double totalFwdPackets{};
    double totalBackwardPackets{};
    double flowBytesPerSecond{};
    double flowPacketsPerSecond{};

    std::string originalLabel;        // Ground truth from the dataset, e.g. "BENIGN"
};

// Readable protocol name for tables and the details panel.
inline std::string protocolName(int protocol)
{
    switch (protocol) {
    case 1:  return "ICMP";
    case 6:  return "TCP";
    case 17: return "UDP";
    default: return std::to_string(protocol);
    }
}
