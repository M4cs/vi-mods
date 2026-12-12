#pragma once
#include "ocr.h"
wstring widen(const string& s){
    int n=MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),nullptr,0);
    wstring r(n,L' ');
    if(n)MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),r.data(),n);
    return r;
}
wstring norm(wstring name){
    wstring out;
    for(auto c:name){
        c=towlower(c);
        if(c>=L'A'&&c<=L'Z')c+=32;
        if(c==L'é'||c==L'è')c=L'e';
        if(c==L'ö')c=L'o';
        if(c==L'ü')c=L'u';
        if(c==L'ï')c=L'i';
        if((c>=L'a'&&c<=L'z')||(c>=L'0'&&c<=L'9'))out+=c;
    }
    return out;
}
int distanceOf(wstring const& a,wstring const& b){
    vector<int> d(b.size()+1);
    for(int j=0;j<int(d.size());++j)d[j]=j;
    for(wchar_t c:a){
        int prev=d[0]++;
        for(int j=1;j<int(d.size());++j){
            int next=d[j];
            d[j]=min({prev+(c!=b[j-1]),d[j-1]+1,d[j]+1});
            prev=next;
        }
    }
    return d.back();
}
struct Model {wstring id,label,name,make;vector<wstring> aliases;};
using Catalog=vector<Model>;
Catalog loadModels(fs::path dir){
    ifstream file(dir/"models.tsv");
    Catalog cars;
    for(string line;getline(file,line);){
        istringstream s(line);
        string a,b,c,d;
        if(!getline(s,a,'\t')||!getline(s,b,'\t')||a.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-")!=string::npos)continue;
        getline(s,c,'\t');getline(s,d,'\t');
        Model m{widen(a),widen(b),widen(c.empty()?b:c),widen(d)};
        wstring name=norm(m.name);
        m.aliases={name,norm(m.label),norm(m.id)};
        if(name.size()>4&&iswdigit(name[0])&&iswdigit(name[1]))m.aliases.push_back(name.substr(2));
        cars.push_back(m);
    }
    ifstream custom(dir/"aliases.tsv");
    for(string line;getline(custom,line);){
        auto tab=line.find('\t');
        if(tab!=string::npos)for(auto& car:cars)if(car.id==widen(line.substr(0,tab)))car.aliases.insert(car.aliases.begin(),norm(widen(line.substr(tab+1))));
    }
    return cars;
}
const Model* match(Catalog const& cars,wstring text){
    auto q=norm(text);
    if(q.size()<2||q.size()>45||q==L"garage"||q==L"empty")return nullptr;
    int best=10000; const Model* found=nullptr;
    for(auto& car:cars)for(size_t i=0;i<car.aliases.size();i++){
        auto& key=car.aliases[i];
        int limit=q.size()<=3?0:q.size()<=7?1:q.size()<=12?2:3;
        if(key.empty()||abs(int(key.size())-int(q.size()))>limit)continue;
        int edits=distanceOf(q,key);
        if(edits>limit)continue;
        int score=edits*10+(i>0?int(i):0);
        if(score<best){found=&car;best=score;}
    }
    return found;
}
const Model* readRow(OcrEngine const& engine,Catalog const& cars,Buffer& view,Row const& row){
    for(int mode=0;mode<=2;mode++){
        auto tile=straighten(view,row,mode);
        auto lines=recognize(engine,tile);
        wstring full;
        for(auto &l:lines)full+=l.text;
#ifdef CHECK
        wprintf(L" OCR(%d) [%ls]",mode,full.c_str());
#endif
        if(auto m=match(cars,full))return m;
    }
    return nullptr;
}
