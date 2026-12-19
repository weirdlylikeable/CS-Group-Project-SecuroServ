#include <iostream>
#include <fstream>
#include <sstream>
#include <cstdlib>
#include <vector>
#include <string>
#include <cerrno>
#include <algorithm>
#include <cctype>
#include<map>
#include<set>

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

struct Dataset{
	vector<string> headers;
	vector<vector<string>> rows;
	
	int invalidRecords = 0;
};

vector<string> splitCSVLine(string line){
	vector<string> values;
	string value;
	stringstream ss(line);
	while(getline(ss,value,',')){
		values.push_back(trim(value));
	}
	
	if(!line.empty()&&line.back()==','){
		values.push_back("");
	}
	
	return values;
}

bool loadDataset(string filename, Dataset &data){
	ifstream file(filename);
	if(!file.is_open()){
		cout<<"Error : Cannot open : "<<filename<<endl;
		return false;
	}
	
	string line;
	if(!getline(file,line)){
		cout<<"Dataset is empty : "<<filename<<endl;
		return false;
	}
	
	data.headers=splitCSVLine(line);
	while(getline(file,line)){
		if(trim(line).empty()){
			continue;
		}
		
		vector<string> row=splitCSVLine(line);
		if(row.size() != data.headers.size()){
			data.invalidRecords++;
			continue;
		}
		data.rows.push_back(row);
	}
	file.close();
	
	return true;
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
	
	
vector<string> getRequiredColumns() {

    return {"Source IP","Source Port","Destination IP","Protocol",
	"Flow Duration","Total Fwd Packets","Total Backward Packets","Total Length of Fwd Packets","Total Length of Bwd Packets",
	"Fwd Packet Length Max","Fwd Packet Length Min","Fwd Packet Length Mean","Fwd Packet Length Std",
	"Bwd Packet Length Max","Bwd Packet Length Min","Bwd Packet Length Mean","Bwd Packet Length Std",
	"Flow Bytes/s","Flow Packets/s",
	"Flow IAT Mean","Flow IAT Std","Flow IAT Max","Flow IAT Min",
	"Fwd IAT Total","Fwd IAT Mean","Fwd IAT Std","Fwd IAT Max","Fwd IAT Min",
	"Bwd IAT Total","Bwd IAT Mean","Bwd IAT Std","Bwd IAT Max",
	"Bwd PSH Flags","Fwd Header Length","Bwd Header Length",
	"Fwd Packets/s","Bwd Packets/s",
	"Min Packet Length","Max Packet Length","Packet Length Mean","Packet Length Std","Packet Length Variance",
    "SYN Flag Count","PSH Flag Count","ACK Flag Count","ECE Flag Count",
    "Down/Up Ratio","Average Packet Size","Avg Fwd Segment Size","Avg Bwd Segment Size","Bwd Avg Bulk Rate",
    "Subflow Fwd Packets","Subflow Fwd Bytes","Subflow Bwd Packets","Subflow Bwd Bytes",
    "Init_Win_bytes_forward","Init_Win_bytes_backward","act_data_pkt_fwd","min_seg_size_forward",
    "Active Mean","Active Std","Active Max","Active Min",
	"Idle Mean","Idle Std","Idle Max","Idle Min","Label"
    };
}
bool removeUnwantedColumns(Dataset &data, const vector<string> &requiredColumns){
	vector<int> columnIndexes;
	
	for(int i= 0;i<requiredColumns.size();i++){
		auto it=find(data.headers.begin(),data.headers.end(),requiredColumns[i]);
		
		if(it==data.headers.end()){
			cout<<"Missing column: "<<requiredColumns[i]<<endl;
			return false;
		}
		
		int index=it-data.headers.begin();
		columnIndexes.push_back(index);
	}
	
	for(auto &row :data.rows){
		vector<string> selectRow;
		for(int index : columnIndexes){
			selectRow.push_back(row[index]);
		}
		row.swap(selectRow);
	}
	
	data.headers= requiredColumns;
	
	return true;
}


map<string, int> createLabelMapping(const Dataset &tuesday,const Dataset &wednesday){
    map<string, int> mapping = {
        {"BENIGN", 0},
        {"DoS Hulk", 1},
        {"DoS GoldenEye", 2},
        {"DoS slowloris", 3},
        {"DoS Slowhttptest", 4},
        {"Heartbleed", 5}
    };

    set<string> allLabels;
	int labelIndex = tuesday.headers.size() - 1;

    for (const auto &row : tuesday.rows) {
        allLabels.insert(trim(row[labelIndex]));
    }

    for (const auto &row : wednesday.rows) {
        allLabels.insert(trim(row[labelIndex]));
    }
	int nextNumber = 6;

    for (const string &label : allLabels) {

        if (mapping.find(label) == mapping.end()) {
            mapping[label] = nextNumber++;
        }
    }

    return mapping;
}

bool convertLabels(Dataset &data, const map<string,int> &mapping){
	int labelIndex = data.headers.size()-1;
	
	for(auto &row : data.rows){
		string label=trim(row[labelIndex]);
		auto it=mapping.find(label);
		
		if(it==mapping.end()){
			cout<<"Unknown label : "<<label<<endl;
			return false;
		}
		row[labelIndex]=to_string(it->second);
	}
	
	return true;
}

bool writeCSV(string filename,Dataset &data){
	ofstream file("CleanData.csv");
	
	if(!file.is_open()){
		cout<<"Cannot create file: "<<filename<<endl;
		return false;
		
	}
	
	for(int i=0;i<data.headers.size();i++){
		file<<data.headers[i];
		if(i!=data.headers.size()-1){
			file<<",";
		}
	}
	
	file<<"\n";
	
	for(const auto &row : data.rows){
		for(int i=0;i<row.size();i++){
		file<<row[i];
		if(i!=row.size()-1)
		file<<",";
		}
		file<<"\n";
	}
	file.close();
	
	return true;
}	
int main(){
    Dataset dataset1;
    Dataset dataset2;
    
    bool first=loadDataset("data/Tuesday-WorkingHours.pcap_ISCX.csv",dataset1);
    
    
    bool second=loadDataset("data/Wednesday-workingHours.pcap_ISCX.csv",dataset2);
    
    if(!first||!second){
    	cout<<"Dataset loading failed!"<<endl;
    	return 1;
    	
	}
	
	vector<string> requiredColumns=getRequiredColumns();
	
	bool tuesdayResult = removeUnwantedColumns(dataset1,requiredColumns);
	
	bool wednesdayResult = removeUnwantedColumns(dataset2,requiredColumns);
	
	if(!tuesdayResult||!wednesdayResult){
		cout<<"Column selection failed!"<<endl;
		return 1;
	}
	
	map<string, int> labelMapping=createLabelMapping(dataset1,dataset2);
	
	bool third = convertLabels(dataset1,labelMapping);
	
	bool forth = convertLabels(dataset2, labelMapping);
	
	if(!third|| !forth){
		cout<<"Label conversation failed!"<<endl;
		return 1;
	}
	
	cout<<"========Dataset 1========"<<endl;
	
	cout<<"Tuesday Columns : "<<dataset1.headers.size()<<endl;
	
	cout<<"Tuesday records : "<<dataset1.rows.size()<<endl;
	
    
    cout<<"Wednesday Columns : "<<dataset2.headers.size()<<endl;
	
	cout<<"Wednesday records : "<<dataset2.rows.size()<<endl;
	
    for(int i=0 ;i<dataset1.headers.size();i++){
    	cout<<i+1<<"."<<dataset1.headers[i]<<endl;
	}
	if(dataset1.headers == dataset2.headers){
		
		cout<<"\n Both datasets have hte same headers."<<endl;
	}else{
		
		cout<<"\n Dataset headers do not match!"<<endl;
	}
	
	cout << "\n===== ATTACK LABEL MAPPING =====" << endl;

	for (const auto &item : labelMapping) {
    cout << item.second << " : " << item.first << endl;
	}
	
	// Verify attack labels

/*bool attack1 = verifyAttackLabels(dataset1);
bool attack2 = verifyAttackLabels(dataset2);

if (!attack1 || !attack2)
{
    cout << "Required attacks are missing!" << endl;
    return 1;
}
*/
// Generate processed CSV files

bool save1 = writeCSV(
    "output/Tuesday_processed.csv",
    dataset1
);

bool save2 = writeCSV(
    "output/Wednesday_processed.csv",
    dataset2
);

if (!save1 || !save2)
{
    cout << "CSV generation failed!" << endl;
    return 1;
}

cout << "Both CSV files generated successfully!" << endl;
	return 0;
}
	
	
