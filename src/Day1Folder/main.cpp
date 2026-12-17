// Day 1: CSV consistency check.
// Reads a CSV file, lists its columns, and checks that every data row has the
// same number of fields as the header. Prints a summary and the first 5 data rows.
//
// Usage:  csv_check [path/to/file.csv]      (default: data/monday.csv)

#include <fstream>
#include <iostream>
#include <string>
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

int main(int argc, char *argv[]){
	string path = "data/monday.csv";
	if(argc > 1){
		path = argv[1];
	}

	ifstream file(path);
	if(!file.is_open()){
		cerr << "Could not open the file: " << path << endl;
		return 1;
	}

	string line;
	if(!getline(file, line)){
		cerr << "The file is empty: " << path << endl;
		return 1;
	}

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

	while(getline(file, line)){
		line_number++;
		if(trim(line).empty()){
			empty_rows++;
			continue;
		}
		record_number++;

		vector<string> row = splitCsvLine(line);   // fields of THIS line

		if(row.size() == expected_column){
			valid_rows++;
		}else{
			invalid_rows++;
			if(invalid_rows <= max_listed){
				cout << "Invalid record number : " << record_number
				     << " (line " << line_number << ")" << endl;
				cout << "Expected fields : " << expected_column << endl;
				cout << "Actual fields   : " << row.size() << endl;
			}
		}

		if(static_cast<int>(first_rows.size()) < preview_rows){
			first_rows.push_back(row);
		}
	}
	file.close();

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
