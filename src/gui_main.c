/* Win32 graphical client and local-server control panel. */
#include "line_buffer.h"
#include "net.h"
#include "protocol.h"

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

enum { ID_SEND = IDOK, ID_HOST = 100, ID_PORT, ID_NICK, ID_CONNECT, ID_SETNICK,
       ID_SERVER, ID_LOG, ID_USERS, ID_INPUT, ID_WHO, ID_STATS, ID_STATUS };

#define TIMER_MS 50
#define CONNECT_TIMEOUT_MS 3000
#define LOG_LIMIT 60000
#define WIDE_LINE (LC_MAX_SERVER_LINE + 1)

static HWND window, host_box, port_box, nick_box, connect_button, nick_button;
static HWND server_button, log_box, users_box, input_box, send_button;
static HWND who_button, stats_button, status_label;
static HWND host_label, port_label, nick_label, users_label;
static net_socket sock = NET_INVALID;
static line_buffer incoming;
static char wanted_nick[LC_MAX_NICK + 1];
static char my_nick[LC_MAX_NICK + 1];
static HANDLE server_process = NULL;

static void widen(const char *src, wchar_t *dst, int size)
{
    if (MultiByteToWideChar(CP_UTF8, 0, src, -1, dst, size) == 0) {
        dst[0] = L'\0';
    }
}

static void get_utf8(HWND box, char *dst, int size)
{
    wchar_t wide[WIDE_LINE];

    GetWindowTextW(box, wide, WIDE_LINE);
    if (WideCharToMultiByte(CP_UTF8, 0, wide, -1, dst, size, NULL, NULL) == 0) {
        dst[0] = '\0';
    }
}

static void set_status(const wchar_t *text)
{
    SetWindowTextW(status_label, text);
}

static void append_log(const char *line)
{
    wchar_t wide[WIDE_LINE + 2];
    int length = GetWindowTextLengthW(log_box);

    widen(line, wide, WIDE_LINE);
    wcscat(wide, L"\r\n");
    if (length > LOG_LIMIT) {
        SendMessageW(log_box, EM_SETSEL, 0, LOG_LIMIT / 2);
        SendMessageW(log_box, EM_REPLACESEL, FALSE, (LPARAM)L"");
        length = GetWindowTextLengthW(log_box);
    }
    SendMessageW(log_box, EM_SETSEL, (WPARAM)length, (LPARAM)length);
    SendMessageW(log_box, EM_REPLACESEL, FALSE, (LPARAM)wide);
}

static void update_controls(void)
{
    BOOL online = sock != NET_INVALID;

    SetWindowTextW(connect_button, online ? L"Disconnect" : L"Connect");
    EnableWindow(host_box, !online);
    EnableWindow(port_box, !online && server_process == NULL);
    EnableWindow(nick_button, online);
    EnableWindow(send_button, online);
    EnableWindow(who_button, online);
    EnableWindow(stats_button, online);
    SetWindowTextW(server_button, server_process ? L"Stop local server" : L"Start local server");
}

static void disconnect(const wchar_t *reason)
{
    net_close(sock);
    sock = NET_INVALID;
    my_nick[0] = '\0';
    SendMessageW(users_box, LB_RESETCONTENT, 0, 0);
    set_status(reason);
    update_controls();
}

static int send_text(const char *text)
{
    char framed[LC_MAX_LINE + 2];
    int n = snprintf(framed, sizeof framed, "%s\n", text);

    if (sock == NET_INVALID) {
        return -1;
    }
    if (net_send_all(sock, framed, (size_t)n, CONNECT_TIMEOUT_MS) != 0) {
        disconnect(L"Connection lost while sending.");
        return -1;
    }
    return 0;
}

static int read_port(long *port)
{
    char text[16];

    get_utf8(port_box, text, sizeof text);
    if (lc_parse_number(text, 1, 65535, port) != 0) {
        set_status(L"Port must be a number from 1 to 65535.");
        return -1;
    }
    return 0;
}

static void request_nick(void)
{
    char nick[64];
    char command[96];

    get_utf8(nick_box, nick, sizeof nick);
    if (!lc_valid_nick(nick)) {
        set_status(L"Name must be 1-16 letters, digits, '_' or '-'.");
        return;
    }
    snprintf(wanted_nick, sizeof wanted_nick, "%s", nick);
    snprintf(command, sizeof command, "/nick %s", nick);
    (void)send_text(command);
}

static void connect_to_server(void)
{
    char host[128];
    char nick[64];
    long port;

    get_utf8(host_box, host, sizeof host);
    get_utf8(nick_box, nick, sizeof nick);
    if (host[0] == '\0') {
        set_status(L"Enter a server address.");
        return;
    }
    if (read_port(&port) != 0) {
        return;
    }
    if (!lc_valid_nick(nick)) {
        set_status(L"Name must be 1-16 letters, digits, '_' or '-'.");
        return;
    }
    set_status(L"Connecting...");
    sock = net_connect(host, (uint16_t)port, CONNECT_TIMEOUT_MS);
    if (sock == NET_INVALID) {
        set_status(L"Cannot connect. Is the server running at that address and port?");
        return;
    }
    lb_init(&incoming, LC_MAX_SERVER_LINE);
    set_status(L"Connected. Joining...");
    update_controls();
    request_nick();
}

static void remove_user(const char *name)
{
    wchar_t wide[LC_MAX_NICK + 1];
    LRESULT i;

    widen(name, wide, LC_MAX_NICK + 1);
    i = SendMessageW(users_box, LB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)wide);
    if (i != LB_ERR) {
        SendMessageW(users_box, LB_DELETESTRING, (WPARAM)i, 0);
    }
}

static void add_user(const char *name)
{
    wchar_t wide[LC_MAX_NICK + 1];

    remove_user(name);
    widen(name, wide, LC_MAX_NICK + 1);
    SendMessageW(users_box, LB_ADDSTRING, 0, (LPARAM)wide);
}

static void joined_as(const char *name)
{
    wchar_t status[64];
    wchar_t wide[LC_MAX_NICK + 1];

    snprintf(my_nick, sizeof my_nick, "%s", name);
    widen(name, wide, LC_MAX_NICK + 1);
    swprintf(status, 64, L"Connected as %ls", wide);
    set_status(status);
}

/* Server notices start with '*' or '!'; chat lines start with '<', so
   other users cannot fake these notices. */
static void track_state(const char *line)
{
    char a[LC_MAX_NICK + 1];
    char b[LC_MAX_NICK + 1];
    char tail[8];

    if (strcmp(line, "* users online:") == 0) {
        SendMessageW(users_box, LB_RESETCONTENT, 0, 0);
    } else if (strncmp(line, "*   ", 4) == 0) {
        add_user(line + 4);
    } else if (sscanf(line, "* %16s is now %16s", a, b) == 2) {
        remove_user(a);
        add_user(b);
        if (strcmp(a, my_nick) == 0) {
            joined_as(b);
        }
    } else if (sscanf(line, "* %16s %7s", a, tail) == 2 && strcmp(tail, "joined") == 0) {
        add_user(a);
        if (my_nick[0] == '\0' && strcmp(a, wanted_nick) == 0) {
            joined_as(a);
            (void)send_text("/who");
        }
    } else if (sscanf(line, "* %16s %7s", a, tail) == 2 && strcmp(tail, "left") == 0) {
        remove_user(a);
    } else if (line[0] == '!') {
        wchar_t wide[WIDE_LINE];

        widen(line + 2, wide, WIDE_LINE);
        set_status(wide);
    }
}

static void poll_network(void)
{
    char line[LC_MAX_SERVER_LINE + 1];
    size_t len;

    while (sock != NET_INVALID) {
        size_t space;
        char *dst = lb_reserve(&incoming, &space);
        int n = net_recv(sock, dst, space);

        if (n == NET_WOULD_BLOCK) {
            return;
        }
        if (n <= 0) {
            disconnect(L"Disconnected: the server closed the connection.");
            return;
        }
        lb_commit(&incoming, (size_t)n);
        for (lb_result r = lb_next(&incoming, line, &len); r != LB_NONE && sock != NET_INVALID;
             r = lb_next(&incoming, line, &len)) {
            if (r == LB_LINE && lc_valid_text(line, len)) {
                append_log(line);
                track_state(line);
            }
        }
    }
}

static void send_input(void)
{
    char text[WIDE_LINE * 3];

    get_utf8(input_box, text, (int)sizeof text);
    if (text[0] == '\0' || sock == NET_INVALID) {
        return;
    }
    if (strlen(text) > LC_MAX_LINE) {
        set_status(L"Message is longer than 512 bytes. Shorten it and send again.");
        return;
    }
    if (strncmp(text, "/nick ", 6) == 0) {
        snprintf(wanted_nick, sizeof wanted_nick, "%.16s", text + 6);
    }
    if (send_text(text) == 0) {
        SetWindowTextW(input_box, L"");
    }
}

static void toggle_server(void)
{
    wchar_t path[MAX_PATH];
    wchar_t command[MAX_PATH + 64];
    wchar_t *slash;
    STARTUPINFOW startup = { .cb = sizeof startup, .dwFlags = STARTF_USESHOWWINDOW,
                             .wShowWindow = SW_SHOWMINNOACTIVE };  /* keep the GUI on top */
    PROCESS_INFORMATION process;
    long port;

    if (server_process != NULL) {
        TerminateProcess(server_process, 0);
        CloseHandle(server_process);
        server_process = NULL;
        set_status(L"Local server stopped.");
        update_controls();
        return;
    }
    if (read_port(&port) != 0) {
        return;
    }
    if (GetModuleFileNameW(NULL, path, MAX_PATH) == 0 || (slash = wcsrchr(path, L'\\')) == NULL) {
        return;
    }
    *slash = L'\0';
    swprintf(command, MAX_PATH + 64, L"\"%ls\\chat_server.exe\" --port %ld", path, port);
    if (!CreateProcessW(NULL, command, NULL, NULL, FALSE, CREATE_NEW_CONSOLE, NULL, NULL,
                        &startup, &process)) {
        set_status(L"Could not start chat_server.exe (it must be in the same folder).");
        return;
    }
    CloseHandle(process.hThread);
    server_process = process.hProcess;
    set_status(L"Local server started.");
    update_controls();
}

static void check_server(void)
{
    if (server_process != NULL && WaitForSingleObject(server_process, 0) == WAIT_OBJECT_0) {
        CloseHandle(server_process);
        server_process = NULL;
        set_status(L"The local server stopped. Is the port already in use?");
        update_controls();
    }
}

static HWND make(const wchar_t *class_name, const wchar_t *text, DWORD style, int id)
{
    HWND h = CreateWindowExW(0, class_name, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0,
                             window, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);

    SendMessageW(h, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
    return h;
}

static void create_controls(void)
{
    const DWORD edit = WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL;
    const DWORD button = WS_TABSTOP | BS_PUSHBUTTON;

    host_label = make(L"STATIC", L"Server", 0, -1);
    host_box = make(L"EDIT", L"127.0.0.1", edit, ID_HOST);
    port_label = make(L"STATIC", L"Port", 0, -1);
    port_box = make(L"EDIT", L"5555", edit | ES_NUMBER, ID_PORT);
    nick_label = make(L"STATIC", L"Name", 0, -1);
    nick_box = make(L"EDIT", L"", edit, ID_NICK);
    connect_button = make(L"BUTTON", L"Connect", button, ID_CONNECT);
    nick_button = make(L"BUTTON", L"Change name", button, ID_SETNICK);
    server_button = make(L"BUTTON", L"Start local server", button, ID_SERVER);
    log_box = make(L"EDIT", L"", WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_READONLY, ID_LOG);
    users_label = make(L"STATIC", L"People online", 0, -1);
    users_box = make(L"LISTBOX", L"", WS_BORDER | WS_VSCROLL | LBS_SORT | LBS_NOINTEGRALHEIGHT,
                     ID_USERS);
    who_button = make(L"BUTTON", L"Refresh list", button, ID_WHO);
    stats_button = make(L"BUTTON", L"Server stats", button, ID_STATS);
    input_box = make(L"EDIT", L"", edit, ID_INPUT);
    send_button = make(L"BUTTON", L"Send", button | BS_DEFPUSHBUTTON, ID_SEND);
    status_label = make(L"STATIC", L"Not connected.", 0, ID_STATUS);
    SendMessageW(nick_box, EM_SETLIMITTEXT, LC_MAX_NICK, 0);
    SendMessageW(input_box, EM_SETLIMITTEXT, LC_MAX_LINE, 0);
    SendMessageW(log_box, EM_SETLIMITTEXT, 2 * LOG_LIMIT, 0);
}

static void place(HWND h, int x, int y, int w, int height)
{
    MoveWindow(h, x, y, w, height, TRUE);
}

static void layout(int width, int height)
{
    int side = 160;
    int right = width - side - 10;
    int bottom = height - 60;

    place(host_label, 10, 14, 45, 20);
    place(host_box, 55, 10, 130, 24);
    place(port_label, 195, 14, 30, 20);
    place(port_box, 225, 10, 60, 24);
    place(nick_label, 295, 14, 40, 20);
    place(nick_box, 335, 10, 120, 24);
    place(connect_button, 465, 9, 95, 26);
    place(nick_button, 565, 9, 100, 26);
    place(server_button, 10, 40, 150, 26);
    place(log_box, 10, 74, right - 20, bottom - 74);
    place(users_label, right, 74, side, 20);
    place(users_box, right, 94, side, bottom - 160);
    place(who_button, right, bottom - 60, side, 26);
    place(stats_button, right, bottom - 30, side, 26);
    place(input_box, 10, bottom + 4, width - 120, 24);
    place(send_button, width - 100, bottom + 3, 90, 26);
    place(status_label, 10, height - 24, width - 20, 20);
}

static LRESULT CALLBACK window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_CREATE:
        window = hwnd;
        create_controls();
        update_controls();
        SetTimer(hwnd, 1, TIMER_MS, NULL);
        return 0;
    case WM_SIZE:
        layout(LOWORD(lparam), HIWORD(lparam));
        return 0;
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)lparam)->ptMinTrackSize = (POINT){ 700, 400 };
        return 0;
    case WM_TIMER:
        poll_network();
        check_server();
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wparam)) {
        case ID_CONNECT:
            if (sock == NET_INVALID) {
                connect_to_server();
            } else {
                disconnect(L"Disconnected.");
            }
            break;
        case ID_SETNICK: request_nick(); break;
        case ID_SERVER:  toggle_server(); break;
        case ID_SEND:    send_input(); break;
        case ID_WHO:     (void)send_text("/who"); break;
        case ID_STATS:   (void)send_text("/stats"); break;
        default: break;
        }
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, 1);
        net_close(sock);
        if (server_process != NULL) {
            TerminateProcess(server_process, 0);
            CloseHandle(server_process);
        }
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(hwnd, message, wparam, lparam);
    }
}

/* Optional argument: a nickname, which fills the box and connects at once. */
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR arguments, int show)
{
    WNDCLASSW wc = { .lpfnWndProc = window_proc, .hInstance = instance,
                     .lpszClassName = L"LineChatWindow",
                     .hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1) };
    MSG msg;

    (void)previous;
    if (net_init() != 0) {
        MessageBoxW(NULL, L"Could not start networking.", L"Line Chat", MB_ICONERROR);
        return 1;
    }
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    if (!RegisterClassW(&wc) ||
        CreateWindowExW(0, wc.lpszClassName, L"Line Chat", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                        CW_USEDEFAULT, 700, 480, NULL, NULL, instance, NULL) == NULL) {
        net_cleanup();
        return 1;
    }
    ShowWindow(window, show);
    if (arguments != NULL && arguments[0] != L'\0') {
        SetWindowTextW(nick_box, arguments);
        connect_to_server();
    }
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(window, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    net_cleanup();
    return (int)msg.wParam;
}
