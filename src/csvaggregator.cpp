#include <iostream>
#include <vector>
#include <fstream>
#include <sstream>
#include <string>
#include <regex>
#include "/home/abdul/netcanvas.project/CS-Group-Project-SecuroServ/src/csvaggregator.h"
using namespace std;
vector <vector<int>> culminat(vector <vector<string>>& x,vector <vector<int>>& a);

// vector <vector<string>> forwardpass(std::ifstream& n);
// std::vector<int> totalpairs(vector <vector<string>>& x);
// vector<vector<int>> indiappear(vector <vector<string>>& x);
// bool Regex(std::string n,std::string m);
int main(){

    std::ifstream notes1("/home/abdul/netcanvas.project/CS-Group-Project-SecuroServ/src/Wednesday-workingHours.pcap_ISCX.csv");
    // std::vector<vector<int>> count;
    // std::vector<int> paired;
    vector<vector<string>>agr=forwardpass(notes1);
    notes1.close();
    // forwardpass(notes1);
    // cout<<columns(notes1)[0].size()<<endl;
    // int fwdsize=columns(notes1)[0].size();
    // int bwdsize=columns(notes1)[1].size();
    // for (int m=0;m<fwdsize;m++){
    //      cout<<columns(notes1)[0][m]<<endl;
    // }
    // for (int n=0;n<bwdsize;n++){
    //     cout<<columns(notes1)[1][n]<<endl;
    // }
    // culminat(vector <vector<string>>& x,)
    // cout<<"so fuckin first IP pair have arrived this much: "<<totalpairs(agr)[0]<<endl;
    // cout<<"so the pairs ocount is: "<<(indiappear(agr)[0][2])<<endl;
    vector <vector<int>> sumo=columns(notes1);
    // cout<<columns(notes1)[0][4]<<endl;

    cout<<culminat(agr,sumo)[0][1]<<endl;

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
    //so it is to be noted that specific size initilize it properly and also to see how can i predict the passages
    int i=0;
    int k=0;
    int j=0;

    while (std::getline(n,line)){
        stringstream ss(line);
        i++;
        vector <string> row1;
        while(std::getline(ss,numer,',')){
            j++;
            const regex forward(R"(\bfwd\b)",regex_constants::icase);
            const regex backward(R"(\bbwd\b)",regex_constants::icase);
            row1.push_back(numer);
            if (i==1){
              k++;
            }
        }
        collect.push_back(std::move(row1));
    }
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
    vector<vector<int>> result(2);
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
        for (int n=1;n<=x.size()-1;n++){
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
vector <vector<int>> columns(std::ifstream& n){

    std:: string line;
    std::string numer;
    vector <vector<int>> hold1(2);
    int i=0;
    int k=0;
    int j=0;

    while (std::getline(n,line)){
        stringstream ss(line);
        i++;
        while(std::getline(ss,numer,',')){
            j++;
            const regex forward(R"(\bfwd\b)",regex_constants::icase);
            const regex backward(R"(\bbwd\b)",regex_constants::icase);
            if (regex_search(numer,forward)){
                hold1[0].push_back(j);
            }
            if (regex_search(numer,backward)){
                hold1[1].push_back(j);
            }
            if (i==1){
              k++;
            }

        }
        if (i==1){
            break;
        }
    }

    return hold1;
}
//ok so now the ip scanning and data accumulation must take place for that just get to an ip and than scan the downward columns of both 1 and 3 and if ou find that the ip came again ,just go to the respective columns and get the data added in the given row so keep the row in check as well
//check for row while scanning and than iterate over all m in corresponding from a taget vector,
//it needs the attr and also the hold1
vector <vector<int>> culminat(vector <vector<string>>& x,vector <vector<int>>& a){
    vector <vector<int>> totfow(2);
    int sumfor=0;
    int sumback=0;

    for (int m=1;m<x.size();m++){
        for (int n=1;n<x.size()-1;n++){
             if (x[m][1]==x[n][3] || x[m][1]==x[n][1]){
                for (int l=0;l<m;l++){
                    if (x[m][1]==x[l][1] || x[m][1]==x[l][3])
                {
                    continue;
                }
                else{
                    cout<<a[0][5]<<endl;
                    for (int i=0;i<a[0].size();i++){
                        sumfor=sumfor+std::stoi(x[m][a[0][i]]);
                    }
                }

                }

             }
        }
        totfow[0].push_back(sumfor);
    }
for (int m=1;m<x.size();m++){
    for (int n=1;n<x.size()-1;n++){
            if (x[m][3]==x[n][1] || x[m][3]==x[n][3]){
                for (int l=0;l<m;l++){
                    if ((x[m][3]==x[l][3] || x[m][3]==x[l][1]))
                {
                    continue;
                }
                else{
                    cout<<a[1][5]<<endl;
                    for (int i=0;i<a[1].size();i++){
                        sumback=sumback+std::stoi(x[m][a[1][i]]);
                    }
                }

                }

             }
        }
        totfow[1].push_back(sumback);
    }
    return totfow;
}
// int summation(,int m,int n){
//     static int x=0;
//     for (int i=0;i<)
//     //so the hold1 iteration gives us m value and here we go to that value as x[n+1][mth]+sum;


// }



