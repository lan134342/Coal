#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <shellapi.h>
#include <cstdio>
#include <string>
#include "paint.h"

static const wchar_t cls[] = L"Coal.Pet.Native.1";
static constexpr UINT trayMessage = WM_APP + 8;
static constexpr UINT duplicateMessage = WM_APP + 9;
static UINT explorerRestart = 0;
static HINSTANCE instance;
static std::wstring exeName() {
    wchar_t path[32768]{};
    GetModuleFileNameW(nullptr, path, _countof(path));
    return path;
}
static double now() {
    static double freq = []() {
        LARGE_INTEGER v;
        QueryPerformanceFrequency(&v);
        return double(v.QuadPart);
    }();
    LARGE_INTEGER v;
    QueryPerformanceCounter(&v);
    return v.QuadPart / freq;
}
static bool reloadPointers() {
    return SystemParametersInfoW(SPI_SETCURSORS, 0, nullptr, 0) != 0;
}
// A second copy sleeps in the kernel. It only restores the user's configured scheme
// when the renderer exits while our temporary pointer set is still active.
static int watch(const wchar_t *args) {
    unsigned long long p = 0, a = 0, r = 0;
    if (swscanf_s(args, L"--watch %llu %llu %llu", &p, &a, &r) != 3)
        return 2;
    HANDLE parent = (HANDLE)(uintptr_t)p, armed = (HANDLE)(uintptr_t)a, ready = (HANDLE)(uintptr_t)r;
    if (!SetEvent(ready))
        return 3;
    if (WaitForSingleObject(parent, INFINITE) == WAIT_OBJECT_0 &&
        WaitForSingleObject(armed, 0) == WAIT_OBJECT_0) {
        for (int i = 0; i < 3 && !reloadPointers(); i++)
            Sleep(150);
    }
    return 0;
}
struct Pointers {
    HANDLE guard = nullptr, armed = nullptr;
    bool applied = false, dynamic = false, supported[13]{};
    bool protect() {
        if (guard)
            return WaitForSingleObject(guard, 0) == WAIT_TIMEOUT;
        SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
        HANDLE parent = nullptr, ready = CreateEventW(&sa, TRUE, FALSE, nullptr);
        armed = CreateEventW(&sa, TRUE, FALSE, nullptr);
        bool ok = false;
        if (armed && ready &&
            DuplicateHandle(GetCurrentProcess(), GetCurrentProcess(), GetCurrentProcess(), &parent,
                            SYNCHRONIZE, TRUE, 0)) {
            std::wstring path = exeName();
            wchar_t args[160];
            swprintf_s(args, L" --watch %llu %llu %llu", (uintptr_t)parent, (uintptr_t)armed,
                       (uintptr_t)ready);
            std::wstring cmd = L"\"" + path + L"\"" + args;
            PROCESS_INFORMATION pi{};
            STARTUPINFOW si{};
            si.cb = sizeof(si);
            if (CreateProcessW(path.c_str(), cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                               nullptr, &si, &pi)) {
                CloseHandle(pi.hThread);
                guard = pi.hProcess;
                HANDLE startup[]{ready, guard};
                ok = WaitForMultipleObjects(2, startup, FALSE, 4000) == WAIT_OBJECT_0;
            }
        }
        if (parent)
            CloseHandle(parent);
        if (ready)
            CloseHandle(ready);
        if (armed)
            SetHandleInformation(armed, HANDLE_FLAG_INHERIT, 0);
        if (!ok) {
            if (guard)
                CloseHandle(guard);
            if (armed)
                CloseHandle(armed);
            guard = armed = nullptr;
        }
        return ok;
    }
    static constexpr DWORD ids[] = {32512, 32513, 32515, 32644, 32645, 32642, 32643,
                                    32646, 32516, 32649, 32651, 32648, 32650};
    static HCURSOR load(int idx) {
        int size = GetSystemMetrics(SM_CXCURSOR);
        return (HCURSOR)LoadImageW(instance, MAKEINTRESOURCEW(101 + idx), IMAGE_CURSOR, size, size,
                                   LR_DEFAULTCOLOR);
    }
    bool restore() {
        if (!applied)
            return true;
        if (!reloadPointers())
            return false;
        ResetEvent(armed);
        applied = false;
        return true;
    }
    bool apply(bool animate) {
        if (applied && dynamic == animate)
            return true;
        if (applied && !restore())
            return false;
        if (!protect() || !SetEvent(armed))
            return false;
        applied = true;
        dynamic = animate;
        for (int i = 0; i < int(_countof(ids)); i++) {
            HCURSOR cursor = load(animate ? 13 : i);
            supported[i] = false;
            // Some Windows versions expose IDC_HELP without an OCR_HELP role.
            // Keep unsupported secondary roles in their original system style.
            if (!cursor || !SetSystemCursor(cursor, ids[i])) {
                if (i == 0) {
                    restore();
                    return false;
                }
            } else
                supported[i] = true;
        }
        return true;
    }
    ~Pointers() {
        restore();
        if (guard)
            CloseHandle(guard);
        if (armed)
            CloseHandle(armed);
    }
};
struct Layer {
    Paint paint;
    HDC dc = nullptr;
    HBITMAP bmp = nullptr;
    HGDIOBJ old = nullptr;
    void *bits = nullptr;
    void release() {
        if (dc && old)
            SelectObject(dc, old);
        if (bmp)
            DeleteObject(bmp);
        if (dc)
            DeleteDC(dc);
        bmp = nullptr;
        dc = nullptr;
        old = nullptr;
        bits = nullptr;
    }
    ~Layer() { release(); }
    bool create(double scale) {
        release();
        paint.resize(scale);
        BITMAPINFO info{};
        auto &bi = info.bmiHeader;
        bi.biSize = sizeof(bi);
        bi.biWidth = paint.w;
        bi.biHeight = -paint.h;
        bi.biPlanes = 1;
        bi.biBitCount = 32;
        bi.biCompression = BI_RGB;
        dc = CreateCompatibleDC(nullptr);
        bmp = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!dc || !bmp || !bits)
            return false;
        old = SelectObject(dc, bmp);
        return old != nullptr;
    }
    bool draw(HWND hwnd, const Cat &c, const RECT &monitor) {
        double x = c.pos.x * paint.scale, y = c.pos.y * P * paint.scale;
        double top = y - 116 * paint.scale;
        POINT dst{monitor.left + LONG(floor(x)) - paint.w / 2, monitor.top + LONG(floor(top))}, src{};
        SIZE size{paint.w, paint.h};
        paint.render(c, x - floor(x), top - floor(top));
        memcpy(bits, paint.pixels.data(), paint.pixels.size() * sizeof(Pixel));
        BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        return UpdateLayeredWindow(hwnd, nullptr, &dst, &size, dc, &src, 0, &blend, ULW_ALPHA) != 0;
    }
};
static bool coversScreen(HWND hwnd) {
    if (!hwnd || hwnd == GetDesktopWindow() || hwnd == GetShellWindow() || IsIconic(hwnd) ||
        !IsWindowVisible(hwnd))
        return false;
    wchar_t name[96]{};
    GetClassNameW(hwnd, name, _countof(name));
    for (auto skip : {L"WorkerW", L"Progman", L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd", cls})
        if (!wcscmp(name, skip))
            return false;
    RECT r{};
    MONITORINFO m{};
    m.cbSize = sizeof(m);
    if (!GetClientRect(hwnd, &r) || !GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &m))
        return false;
    MapWindowPoints(hwnd, nullptr, (POINT *)&r, 2);
    RECT a = m.rcMonitor;
    return r.left <= a.left && r.top <= a.top && r.right >= a.right && r.bottom >= a.bottom;
}
static double monitorScale(HMONITOR mon) {
    using GetDpi = HRESULT(WINAPI *)(HMONITOR, int, UINT *, UINT *);
    static auto dpi = (GetDpi)GetProcAddress(LoadLibraryW(L"shcore.dll"), "GetDpiForMonitor");
    UINT x = 96, y = 96;
    if (dpi)
        dpi(mon, 0, &x, &y);
    return lim(x / 96., 1., 2.);
}
static constexpr wchar_t runPath[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static bool autorun() {
    wchar_t val[1024]{};
    DWORD size = sizeof(val);
    std::wstring expected = L"\"" + exeName() + L"\"";
    return RegGetValueW(HKEY_CURRENT_USER, runPath, L"CoalDesktopPet", RRF_RT_REG_SZ, nullptr, val, &size) ==
               ERROR_SUCCESS &&
           expected == val;
}
static bool setAutorun(bool on) {
    if (!on)
        return RegDeleteKeyValueW(HKEY_CURRENT_USER, runPath, L"CoalDesktopPet") == ERROR_SUCCESS;
    std::wstring cmd = L"\"" + exeName() + L"\"";
    if (cmd.size() >= 260)
        return false;
    return RegSetKeyValueW(HKEY_CURRENT_USER, runPath, L"CoalDesktopPet", REG_SZ, cmd.c_str(),
                           DWORD((cmd.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}
#include "overlay.h"
enum MenuId { Pause = 1, Pointer, Startup, Exit, Small, Normal, Large, RollNow, Basic, SelectFx, PlayNow };
static bool registerMouse(HWND h);
struct App {
    HWND hwnd = nullptr;
    NOTIFYICONDATAW tray{};
    HMONITOR mon = nullptr;
    RECT bounds{};
    Cat cat;
    Layer layer;
    Pointers pointers;
    Effects ink;
    void settings(bool save) {
        if (testing)
            return;
        constexpr auto path = L"Software\\CoalDesktopPet";
        DWORD value = (ink.basic ? 1 : 0) | (ink.selection ? 2 : 0), bytes = sizeof(value);
        if (save) {
            if (RegSetKeyValueW(HKEY_CURRENT_USER, path, L"Effects", REG_DWORD, &value, bytes) !=
                ERROR_SUCCESS)
                notify(L"设置本次有效，无法保存到下次启动。");
        } else if (RegGetValueW(HKEY_CURRENT_USER, path, L"Effects", RRF_RT_REG_DWORD, nullptr, &value,
                                &bytes) == ERROR_SUCCESS) {
            ink.basic = (value & 1) != 0;
            ink.selection = (value & 2) != 0;
        }
    }
    bool paused = false, full = false, shown = false, custom = true, dirty = true, inMenu = false,
         testing = false, done = false;
    int size = Normal;
    double scale = 1, prev = 0, next = 0, nextCheck = 0, interval = 1. / 60;
    bool enabled() const { return !paused && !full && !done; }
    bool addIcon() {
        tray.cbSize = sizeof(tray);
        tray.hWnd = hwnd;
        tray.uID = 1;
        tray.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        tray.uCallbackMessage = trayMessage;
        tray.hIcon =
            (HICON)LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON),
                              GetSystemMetrics(SM_CYSMICON), LR_SHARED);
        wcscpy_s(tray.szTip, L"煤球  ·  右键打开菜单，双击暂停或继续");
        return Shell_NotifyIconW(NIM_ADD, &tray) != FALSE;
    }
    void notify(const wchar_t *msg) {
        tray.uFlags = NIF_INFO;
        tray.dwInfoFlags = NIIF_INFO;
        wcscpy_s(tray.szInfoTitle, L"煤球");
        wcscpy_s(tray.szInfo, msg);
        Shell_NotifyIconW(NIM_MODIFY, &tray);
    }
    void sync() {
        ink.reset();
        if (!testing) {
            if (enabled())
                registerMouse(hwnd);
            else {
                RAWINPUTDEVICE mouse{1, 2, RIDEV_REMOVE, nullptr};
                RegisterRawInputDevices(&mouse, 1, sizeof(mouse));
            }
        }
        if (!enabled()) {
            ShowWindow(hwnd, SW_HIDE);
            shown = false;
            mon = nullptr;
        }
        bool wantDynamic = !testing && enabled() && custom && ink.basic && !ink.failed;
        if (pointers.applied && (!enabled() || !custom || pointers.dynamic != wantDynamic))
            pointers.restore();
        if (!pointers.applied)
            ink.rememberRoles();
        if (!testing && enabled() && custom) {
            if (!pointers.apply(ink.basic && !ink.failed)) {
                custom = false;
                notify(L"无法应用临时光标，已保留系统鼠标。");
            }
        } else if (!pointers.restore())
            notify(L"恢复光标失败，请在 Windows 鼠标属性中重新应用指针方案。");
        if (pointers.applied)
            ink.rememberRoles();
        dirty = true;
        next = prev = 0;
    }
    void check() {
        bool b = coversScreen(GetForegroundWindow());
        if (b != full) {
            full = b;
            sync();
        }
        if (pointers.applied && WaitForSingleObject(pointers.guard, 0) != WAIT_TIMEOUT) {
            custom = false;
            sync();
        }
        nextCheck = now() + .38;
    }
    bool track() {
        POINT p{};
        if (!GetCursorPos(&p))
            return false;
        auto m = MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST);
        if (!mon || mon != m) {
            MONITORINFOEXW info{};
            info.cbSize = sizeof(info);
            if (!GetMonitorInfoW(m, &info))
                return false;
            bounds = info.rcMonitor;
            ink.scale = lim(monitorScale(m) * GetSystemMetricsForDpi(SM_CXCURSOR, 96) / 32., .8, 3);
            scale = monitorScale(m) * (size == Small ? .75 : size == Large ? 1.3 : 1.);
            if (!layer.create(scale))
                return false;
            mon = m;
            cat.reset((bounds.right - bounds.left) / scale, (bounds.bottom - bounds.top) / scale,
                      (p.x - bounds.left) / scale, (p.y - bounds.top) / scale);
            DEVMODEW mode{};
            mode.dmSize = sizeof(mode);
            interval = 1. / 60;
            if (EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode) &&
                mode.dmDisplayFrequency >= 50)
                interval = 1. / lim(mode.dmDisplayFrequency, 60, 120);
        }
        cat.target((p.x - bounds.left) / scale, (p.y - bounds.top) / scale);
        return true;
    }
    void input(LPARAM l) {
        if (!enabled() || inMenu)
            return;
        RAWINPUT raw{};
        UINT bytes = sizeof(raw);
        if (GetRawInputData((HRAWINPUT)l, RID_INPUT, &raw, &bytes, sizeof(RAWINPUTHEADER)) != sizeof(raw) ||
            raw.header.dwType != RIM_TYPEMOUSE)
            return;
        const auto mask = raw.data.mouse.usButtonFlags;
        if (mask && track()) {
            ink.button(mask, now());
            if (mask & RI_MOUSE_LEFT_BUTTON_DOWN)
                cat.left(true);
            if (mask & RI_MOUSE_LEFT_BUTTON_UP)
                cat.left(false);
            if (mask & RI_MOUSE_RIGHT_BUTTON_DOWN) {
                cat.rightHeld = true;
                cat.queue(Wave);
            }
            if (mask & RI_MOUSE_RIGHT_BUTTON_UP)
                cat.rightHeld = false;
            if (mask & RI_MOUSE_MIDDLE_BUTTON_DOWN)
                cat.queue(Hop);
            if ((mask & RI_MOUSE_WHEEL) && !(GetAsyncKeyState(VK_CONTROL) & 0x8000))
                cat.wheel();
        }
        dirty = true;
        if (ink.basic || ink.down)
            ink.dirty = true;
    }
    void effects(double clock) {
        if (!enabled() || inMenu || (!ink.basic && !ink.selection))
            return;
        if (ink.dirty || clock >= ink.next) {
            ink.update(clock, custom, pointers, interval);
            if (ink.failed && pointers.dynamic && pointers.applied) {
                sync();
                notify(L"动画窗口不可用，已切回静态光标。");
            }
        }
    }
    void frame(double clock) {
        if (!track()) {
            next = clock + .2;
            dirty = false;
            return;
        }
        double dt = prev ? lim(clock - prev, .0001, .13) : interval;
        prev = clock;
        if (dirty && dt > .04)
            dt = interval;
        cat.advance(dt);
        if (!layer.draw(hwnd, cat, bounds)) {
            paused = true;
            sync();
            notify(L"桌面绘制失败，已暂停。");
            return;
        }
        if (!shown) {
            SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
            shown = true;
        }
        bool active = cat.play > .001 || cat.act || cat.pending || cat.speed > 1 || abs(cat.omega) > .04 ||
                      cat.t - cat.last < .55 || cat.yawn > .01 || cat.arch > .01 || cat.wake > .01 ||
                      (cat.sleep > .001 && cat.sleep < .998);
        double period = active ? interval : cat.sleep > .99 ? .125 : 1. / 24;
        next = (clock - next > period * .6 || clock < next) ? clock + period : next + period;
        dirty = false;
    }
    void menu() {
        if (inMenu || done)
            return;
        inMenu = true;
        ink.reset();
        if (pointers.applied && pointers.dynamic)
            pointers.apply(false);
        POINT p{};
        GetCursorPos(&p);
        HMENU h = CreatePopupMenu();
        auto add = [&](UINT id, const wchar_t *s, bool checked = false) {
            AppendMenuW(h, MF_STRING | (checked ? MF_CHECKED : 0), id, s);
        };
        add(Pause, paused ? L"继续跟随" : L"暂停跟随");
        add(Pointer, L"黑点和配套光标", custom);
        add(Basic, L"基础动画（切换、点击）", ink.basic);
        add(SelectFx, L"文字选择动画", ink.selection);
        add(Startup, L"登录时启动", autorun());
        AppendMenuW(h, MF_SEPARATOR, 0, nullptr);
        add(Small, L"小号", size == Small);
        add(Normal, L"标准大小", size == Normal);
        add(Large, L"大号", size == Large);
        AppendMenuW(h, MF_SEPARATOR, 0, nullptr);
        if (enabled())
            add(RollNow, L"打个滚");
        if (enabled())
            add(PlayNow, L"玩毛线球");
        add(Exit, L"退出并恢复光标");
        SetForegroundWindow(hwnd);
        UINT cmd =
            TrackPopupMenu(h, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, p.x, p.y, 0, hwnd, nullptr);
        DestroyMenu(h);
        PostMessageW(hwnd, WM_NULL, 0, 0);
        inMenu = false;
        cat.held = cat.drag = cat.rightHeld = false;
        if (cmd == Exit) {
            DestroyWindow(hwnd);
            return;
        }
        if (cmd == Pause)
            paused = !paused;
        if (cmd == Pointer)
            custom = !custom;
        if (cmd == Basic) {
            ink.basic = !ink.basic;
            ink.failed = false;
            settings(true);
        }
        if (cmd == SelectFx) {
            ink.selection = !ink.selection;
            settings(true);
        }
        if (cmd == Startup && !setAutorun(!autorun()))
            notify(L"未能修改登录启动选项。请检查权限和文件路径。");
        if (cmd >= Small && cmd <= Large) {
            size = cmd;
            mon = nullptr;
        }
        if (cmd == RollNow)
            cat.wheel();
        if (cmd == PlayNow && track())
            cat.playNow();
        sync();
    }
};

static App app;
static LRESULT CALLBACK windowProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (explorerRestart && msg == explorerRestart) {
        if (!app.testing && !app.addIcon())
            DestroyWindow(h);
        return 0;
    }
    switch (msg) {
    case WM_INPUT:
        app.input(l);
        break;
    case WM_DISPLAYCHANGE:
        app.mon = nullptr;
        app.dirty = true;
        return 0;
    case WM_NCHITTEST:
        return HTTRANSPARENT;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_QUERYENDSESSION:
        return TRUE;
    case WM_ENDSESSION:
        if (w)
            DestroyWindow(h);
        return 0;
    case duplicateMessage:
        app.menu();
        return 0;
    case trayMessage:
        if (l == WM_RBUTTONUP || l == WM_CONTEXTMENU)
            app.menu();
        if (l == WM_LBUTTONDBLCLK) {
            app.paused = !app.paused;
            app.sync();
        }
        return 0;
    case WM_CLOSE:
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        app.done = true;
        app.pointers.restore();
        if (!app.testing)
            Shell_NotifyIconW(NIM_DELETE, &app.tray);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}
static bool registerMouse(HWND h) {
    RAWINPUTDEVICE mouse{1, 2, RIDEV_INPUTSINK, h};
    return RegisterRawInputDevices(&mouse, 1, sizeof(mouse)) != 0;
}
// A local edit control is the only automation target of this standalone test.
static int testSelection() {
    HWND host = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP, -8000, -8000,
                                480, 140, nullptr, nullptr, instance, nullptr);
    if (!host)
        return 110;
    HWND edit = CreateWindowExW(0, L"EDIT", L"Coal selection test", WS_CHILD | WS_VISIBLE | ES_MULTILINE, 2,
                                2, 460, 102, host, nullptr, instance, nullptr);
    if (!edit)
        return 111;
    ShowWindow(host, SW_SHOWNOACTIVATE);
    SendMessageW(edit, EM_SETSEL, 0, 4);
    POINT end{25, 9};
    ClientToScreen(edit, &end);
    struct Local {
        HWND edit;
        POINT end;
        std::atomic<int> result{-1};
    };
    Local sample{edit, end};
    bool submitted =
        TrySubmitThreadpoolCallback(
            [](PTP_CALLBACK_INSTANCE, void *arg) {
                Local &s = *static_cast<Local *>(arg);
                int status = 112;
                if (SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {
                    {
                        ComPtr<IUIAutomation> ui;
                        ComPtr<IUIAutomationElement> el;
                        if (SUCCEEDED(CoCreateInstance(CLSID_CUIAutomation8, nullptr, CLSCTX_INPROC_SERVER,
                                                       IID_PPV_ARGS(&ui))) &&
                            SUCCEEDED(ui->ElementFromHandle(s.edit, &el))) {
                            SelectionQuery probe;
                            probe.anchor = s.end;
                            probe.end = {s.end.x + 450, s.end.y + 60};
                            status = probe.consider(el.Get()) && probe.count == 1 ? 0 : 113;
                            if (!status) {
                                SelectionPose pose;
                                pose.place(probe.lines.data(), probe.count, 1, 0);
                                if (pose.left.x >= probe.lines[0].left ||
                                    pose.right.x <= probe.lines[0].right || pose.right.x > s.end.x + 100 ||
                                    pose.right.y != pose.left.y)
                                    status = 115;
                            }
                        }
                    }
                    CoUninitialize();
                }
                s.result.store(status);
            },
            &sample, nullptr) != FALSE;
    if (!submitted)
        return 114;
    while (sample.result.load() < 0) {
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
            DispatchMessageW(&msg);
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 10, QS_ALLINPUT);
    }
    DestroyWindow(host);
    return sample.result.load();
}
// Verification uses a hidden layered window, real cursor resources, and no SetSystemCursor calls.
static int verify(HWND h, bool profile) {
    if (!registerMouse(h))
        return 11;
    {
        SelectionQuery q;
        q.anchor = {55, 36};
        q.end = {554, 77};
        double fragments[] = {148, 25, 163, 20, 52, 25, 96, 20};
        if (!q.collect(fragments, 8) || q.count != 1)
            return 120;
        SelectionPose pose;
        pose.place(q.lines.data(), q.count, 1, 0);
        if (pose.left.x != 48.5 || pose.right.x != 314.5 || pose.left.y != 35 || pose.right.y != 35)
            return 121;
        for (int i = 1; i <= 20; i++)
            if (pose.opacity(i * .01) < pose.opacity((i - 1) * .01))
                return 122;
        pose.leave = .35;
        for (int i = 36; i <= 60; i++)
            if (pose.opacity(i * .01) > pose.opacity((i - 1) * .01))
                return 123;
        std::swap(q.anchor, q.end);
        double wrapped[] = {42, 49, 35, 20, 52, 25, 259, 20};
        if (!q.collect(wrapped, 8) || q.count != 2)
            return 124;
        pose.place(q.lines.data(), q.count, 1.5, 2);
        if (pose.left.x != 46.75 || pose.left.y != 35 || pose.right.x != 82.25 || pose.right.y != 59)
            return 125;
        q.anchor = q.end = {900, 550};
        if (q.collect(fragments, 8))
            return 126;
    }
    for (int i = 0; i <= int(_countof(Pointers::ids)); i++) {
        HCURSOR cur = Pointers::load(i);
        if (!cur)
            return 20 + i;
        ICONINFO info{};
        if (!GetIconInfo(cur, &info) || info.fIcon)
            return 40 + i;
        if (info.hbmColor)
            DeleteObject(info.hbmColor);
        if (info.hbmMask)
            DeleteObject(info.hbmMask);
        DestroyCursor(cur);
    }
    if (!app.pointers.protect())
        return 60;
    app.ink.rememberRoles();
    for (int i = 0; i < 13; i++) {
        if (i != 10 && !app.ink.roles[i])
            return 72 + i;
        for (int j = 0; j < i; j++)
            if (app.ink.roles[i] && app.ink.roles[i] == app.ink.roles[j])
                return 85 + i;
    }
    for (bool basic : {false, true})
        for (bool text : {false, true}) {
            Effects probe;
            probe.basic = basic;
            probe.selection = text;
            probe.button(RI_MOUSE_LEFT_BUTTON_DOWN, 10);
            if ((probe.motion.click == 10) != basic)
                return 99;
            if (!text && (probe.down || probe.drag || probe.job))
                return 100;
            if (!probe.cursor.square(1.5))
                return 101;
            probe.cursor.raster.glyph(symbol(1));
            if (!probe.cursor.show({-4000, -4000}, true))
                return 102;
            if (SendMessageW(probe.cursor.window, WM_NCHITTEST, 0, 0) != HTTRANSPARENT ||
                SendMessageW(probe.cursor.window, WM_MOUSEACTIVATE, 0, 0) != MA_NOACTIVATE)
                return 103;
            if (!probe.lines[0].allocate(140, 6, 1.5))
                return 104;
            probe.lines[0].raster.sweep(.34, false);
            if (!probe.lines[0].show({-4000, -4000}, true))
                return 105;
            probe.reset();
            if (probe.motion.active(10) || probe.drag || probe.down || probe.count)
                return 106;
        }
    if (!app.track())
        return 61;
    app.sync();
    if (app.pointers.applied || IsWindowVisible(h))
        return 62;
    if (SendMessageW(h, WM_NCHITTEST, 0, 0) != HTTRANSPARENT)
        return 69;
    if (SendMessageW(h, WM_MOUSEACTIVATE, 0, 0) != MA_NOACTIVATE)
        return 70;
    app.full = true;
    app.sync();
    if (app.enabled() || app.mon)
        return 71;
    app.full = false;
    app.paused = true;
    app.sync();
    if (app.enabled())
        return 63;
    app.paused = false;
    app.sync();
    RECT area{-4000, -4000, -3000, -3300};
    Cat cat;
    cat.reset(1024, 700, 500, 450);
    Layer layer;
    for (double s : {.75, 1., 1.25, 1.5, 2., 2.6}) {
        if (!layer.create(s))
            return 64;
        cat.queue(Hop);
        for (int i = 0; i < 12; i++) {
            cat.advance(.04);
            if (!layer.draw(h, cat, area))
                return 65;
        }
    }
    if (IsWindowVisible(h) || app.pointers.applied)
        return 66;
    if (profile) {
        if (!layer.create(1))
            return 67;
        double start = now();
        int frame = 0;
        bool rested = false;
        while (now() - start < 12) {
            double t = now() - start;
            if (t < 6)
                cat.target(500 + 210 * cos(t * 2), 350 + 128 * sin(t * 2));
            else if (!rested) {
                cat.reset(1024, 700, 500, 450);
                cat.advance(10);
                rested = true;
            }
            cat.advance(t < 6 ? 1. / 60 : 1. / 8);
            if (!layer.draw(h, cat, area))
                return 68;
            if (t < 6)
                frame++;
            else
                frame = 0;
            double wait = t < 6 ? start + frame / 60. - now() : .124;
            if (wait > 0)
                Sleep(DWORD(wait * 1000));
        }
    }
    return 0;
}
int WINAPI wWinMain(HINSTANCE ins, HINSTANCE, PWSTR args, int) {
    instance = ins;
    if (!wcsncmp(args, L"--watch ", 8))
        return watch(args);
    if (!wcscmp(args, L"--test-selection"))
        return testSelection();
    app.testing = !wcscmp(args, L"--selftest") || !wcscmp(args, L"--profile");
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (!app.testing) {
        HANDLE lock = CreateMutexW(nullptr, FALSE, L"Local\\Coal.DesktopPet.Mutex.1");
        if (!lock || GetLastError() == ERROR_ALREADY_EXISTS) {
            if (HWND existing = FindWindowW(cls, nullptr))
                PostMessageW(existing, duplicateMessage, 0, 0);
            return 0;
        }
    }
    explorerRestart = RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSW wc{};
    wc.hInstance = instance;
    wc.lpszClassName = cls;
    wc.lpfnWndProc = windowProc;
    wc.hIcon = LoadIconW(ins, MAKEINTRESOURCEW(1));
    if (!RegisterClassW(&wc))
        return 1;
    WNDCLASSW overlay{};
    overlay.hInstance = instance;
    overlay.lpfnWndProc = effectProc;
    overlay.lpszClassName = L"Coal.Ink.2";
    if (!RegisterClassW(&overlay))
        return 4;
    HWND h = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW |
                                 WS_EX_NOACTIVATE,
                             cls, L"煤球", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, instance, nullptr);
    if (!h)
        return 2;
    app.hwnd = h;
    if (app.testing) {
        int ret = verify(h, !wcscmp(args, L"--profile"));
        DestroyWindow(h);
        return ret;
    }
    if (!registerMouse(h) || !app.addIcon()) {
        DestroyWindow(h);
        MessageBoxW(nullptr, L"无法启动鼠标输入或托盘图标，系统光标未更改。", L"煤球", MB_ICONWARNING);
        return 3;
    }
    app.settings(false);
    app.check();
    app.sync();
    HANDLE timer =
        CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!timer)
        timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    double scheduled = 0;
    while (!app.done) {
        MSG msg{};
        for (int i = 0; i < 96 && PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE); i++) {
            if (msg.message == WM_QUIT) {
                app.done = true;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (app.done)
            break;
        double clock = now();
        if (clock >= app.nextCheck)
            app.check();
        if (app.enabled() && (clock >= app.next || (app.dirty && clock - app.prev >= app.interval * .9)))
            app.frame(clock);
        app.effects(now());
        double until = app.enabled() ? min(app.next, app.nextCheck) : app.nextCheck;
        if (app.enabled() && (app.ink.basic || app.ink.selection))
            until = min(until, app.ink.next);
        if (app.enabled() && app.dirty)
            until = min(until, app.prev + app.interval);
        double wait = until - now();
        if (wait <= 0)
            continue;
        LARGE_INTEGER due;
        due.QuadPart = -max(1LL, LONGLONG(wait * 10000000));
        if (timer && (scheduled == until || SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE))) {
            scheduled = until;
            if (MsgWaitForMultipleObjectsEx(1, &timer, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE) ==
                WAIT_OBJECT_0)
                scheduled = 0;
        } else
            MsgWaitForMultipleObjectsEx(0, nullptr, DWORD(ceil(wait * 1000)), QS_ALLINPUT,
                                        MWMO_INPUTAVAILABLE);
    }
    if (timer)
        CloseHandle(timer);
    if (IsWindow(h))
        DestroyWindow(h);
    return 0;
}
