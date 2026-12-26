#define NOMINMAX
#include <winsock2.h>
#include <windows.h>
#include <thread>
#include <atomic>
#include <iostream>
#include "cache.hpp"

atomic<bool> running{true};
atomic<int> active{0};
BOOL WINAPI endRun(DWORD){running=false;return TRUE;}
bool sendAll(SOCKET sock,const string &msg){
    size_t sent=0;
    while(sent<msg.size()){
        int n=send(sock,msg.data()+sent,int(msg.size()-sent),0);
        if(n<=0)return false;
        sent+=n;
    }
    return true;
}
void web(SOCKET s,const string &request,Cache &cache){
    string body,type="text/plain",status="200 OK";
    if(request=="GET /stats HTTP/1.1"){
        body=cache.run("STATS");
        body.pop_back();
        body+=",\"clients\":"+to_string(active.load()-1)+"}";
        type="application/json";
    }else if(request=="GET / HTTP/1.1"||request=="GET /app.js HTTP/1.1"){
        bool js=request.find("app.js")!=string::npos;
        ifstream f(js?"ui/app.js":"ui/index.html",ios::binary);
        if(!f)status="404 Not Found";
        else body.assign(istreambuf_iterator<char>(f),{});
        type=js?"text/javascript":"text/html; charset=utf-8";
    }else status="404 Not Found";
    sendAll(s,"HTTP/1.1 "+status+"\r\nConnection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nContent-Type: "+type+"\r\nContent-Length: "+to_string(body.size())+"\r\n\r\n"+body);
}
void serve(SOCKET s,Cache &cache){
    DWORD timeout=15000;
    setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,(char*)&timeout,sizeof(timeout));
    setsockopt(s,SOL_SOCKET,SO_SNDTIMEO,(char*)&timeout,sizeof(timeout));
    int flag=1;
    setsockopt(s,IPPROTO_TCP,TCP_NODELAY,(char*)&flag,sizeof(flag));
    string buf;
    bool ready=false;
    char chunk[4096];
    while(running){
        int n=recv(s,chunk,sizeof(chunk),0);
        if(n<=0)break;
        buf.append(chunk,n);
        if(buf.size()>40000)break;
        if(!ready&&buf.rfind("GET ",0)==0){
            if(buf.find("\r\n\r\n")==string::npos)continue;
            web(s,buf.substr(0,buf.find('\r')),cache);
            return;
        }
        size_t pos;
        while((pos=buf.find('\n'))!=string::npos){
            string line=buf.substr(0,pos);
            buf.erase(0,pos+1);
            if(!line.empty()&&line.back()=='\r')line.pop_back();
            if(!ready){
                if(line!="CACHECRAFT 1")return;
                ready=true;
                if(!sendAll(s,"OK\n"))return;
            }else if(line.find('\r')!=string::npos||!sendAll(s,cache.run(line)+"\n"))return;
        }
    }
}
#include "console.hpp"
int main(int argc,char**argv) try{
    if(argc>1 && string(argv[1])=="--cli")return console(argc>2?stoi(argv[2]):7481);
    int port=argc>1?stoi(argv[1]):7481;
    int cap=argc>2?stoi(argv[2]):10000;
    if(port<1024||port>65535||cap<1||cap>1000000)throw runtime_error("Invalid port or capacity");
    WSADATA w;
    if(WSAStartup(MAKEWORD(2,2),&w))return 1;
    SOCKET listener=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    sockaddr_in addr{};
    addr.sin_family=AF_INET; addr.sin_port=htons(port); addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    if(::bind(listener,(sockaddr*)&addr,sizeof(addr))||listen(listener,64))
        throw runtime_error("Cannot listen on local port");
    auto db=make_shared<Cache>(cap,argc>3?argv[3]:"cache.snapshot");
    SetConsoleCtrlHandler(endRun,TRUE);
    cout<<"CacheCraft | http://127.0.0.1:"<<port<<" | "<<cap<<" keys | Ctrl+C to save and exit"<<endl;
    auto next=now_ms()+5000;
    while(running){
        fd_set r;FD_ZERO(&r);FD_SET(listener,&r);
        timeval wait{0,100000};
        if(select(0,&r,nullptr,nullptr,&wait)>0){
            SOCKET s=accept(listener,nullptr,nullptr);
            if(s!=INVALID_SOCKET){
                if(active>=64)closesocket(s);
                else{
                    ++active;
                    thread([s,db]{
                        try{serve(s,*db);}catch(const exception& e){cerr<<e.what()<<endl;}
                        closesocket(s);--active;
                    }).detach();
                }
            }
        }
        auto t=now_ms();
        db->tick(t>=next);
        if(t>=next)next=t+5000;
    }
    closesocket(listener);
    db->tick(true);
    return 0;
}catch(const exception&e){cerr<<e.what()<<endl;return 1;}

