/* nsmbw_dummies - adds artificial players ("dummies") to a running NSMBW recomp (docs/DUMMIES.md).
 *
 * Windows: a small window (port, how many, mode, Connect / Disconnect, status).
 *   build: zig cc -target x86_64-windows-gnu -O2 -mwindows nsmbw_dummies.c -o nsmbw_dummies.exe -lws2_32 -luser32 -lgdi32
 * Linux / anywhere else: a command line -
 *   nsmbw_dummies <count> <idle|mirror|follow|bot> [port] [seconds]
 *   (keeps the dummies in for <seconds>, or until Ctrl+C; then lets them go)
 *
 * It talks to the game over UDP on 127.0.0.1 (the game's settings.ini `dummy_port`, default 41795):
 * "NSMBWDUMMIES 1 SET <count> <mode>" every 0.5 s while connected (the game lets the dummies go
 * after 3 s without one), "NSMBWDUMMIES 1 BYE" to disconnect. The game answers "OK <count>
 * <slots>" or "ERR <text>". The dummies themselves (their buttons, the bot) run inside the game. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
typedef SOCKET sock_t;
#define BADSOCK INVALID_SOCKET
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
typedef int sock_t;
#define BADSOCK (-1)
#define closesocket close
#endif

static const char *MODES[] = {"idle", "mirror", "follow", "bot"};
static sock_t sk = BADSOCK;
static struct sockaddr_in game;

static int net_open(int port) {
#ifdef _WIN32
    static int ws; if (!ws) { WSADATA w; WSAStartup(MAKEWORD(2, 2), &w); ws = 1; }
#endif
    if (sk != BADSOCK) closesocket(sk);
    sk = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sk == BADSOCK) return 0;
#ifdef _WIN32
    u_long nb = 1; ioctlsocket(sk, FIONBIO, &nb);
    DWORD no = FALSE, br; WSAIoctl(sk, 0x9800000C /* SIO_UDP_CONNRESET */, &no, sizeof no, NULL, 0, &br, NULL, NULL);
#else
    fcntl(sk, F_SETFL, fcntl(sk, F_GETFL) | O_NONBLOCK);
#endif
    memset(&game, 0, sizeof game);
    game.sin_family = AF_INET; game.sin_addr.s_addr = htonl(INADDR_LOOPBACK); game.sin_port = htons((unsigned short)port);
    return 1;
}
static void net_send(const char *s) { if (sk != BADSOCK) sendto(sk, s, (int)strlen(s), 0, (struct sockaddr *)&game, sizeof game); }
static void send_set(int n, int mode) { char b[64]; snprintf(b, sizeof b, "NSMBWDUMMIES 1 SET %d %s", n, MODES[mode]); net_send(b); }
static void send_bye(void) { net_send("NSMBWDUMMIES 1 BYE"); }
/* the game's latest answer (1), if any */
static int net_recv(char *out, int cap) {
    int got = 0;
    for (;;) {
        char b[256]; int n = (int)recv(sk, b, sizeof b - 1, 0);
        if (n <= 0) break;
        b[n] = 0; snprintf(out, cap, "%s", b); got = 1;
    }
    return got;
}
static void describe(const char *r, char *out, int cap) {
    int n = 0; char slots[64] = "";
    if (sscanf(r, "OK %d %63s", &n, slots) >= 1) {
        if (n == 0) snprintf(out, cap, "Connected - no dummies (no free player slots?)");
        else snprintf(out, cap, "Connected - %d dumm%s in player slot%s %s", n, n == 1 ? "y" : "ies", strchr(slots, ',') ? "s" : "", slots);
    } else if (!strncmp(r, "ERR ", 4)) snprintf(out, cap, "The game says: %.200s", r + 4);
    else snprintf(out, cap, "%s", r);
}

#ifdef _WIN32
/* ---------------- the window ---------------- */
enum { ID_PORT = 101, ID_COUNT, ID_MODE, ID_CONNECT, ID_STATUS, ID_TIMER = 1 };
static HWND h_port, h_count, h_mode, h_btn, h_status;
static int connected, cur_n, cur_mode;
static DWORD last_answer, connect_time;

static int cur_port;
static void set_status(const char *s) { SetWindowTextA(h_status, s); }
/* the game's dummies port: settings.ini next to this exe (the game folder) - dummy_port, else 41795
   (not net_port: that's online play's) */
static int settings_port(void) {
    char p[MAX_PATH]; DWORD n = GetModuleFileNameA(NULL, p, MAX_PATH); int port = 41795;
    if (!n || n >= MAX_PATH) return port;
    char *sl = strrchr(p, '\\'); if (!sl) return port;
    strcpy(sl + 1, "settings.ini");
    FILE *f = fopen(p, "r"); if (!f) return port;
    char line[200]; while (fgets(line, sizeof line, f)) sscanf(line, " dummy_port = %d", &port);
    fclose(f); return port;
}
static void read_controls(void) {
    char b[16]; GetWindowTextA(h_count, b, sizeof b); cur_n = atoi(b);
    if (cur_n < 0) cur_n = 0;
    if (cur_n > 7) cur_n = 7;
    int m = (int)SendMessageA(h_mode, CB_GETCURSEL, 0, 0); cur_mode = m >= 0 && m < 4 ? m : 0;
}
static void do_connect(HWND w) {
    if (connected) {
        send_bye(); connected = 0; KillTimer(w, ID_TIMER);
        SetWindowTextA(h_btn, "Connect"); EnableWindow(h_port, TRUE); set_status("Disconnected - the dummies left");
        return;
    }
    char b[16]; GetWindowTextA(h_port, b, sizeof b); int port = atoi(b);
    if (port <= 0 || port > 65535) { set_status("The port should be a number (the game's dummy_port, 41795 if not set)"); return; }
    if (!net_open(port)) { set_status("Can't open a network socket"); return; }
    read_controls(); send_set(cur_n, cur_mode); cur_port = port;
    connected = 1; last_answer = 0; connect_time = GetTickCount();
    SetTimer(w, ID_TIMER, 500, NULL);
    SetWindowTextA(h_btn, "Disconnect"); EnableWindow(h_port, FALSE);
    { char m[96]; snprintf(m, sizeof m, "Waiting for the game on 127.0.0.1:%d...", port); set_status(m); }
}
static HWND mk(HWND p, const char *cls, const char *txt, DWORD st, int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExA(!strcmp(cls, "EDIT") ? WS_EX_CLIENTEDGE : 0, cls, txt, WS_CHILD | WS_VISIBLE | st, x, y, w, h, p, (HMENU)(INT_PTR)id, GetModuleHandleA(NULL), NULL);
    SendMessageA(c, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
    return c;
}
static LRESULT CALLBACK wndproc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_CREATE:
        mk(w, "STATIC", "Dummies port:", 0, 12, 15, 90, 18, 0);
        { char pb[16]; snprintf(pb, sizeof pb, "%d", settings_port()); h_port = mk(w, "EDIT", pb, ES_NUMBER | WS_TABSTOP, 110, 12, 60, 22, ID_PORT); }
        mk(w, "STATIC", "(not the online port)", 0, 176, 15, 110, 18, 0);
        mk(w, "STATIC", "Dummies (1-7):", 0, 12, 45, 95, 18, 0);
        h_count = mk(w, "EDIT", "3", ES_NUMBER | WS_TABSTOP, 110, 42, 40, 22, ID_COUNT);
        CreateWindowExA(0, "msctls_updown32", "", WS_CHILD | WS_VISIBLE | 0x0002 /*UDS_SETBUDDYINT*/ | 0x0004 /*UDS_ALIGNRIGHT*/ | 0x0020 /*UDS_ARROWKEYS*/ | 0x0008 /*UDS_AUTOBUDDY*/,
                        0, 0, 0, 0, w, (HMENU)0, GetModuleHandleA(NULL), NULL);
        { HWND ud = GetWindow(h_count, GW_HWNDNEXT); if (ud) SendMessageA(ud, 0x0465 /*UDM_SETRANGE32*/, 1, 7); }
        mk(w, "STATIC", "Mode:", 0, 12, 75, 90, 18, 0);
        h_mode = mk(w, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, 110, 72, 170, 120, ID_MODE);
        SendMessageA(h_mode, CB_ADDSTRING, 0, (LPARAM)"Idle (stand still)");
        SendMessageA(h_mode, CB_ADDSTRING, 0, (LPARAM)"Mirror player 1");
        SendMessageA(h_mode, CB_ADDSTRING, 0, (LPARAM)"Follow player 1");
        SendMessageA(h_mode, CB_ADDSTRING, 0, (LPARAM)"Bot (play the level)");
        SendMessageA(h_mode, CB_SETCURSEL, 3, 0);
        h_btn = mk(w, "BUTTON", "Connect", BS_DEFPUSHBUTTON | WS_TABSTOP, 12, 108, 268, 30, ID_CONNECT);
        h_status = mk(w, "STATIC", "Start the game, then Connect. Count and mode can change while connected.", SS_LEFT, 12, 148, 268, 70, ID_STATUS);
        return 0;
    case WM_COMMAND:
        if (LOWORD(wp) == ID_CONNECT) do_connect(w);
        else if (connected && ((LOWORD(wp) == ID_COUNT && HIWORD(wp) == EN_CHANGE) || (LOWORD(wp) == ID_MODE && HIWORD(wp) == CBN_SELCHANGE))) { read_controls(); send_set(cur_n, cur_mode); }
        return 0;
    case WM_TIMER:
        if (connected) {
            char r[256], d[256];
            read_controls(); send_set(cur_n, cur_mode);
            if (net_recv(r, sizeof r)) { last_answer = GetTickCount(); describe(r, d, sizeof d); set_status(d); }
            else if (GetTickCount() - (last_answer ? last_answer : connect_time) > 2500) {
                char m[200];
                snprintf(m, sizeof m, "No answer on port %d. Is the game running? It listens on %d (settings.ini dummy_port; the game log says so: [dummies] listening...).", cur_port, settings_port());
                set_status(m);
            }
        }
        return 0;
    case WM_CLOSE: if (connected) send_bye(); DestroyWindow(w); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcA(w, m, wp, lp);
}
int WINAPI WinMain(HINSTANCE hi, HINSTANCE prev, LPSTR cmd, int show) {
    (void)prev; (void)cmd;
    LoadLibraryA("comctl32.dll");                   /* (registers the up/down arrows' window class) */
    WNDCLASSA wc = {0};
    wc.lpfnWndProc = wndproc; wc.hInstance = hi; wc.lpszClassName = "NSMBWDummies";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    RegisterClassA(&wc);
    RECT r = {0, 0, 292, 226}; DWORD st = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRect(&r, st, FALSE);
    HWND w = CreateWindowA("NSMBWDummies", "NSMBW Dummies", st, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, NULL, NULL, hi, NULL);
    ShowWindow(w, show); UpdateWindow(w);
    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0) > 0) { if (!IsDialogMessageA(w, &msg)) { TranslateMessage(&msg); DispatchMessageA(&msg); } }
    return 0;
}
#else
/* ---------------- the command line ---------------- */
static volatile sig_atomic_t stop;
static void on_sig(int s) { (void)s; stop = 1; }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: %s <count 0-7> <idle|mirror|follow|bot> [port 41795] [seconds]\n", argv[0]); return 2; }
    int n = atoi(argv[1]), mode = -1, port = argc > 3 ? atoi(argv[3]) : 41795, secs = argc > 4 ? atoi(argv[4]) : 0;
    for (int m = 0; m < 4; m++) if (!strcmp(argv[2], MODES[m])) mode = m;
    if (mode < 0) { fprintf(stderr, "mode: idle, mirror, follow or bot\n"); return 2; }
    if (!net_open(port)) { perror("socket"); return 1; }
    signal(SIGINT, on_sig); signal(SIGTERM, on_sig);
    char last[256] = "";
    struct timespec t0; clock_gettime(CLOCK_MONOTONIC, &t0);
    while (!stop) {
        send_set(n, mode);
        struct timespec h = {0, 500000000}; nanosleep(&h, NULL);
        char r[256], d[256];
        if (net_recv(r, sizeof r) && strcmp(r, last)) { snprintf(last, sizeof last, "%s", r); describe(r, d, sizeof d); printf("%s\n", d); fflush(stdout); }
        struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
        if (secs > 0 && t.tv_sec - t0.tv_sec >= secs) break;
    }
    send_bye(); printf("disconnected\n");
    return 0;
}
#endif
