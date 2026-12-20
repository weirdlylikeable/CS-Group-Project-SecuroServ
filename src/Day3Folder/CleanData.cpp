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
// How it stays fast and small:
//   * it reads the file in blocks of 256 KB instead of line by line,
//   * it looks at each value where it already is in the block (string_view) instead of copying it,
//   * it collects the output in a block of the same size and writes that in one go,
//   * it skips the slow checks for ordinary numbers (almost every value).
//   Only these two blocks are in memory, so the whole program needs under 5 MB of RAM,
//   however big the files are.
//
// How to run it:
//   CleanData                         cleans the days listed in main() (files in data/)
//   CleanData input.csv output.csv    cleans one file
 
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <map>
#include <string>
#include <string_view>
#include <vector>
 
using namespace std;
 
// The value written when a number is missing.
const string MISSING = "-999.0";   // written the same way as in train.csv
 
// Size of the blocks we read and write.
const size_t BLOCK_SIZE = 256 * 1024;   // 256 KB (bigger blocks use more RAM and aren't faster)
 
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
// (less<> lets us look labels up without copying them into a string first.)
const map<string, int, less<>> LABEL_NUMBERS = {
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
 
// The label numbers as text, ready to write (quicker than converting every row).
const string LABEL_TEXT[] = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14"};
 
// Number of classes the model in ml/ is set up for (num_class).
const int MODEL_CLASSES = 6;
 
// A string_view is a "window" onto text that already exists: a start and a length.
// Making one copies nothing, which is what makes this program fast.
 
inline bool isBlank(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
 
// Remove spaces, tabs and line-break characters from both ends (just moves the window).
// The quick check is in trim(); the rare real trimming is in trimEnds().
string_view trimEnds(string_view value)
{
    const char* blanks = " \t\r\n";
    size_t start = value.find_first_not_of(blanks);
    if (start == string_view::npos)
        return {};
    size_t end = value.find_last_not_of(blanks);
    return value.substr(start, end - start + 1);
}
 
inline string_view trim(string_view value)
{
    if (value.empty() || (!isBlank(value.front()) && !isBlank(value.back())))
        return value;   // nothing to trim (almost every value): stop here
    return trimEnds(value);
}
 
// Split one line at the commas into windows onto the line. Nothing is copied, and the
// values are not trimmed yet (we only trim the ones we use).
// Keeps an empty last value ("a,b," gives 3 values).
// (The CIC-IDS2017 files don't put commas inside quotes, so this is enough.)
void splitLine(string_view line, vector<string_view>& values)
{
    values.clear();   // reuse the same vector for every line
    size_t start = 0;
    for (size_t i = 0; i < line.size(); i++) {
        if (line[i] == ',') {
            values.emplace_back(line.data() + start, i - start);
            start = i + 1;
        }
    }
    values.emplace_back(line.data() + start, line.size() - start);
}
 
// True for NaN, Infinity and -Infinity, however they are written ("nan", "inf", "+Infinity", ...).
bool isNanOrInfinity(string_view value)
{
    if (!value.empty() && value[0] >= '0' && value[0] <= '9')
        return false;   // starts with a digit: an ordinary number (almost every value)
    if (!value.empty() && (value[0] == '+' || value[0] == '-'))
        value.remove_prefix(1);
    // Quick exit for ordinary numbers: they start with a digit, not with n or i.
    if (value.empty() || (value[0] != 'n' && value[0] != 'N' && value[0] != 'i' && value[0] != 'I'))
        return false;
    string lower(value);
    for (char& c : lower)
        c = char(tolower(c));
    return lower == "nan" || lower == "inf" || lower == "infinity";
}
 
// The original files write the web-attack labels with an odd dash, like "Web Attack – XSS".
// Rewrite them with a normal "-" so they match LABEL_NUMBERS.
string fixLabel(string_view label)
{
    for (string attack : {"Brute Force", "XSS", "Sql Injection"})
        if (label.find(attack) != string_view::npos)
            return "Web Attack - " + attack;
    return string(label);
}
 
// Position of a column in the header, or -1 if it isn't there.
// (The original files have "Fwd Header Length" twice; this finds the first one.)
int findColumn(const vector<string_view>& header, const string& name)
{
    for (size_t i = 0; i < header.size(); i++)
        if (header[i] == name)
            return int(i);
    return -1;
}
 
// The output is collected here and written to the file one block at a time.
// add() is a plain memory copy, which is much cheaper than many small string appends.
struct OutputBlock {
    FILE* file = nullptr;
    vector<char> buffer = vector<char>(BLOCK_SIZE);
    size_t used = 0;
 
    void add(string_view text)
    {
        if (used + text.size() > buffer.size())
            writeOut();                    // full: write what we have first
        if (text.size() > buffer.size())
            buffer.resize(text.size());    // (only for a value longer than a whole block)
        memcpy(buffer.data() + used, text.data(), text.size());
        used += text.size();
    }
    void add(char c)
    {
        if (used == buffer.size())
            writeOut();
        buffer[used++] = c;
    }
    void writeOut()
    {
        fwrite(buffer.data(), 1, used, file);
        used = 0;
    }
};
 
// Clean one file. Returns false if it could not be done.
bool cleanFile(const string& inputPath, const string& outputPath)
{
    cout << "\nCleaning " << inputPath << endl;
 
    FILE* input = fopen(inputPath.c_str(), "rb");
    if (!input) {
        cout << "  Error: cannot open " << inputPath << endl;
        return false;
    }
 
    filesystem::path outputFolder = filesystem::path(outputPath).parent_path();
    if (!outputFolder.empty())
        filesystem::create_directories(outputFolder);   // e.g. make "output/" if it's not there
 
    OutputBlock output;               // the file is opened once the header has been checked
 
    // What we learn from the header line
    bool haveHeader = false, ok = true;
    size_t columnCount = 0;
    int labelColumn = -1;
    vector<int> featureColumns;
 
    // Counts for the summary
    long long rowsWritten = 0, wrongLength = 0, unknownLabel = 0, missingValues = 0;
    long long rowsPerLabel[16] = {};  // rows counted for each label number
    string firstUnknownLabel;
 
    vector<string_view> values;       // the values of the current line (reused)
 
    // ---- What to do with each line ----
    auto handleLine = [&](string_view line) {
        if (!ok)
            return;
        if (trim(line).empty())
            return;   // blank line
        splitLine(line, values);
 
        // Step 1: the first line is the header. Find the columns we need.
        if (!haveHeader) {
            haveHeader = true;
            for (string_view& name : values)
                name = trim(name);   // the original files have spaces around the names
            columnCount = values.size();
            labelColumn = findColumn(values, "Label");
            if (labelColumn < 0) {
                cout << "  Error: missing column: Label" << endl;
                ok = false;
            }
            for (const string& name : FEATURE_COLUMNS) {
                int column = findColumn(values, name);
                if (column < 0) {
                    cout << "  Error: missing column: " << name << endl;
                    ok = false;
                }
                featureColumns.push_back(column);
            }
            if (!ok)
                return;
 
            // Step 2: open the output file and write its header.
            output.file = fopen(outputPath.c_str(), "wb");
            if (!output.file) {
                cout << "  Error: cannot create " << outputPath << endl;
                ok = false;
                return;
            }
            output.add("Label");
            for (const string& name : FEATURE_COLUMNS) {
                output.add(',');
                output.add(name);
            }
            output.add('\n');
            return;
        }
 
        // Step 3: an ordinary row. Check it, then add it to the output block.
        if (values.size() != columnCount) {
            wrongLength++;
            return;
        }
        string_view label = trim(values[labelColumn]);
        string fixed;
        if (label.rfind("Web Attack", 0) == 0) {   // starts with "Web Attack"
            fixed = fixLabel(label);
            label = fixed;
        }
        auto found = LABEL_NUMBERS.find(label);
        if (found == LABEL_NUMBERS.end()) {
            if (unknownLabel == 0)
                firstUnknownLabel = string(label);
            unknownLabel++;
            return;
        }
 
        output.add(LABEL_TEXT[found->second]);  // label number first
        for (int column : featureColumns) {
            string_view value = trim(values[column]);
            output.add(',');
            bool ordinaryNumber = !value.empty() && value[0] >= '0' && value[0] <= '9';
            if (!ordinaryNumber && (value.empty() || isNanOrInfinity(value))) {
                output.add(MISSING);
                missingValues++;
            } else {
                output.add(value);
            }
        }
        output.add('\n');
        rowsWritten++;
        rowsPerLabel[found->second]++;
    };
 
    // ---- Read the file block by block and hand over each complete line ----
    vector<char> block;
    size_t leftover = 0;              // start of a line that continues in the next block
    while (true) {
        block.resize(leftover + BLOCK_SIZE);
        size_t got = fread(block.data() + leftover, 1, BLOCK_SIZE, input);
        size_t filled = leftover + got;
 
        size_t lineStart = 0;
        while (true) {
            const void* newline = memchr(block.data() + lineStart, '\n', filled - lineStart);
            if (!newline)
                break;
            size_t lineEnd = size_t(static_cast<const char*>(newline) - block.data());
            handleLine(string_view(block.data() + lineStart, lineEnd - lineStart));
            lineStart = lineEnd + 1;
        }
 
        leftover = filled - lineStart;          // a line cut off at the end of this block
        memmove(block.data(), block.data() + lineStart, leftover);
        if (got == 0) {                          // end of the file
            if (leftover > 0)
                handleLine(string_view(block.data(), leftover));   // last line had no "\n"
            break;
        }
    }
    fclose(input);
 
    if (!haveHeader) {
        cout << "  Error: the file is empty" << endl;
        return false;
    }
    if (!ok) {
        if (output.file)
            fclose(output.file);
        return false;
    }
    output.writeOut();   // whatever is left
    fclose(output.file);
 
    // ---- Step 4: say what happened ----
    cout << "  Rows written:                     " << rowsWritten << "  ->  " << outputPath << endl;
    cout << "  NaN / Infinity / empty -> -999.0: " << missingValues << " values" << endl;
    cout << "  Skipped, wrong number of values:  " << wrongLength << endl;
    cout << "  Skipped, unknown label:           " << unknownLabel;
    if (unknownLabel > 0)
        cout << "  (first one: \"" << firstUnknownLabel << "\")";
    cout << endl;
    cout << "  Rows per label:" << endl;
    for (int number = 0; number < 16; number++) {
        long long count = rowsPerLabel[number];
        if (count == 0)
            continue;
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
        {"D:/GIKI Programming/Semester 1/securoserv.project_details/GeneratedLabelledFlows/data/Tuesday-WorkingHours.pcap_ISCX.csv", "output/Tuesday_processed.csv"},
        {"D:/GIKI Programming/Semester 1/securoserv.project_details/GeneratedLabelledFlows/data/Wednesday-workingHours.pcap_ISCX.csv", "output/Wednesday_processed.csv"},
    };
 
    bool allDone = true;
    for (const auto& 
	
	
	
	[inputPath, outputPath] : days)
        if (!cleanFile(inputPath, outputPath))
            allDone = false;
 
    cout << (allDone ? "\nAll files cleaned." : "\nSome files could not be cleaned (see above).") << endl;
    return allDone ? 0 : 1;
}