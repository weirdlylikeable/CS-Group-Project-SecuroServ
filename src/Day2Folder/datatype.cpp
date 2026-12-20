// Day 2: column data types.
// For every column of a CSV file, counts how many values are integers, decimals, text,
// empty, NaN, +Infinity and -Infinity.
//
// Usage:  datatype [path/to/file.csv]      (default: data/monday.csv)
//
// Speed: the file is read in 256 KB blocks and each value is looked at where it already is
// (string_view) instead of being copied. Ordinary numbers are recognised by a quick check;
// only unusual values go through strtoll/strtod.

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

using namespace std;

const size_t BLOCK_SIZE = 256 * 1024;

// Remove spaces, tabs and line-break characters from both ends (just moves the window).
string_view trim(string_view value){
	const char *blanks = " \t\r\n";
	size_t start = value.find_first_not_of(blanks);
	if(start == string_view::npos){
		return {};
	}
	size_t end = value.find_last_not_of(blanks);
	return value.substr(start, end - start + 1);
}

// Split a line at the commas and, in the same look at each character, sort out the
// common cases: 'i' = integer, 'f' = decimal, 'e' = empty, '?' = something else (spaces
// around it, a sign, letters, ...): for '?' the full checks below decide.
// Keeps an empty last value ("a,b," gives 3 values).
void splitLine(string_view line, vector<string_view> &values, vector<char> &types){
	values.clear();
	types.clear();
	size_t start = 0, dots = 0;
	bool other = false;   // a character that is not a digit or '.'
	for(size_t i = 0; i <= line.size(); i++){
		char c = (i < line.size()) ? line[i] : ',';   // the end of the line ends the last value
		if(c == ','){
			string_view value = line.substr(start, i - start);
			char type = '?';
			if(value.empty()){
				type = 'e';
			}else if(!other && value[0] != '.'){
				if(dots == 0 && value.size() <= 18){
					type = 'i';
				}else if(dots == 1 && value.size() <= 30){
					type = 'f';
				}
			}
			values.push_back(value);
			types.push_back(type);
			start = i + 1;
			dots = 0;
			other = false;
		}else if(c == '.'){
			dots++;
		}else if(c < '0' || c > '9'){
			other = true;
		}
	}
}

// True if value equals word (written in lower case), ignoring upper/lower case.
bool sameIgnoringCase(string_view value, const char *word){
	size_t n = strlen(word);
	if(value.size() != n){
		return false;
	}
	for(size_t i = 0; i < n; i++){
		char c = value[i];
		if(c >= 'A' && c <= 'Z'){
			c = char(c - 'A' + 'a');
		}
		if(c != word[i]){
			return false;
		}
	}
	return true;
}

// 1 = NaN, 2 = +Infinity, 3 = -Infinity, 0 = none of these.
int specificValue(string_view value){
	if(value.empty()){
		return 0;
	}
	char sign = 0;
	if(value[0] == '+' || value[0] == '-'){
		sign = value[0];
		value.remove_prefix(1);
	}
	if(sameIgnoringCase(value, "nan")){
		return 1;
	}
	if(sameIgnoringCase(value, "inf") || sameIgnoringCase(value, "infinity")){
		return sign == '-' ? 3 : 2;
	}
	return 0;
}

// strtoll/strtod need text that ends with '\0', so copy the (short) value first.
// Only used for values the quick checks below can't decide.
bool parsesFully(string_view value, bool integer){
	string text(value);
	errno = 0;
	char *end = nullptr;
	if(integer){
		strtoll(text.c_str(), &end, 10);
	}else{
		strtod(text.c_str(), &end);
	}
	return end != text.c_str() && *end == '\0' && errno != ERANGE;
}

// Quick check: digits only, with an optional sign, at most 18 digits (so it can't overflow).
bool plainInteger(string_view value){
	size_t i = (value[0] == '+' || value[0] == '-') ? 1 : 0;
	if(i == value.size() || value.size() - i > 18){
		return false;
	}
	for(; i < value.size(); i++){
		if(value[i] < '0' || value[i] > '9'){
			return false;
		}
	}
	return true;
}

// Quick check: digits with one '.', e.g. 12.5, short enough that strtod can't overflow.
bool plainDecimal(string_view value){
	size_t i = (value[0] == '+' || value[0] == '-') ? 1 : 0;
	if(value.size() > 30){
		return false;
	}
	bool digits = false, dot = false;
	for(; i < value.size(); i++){
		char c = value[i];
		if(c >= '0' && c <= '9'){
			digits = true;
		}else if(c == '.' && !dot){
			dot = true;
		}else{
			return false;
		}
	}
	return digits && dot;
}

// Quick check for text such as an IP address, a date or a label, so that strtoll/strtod
// are not needed. A number can only start (after a sign) with a digit, '.', "inf" or "nan";
// it never contains '/', ':' or a space, and never has two dots (except inside "nan(...)").
bool clearlyText(string_view value){
	size_t i = (value[0] == '+' || value[0] == '-') ? 1 : 0;
	if(i == value.size()){
		return true;   // just a sign
	}
	char first = value[i];
	bool canStartNumber = (first >= '0' && first <= '9') || first == '.' ||
	                      first == 'i' || first == 'I' || first == 'n' || first == 'N';
	if(!canStartNumber){
		return true;
	}
	if(value.find('(') != string_view::npos){
		return false;   // maybe "nan(...)": let strtod decide
	}
	int dots = 0;
	for(char c : value){
		if(c == '/' || c == ':' || c == ' '){
			return true;
		}
		dots += (c == '.');
	}
	return dots >= 2;
}

struct columnData{
	long long integerCount = 0;
	long long floatCount = 0;
	long long textCount = 0;
	long long emptyCount = 0;
	long long nanCount = 0;
	long long infinityCount = 0;
	long long negativeInfinityCount = 0;
};

int main(int argc, char *argv[]){
	string path = "data/monday.csv";
	if(argc > 1){
		path = argv[1];
	}
	FILE *file = fopen(path.c_str(), "rb");
	if(!file){
		cout << "File didn't open: " << path << endl;
		cout << "Give the CSV's path, for example:  datatype \"D:/data/Monday-WorkingHours.pcap_ISCX.csv\"" << endl;
		return 1;
	}

	vector<string> headers;
	vector<columnData> stats;
	size_t totalColumns = 0;
	long long totalRecords = 0;
	long long invalidRecords = 0;
	vector<string_view> values;   // the values of the current line (reused)
	vector<char> types;           // their quick types (see splitLine)

	auto handleLine = [&](string_view line){
		if(trim(line).empty()){
			return;   // blank line
		}
		splitLine(line, values, types);
		if(headers.empty()){   // the first line is the header
			for(string_view name : values){
				headers.push_back(string(trim(name)));
			}
			totalColumns = headers.size();
			stats.resize(totalColumns);
			return;
		}
		if(values.size() != totalColumns){
			invalidRecords++;
			return;
		}
		totalRecords++;
		for(size_t i = 0; i < totalColumns; i++){
			columnData &s = stats[i];
			char quick = types[i];   // the usual cases were decided while splitting
			if(quick == 'i'){
				s.integerCount++;
				continue;
			}
			if(quick == 'f'){
				s.floatCount++;
				continue;
			}
			string_view value = trim(values[i]);
			bool startsWithDigit = !value.empty() && value[0] >= '0' && value[0] <= '9';
			if(value.empty()){
				s.emptyCount++;
			}else if(startsWithDigit && plainInteger(value)){
				s.integerCount++;
			}else if(startsWithDigit && plainDecimal(value)){
				s.floatCount++;
			}else{
				int special = specificValue(value);
				if(special == 1){
					s.nanCount++;
				}else if(special == 2){
					s.infinityCount++;
				}else if(special == 3){
					s.negativeInfinityCount++;
				}else if(clearlyText(value)){
					s.textCount++;
				}else if(plainInteger(value) || parsesFully(value, true)){
					s.integerCount++;
				}else if(plainDecimal(value) || parsesFully(value, false)){
					s.floatCount++;
				}else{
					s.textCount++;
				}
			}
		}
	};

	// Read the file in blocks and hand over each complete line.
	vector<char> block;
	size_t leftover = 0;   // start of a line that continues in the next block
	while(true){
		block.resize(leftover + BLOCK_SIZE);
		size_t got = fread(block.data() + leftover, 1, BLOCK_SIZE, file);
		size_t filled = leftover + got;
		size_t lineStart = 0;
		while(true){
			const void *newline = memchr(block.data() + lineStart, '\n', filled - lineStart);
			if(!newline){
				break;
			}
			size_t lineEnd = size_t(static_cast<const char *>(newline) - block.data());
			handleLine(string_view(block.data() + lineStart, lineEnd - lineStart));
			lineStart = lineEnd + 1;
		}
		leftover = filled - lineStart;   // a line cut off at the end of this block
		if(leftover > 0){
			memmove(block.data(), block.data() + lineStart, leftover);
		}
		if(got == 0){   // end of the file
			if(leftover > 0){
				handleLine(string_view(block.data(), leftover));   // last line had no '\n'
			}
			break;
		}
	}
	fclose(file);

	cout << "Total columns: " << totalColumns << endl;
	cout << "Valid records: " << totalRecords << endl;
	cout << "Invalid records: " << invalidRecords << endl;

	for(size_t i = 0; i < totalColumns; i++){
		cout << "\nColumn " << i + 1 << ": " << headers[i] << endl;
		cout << "Integer values: " << stats[i].integerCount << endl;
		cout << "Floating-point values: " << stats[i].floatCount << endl;
		cout << "Text values: " << stats[i].textCount << endl;
		cout << "Empty values: " << stats[i].emptyCount << endl;
		cout << "NaN values: " << stats[i].nanCount << endl;
		cout << "Positive infinity: " << stats[i].infinityCount << endl;
		cout << "Negative infinity: " << stats[i].negativeInfinityCount << endl;
	}
	return 0;
}
