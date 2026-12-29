#pragma once
#include <map>
#include <vector>
#include <string>
#include <set>
#include <cstring>
#include <algorithm>
#include <filesystem>
#define FILE_READ "r"
#define FILE_WRITE "w"
#define CARD_NONE 0
struct File {std::vector<uint8_t>* data=nullptr;unsigned pos=0;bool shortWrite=false;explicit operator bool() const{return data!=nullptr;} bool isDirectory(){return false;} size_t size(){return data?data->size():0;} size_t read(uint8_t*p,size_t n){if(!data)return 0;n=std::min(n,data->size()-pos);memcpy(p,data->data()+pos,n);pos+=n;return n;} size_t write(const uint8_t*p,size_t n){if(!data)return 0;if(shortWrite)n/=2;data->insert(data->end(),p,p+n);return n;}void flush(){}void close(){} };
struct SDMock {std::map<std::string,std::vector<uint8_t>> files;std::set<std::string> dirs;bool mounted=true,shortWrite=false; std::string root; unsigned existsCalls=0,readOpens=0; const char *mountpoint(){return root.c_str();} bool begin(int,SPIClass&,unsigned){return mounted;} void end(){} int cardType(){return mounted?1:0;} bool exists(const char*p){existsCalls++;return mounted&&(files.count(p)||dirs.count(p));} bool mkdir(const char*p){if(!mounted)return false;dirs.insert(p);if(!root.empty())std::filesystem::create_directories(root+p);return true;} bool remove(const char*p){return mounted&&files.erase(p);} File open(const char*p,const char*mode){if(!mounted)return {};if(*mode=='r'){readOpens++;auto it=files.find(p);if(it==files.end())return {};return {&it->second,0,false};}return {&files[p],0,shortWrite};} };
inline SDMock SD;
