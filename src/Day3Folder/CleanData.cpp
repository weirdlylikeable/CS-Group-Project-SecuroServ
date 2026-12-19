// Day 3: CleanData
//
// Turns the original CIC-IDS2017 CSV files into files the model can train on,
// in the same layout as train.csv:
//   1. keeps the 67 feature columns the model uses, in a fixed order
//   2. writes the label first, as a number (BENIGN = 0, DoS Hulk = 1, ...)
//   3. writes -999.0 in place of NaN, Infinity or an empty value
//      (-999 is the model's "missing" value, see ml/model_loader.cpp)
//   4. skips broken rows (wrong number of values, or a label we don't know) and counts them
//
// It reads ONE line, writes ONE line, and forgets it. So it only needs a few MB of
// memory, however big the files are.
//
// How to run it:
//   CleanData                         cleans the days listed in main() (files in data/)
//   CleanData input.csv output.csv    cleans one file

#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include <vector>

using namespace std;

// The value written when a number is missing.
const string MISSING = "-999.0";   // written the same way as in train.csv

// The feature columns the model uses, in the order it expects them.
// (The label is written before these.)
const vector<string> FEATURE_COLUMNS = {
    "Source IP", "Source Port", "Destination IP", "Protocol",
    "Flow Duration", "Total Fwd Packets", "Total Backward Packets",
    "Total Length of Fwd Packets", "Total Length of Bwd Packets",
    "Fwd Packet Length Max", "Fwd Packet Length Min", "Fwd Packet Length Mean", "Fwd Packet Length Std",
    "Bwd Packet Length Max", "Bwd Packet Length Min", "Bwd Packet Length Mean", "Bwd Packet Length Std",
    "Flow Bytes/s", "Flow Packets/s",
    "Flow IAT Mean", "Flow IAT Std", "Flow IAT Max", "Flow IAT Min",
    "Fwd IAT Total", "Fwd IAT Mean", "Fwd IAT Std", "Fwd IAT Max", "Fwd IAT Min",
    "Bwd IAT Total", "Bwd IAT Mean", "Bwd IAT Std", "Bwd IAT Max",
    "Bwd PSH Flags", "Fwd Header Length", "Bwd Header Length",
    "Fwd Packets/s", "Bwd Packets/s",
    "Min Packet Length", "Max Packet Length", "Packet Length Mean", "Packet Length Std", "Packet Length Variance",
    "SYN Flag Count", "PSH Flag Count", "ACK Flag Count", "ECE Flag Count",
    "Down/Up Ratio", "Average Packet Size", "Avg Fwd Segment Size", "Avg Bwd Segment Size", "Bwd Avg Bulk Rate",
    "Subflow Fwd Packets", "Subflow Fwd Bytes", "Subflow Bwd Packets", "Subflow Bwd Bytes",
    "Init_Win_bytes_forward", "Init_Win_bytes_backward", "act_data_pkt_fwd", "min_seg_size_forward",
    "Active Mean", "Active Std", "Active Max", "Active Min",
    "Idle Mean", "Idle Std", "Idle Max", "Idle Min"};

// A number for every label in CIC-IDS2017.
// 0-5 are the six classes the current model knows; keep them the same as
// include/common/AttackClasses.h in the app. The rest come from the other days.
const map<string, int> LABEL_NUMBERS = {
    {"BENIGN", 0},
    {"DoS Hulk", 1},
    {"DoS GoldenEye", 2},
    {"DoS slowloris", 3},
    {"DoS Slowhttptest", 4},
    {"Heartbleed", 5},
    {"FTP-Patator", 6},
    {"SSH-Patator", 7},
    {"Bot", 8},
    {"DDoS", 9},
    {"Infiltration", 10},
    {"PortScan", 11},
    {"Web Attack - Brute Force", 12},
    {"Web Attack - XSS", 13},
    {"Web Attack - Sql Injection", 14}};

// Number of classes the model in ml/ is set up for (num_class).
const int MODEL_CLASSES = 6;

// Remove spaces, tabs and line-break characters from both ends.
string trim(const string& value)
{
    size_t start = value.find_first_not_of(" \t\r\n");
    if (start == string::npos)
        return "";
    size_t end = value.find_last_not_of(" \t\r\n");
    return value.substr(start, end - start + 1);
}

// Split one line at the commas. Keeps an empty last value ("a,b," gives 3 values).
// (The CIC-IDS2017 files don't put commas inside quotes, so this is enough.)
vector<string> splitCSVLine(const string& line)
{
    vector<string> values;
    string value;
    for (char c : line) {
        if (c == ',') {
            values.push_back(trim(value));
            value.clear();
        } else {
            value += c;
        }
    }
    values.push_back(trim(value));
    return values;
}

// True for NaN, Infinity and -Infinity, however they are written ("nan", "inf", "+Infinity", ...).
bool isNanOrInfinity(string value)
{
    for (char& c : value)
        c = char(tolower(c));
    if (!value.empty() && (value[0] == '+' || value[0] == '-'))
        value.erase(0, 1);
    return value == "nan" || value == "inf" || value == "infinity";
}

// The original files write the web-attack labels with an odd dash, like "Web Attack – XSS".
// Rewrite them with a normal "-" so they match LABEL_NUMBERS.
string fixLabel(const string& label)
{
    string clean = trim(label);
    if (clean.rfind("Web Attack", 0) == 0) {   // starts with "Web Attack"
        for (string attack : {"Brute Force", "XSS", "Sql Injection"})
            if (clean.find(attack) != string::npos)
                return "Web Attack - " + attack;
    }
    return clean;
}

// Position of a column in the header, or -1 if it isn't there.
// (The original files have "Fwd Header Length" twice; this finds the first one.)
int findColumn(const vector<string>& header, const string& name)
{
    for (size_t i = 0; i < header.size(); i++)
        if (header[i] == name)
            return int(i);
    return -1;
}

// Clean one file. Returns false if it could not be done.
bool cleanFile(const string& inputPath, const string& outputPath)
{
    cout << "\nCleaning " << inputPath << endl;

    ifstream input(inputPath);
    if (!input.is_open()) {
        cout << "  Error: cannot open " << inputPath << endl;
        return false;
    }

    // ---- Step 1: read the header and find the columns we need ----
    string line;
    if (!getline(input, line)) {
        cout << "  Error: the file is empty" << endl;
        return false;
    }
    vector<string> header = splitCSVLine(line);

    int labelColumn = findColumn(header, "Label");
    vector<int> featureColumns;
    bool allFound = labelColumn >= 0;
    if (labelColumn < 0)
        cout << "  Error: missing column: Label" << endl;
    for (const string& name : FEATURE_COLUMNS) {
        int column = findColumn(header, name);
        if (column < 0) {
            cout << "  Error: missing column: " << name << endl;
            allFound = false;
        }
        featureColumns.push_back(column);
    }
    if (!allFound)
        return false;

    // ---- Step 2: open the output file and write its header ----
    filesystem::path outputFolder = filesystem::path(outputPath).parent_path();
    if (!outputFolder.empty())
        filesystem::create_directories(outputFolder);   // e.g. make "output/" if it's not there

    ofstream output(outputPath);
    if (!output.is_open()) {
        cout << "  Error: cannot create " << outputPath << endl;
        return false;
    }
    output << "Label";
    for (const string& name : FEATURE_COLUMNS)
        output << "," << name;
    output << "\n";

    // ---- Step 3: one row at a time: check it, then write it ----
    long long rowsWritten = 0, wrongLength = 0, unknownLabel = 0, missingValues = 0;
    map<int, long long> rowsPerLabel;
    string firstUnknownLabel;

    while (getline(input, line)) {
        if (trim(line).empty())
            continue;   // blank line

        vector<string> values = splitCSVLine(line);
        if (values.size() != header.size()) {
            wrongLength++;
            continue;
        }

        string label = fixLabel(values[labelColumn]);
        auto found = LABEL_NUMBERS.find(label);
        if (found == LABEL_NUMBERS.end()) {
            if (unknownLabel == 0)
                firstUnknownLabel = label;
            unknownLabel++;
            continue;
        }

        output << found->second;   // label number first
        for (int column : featureColumns) {
            const string& value = values[column];
            if (value.empty() || isNanOrInfinity(value)) {
                output << "," << MISSING;
                missingValues++;
            } else {
                output << "," << value;
            }
        }
        output << "\n";

        rowsWritten++;
        rowsPerLabel[found->second]++;
    }

    // ---- Step 4: say what happened ----
    cout << "  Rows written:                     " << rowsWritten << "  ->  " << outputPath << endl;
    cout << "  NaN / Infinity / empty -> -999.0: " << missingValues << " values" << endl;
    cout << "  Skipped, wrong number of values:  " << wrongLength << endl;
    cout << "  Skipped, unknown label:           " << unknownLabel;
    if (unknownLabel > 0)
        cout << "  (first one: \"" << firstUnknownLabel << "\")";
    cout << endl;
    cout << "  Rows per label:" << endl;
    for (const auto& [number, count] : rowsPerLabel) {
        for (const auto& [name, n] : LABEL_NUMBERS)
            if (n == number)
                cout << "    " << number << "  " << name << ": " << count << endl;
        if (number >= MODEL_CLASSES)
            cout << "       (the model in ml/ is set up for classes 0-" << MODEL_CLASSES - 1
                 << " only; raise num_class to train on this one)" << endl;
    }
    return true;
}

int main(int argc, char* argv[])
{
    // One file named on the command line: clean just that one.
    if (argc == 3)
        return cleanFile(argv[1], argv[2]) ? 0 : 1;

    // Otherwise clean these days. Add a line here for each extra day.
    vector<pair<string, string>> days = {
        {"data/Tuesday-WorkingHours.pcap_ISCX.csv", "output/Tuesday_processed.csv"},
        {"data/Wednesday-workingHours.pcap_ISCX.csv", "output/Wednesday_processed.csv"},
    };

    bool allDone = true;
    for (const auto& [inputPath, outputPath] : days)
        if (!cleanFile(inputPath, outputPath))
            allDone = false;

    cout << (allDone ? "\nAll files cleaned." : "\nSome files could not be cleaned (see above).") << endl;
    return allDone ? 0 : 1;
}
