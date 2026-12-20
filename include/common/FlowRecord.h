#pragma once
// FlowRecord: one row of the network-flow CSV.
// Agreed contract from docs/architecture.md. The data team fills these in
// (CsvReader / DataValidator); the GUI only reads them.

#include <cstddef>
#include <cstdint>
#include <string>

struct FlowRecord {
    std::size_t id{};                 // Stable row identifier within loaded file
    std::string sourceIP;
    std::string destinationIP;
    int sourcePort{};
    int destinationPort{};
    int protocol{};                   // IANA number: 6 = TCP, 17 = UDP, 1 = ICMP, 0 = other
    std::string timestamp;            // e.g. "05/07/2017 09:47:12" 

    double duration{};                // CIC-IDS2017 "Flow Duration" (microseconds)
    double totalFwdPackets{};
    double totalBackwardPackets{};
    double flowBytesPerSecond{};
    double flowPacketsPerSecond{};

    std::string originalLabel;        // Ground truth from the dataset, e.g. "BENIGN"

    // Worked out once by prepareFlows() (FlowFilter.h) when data is loaded, so filters and
    // charts don't re-read the text of every flow on every click.
    int minute = -1;                  // minutes since midnight from timestamp; -1 if none
    int labelClass = -1;              // model class of originalLabel; -1 if the model lacks it
    std::uint32_t sourceNode = 0;     // endpoint numbers: equal IPs get equal numbers, so the
    std::uint32_t destinationNode = 0;//   graph and dashboard count endpoints without comparing text
};

// Readable protocol name for tables, the graph and the details panel.
// CIC-IDS2017 uses 6 (TCP), 17 (UDP) and 0 (flows the capture tool could not classify).
inline std::string protocolName(int protocol)
{
    switch (protocol) {
    case 0:  return "Other (0)";
    case 1:  return "ICMP";
    case 6:  return "TCP";
    case 17: return "UDP";
    default: return "Protocol " + std::to_string(protocol);
    }
}
