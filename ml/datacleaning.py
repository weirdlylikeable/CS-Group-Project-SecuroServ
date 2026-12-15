import pandas as pd


df =pd.read_csv("/home/abdul/xgboost-c-api-training/Data/Training/Wednesday-workingHours.pcap_ISCX_numeric.before_remove_46_47.pre_edit.csv")


df.columns=df.columns.str.strip()

# print(df.head())
# # x="BENIGN"
# df.drop(['Destination Port'],axis=1,inplace=True)
# df.drop((['Timestamp','Fwd URG Flags','Bwd URG Flags','Flow ID','RST Flag Count','FIN Flag Count']),axis=1,inplace=True)

# print(df['Label'][2])
# print(len(df['Label']))
# df['Label']=(df['Label']!="BENIGN").astype(int)
# X=df.copy()

# X.drop(["Label"],axis=1,inplace=True)
# print(X.head())
# X.to_csv("train.csv",index=False)
# df["Label"].to_csv("valida_lab.csv",index=False)

df1=pd.read_csv("/home/abdul/xgboost-c-api-training/train.csv")
print(df1.head())
df2=pd.read_csv("/home/abdul/xgboost-c-api-training/valida_lab.csv")
print(df2.head())
# print(df.head())


# df.to_csv('device_capture_5min.csv',index=False)

# print(df.head())s
# for y in range(len(df['Label'])-1):
#     if df['Label'][y]=="BENIGN":
#         df['Label'][y]=0
#     else:
#          df['Label'][y]=1
# print(df['Label'].head())

    # if (y==)

#first i am gone myself remove the prediction in efficient columns and than seperating the label and giving them a float value









