#include <iostream>
#include <string>
#include <sstream>
#include <string>
#include <vector>
#include <fstream>
using namespace std;
string trim(string column){
	size_t start = column.find_first_not_of("  \t,\r,\n");
	if(start==string::npos){
		return "";
	}
	size_t end = column.find_last_not_of("  \t,\r,\n");
	
	return column.substr(start, end - start + 1);
	


}

int main(){
	string value;
	string line;
	string columnname;
	int rowcount = 0;
	
	
	fstream file("data/monday.csv");
	if (!file.is_open()){
		cout<<"the file does not open";
	}
	
	
	vector<string>row;
	int rowCount = 0;
	int valid_rows = 0;
	int invalid_rows = 0;
	int empty_rows = 0;
	int record_number = 0;
	
	vector <string> headers;
	
	getline(file,line);
	
	stringstream ss(line);
	
	while(getline(ss,columnname,',')){
		columnname = trim(columnname);
		headers.push_back (columnname);
	}
	
	
	for (int i =00;i<headers.size();i++){
		cout<<i+1<<". "<<headers[i]<<endl;
	}
	
	
	stringstream streamrow(line);
	while(getline(streamrow,value,',')){
		value = trim(value);
		row.push_back(value);
	}
	
	
	int expected_column = headers.size();
	
	while(getline(file,line)){
		if(trim(line).empty()){
			empty_rows++;
			continue;
		}
		record_number++;
		
		
		if(row.size()==expected_column){
			valid_rows++;
		}else{
			invalid_rows++;
			if(invalid_rows<=100){
				cout<<"Invalid record number : "<<record_number<<endl;
				cout<<"Expected field : "<<headers.size()<<endl;
				cout<<"AActual field : "<<row.size()<<endl;
			}
		}
		
	}
	// Display summary
	cout << "\n===== CONSISTENCY SUMMARY =====\n";

	cout << "Expected columns: "<< expected_column << "\n";
	cout << "Total data records: "<< record_number << "\n";
	cout << "Valid records: "<< valid_rows << "\n";
	cout << "Inconsistent records: "<< invalid_rows << "\n";
	cout << "Empty lines skipped: "<< empty_rows << "\n";
	
	cout<<"total number of column : "<<headers.size()<<endl;
	
	cout << "\nFirst 5 data rows:\n";
	file.clear();
	file.seekg(0);

	while (getline(file, line) && rowCount < 5)
	{
    stringstream ss(line);
    string value;

    cout << "Row " << rowCount + 1 << ": ";

    
	while (getline(ss, value, ','))
    {
        value = trim(value);
        cout << value << " | ";
    }

    cout << endl;
    rowCount++;
	}
	file.close();
	
	return 0;
}



