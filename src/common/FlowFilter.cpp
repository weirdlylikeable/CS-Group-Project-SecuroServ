#include "common/FlowFilter.h"

#include <cctype>
#include <cstdio>
#include <string_view>
#include <unordered_map>
#include <vector>

int minuteOfDay(const std::string& timestamp)
{
    // Look at the words one by one (no copies): the first word with a ':' is the time,
    // and an AM/PM word after it turns it into 24-hour time.
    const std::string_view text(timestamp);
    std::string_view timePart, ampm;
    std::size_t pos = 0;
    while (pos < text.size()) {
        while (pos < text.size() && std::isspace(static_cast<unsigned char>(text[pos])))
            ++pos;
        const std::size_t start = pos;
        while (pos < text.size() && !std::isspace(static_cast<unsigned char>(text[pos])))
            ++pos;
        const std::string_view token = text.substr(start, pos - start);
        if (token.empty())
            break;
        if (timePart.empty() && token.find(':') != std::string_view::npos)
            timePart = token;
        else if (!timePart.empty() && (token == "AM" || token == "PM" || token == "am" || token == "pm"))
            ampm = token;
    }
    if (timePart.empty())
        return -1;

    int h = -1, m = -1;
    std::size_t i = 0;
    auto readNumber = [&](int& out) {
        if (i >= timePart.size() || !std::isdigit(static_cast<unsigned char>(timePart[i])))
            return false;
        out = 0;
        while (i < timePart.size() && std::isdigit(static_cast<unsigned char>(timePart[i])))
            out = out * 10 + (timePart[i++] - '0');
        return true;
    };
    if (!readNumber(h) || i >= timePart.size() || timePart[i] != ':')
        return -1;
    ++i;
    if (!readNumber(m))
        return -1;

    if (ampm == "PM" || ampm == "pm") {
        if (h < 12) h += 12;
    } else if ((ampm == "AM" || ampm == "am") && h == 12) {
        h = 0;
    }
    if (h < 0 || h > 23 || m < 0 || m > 59)
        return -1;
    return h * 60 + m;
}

std::string clockText(int minute)
{
    if (minute < 0)
        return "--:--";
    char buf[8];
    std::snprintf(buf, sizeof buf, "%02d:%02d", (minute / 60) % 24, minute % 60);
    return buf;
}

std::size_t prepareFlows(std::vector<FlowRecord>& flows)
{
    std::unordered_map<std::string, std::uint32_t> endpoint;   // IP -> its number
    auto number = [&endpoint](const std::string& ip) {
        return endpoint.try_emplace(ip, std::uint32_t(endpoint.size())).first->second;
    };
    for (FlowRecord& f : flows) {
        f.minute = minuteOfDay(f.timestamp);
        f.labelClass = attack::classIndex(f.originalLabel);
        f.sourceNode = number(f.sourceIP);
        f.destinationNode = number(f.destinationIP);
    }
    return endpoint.size();
}

bool FlowFilter::isActive() const
{
    return predictedClass != kAny || actualClass != kAny || protocol != kAny || hasTime();
}

std::string FlowFilter::describe() const
{
    std::vector<std::string> parts;
    if (predictedClass == kAnyAttack)
        parts.push_back("Predicted: any attack");
    else if (predictedClass >= 0)
        parts.push_back("Predicted: " + attack::className(predictedClass));
    if (actualClass >= 0)
        parts.push_back("Labelled: " + attack::className(actualClass));
    if (protocol != kAny)
        parts.push_back(protocolName(protocol));
    if (hasTime())
        parts.push_back(clockText(fromMinute) + "\u2013" + clockText(toMinute));   // en dash

    std::string out;
    for (std::size_t i = 0; i < parts.size(); ++i)
        out += (i ? " \u00b7 " : "") + parts[i];   // middle dot
    return out;
}
