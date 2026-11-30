#include <iostream>
#include <vector>
#include <fstream>
#include <sstream>
#include <string>
#include <regex>
#include "/home/abdul/netcanvas.project/CS-Group-Project-SecuroServ/src/csvaggregator.h"


using namespace std;

// vector <vector<string>> forwardpass(std::ifstream& n);
// std::vector<int> totalpairs(vector <vector<string>>& x);
// vector<vector<int>> indiappear(vector <vector<string>>& x);
// bool Regex(std::string n,std::string m);
int main(){

    std::ifstream notes1("/home/abdul/netcanvas.project/CS-Group-Project-SecuroServ/src/Wednesday-workingHours.pcap_ISCX.csv");
    // std::vector<vector<int>> count;
    // std::vector<int> paired;
    vector <vector<string>> agr=forwardpass(notes1);
    forwardpass(notes1);


    // cout<<"so fuckin first IP pair have arrived this much: "<<totalpairs(agr)[0]<<endl;
    // cout<<"so the pairs ocount is: "<<(indiappear(agr)[0][2])<<endl;

    return 0;

}
/*the function are damn starting from here
where we all the useability







*/

std::vector<int> totalpairs(vector <vector<string>>& x){

    int m=1;
    std::vector<int>a(2*(x.size()),0);
    int n=1;
    for (;m<x.size();m++){
        for (;n<x.size();n++)
        {
             for (int l=n+1;l<x.size();l++){
                 if (x[n][3]==x[l][3]){
                     a[m-1]++;
                   }
                }
            }
    }
         return a;
}
vector <vector<string>> forwardpass(std::ifstream& n){

    std:: string line;

    std::string numer;
    vector <vector<string>> collect;
    vector <string> row1;
    vector <vector<string>> hold(2);
    //so it is to be noted that specific size initilize it properly and also to see how can i predict the passages
    int i=0;
    int k=0;
    // int j=0;

    while (std::getline(n,line)){
        stringstream ss(line);
        i++;
        while(std::getline(ss,numer,',')){
            // j++;
            const regex forward(R"(\bfwd\b)",regex_constants::icase);
            const regex backward(R"(\bbwd\b)",regex_constants::icase);
            if (regex_search(numer,forward)){
                // cout<<j<<numer<<endl;
                hold[0].push_back(numer);
            }
            if (regex_search(numer,backward)){
                // cout<<j<<numer<<endl;
                hold[1].push_back(numer);
                            // cout<<"there you go for forward: "<<hold[0][i]<<endl;
            }
            row1.push_back(numer);
            if (i==1){
              k++;
            }
        }
            // int m=0;
            // while (m<4){
            //     m++;

            // cout<<"there you go for forward: "<<hold[0][2]<<endl;
            // }
            // int i=0;
            // while (i<4){
            // cout<<"there you go for forward: "<<hold[0][1]<<endl;
                // i++;

        // }


        collect.push_back(std::move(row1));
    }
    for (int m=0;m<hold[1].size();m++){
        cout<<hold[1][m]<<endl;
    }
    cout<<"=======finished the fwd ==========="<<endl;

    for (int m=0;m<hold[0].size();m++){
        cout<<hold[0][m]<<endl;
    }
        cout<<"=======finished the bwd ==========="<<endl;

    //  std:: string a=" Source IP";
    // std:: string b=" Destination IP";
    // cout<<collect[0][1]<<endl;
    // cout<<a.size()<<endl;
    // for (int k=0;k<collect.size();k++){
        // for (int m=0;m<j;m++){
        //         cout<<collect[0][m]<<endl;
        //         cout<<"and its column is: "<<m<<endl;
        return collect;
}
//for my web i want to actually make the data of each ip on its appearance to be able to make sense
vector<vector<int>> indiappear(vector <vector<string>>& x){
    vector<vector<int>> result;
    //pick one ip in first and than see how it checks on its reappearance and maybe run two ip checks on each other simulatouly
    vector<int> count1(x.size(),0);
    vector<int> count2(x.size(),0);
    for (int m=1;m<x.size();m++){
        for (int n=1;n<x.size();n++){
             if (x[m][1]==x[n][3] || x[m][1]==x[n][1]){
                count1[m-1]++;
                //is i use some trick to find the fwd and bwd and their respective rows as well and columns which must be separatley determined
             }
        }
    }
    for (int m=1;m<x.size();m++){
        for (int n=1;n<x.size();n++){
             if (x[m][3]==x[n][1] || x[m][3]==x[n][3]){
                count2[m-1]++;
                //here commulation would be occuring
//it wont or cannot communicate with itself
             }
        }
    }
    result[0]=count1;
    result[1]=count2;
    return result;
}
bool Regex(std::string n,std::string m){

    regex pattern(R"(m)");
    smatch result;
    if (regex_search(n,result,pattern)){
        return true;
}
    else {
        return false;
    }
}


