#pragma once
// AttackClasses: the six classes the XGBoost model in ml/ predicts (num_class = 6).
//
// The numbers are the values of the "Label" column in data/train.csv, which comes from the
// CIC-IDS2017 Wednesday capture (5 July 2017). Worked out on 17 Dec 2026 from the data itself:
//   * rows per label (440,031 / 231,073 / 10,293 / 5,796 / 5,499 / 11) match Wednesday's labels
//   * labels 1-4 all target the web server 192.168.10.50; label 5 targets 192.168.10.51
//   * in file order the attack rows run 3, 4, 1, 2, then 5 in the afternoon, which is the
//     published schedule: slowloris 9:47, Slowhttptest 10:14, Hulk 10:43, GoldenEye 11:10,
//     Heartbleed 15:12
// If the ML team re-encodes the labels or adds classes, change this list to match.

#include <array>
#include <string>

namespace attack {

constexpr int kClassCount = 6;
constexpr int kBenign = 0;

inline const std::array<std::string, kClassCount> kClassNames = {
    "BENIGN",           // 0
    "DoS Hulk",         // 1
    "DoS GoldenEye",    // 2
    "DoS slowloris",    // 3
    "DoS Slowhttptest", // 4
    "Heartbleed",       // 5
};

// Name for a class number, or "Class N" if the number is out of range.
inline std::string className(int cls)
{
    if (cls >= 0 && cls < kClassCount)
        return kClassNames[cls];
    return "Class " + std::to_string(cls);
}

// Class number for a dataset label such as "DoS Hulk", or -1 if the model has no such class.
// Ignores case and surrounding spaces ("  dos hulk " matches).
inline int classIndex(const std::string& label)
{
    auto norm = [](const std::string& s) {
        std::string out;
        for (char c : s)
            if (c != ' ' && c != '\t')
                out += char((c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c);
        return out;
    };
    const std::string want = norm(label);
    for (int i = 0; i < kClassCount; ++i)
        if (norm(kClassNames[i]) == want)
            return i;
    return -1;
}

} // namespace attack
