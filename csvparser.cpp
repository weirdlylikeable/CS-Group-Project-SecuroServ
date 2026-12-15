#include <iostream>
using namespace std;
#include <vector>
#include <fstream>
#include <sstream>
#include <string>
#include <typeinfo>
// #include "/home/abdul/netcanvas.project/common/csvparser.h"
void forwardpass(std::ifstream& n);

int main(){
    std::ifstream notes("/home/abdul/netcanvas.project/GeneratedLabelledFlows/TrafficLabelling /Thursday-WorkingHours-Afternoon-Infilteration.pcap_ISCX.csv");

    forwardpass(notes);

    return 0;
    }
void forwardpass(std::ifstream& n){

    std:: string line;
    std::string numer;
    vector <vector<string>> collect;
    vector <string> row1;
    int i=0;
    int j=0;
    while (std::getline(n,line)){
        stringstream ss(line);
        i++;
        while(std::getline(ss,numer,',')){

                 row1.push_back(numer);
            if (i==1){
              j++;
            }
        }
        collect.push_back(std::move(row1));
    }
     std:: string a=" Source IP";
    std:: string b=" Destination IP";
    // cout<<collect[0][1]<<endl;
    // cout<<a.size()<<endl;
    // for (int k=0;k<collect.size();k++){
        for (int m=0;m<j;m++){
                cout<<collect[0][m]<<endl;
                cout<<"and its column is: "<<m<<endl;


// }

    }
}

