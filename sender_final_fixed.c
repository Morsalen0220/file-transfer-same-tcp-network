#include <winsock2.h>
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <string.h>

#pragma comment(lib,"ws2_32.lib")
#pragma comment(lib,"comctl32.lib")

#define UDP_PORT 7777
#define TCP_PORT 9000
#define BUF 65536

HWND hProg, hText;
long long total_size = 0, sent_size = 0;
DWORD start_time;

/* -------- SAFE SEND -------- */
int send_all(SOCKET s, const char *buf, int len){
    int sent = 0;
    while(sent < len){
        int n = send(s, buf + sent, len - sent, 0);
        if(n <= 0) return -1;
        sent += n;
    }
    return sent;
}

void update_ui(){
    int percent = (int)((sent_size * 100LL) / total_size);
    if(percent > 100) percent = 100;

    SendMessage(hProg, PBM_SETPOS, percent, 0);

    DWORD now = GetTickCount();
    double sec = (now - start_time) / 1000.0;
    double speed = (sent_size / 1024.0 / 1024.0) / (sec > 0 ? sec : 1);

    char t[256];
    sprintf(t, "Sending... %d%%   Speed: %.2f MB/s", percent, speed);
    SetWindowText(hText, t);
}

DWORD WINAPI send_loop(LPVOID){
    while(1){
        char file_path[MAX_PATH] = {0};

        OPENFILENAME ofn = {0};
        ofn.lStructSize = sizeof(ofn);
        ofn.lpstrFile = file_path;
        ofn.nMaxFile = MAX_PATH;
        ofn.lpstrFilter = "All Files\0*.*\0";
        ofn.Flags = OFN_FILEMUSTEXIST;

        if(!GetOpenFileName(&ofn)){
            PostQuitMessage(0);
            return 0;
        }

        FILE *f = fopen(file_path,"rb");
        if(!f) continue;

        _fseeki64(f,0,SEEK_END);
        total_size = _ftelli64(f);
        _fseeki64(f,0,SEEK_SET);

        char *fname = strrchr(file_path,'\\');
        fname = fname ? fname+1 : file_path;
        int fname_len = strlen(fname) + 1;

        /* UDP broadcast */
        SOCKET udp = socket(AF_INET,SOCK_DGRAM,0);
        BOOL b = 1;
        setsockopt(udp,SOL_SOCKET,SO_BROADCAST,(char*)&b,sizeof(b));
        struct sockaddr_in baddr={0};
        baddr.sin_family=AF_INET;
        baddr.sin_port=htons(UDP_PORT);
        baddr.sin_addr.s_addr=INADDR_BROADCAST;
        sendto(udp,"UF",2,0,(SOCKADDR*)&baddr,sizeof(baddr));
        closesocket(udp);

        /* TCP server */
        SOCKET srv = socket(AF_INET,SOCK_STREAM,0);
        int opt = 1, bufsize = 8*1024*1024;
        setsockopt(srv,SOL_SOCKET,SO_REUSEADDR,(char*)&opt,sizeof(opt));
        setsockopt(srv,SOL_SOCKET,SO_SNDBUF,(char*)&bufsize,sizeof(bufsize));

        struct sockaddr_in a={0};
        a.sin_family=AF_INET;
        a.sin_port=htons(TCP_PORT);
        a.sin_addr.s_addr=INADDR_ANY;

        if(bind(srv,(SOCKADDR*)&a,sizeof(a))!=0){
            fclose(f); closesocket(srv); continue;
        }
        listen(srv,1);

        SOCKET cli = accept(srv,NULL,NULL);

        send_all(cli,(char*)&fname_len,sizeof(int));
        send_all(cli,fname,fname_len);
        send_all(cli,(char*)&total_size,sizeof(long long));

        sent_size = 0;
        start_time = GetTickCount();

        char buf[BUF];
        int n;
        while((n=fread(buf,1,BUF,f))>0){
            if(send_all(cli,buf,n)<0) break;
            sent_size += n;
            update_ui();
        }

        fclose(f);
        closesocket(cli);
        closesocket(srv);

        SetWindowText(hText,"Completed. Select next file...");
        SendMessage(hProg,PBM_SETPOS,0,0);
    }
}

LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l){
    if(m==WM_DESTROY) PostQuitMessage(0);
    return DefWindowProc(h,m,w,l);
}

int WINAPI WinMain(HINSTANCE hInst,HINSTANCE,LPSTR,int){
    WSADATA w; WSAStartup(MAKEWORD(2,2),&w);

    INITCOMMONCONTROLSEX ic={sizeof(ic),ICC_PROGRESS_CLASS};
    InitCommonControlsEx(&ic);

    WNDCLASS wc={0};
    wc.lpfnWndProc=WndProc;
    wc.hInstance=hInst;
    wc.lpszClassName="UF";
    RegisterClass(&wc);

    HWND hWnd = CreateWindow("UF","UltraFast Sender",
        WS_OVERLAPPED|WS_SYSMENU,500,300,420,140,
        0,0,hInst,0);

    hProg = CreateWindow(PROGRESS_CLASS,"",
        WS_CHILD|WS_VISIBLE,20,30,360,25,
        hWnd,0,hInst,0);
    SendMessage(hProg,PBM_SETRANGE,0,MAKELPARAM(0,100));

    hText = CreateWindow("STATIC","Select a file to send",
        WS_CHILD|WS_VISIBLE,20,70,360,20,
        hWnd,0,hInst,0);

    ShowWindow(hWnd,SW_SHOW);
    CreateThread(0,0,send_loop,0,0,0);

    MSG msg;
    while(GetMessage(&msg,0,0,0)){
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return 0;
}
