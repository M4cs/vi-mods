#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <cstdint>
#include <vector>
#include <algorithm>
#include <string>
#include <cmath>
#pragma comment(lib,"gdi32.lib")
#pragma comment(lib,"gdiplus.lib")
#pragma comment(lib,"user32.lib")
using namespace std;
namespace fs=std::filesystem;
namespace gp=Gdiplus;
#include <string_view>
#include <memory>
#include <utility>
#include <cstdio>
#include "selection.h"
wstring widen(const string& s){
    int n=MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),nullptr,0);
    wstring r(n,L' ');
    if(n)MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),r.data(),n);
    return r;
}

struct Model {wstring id,label,name,make;uint64_t hash;};
struct AssetId {uint64_t hash;string_view id,category;};
static constexpr AssetId vehicles[]={
#include "models.inc"
};
using Catalog=vector<Model>;
Catalog loadModels(fs::path dir){
    ifstream file(dir/"models.tsv");
    Catalog cars;
    for(string line;getline(file,line);){
        istringstream s(line);
        string a,b,c,d;
        if(!getline(s,a,'\t')||!getline(s,b,'\t'))continue;
        getline(s,c,'\t');getline(s,d,'\t');
        auto found=find_if(begin(vehicles),end(vehicles),[&](const auto& v){return v.id==a;});
        if(found!=end(vehicles))
            cars.push_back({widen(a),widen(b),widen(c.empty()?b:c),widen(d),found->hash});
    }
    return cars;
}
const Model* modelByHash(const Catalog& cars,uint64_t hash){
    for(auto& car:cars)if(car.hash==hash)return &car;
    return nullptr;
}
wstring storedName(const Model& car,uint32_t vehicle){
    if(vehicle==scooter::invalid)return {};
    wchar_t suffix[16]{};
    swprintf_s(suffix,L"-%08X",vehicle);
    return car.id+suffix;
}
