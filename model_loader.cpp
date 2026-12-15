#include <iostream>
#include <fstream>
#include <string>
#include <sstream>
#include <vector>
#include <cmath>
using namespace std;
#include <xgboost/c_api.h>
vector<vector<float>> datahold(std::ifstream &x,std::string n);
int main(){
// std::ifstream notes("/home/abdul/xgboost-c-api-training/Data/Training/Wednesday-workingHours.pcap_ISCX_numeric.before_remove_46_47.csv");
// std::ifstream notes1("/home/abdul/xgboost-c-api-training/train.csv");

    // std::string LINE1;
    // std::string LINE;
    // datahold(notes,LINE);s

DMatrixHandle dtrain;
DMatrixHandle dvalidation;
const char* config = R"({"uri": "train.csv?format=csv&label_column=0", "missing": -999.0, "silent": 1})";
const char* val_config1 = R"({"uri": "VALIDATE.csv?format=csv&label_column=0", "missing": -999.0, "silent": 1})";
// int re = XGDMatrixCreateFromMat(
//     datahold(notes,LINE)[0].data(), num_rows, num_colu, NAN, &dtrain
// );
// datahold(notes1,LINE1);
int re1 = XGDMatrixCreateFromURI(config, &dtrain);
int re2 = XGDMatrixCreateFromURI(val_config1,&dvalidation);
if (re1 != 0) {
    cerr << "Matrix creation failed: "
         << XGBGetLastError() << endl;
    return 1;
}

// re = XGDMatrixSetFloatInfo(config2,&dvalidate);

if (re2 != 0) {
    cerr << "Label assignment failed: "
         << XGBGetLastError() << endl;

    XGDMatrixFree(dtrain);
    return 1;
}
// X.clear();
// X.shrink_to_fit();
// y.clear();
// y.shrink_to_fit();


// XGDMatrixFree(dtrain);
    BoosterHandle booster;
    // XGBoosterSetParam(booster, "device", use_gpu ? "cuda" : "cpu");
    const char* eval_names[2]={"dtrain","dvalidation"};

    XGBoosterCreate(&dtrain,1,&booster);
    XGBoosterSetParam(booster,"objective","multi:softprob");
    XGBoosterSetParam(booster,"tree_method","hist");
    XGBoosterSetParam(booster,"gamma","1");
    XGBoosterSetParam(booster,"max_depth","4");
    XGBoosterSetParam(booster,"min_child_weight","1");
    XGBoosterSetParam(booster, "eta", "0.1");
    // XGBoosterSetParam(booster, "scale_pos_weight","1");
    XGBoosterSetParam(booster, "eval_metric", "auc");
    XGBoosterSetParam(booster, "num_class", "6");
    const char* eval_result=NULL;
    DMatrixHandle cache[]={dtrain,dvalidation};

    for (int i=0; i<10;i++){
        // XGBoosterSetParam(booster, "eta", "0.3");
        int re=XGBoosterUpdateOneIter(booster,i,dtrain);
        if (re==1){
            cout<<XGBGetLastError()<<endl;
            return 1;
        }
        int eval=XGBoosterEvalOneIter(booster,i,cache,eval_names,2,&eval_result);
        if (eval==1){
            cout<<XGBGetLastError()<<endl;
            return 1;
        }
        cout<<"so the result of this boosting round is:"<<eval_result<<endl;

    }
    // XGBoosterEvalOneIter(booster,9,&eval_result);


    XGBoosterFree(booster);
    XGDMatrixFree(dvalidation);
    XGDMatrixFree(dtrain);


    return 0;

// XGDMatrixCreateFromURI("device_capture_5min.csv?format=csv&label_columns=78&has_header=1",&dtrain);

}
vector<vector<float>> datahold(std::ifstream &x,std::string n){
int num_rows=0;
int num_colu=67;
vector<vector<float>> result(2);
if (!x.is_open()){
    cerr<<"the file failed to open";
    return result;
}
std::string line;
std::string line1;
int i=1;
//the main datastrucure for this engine
DMatrixHandle dtrain;
DMatrixHandle dvalidation;
vector<float> X;
vector<float> y;

// stringstream ss(line);
// stringstream ssar(line);

while (std::getline(x,n)){
    stringstream ss(line);

    if (line.empty()){
        continue;

    }
    num_rows++;
    std::string value;
     int column=1;

    while(std::getline(ss,value,',')){
        // int column=1;

        if (num_rows==1){
            break;
        }

         if (column==68){
            y.push_back(std::stof(value));
            break;
        }
        try {

            float number=std::stof(value);
            if(!std::isfinite(number)){
                X.push_back(NAN);

            }
            else{
                X.push_back(number);

            }

        }
        catch(...){
            X.push_back(NAN);

        }
        column++;

    }
    // cout<<column<<endl;

}
// vector<vector<float>> result(2);
    result[0]=X;
    result[1]=y;
    return result;
}
