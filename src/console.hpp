#pragma once
// Native companion console. Fresh connections allow unlimited time between commands.
int console(int port){
    WSADATA w;
    if(WSAStartup(MAKEWORD(2,2),&w))return 1;
    sockaddr_in addr{};
    addr.sin_family=AF_INET;addr.sin_port=htons(port);addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    cout<<"CacheCraft | SET key \"value\" [ttl_ms] | GET key | TTL key | DEL key | STATS | SAVE | EXIT\n";
    string line;
    while(cout<<"cache> " && getline(cin,line)){
        if(line=="EXIT"||line=="exit")break;
        if(line.empty())continue;
        SOCKET s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
        if(connect(s,(sockaddr*)&addr,sizeof(addr))!=0){
            cerr<<"Start the local CacheCraft server first.\n";closesocket(s);continue;
        }
        DWORD ms=5000;
        setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,(char*)&ms,sizeof(ms));
        string reply;
        if(sendAll(s,"CACHECRAFT 1\n"+line+"\n")){
            char buf[4096];
            while(count(reply.begin(),reply.end(),'\n')<2){
                int len=recv(s,buf,sizeof(buf),0);
                if(len<=0)break;
                reply.append(buf,len);
            }
        }
        closesocket(s);
        if(reply.size()>3&&reply.substr(0,3)=="OK\n")cout<<reply.substr(3);
        else cerr<<"No response\n";
    }
    WSACleanup();return 0;
}
