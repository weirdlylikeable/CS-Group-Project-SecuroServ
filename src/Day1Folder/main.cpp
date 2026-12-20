// Day 1: CSV consistency check.
// Reads a CSV file, lists its columns, and checks that every data row has the
// same number of fields as the header. Prints a summary and the first 5 data rows.
//
// Usage:  csv_check [path/to/file.csv]      (default: data/monday.csv)
//
// Speed: the file is read in 256 KB blocks, and for most rows we only count the commas
// (outside quotes) instead of copying every field. Only the header and the 5 preview rows
// are split into fields.

#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>
using namespace std;

// Remove spaces, tabs and line-break characters from both ends of a value.
string trim(const string &column){
	const char *blanks = " \t\r\n";
	size_t start = column.find_first_not_of(blanks);
	if(start == string::npos){
		return "";
	}
	size_t end = column.find_last_not_of(blanks);
	return column.substr(start, end - start + 1);
}

// Split one CSV line into trimmed fields.
// Keeps empty fields (so "a,b," has 3 fields) and does not split on commas
// inside double quotes ("Smith, John" stays one field).
vector<string> splitCsvLine(const string &line){
	vector<string> fields;
	string value;
	bool inQuotes = false;

	for(size_t i = 0; i < line.size(); i++){
		char c = line[i];
		if(c == '"'){
			if(inQuotes && i + 1 < line.size() && line[i + 1] == '"'){
				value += '"';          // "" inside quotes is a literal quote
				i++;
			}else{
				inQuotes = !inQuotes;
			}
		}else if(c == ',' && !inQuotes){
			fields.push_back(trim(value));
			value.clear();
		}else{
			value += c;
		}
	}
	fields.push_back(trim(value));   // last field (empty if the line ends with a comma)
	return fields;
}

// Number of fields in a line, counting the same way as splitCsvLine (commas inside
// double quotes don't count) but without copying anything.
size_t countFields(string_view line){
	if(line.find('"') == string_view::npos){   // no quotes (almost every row): just count commas
		size_t commas = 0;
		for(char c : line){
			commas += (c == ',');
		}
		return commas + 1;
	}
	size_t fields = 1;
	bool inQuotes = false;
	for(char c : line){
		if(c == '"'){
			inQuotes = !inQuotes;   // "" inside quotes flips twice: no change, as in splitCsvLine
		}else if(c == ',' && !inQuotes){
			fields++;
		}
	}
	return fields;
}

// True if the line has only spaces, tabs and line-break characters.
bool isBlankLine(string_view line){
	for(char c : line){
		if(c != ' ' && c != '\t' && c != '\r' && c != '\n'){
			return false;
		}
	}
	return true;
}

int main(int argc, char *argv[]){
	string path = "data/monday.csv";
	if(argc > 1){
		path = argv[1];
	}

	FILE *file = fopen(path.c_str(), "rb");
	if(!file){
		cerr << "Could not open the file: " << path << endl;
		cerr << "Give the CSV's path, for example:  csv_check \"D:/data/Monday-WorkingHours.pcap_ISCX.csv\"" << endl;
		cerr << "(use / or \\\\ between folders, and quotes if the path has spaces)" << endl;
		return 1;
	}

	// Read the file in big blocks; "leftover" is a line cut off at the end of a block.
	const size_t BLOCK_SIZE = 256 * 1024;
	vector<char> block;
	size_t leftover = 0, lineStart = 0, filled = 0;
	bool endOfFile = false;
	// Gives the next line (without its '\n') in "line"; false when the file is finished.
	auto nextLine = [&](string_view &line) -> bool {
		while(true){
			const void *newline = memchr(block.data() + lineStart, '\n', filled - lineStart);
			if(newline){
				size_t lineEnd = size_t(static_cast<const char *>(newline) - block.data());
				line = string_view(block.data() + lineStart, lineEnd - lineStart);
				lineStart = lineEnd + 1;
				return true;
			}
			if(endOfFile){
				if(lineStart < filled){   // last line without a '\n'
					line = string_view(block.data() + lineStart, filled - lineStart);
					lineStart = filled;
					return true;
				}
				return false;
			}
			leftover = filled - lineStart;          // move the cut-off line to the front
			if(leftover > 0){
				memmove(block.data(), block.data() + lineStart, leftover);
			}
			block.resize(leftover + BLOCK_SIZE);
			size_t got = fread(block.data() + leftover, 1, BLOCK_SIZE, file);
			filled = leftover + got;
			lineStart = 0;
			endOfFile = (got == 0);
		}
	};

	string_view firstLine;
	if(!nextLine(firstLine)){
		cerr << "The file is empty: " << path << endl;
		fclose(file);
		return 1;
	}
	string line(firstLine);

	// Some programs save CSV files with a UTF-8 marker (BOM) before the first header.
	if(line.size() >= 3 && line.compare(0, 3, "\xEF\xBB\xBF") == 0){
		line.erase(0, 3);
	}

	vector<string> headers = splitCsvLine(line);
	if(headers.size() == 1 && headers[0].empty()){
		cerr << "The first line (header) is blank: " << path << endl;
		return 1;
	}

	cout << "File: " << path << "\n";
	cout << "Columns:\n";
	for(size_t i = 0; i < headers.size(); i++){
		cout << i + 1 << ". " << headers[i] << endl;
	}

	const size_t expected_column = headers.size();
	const int max_listed = 100;   // print details for at most this many bad rows
	const int preview_rows = 5;

	int valid_rows = 0;
	int invalid_rows = 0;
	int empty_rows = 0;
	int record_number = 0;   // data records, not counting the header or empty lines
	int line_number = 1;     // line in the file (the header is line 1)
	vector<vector<string>> first_rows;

	string_view row;
	while(nextLine(row)){
		line_number++;
		if(isBlankLine(row)){
			empty_rows++;
			continue;
		}
		record_number++;

		size_t fields = countFields(row);   // fields of THIS line

		if(fields == expected_column){
			valid_rows++;
		}else{
			invalid_rows++;
			if(invalid_rows <= max_listed){
				cout << "Invalid record number : " << record_number
				     << " (line " << line_number << ")" << endl;
				cout << "Expected fields : " << expected_column << endl;
				cout << "Actual fields   : " << fields << endl;
			}
		}

		if(static_cast<int>(first_rows.size()) < preview_rows){
			first_rows.push_back(splitCsvLine(string(row)));
		}
	}
	fclose(file);

	if(invalid_rows > max_listed){
		cout << "(" << invalid_rows - max_listed << " more invalid records not listed)" << endl;
	}

	// Display summary
	cout << "\n===== CONSISTENCY SUMMARY =====\n";
	cout << "Expected columns: "     << expected_column << "\n";
	cout << "Total data records: "   << record_number << "\n";
	cout << "Valid records: "        << valid_rows << "\n";
	cout << "Inconsistent records: " << invalid_rows << "\n";
	cout << "Empty lines skipped: "  << empty_rows << "\n";

	cout << "\nFirst " << preview_rows << " data rows:\n";
	if(first_rows.empty()){
		cout << "(no data rows)\n";
	}
	for(size_t r = 0; r < first_rows.size(); r++){
		cout << "Row " << r + 1 << ": ";
		for(size_t c = 0; c < first_rows[r].size(); c++){
			cout << first_rows[r][c] << " | ";
		}
		cout << endl;
	}

	return 0;
}
