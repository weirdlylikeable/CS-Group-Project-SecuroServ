#include "common/FlowFilter.h"

#include <cctype>
#include <cstdio>
#include <sstream>
#include <vector>

int minuteOfDay(const std::string& timestamp)
{
    std::istringstream in(timestamp);
    std::string token, timePart, ampm;
    while (in >> token) {
        if (timePart.empty() && token.find(':') != std::string::npos)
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

bool FlowFilter::isActive() const
{
    return predictedClass != kAny || actualClass != kAny || protocol != kAny || hasTime();
}

bool FlowFilter::matches(const FlowRecord& flow, const Prediction& prediction) const
{
    if (predictedClass == kAnyAttack && !prediction.isAttack())
        return false;
    if (predictedClass >= 0 && prediction.predictedClass != predictedClass)
        return false;
    if (actualClass >= 0 && attack::classIndex(flow.originalLabel) != actualClass)
        return false;
    if (protocol != kAny && flow.protocol != protocol)
        return false;
    if (hasTime()) {
        const int t = minuteOfDay(flow.timestamp);
        if (t < fromMinute || t >= toMinute)
            return false;
    }
    return true;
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
