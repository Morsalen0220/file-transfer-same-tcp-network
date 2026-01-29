#include <winsock2.h>
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <string.h>

#pragma comment(lib,"ws2_32.lib")

#define UDP_PORT 7777
#define TCP_PORT 9000
#define BUF 65536

int recv_all(SOCKET s, char *buf, int len){
    int r = 0;
    while(r < len){
        int n = recv(s, buf + r, len - r, 0);
        if(n <= 0) return -1;
        r += n;
    }
    return r;
}

int main(){
    WSADATA w; WSAStartup(MAKEWORD(2,2),&w);

    char dir[MAX_PATH];
    BROWSEINFO bi={0};
    LPITEMIDLIST id = SHBrowseForFolder(&bi);
    if(!id) return 0;
    SHGetPathFromIDList(id, dir);

    while(1){
        /* UDP wait */
        SOCKET udp = socket(AF_INET,SOCK_DGRAM,0);
        struct sockaddr_in u={0};
        u.sin_family=AF_INET;
        u.sin_port=htons(UDP_PORT);
        u.sin_addr.s_addr=INADDR_ANY;
        bind(udp,(SOCKADDR*)&u,sizeof(u));

        struct sockaddr_in sender;
        int sl=sizeof(sender);
        char tmp[16];
        recvfrom(udp,tmp,16,0,(SOCKADDR*)&sender,&sl);
        closesocket(udp);

        /* TCP connect */
        SOCKET tcp = socket(AF_INET,SOCK_STREAM,0);
        int bufsize = 8*1024*1024;
        setsockopt(tcp,SOL_SOCKET,SO_RCVBUF,(char*)&bufsize,sizeof(bufsize));

        sender.sin_port = htons(TCP_PORT);
        connect(tcp,(SOCKADDR*)&sender,sizeof(sender));

        int fname_len;
        recv_all(tcp,(char*)&fname_len,sizeof(int));

        char fname[MAX_PATH];
        recv_all(tcp,fname,fname_len);

        long long size;
        recv_all(tcp,(char*)&size,sizeof(long long));

        char path[MAX_PATH];
        sprintf(path,"%s\\%s",dir,fname);
        FILE *f = fopen(path,"wb");

        char buf[BUF];
        long long rcv = 0;
        int n;
        while(rcv < size && (n = recv(tcp,buf,BUF,0)) > 0){
            fwrite(buf,1,n,f);
            rcv += n;
        }

        fclose(f);
        closesocket(tcp);
        /* loop again – always waiting */
    }
}
