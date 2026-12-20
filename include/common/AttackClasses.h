#pragma once
// AttackClasses: the six classes the trained XGBoost model in ml/ predicts (num_class = 6).
//
// The order is the model's output order (ml/model_loader.cpp, CLASS_NAMES; ml/MODEL_RESULTS.md).
// The model was trained on CIC-IDS2017 flows with the original labels grouped like this:
//   BENIGN                                   -> 0 BENIGN
//   DoS Hulk, GoldenEye, slowloris,
//   Slowhttptest, DDoS, Heartbleed            -> 1 DoS_DDoS
//   PortScan                                 -> 2 PortScan
//   FTP-Patator, SSH-Patator                 -> 3 BruteForce
//   Web Attack (Brute Force, XSS, SQL inj.)  -> 4 WebAttack
//   Bot                                      -> 5 Bot
//   Infiltration                             -> no class (left out of the scores)
// Heartbleed (11 flows on Wednesday) is grouped with DoS_DDoS: the model predicts DoS_DDoS for most
// of them. If the ML team changes the classes, change this file and kLabelGroups below.
#include <array>
#include <string>

namespace attack {

constexpr int kClassCount = 6;
constexpr int kBenign = 0;

inline const std::array<std::string, kClassCount> kClassNames = {
    "BENIGN",      // 0
    "DoS_DDoS",    // 1
    "PortScan",    // 2
    "BruteForce",  // 3
    "WebAttack",   // 4
    "Bot",         // 5
};

// Original CIC-IDS2017 labels and the class each belongs to. A label that starts with
// "Web Attack" is class 4 whatever follows (the dataset writes the dash in an odd encoding).
struct LabelGroup {
    const char* label;
    int cls;
};
inline const std::array<LabelGroup, 8> kLabelGroups = {{
    {"DoS Hulk", 1}, {"DoS GoldenEye", 1}, {"DoS slowloris", 1}, {"DoS Slowhttptest", 1},
    {"DDoS", 1}, {"Heartbleed", 1}, {"FTP-Patator", 3}, {"SSH-Patator", 3},
}};

// Name for a class number, or "Class N" if the number is out of range.
inline std::string className(int cls)
{
    if (cls >= 0 && cls < kClassCount)
        return kClassNames[cls];
    return "Class " + std::to_string(cls);
}

inline int classIndex(const std::string& label)
{
    // Compare letter by letter, skipping spaces and tabs and ignoring case (no copies made).
    auto lower = [](char c) { return (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c; };
    auto same = [&](const std::string& a, const char* b) {
        std::size_t i = 0;
        for (;;) {
            while (i < a.size() && (a[i] == ' ' || a[i] == '\t'))
                ++i;
            while (*b == ' ' || *b == '\t')
                ++b;
            if (i == a.size() || *b == '\0')
                return i == a.size() && *b == '\0';
            if (lower(a[i]) != lower(*b))
                return false;
            ++i;
            ++b;
        }
    };
    for (int i = 0; i < kClassCount; ++i)
        if (same(label, kClassNames[i].c_str()))
            return i;
    for (const LabelGroup& g : kLabelGroups)
        if (same(label, g.label))
            return g.cls;
    // "Web Attack - XSS", "Web Attack \x96 Brute Force", ...: compare the start only.
    const char* web = "webattack";
    std::size_t i = 0, k = 0;
    while (i < label.size() && web[k] != '\0') {
        const char c = lower(label[i++]);
        if (c == ' ' || c == '\t')
            continue;
        if (c != web[k++])
            return -1;
    }
    return web[k] == '\0' ? 4 : -1;
}

} // namespace attack
