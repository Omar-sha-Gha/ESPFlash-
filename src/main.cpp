#include "core.hpp"
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <algorithm>
#include <thread>
#include <memory>
using namespace flash;
namespace {
enum Id {
    Port = 10,
    Detect,
    File,
    Browse,
    Advanced,
    Offset,
    Baud,
    Erase,
    Verify,
    Log,
    Start,
    About,
    Details,
    Status,
    Progress,
    Output,
    End
};
constexpr UINT update = WM_APP + 1;
struct Event {
    Kind kind;
    wstring text;
    int percent;
};
HWND win, ctrl[End];
HFONT normal, bold, title, mono;
HBRUSH bg, field;
COLORREF paper, ink, muted, line, surface, accent;
bool advanced = false, logs = false, busy = false, erase = false, verify = true, dark = false,
     failed = false;
UINT dpi;
std::vector<Device> ports;
wstring path;
std::thread worker;
int px(int n) { return MulDiv(n, dpi, 96); }
void label(int id, const wstring &s) { SetWindowTextW(ctrl[id], s.c_str()); }
int selection(int id) { return int(SendMessageW(ctrl[id], CB_GETCURSEL, 0, 0)); }
void add(int id, const wstring &s) { SendMessageW(ctrl[id], CB_ADDSTRING, 0, (LPARAM)s.c_str()); }
void set(int id, int index) { SendMessageW(ctrl[id], CB_SETCURSEL, index, 0); }
void theme() {
    DWORD light = 1, n = sizeof light;
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &n);
    dark = !light;
    BOOL enabled = dark;
    DwmSetWindowAttribute(win, 20, &enabled, sizeof enabled);
    paper = dark ? RGB(27, 30, 35) : RGB(247, 249, 252);
    ink = dark ? RGB(240, 245, 252) : RGB(23, 34, 53);
    muted = dark ? RGB(176, 190, 207) : RGB(78, 96, 119);
    line = dark ? RGB(66, 74, 86) : RGB(205, 214, 225);
    surface = dark ? RGB(40, 45, 53) : RGB(255, 255, 255);
    accent = dark ? RGB(45, 105, 216) : RGB(23, 93, 205);
    DeleteObject(bg);
    DeleteObject(field);
    bg = CreateSolidBrush(paper);
    field = CreateSolidBrush(surface);
    for (int id : {Port, Offset, Baud, File, Output})
        SetWindowTheme(ctrl[id], dark ? L"DarkMode_Explorer" : L"Explorer", nullptr);
    SetWindowTheme(ctrl[Progress], L"", L"");
    SendMessageW(ctrl[Progress], PBM_SETBKCOLOR, 0, line);
    SendMessageW(ctrl[Progress], PBM_SETBARCOLOR, 0, accent);
    RedrawWindow(win, nullptr, nullptr, RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN);
}
HFONT font(int size, int weight, const wchar_t *face = L"Segoe UI") {
    return CreateFontW(-px(size), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                       face);
}
int extra() { return advanced ? 106 : 0; }
void layout() {
    for (auto f : {normal, bold, title, mono})
        DeleteObject(f);
    normal = font(14, 400);
    bold = font(14, 600);
    title = font(21, 650);
    mono = font(13, 400, L"Consolas");
    for (int i = Port; i < End; i++)
        SendMessageW(ctrl[i], WM_SETFONT, (WPARAM)(i == Output ? mono : normal), FALSE);
    auto put = [](int id, int x, int y, int w, int h, bool visible = true) {
        MoveWindow(ctrl[id], px(x), px(y), px(w), px(h), FALSE);
        ShowWindow(ctrl[id], visible ? SW_SHOWNA : SW_HIDE);
    };
    put(About, 385, 13, 67, 30);
    put(Port, 22, 87, 326, 230);
    put(Detect, 358, 84, 94, 31);
    put(Details, 23, 123, 428, 42);
    put(File, 22, 202, 326, 30);
    put(Browse, 358, 201, 94, 32);
    put(Advanced, 22, 241, 150, 30);
    put(Offset, 22, 300, 192, 180, advanced);
    put(Baud, 232, 300, 220, 180, advanced);
    put(Erase, 22, 334, 249, 29, advanced);
    put(Verify, 278, 334, 174, 29, advanced);
    int y = extra();
    put(Status, 22, 281 + y, 430, 41);
    put(Progress, 22, 327 + y, 430, 7);
    put(Log, 22, 349 + y, 130, 38);
    put(Start, 286, 349 + y, 166, 39);
    put(Output, 22, 403 + y, 430, 125, logs);
    RECT rect{0, 0, px(474), px(408 + y + (logs ? 140 : 0))};
    AdjustWindowRectExForDpi(&rect, GetWindowLongW(win, GWL_STYLE), FALSE, 0, dpi);
    RECT now;
    GetWindowRect(win, &now);
    MONITORINFO m{sizeof(m)};
    GetMonitorInfoW(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &m);
    int h = rect.bottom - rect.top;
    SetWindowPos(win, nullptr, now.left, std::max(m.rcWork.top, std::min(now.top, m.rcWork.bottom - h)),
                 rect.right - rect.left, h, SWP_NOZORDER | SWP_NOACTIVATE);
    RedrawWindow(win, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_ERASE);
}
void box(HDC dc, RECT r, COLORREF color, COLORREF border, int radius) {
    auto b = CreateSolidBrush(color);
    auto p = CreatePen(PS_SOLID, 1, border);
    auto old = SelectObject(dc, b);
    auto pen = SelectObject(dc, p);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, px(radius), px(radius));
    SelectObject(dc, old);
    SelectObject(dc, pen);
    DeleteObject(b);
    DeleteObject(p);
}
void draw(HDC dc, RECT rect, const wchar_t *s, HFONT f, COLORREF color, UINT align = DT_LEFT) {
    auto old = SelectObject(dc, f);
    SetTextColor(dc, color);
    SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, s, -1, &rect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | align);
    SelectObject(dc, old);
}
void paint() {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(win, &ps);
    FillRect(dc, &ps.rcPaint, bg);
    auto text = [&](int x, int y, const wchar_t *s, HFONT f, COLORREF c) {
        draw(dc, {px(x), px(y), px(452), px(y + 24)}, s, f, c);
    };
    box(dc, {px(22), px(12), px(54), px(44)}, accent, accent, 10);
    for (int k : {20, 26, 32}) {
        box(dc, {px(28), px(k), px(48), px(k + 3)}, RGB(255, 255, 255), RGB(255, 255, 255), 2);
    }
    text(64, 16, L"ESPFlash", title, ink);
    text(163, 18, L"v1.0", normal, muted);
    auto section = [&](int y, const wchar_t *s, int x) {
        text(22, y, s, bold, ink);
        RECT r{px(x), px(y + 13), px(452), px(y + 13) + 1};
        SetDCBrushColor(dc, line);
        FillRect(dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
    };
    section(54, L"Device", 79);
    section(171, L"Firmware", 98);
    if (advanced) {
        text(22, 273, L"Flash offset", normal, muted);
        text(232, 273, L"Baud rate", normal, muted);
    }
    EndPaint(win, &ps);
}
void button(DRAWITEMSTRUCT &b) {
    auto id = b.CtlID;
    auto dc = b.hDC;
    RECT r = b.rcItem;
    bool primary = id == Start, check = id == Erase || id == Verify,
         flat = check || id == Advanced || id == Log || id == About;
    bool off = b.itemState & ODS_DISABLED, down = b.itemState & ODS_SELECTED;
    FillRect(dc, &r, bg);
    if (!flat)
        box(dc, r,
            off       ? line
            : down    ? RGB(38, 77, 145)
            : primary ? accent
                      : surface,
            primary && !off ? accent : line, 10);
    wchar_t caption[128]{};
    GetWindowTextW(b.hwndItem, caption, 128);
    if (check) {
        bool on = id == Erase ? erase : verify;
        RECT square{0, px(6), px(17), px(23)};
        box(dc, square, on ? accent : surface, on ? accent : line, 5);
        if (on)
            draw(dc, square, L"\u2713", bold, RGB(255, 255, 255), DT_CENTER);
        r.left += px(24);
    }
    draw(dc, r, caption, check ? normal : bold,
         off                          ? muted
         : primary || (!flat && down) ? RGB(255, 255, 255)
         : flat && !check             ? (dark ? RGB(135, 184, 255) : accent)
                                      : ink,
         flat && id != About ? DT_LEFT : DT_CENTER);
    if (b.itemState & ODS_FOCUS) {
        InflateRect(&r, -3, -3);
        DrawFocusRect(dc, &r);
    }
}
void state() {
    bool selected = selection(Port) >= 0;
    for (int id : {Port, File, Browse, Offset, Baud, Verify, Erase})
        EnableWindow(ctrl[id], !busy);
    EnableWindow(ctrl[Detect], !busy && selected);
    EnableWindow(ctrl[Start], !busy && selected && !path.empty());
    label(Start, busy ? L"Working…" : erase ? L"Erase & flash" : L"Flash");
}
void status(const wstring &s, int percent = 0, bool error = false) {
    failed = error;
    label(Status, s);
    SendMessageW(ctrl[Progress], PBM_SETPOS, percent, 0);
}
void changed() {
    int i = selection(Port);
    wstring s = L"No board detected";
    if (i >= 0 && !ports[i].usb.empty())
        s += L"    ·    VID:PID  " + ports[i].usb;
    label(Details, s);
    status(i < 0          ? L"Connect a board with a USB data cable."
           : path.empty() ? L"Choose a .bin file or drop it here."
                          : L"Ready to flash");
    state();
}
void refresh(bool first = false) {
    if (busy || SendMessageW(ctrl[Port], CB_GETDROPPEDSTATE, 0, 0))
        return;
    auto list = devices();
    if (!first && ports == list)
        return;
    int old = selection(Port), next = -1;
    SendMessageW(ctrl[Port], CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < int(list.size()); ++i) {
        add(Port, list[i].label);
        if (old >= 0 && list[i] == ports[old])
            next = i;
    }
    bool same = next >= 0;
    if (!same && list.size() == 1 && ports.empty())
        next = 0;
    ports = std::move(list);
    set(Port, next);
    SendMessageW(ctrl[Port], CB_SETCUEBANNER, 0,
                 (LPARAM)(ports.empty() ? L"No COM ports" : L"Select a COM port"));
    if (!same)
        changed();
}
void choose(const wstring &file) {
    if (file.size() < 5 || _wcsicmp(file.c_str() + file.size() - 4, L".bin")) {
        path.clear();
        label(File, L"  Drop a .bin file here");
        state();
        status(L"Choose a .bin firmware image.", 0, true);
        return;
    }
    path = file;
    label(File, path.substr(path.find_last_of(L"\\/") + 1));
    status(selection(Port) < 0 ? L"Select a COM port." : L"Ready to flash");
    state();
}
void append(wstring message) {
    if (GetWindowTextLengthW(ctrl[Output]) > 200000)
        label(Output, L"");
    message += L"\r\n";
    SendMessageW(ctrl[Output], EM_SETSEL, -1, -1);
    SendMessageW(ctrl[Output], EM_REPLACESEL, FALSE, (LPARAM)message.c_str());
}
void launch(bool write) {
    int index = selection(Port);
    if (busy || index < 0 || (write && path.empty()))
        return;
    Job j{ports[index]};
    if (write) {
        wchar_t text[128]{};
        GetWindowTextW(ctrl[Offset], text, 128);
        auto address = offset(text);
        if (!address) {
            status(L"Enter a 4 KiB-aligned offset, such as 0x1000.", 0, true);
            return;
        }
        j.address = *address;
        j.file = path;
        j.erase = erase;
        j.verify = verify;
        GetWindowTextW(ctrl[Baud], text, 128);
        j.baud = _wtoi(text);
        if (erase &&
            MessageBoxW(win,
                        (L"Erase all flash on " + j.device.name +
                         L", including settings and user data, then write the selected image?")
                            .c_str(),
                        L"Erase entire flash?", MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES)
            return;
    }
    busy = true;
    state();
    label(Details, L"Checking device…");
    status(L"Connecting…");
    worker = std::thread([j] {
        run(j, [](Kind k, wstring s, int pos) {
            auto e = new Event{k, std::move(s), pos};
            if (!PostMessageW(win, update, 0, (LPARAM)e))
                delete e;
        });
    });
}

INT_PTR CALLBACK about(HWND dlg, UINT msg, WPARAM wp, LPARAM) {
    if (msg == WM_INITDIALOG) {
        wstring all;
        for (int id : {101, 103, 102, 104}) {
            auto res = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
            auto ptr = (const char *)LockResource(LoadResource(nullptr, res));
            int n = int(SizeofResource(nullptr, res));
            wstring buf(n, 0);
            buf.resize(MultiByteToWideChar(CP_UTF8, 0, ptr, n, buf.data(), n));
            for (auto c : buf) {
                if (c == L'\n')
                    all += L"\r";
                if (c != L'\r')
                    all += c;
            }
            all += L"\r\n\r\n";
        }
        SendDlgItemMessageW(dlg, 200, EM_SETLIMITTEXT, 100000, 0);
        SetDlgItemTextW(dlg, 200, all.c_str());
        return TRUE;
    }
    if (msg == WM_COMMAND && (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL)) {
        EndDialog(dlg, 0);
        return TRUE;
    }
    return FALSE;
}
void init() {
    dpi = GetDpiForWindow(win);
    auto make = [](int id, const wchar_t *cls, DWORD flags, const wchar_t *label = L"") {
        ctrl[id] = CreateWindowExW(0, cls, label, WS_CHILD | flags, 0, 0, 0, 0, win, (HMENU)(INT_PTR)id,
                                   GetModuleHandleW(nullptr), nullptr);
    };
    auto btn = [&](int id, const wchar_t *text) {
        make(id, L"BUTTON", WS_TABSTOP | BS_OWNERDRAW, text);
    };
    make(Port, L"COMBOBOX", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL);
    SendMessageW(ctrl[Port], CB_SETDROPPEDWIDTH, px(440), 0);
    btn(Detect, L"Detect");
    make(File, L"EDIT", WS_TABSTOP | ES_AUTOHSCROLL | ES_READONLY | WS_BORDER);
    label(File, L"  Drop a .bin file here");
    btn(Browse, L"Browse…");
    btn(Advanced, L"+   Advanced");
    make(Offset, L"COMBOBOX", WS_TABSTOP | CBS_DROPDOWN | CBS_AUTOHSCROLL);
    SendMessageW(ctrl[Offset], CB_LIMITTEXT, 20, 0);
    for (auto s : {L"0x0", L"0x1000", L"0x8000", L"0x10000"})
        add(Offset, s);
    set(Offset, 0);
    make(Baud, L"COMBOBOX", WS_TABSTOP | CBS_DROPDOWNLIST);
    for (auto s : {L"115200", L"230400", L"460800", L"921600"})
        add(Baud, s);
    set(Baud, 0);
    btn(Erase, L"Erase flash before writing");
    btn(Verify, L"Verify MD5");
    btn(Log, L"+   Show log");
    btn(Start, L"Flash");
    btn(About, L"About");
    make(Details, L"STATIC", SS_NOPREFIX);
    make(Status, L"STATIC", SS_NOPREFIX);
    make(Progress, PROGRESS_CLASSW, PBS_SMOOTH);
    make(Output, L"EDIT",
         WS_TABSTOP | ES_READONLY | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL | WS_BORDER);
    SendMessageW(ctrl[Output], EM_SETLIMITTEXT, 250000, 0);
    theme();
    layout();
    refresh(true);
    DragAcceptFiles(win, TRUE);
    SetTimer(win, 1, 1600, nullptr);
}
LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        win = h;
        init();
        return 0;
    case WM_PAINT:
        paint();
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_SETTINGCHANGE:
        if (ctrl[Output])
            theme();
        return 0;
    case WM_DPICHANGED: {
        dpi = LOWORD(wp);
        auto r = (RECT *)lp;
        SetWindowPos(h, nullptr, r->left, r->top, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
        layout();
        return 0;
    }
    case WM_DRAWITEM:
        button(*(DRAWITEMSTRUCT *)lp);
        return TRUE;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX: {
        HDC dc = (HDC)wp;
        bool edit = (HWND)lp == ctrl[Output] || (HWND)lp == ctrl[File] || msg != WM_CTLCOLORSTATIC;
        SetTextColor(dc, (HWND)lp == ctrl[File] && path.empty() ? muted
                         : (HWND)lp == ctrl[Status] && failed
                             ? (dark ? RGB(255, 150, 145) : RGB(177, 41, 40))
                         : (HWND)lp == ctrl[Details] ? muted
                                                     : ink);
        SetBkColor(dc, edit ? surface : paper);
        return (LRESULT)(edit ? field : bg);
    }
    case WM_TIMER:
        refresh();
        return 0;
    case WM_DROPFILES: {
        HDROP drop = (HDROP)wp;
        if (!busy) {
            if (DragQueryFileW(drop, 0xffffffff, nullptr, 0) == 1) {
                wchar_t filename[32768]{};
                DragQueryFileW(drop, 0, filename, 32768);
                choose(filename);
            } else
                choose(L"");
        }
        DragFinish(drop);
        return 0;
    }
    case update: {
        std::unique_ptr<Event> e((Event *)lp);
        auto k = e->kind;
        append(e->text);
        if (k == Kind::info)
            label(Details, e->text);
        else if (k != Kind::log)
            status(e->text, e->percent, k == Kind::error);
        if (k == Kind::error || k == Kind::done) {
            worker.join();
            busy = false;
            state();
            wchar_t info[128]{};
            GetWindowTextW(ctrl[Details], info, 128);
            if (wstring(info) == L"Checking device…")
                label(Details, L"No board detected");
        }
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == Port && HIWORD(wp) == CBN_SELCHANGE) {
            changed();
            return 0;
        }
        if (HIWORD(wp) != BN_CLICKED)
            return 0;
        switch (id) {
        case Detect:
            launch(false);
            break;
        case Start:
            launch(true);
            break;
        case Advanced:
            advanced = !advanced;
            label(Advanced, advanced ? L"−   Advanced" : L"+   Advanced");
            layout();
            break;
        case Log:
            logs = !logs;
            label(Log, logs ? L"−   Hide log" : L"+   Show log");
            layout();
            break;
        case Verify:
            verify = !verify;
            InvalidateRect(ctrl[id], nullptr, TRUE);
            break;
        case Erase:
            erase = !erase;
            InvalidateRect(ctrl[id], nullptr, TRUE);
            state();
            break;
        case About:
            DialogBoxW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(201), h, about);
            break;
        case Browse: {
            wchar_t filename[32768]{};
            OPENFILENAMEW of{sizeof(of)};
            of.hwndOwner = h;
            of.lpstrFilter = L"Firmware (*.bin)\0*.bin\0";
            of.lpstrFile = filename;
            of.nMaxFile = 32768;
            of.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
            if (GetOpenFileNameW(&of))
                choose(filename);
            break;
        }
        }
        return 0;
    }
    case WM_CLOSE:
        if (busy) {
            MessageBeep(MB_ICONWARNING);
            return 0;
        }
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
} // namespace
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    INITCOMMONCONTROLSEX cc{sizeof(cc), ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&cc);
    WNDCLASSW wc{};
    wc.hInstance = instance;
    wc.lpfnWndProc = proc;
    wc.lpszClassName = L"ESPFlashWindow";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    if (!RegisterClassW(&wc))
        return 1;
    if (!CreateWindowExW(0, wc.lpszClassName, L"ESPFlash",
                         WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN, CW_USEDEFAULT,
                         CW_USEDEFAULT, 500, 460, nullptr, nullptr, instance, nullptr))
        return 2;
    ShowWindow(win, show);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (m.message == WM_KEYDOWN && m.wParam == VK_RETURN &&
            (GetWindowLongW(m.hwnd, GWL_STYLE) & BS_TYPEMASK) == BS_OWNERDRAW) {
            SendMessageW(m.hwnd, BM_CLICK, 0, 0);
            continue;
        }
        if (!IsDialogMessageW(win, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    return int(m.wParam);
}

