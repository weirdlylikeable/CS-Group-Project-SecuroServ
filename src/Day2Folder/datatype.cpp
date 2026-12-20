#include <iostream>
#include <fstream>
#include <sstream>
#include <cstdlib>
#include <vector>
#include <string>
#include <cerrno>
#include <algorithm>
#include <cctype>

using namespace std;

string trim(string value){
	size_t start = value.find_first_not_of(" \t\r\n");
	if (start==string::npos){
		return "";
		
	}
	size_t end = value.find_last_not_of(" \t\r\n");
	if (end==string::npos){
		return "";
	}
	return value.substr(start,end-start+1);
}

bool isInteger(string value){
	if(value.empty()){
		return false;
	}
	errno = 0;
	
	char* end = nullptr;
	
	strtoll(value.c_str(),&end,10);
	return (end != value.c_str() && *end == '\0' && errno != ERANGE);
	
}
	
bool isNumeric(string value){
	if(value.empty()){
		return false;
	}
	errno = 0;
	
	char* end = nullptr;
	
	strtod(value.c_str(),&end);
	return (end != value.c_str() && *end == '\0' && errno != ERANGE);
	
}

string lowercase(string value){
	transform(value.begin(),value.end(),value.begin(),[](unsigned char c)
	{
		return tolower(c);
	});
	return value;
}

int specificValue(string value){
	value = lowercase(trim(value));
	if(value == "nan" || value == "+nan" || value == "-nan"){
		return 1;
	}else if(value == "inf" || value == "+inf" || value == "infinity" || value == "+infinity"){
		return 2;
	}else
	if(value == "-inf" || value == "-infinity"){
		return 3;
	}else{
		return 0;
	}
}
	
struct columnData
	{
		long long integerCount = 0;
		long long floatCount = 0;
		long long textCount = 0;
		long long emptyCount = 0;
		long long nanCount = 0;
		long long infinityCount = 0;
		long long negativeInfinityCount = 0;
	};
	
int main(){
	ifstream file("data/monday.csv");
	
	if(!file.is_open()){
		cout<<"File didn't open"<<endl;
	}
	string line;
	
	vector<string> headers;
	
	getline(file,line);
	
	string value;
	stringstream streamheaders(line);
	while(getline(streamheaders,value, ',')){
		headers.push_back(trim(value));
	}
	int totalColumns = headers.size();
	
	vector<columnData> stats(totalColumns);
	
	int totalRecords = 0;
	int invalidRecords = 0;
	
	while(getline(file,line)){
		if(trim(line).empty())
		continue;
		
		vector<string> rows;
		
		stringstream streamrows(line);
		
		while(getline(streamrows,value,',')){
			rows.push_back(trim(value));	
		}
		
		if(rows.size()!= totalColumns){
			invalidRecords++;
			continue;
		}
		totalRecords++;
		
		
		for(int i=0;i<totalColumns;i++){
			int special = specificValue(rows[i]);
			
			if(special == 1){
				stats[i].nanCount++;
			}else if(special ==2){
				stats[i].infinityCount++;
			}else if(special ==3){
				stats[i].negativeInfinityCount++;
			}else if(rows[i].empty()){
				stats[i].emptyCount++;
			
			}else if(isInteger(rows[i])){
				stats[i].integerCount++;
			
			}else if(isNumeric(rows[i])){
				stats[i].floatCount++;
			
			}else {
				stats[i].textCount++;
			}
			
			
		}
	}
	 cout << "Total columns: "<< totalColumns << endl;

    cout << "Valid records: "<< totalRecords << endl;

    cout << "Invalid records: "<< invalidRecords << endl;
     
	 for(int i=0;i<totalColumns;i++){
	 	cout << "NaN values: "<< stats[i].nanCount << endl;

		cout << "Positive infinity: "<< stats[i].infinityCount << endl;

		cout << "Negative infinity: "<< stats[i].negativeInfinityCount << endl;
		
	 	cout << "\nColumn " << i + 1<< ": " << headers[i] << endl;

        cout << "Integer values: "<< stats[i].integerCount << endl;

        cout << "Floating-point values: "<< stats[i].floatCount << endl;

        cout << "Text values: "<< stats[i].textCount << endl;

        cout << "Empty values: "<< stats[i].emptyCount << endl;
	 }    
         
	file.close();
	
	return 0;
}
	
	
