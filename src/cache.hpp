#pragma once
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <list>
#include <map>
#include <mutex>
#include <sstream>
#include <unordered_map>
#include <filesystem>
using namespace std;
using Millis = long long;
inline Millis now_ms(){
    return chrono::duration_cast<chrono::milliseconds>(chrono::system_clock::now().time_since_epoch()).count();
}

// Every public operation is serialized. The list front is the most recent key.
class Cache {
    using Expiry = multimap<Millis,string>;
    struct Item {string value; list<string>::iterator pos; Expiry::iterator timer;};
    list<string> lru;
    Expiry timers;
    unordered_map<string,Item> items;
    mutex lock_;
    size_t capacity, bytes=0;
    long long hits=0, misses=0, writes=0, evicted=0, expired=0, deletes=0;
    string file;
    bool dirty=false, saveError=false;
    Millis lastSave=0;
    void removeKey(string key){
        auto &v=items.at(key);
        bytes-=key.size()+v.value.size();
        lru.erase(v.pos);
        if(v.timer!=timers.end()) timers.erase(v.timer);
        items.erase(key);
        dirty=true;
    }
    void purge(Millis t){
        while(!timers.empty() && timers.begin()->first<=t){
            removeKey(timers.begin()->second);
            ++expired;
        }
    }
    void insert(const string &key,const string &val,Millis until){
        if(items.count(key)) removeKey(key);
        if(items.size()==capacity){removeKey(lru.back()); ++evicted;}
        lru.push_front(key);
        auto timer=until ? timers.emplace(until,key) : timers.end();
        items.emplace(key,Item{val,lru.begin(),timer});
        bytes+=key.size()+val.size();
        dirty=true;
    }
    Millis deadline(const Item &v) const{
        return v.timer==timers.end()?0:v.timer->first;
    }
    bool save(){
        string temp=file+".tmp";
        ofstream out(temp,ios::binary|ios::trunc);
        out<<"CC1 "<<items.size()<<'\n';
        for(auto i=lru.rbegin();i!=lru.rend();++i){
            const auto &v=items.at(*i);
            out<<deadline(v)<<' '<<quoted(*i)<<' '<<quoted(v.value)<<'\n';
        }
        out.close();
        error_code ec;
        if(out) filesystem::rename(temp,file,ec);
        if(!out || ec){saveError=true;return false;}
        lastSave=now_ms();dirty=saveError=false;
        return true;
    }
    string stats() const{
        ostringstream s;
        s<<"{\"keys\":"<<items.size()<<",\"capacity\":"<<capacity<<",\"bytes\":"<<bytes
         <<",\"hits\":"<<hits<<",\"misses\":"<<misses<<",\"writes\":"<<writes
         <<",\"evicted\":"<<evicted<<",\"expired\":"<<expired<<",\"deletes\":"<<deletes
         <<",\"timers\":"<<timers.size()<<",\"lastSave\":"<<lastSave
         <<",\"dirty\":"<<dirty<<",\"saveError\":"<<saveError<<"}";
        return s.str();
    }
public:
    Cache(size_t cap,string path):capacity(cap),file(path){
        if(!filesystem::exists(file))return;
        ifstream in(file,ios::binary);
        string magic,key,value;
        size_t n;
        Millis until,t=now_ms();
        if(!(in>>magic>>n)||magic!="CC1"||n>capacity)
            throw runtime_error("Invalid snapshot or capacity smaller than snapshot");
        for(size_t i=0;i<n;++i){
            if(!(in>>until>>quoted(key)>>quoted(value))||items.count(key)||key.empty())
                throw runtime_error("Invalid snapshot record");
            if(!until||until>t) insert(key,value,until);
        }
        if(!(in>>ws).eof())throw runtime_error("Invalid snapshot trailer");
        dirty=false;
    }
    void tick(bool flush){
        lock_guard<mutex> guard(lock_);
        purge(now_ms());
        if(flush&&dirty) save();
    }
    string run(const string &line){
        istringstream in(line);
        string op,k,v,junk;
        in>>op;
        for(char &c:op)c=char(toupper((unsigned char)c));
        lock_guard<mutex> guard(lock_);
        auto t=now_ms();
        purge(t);
        if(op=="PING")return "PONG";
        if(op=="STATS")return stats();
        if(op=="SAVE")return save()?"OK":"ERR snapshot write failed";
        if(!(in>>quoted(k))||k.empty()||k.size()>256)return "ERR key required (1-256 bytes)";
        if(op=="SET"){
            if(!(in>>quoted(v))||v.size()>16384)return "ERR value required (max 16384 bytes)";
            Millis ttl=0;
            if(!(in>>ws).eof()&&(!(in>>ttl)||ttl<1||ttl>31536000000LL||in>>junk))
                return "ERR TTL must be 1..31536000000 milliseconds";
            insert(k,v,ttl?t+ttl:0);
            ++writes;
            return "OK";
        }
        if(in>>junk)return "ERR extra arguments";
        auto it=items.find(k);
        if(op=="GET"){
            if(it==items.end()){++misses;return "NIL";}
            ++hits;
            lru.splice(lru.begin(),lru,it->second.pos);
            dirty=true;
            return "VALUE "+it->second.value;
        }
        if(op=="DEL"){
            if(it==items.end())return "0";
            removeKey(k);++deletes;return "1";
        }
        if(op=="TTL"){
            if(it==items.end())return "-2";
            auto d=deadline(it->second);
            return d?to_string(d-t):"-1";
        }
        return "ERR unknown command";
    }
};
