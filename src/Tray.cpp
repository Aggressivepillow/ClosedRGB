#include "Tray.h"

#include "Logger.h"

#ifdef _WIN32

#include <windows.h>
#include <windowsx.h>
#include <ole2.h>  // before the shell headers (WIN32_LEAN_AND_MEAN leaves it out)
#include <shellapi.h>
#include <shlobj.h>
#include <exdisp.h>
#include <shldisp.h>

#include <cmath>
#include <cwchar>
#include <future>
#include <thread>

namespace {
constexpr const wchar_t* kClassName = L"ClosedRGB_Tray";
constexpr UINT kCallback = WM_APP + 1;
constexpr UINT kIconId = 1;
constexpr UINT_PTR kRetryTimer = 1;
enum MenuItem : UINT { kOpen = 1, kReconnect, kExit };

std::wstring Widen(const std::string& s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
    return w;
}

// A lilac ring on transparent, drawn here so no icon file is needed.
HICON MakeIcon(int size) {
    BITMAPV5HEADER bi{};
    bi.bV5Size = sizeof(bi);
    bi.bV5Width = size;
    bi.bV5Height = -size;  // top-down
    bi.bV5Planes = 1;
    bi.bV5BitCount = 32;
    bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask = 0x00FF0000;
    bi.bV5GreenMask = 0x0000FF00;
    bi.bV5BlueMask = 0x000000FF;
    bi.bV5AlphaMask = 0xFF000000;
    void* bits = nullptr;
    HDC dc = GetDC(nullptr);
    HBITMAP colour = CreateDIBSection(dc, reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, dc);
    HBITMAP mask = CreateBitmap(size, size, 1, 1, nullptr);
    HICON icon = nullptr;
    if (colour && mask && bits) {
        auto* px = static_cast<DWORD*>(bits);
        const float c = (size - 1) / 2.0f, radius = size * 0.34f, half = size * 0.13f;
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                const float d = std::fabs(std::hypot(x - c, y - c) - radius) - half;
                const float a = d <= 0.0f ? 1.0f : d >= 1.0f ? 0.0f : 1.0f - d;
                px[y * size + x] = (static_cast<DWORD>(a * 255.0f) << 24) | 0x00B79CED;
            }
        }
        ICONINFO ii{};
        ii.fIcon = TRUE;
        ii.hbmColor = colour;
        ii.hbmMask = mask;
        icon = CreateIconIndirect(&ii);
    }
    if (colour) DeleteObject(colour);
    if (mask) DeleteObject(mask);
    return icon;
}

// Start `path` through the desktop's Explorer, so the GUI gets the user's
// normal rights even though this copy runs as Administrator. COM must be
// initialised on this thread.
HRESULT LaunchAsUser(const std::wstring& path, const std::wstring& dir) {
    IShellWindows* windows = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(&windows));
    if (FAILED(hr)) return hr;
    VARIANT desktop, empty;
    VariantInit(&desktop);
    VariantInit(&empty);
    desktop.vt = VT_I4;
    desktop.lVal = CSIDL_DESKTOP;
    long hwnd = 0;
    IDispatch* disp = nullptr;
    hr = windows->FindWindowSW(&desktop, &empty, SWC_DESKTOP, &hwnd, SWFO_NEEDDISPATCH, &disp);
    windows->Release();
    if (hr != S_OK || !disp) return FAILED(hr) ? hr : E_FAIL;

    IShellBrowser* browser = nullptr;
    IServiceProvider* services = nullptr;
    hr = disp->QueryInterface(IID_PPV_ARGS(&services));
    disp->Release();
    if (SUCCEEDED(hr)) {
        hr = services->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(&browser));
        services->Release();
    }
    if (FAILED(hr)) return hr;
    IShellView* view = nullptr;
    hr = browser->QueryActiveShellView(&view);
    browser->Release();
    if (FAILED(hr)) return hr;
    IDispatch* background = nullptr;
    hr = view->GetItemObject(SVGIO_BACKGROUND, IID_PPV_ARGS(&background));
    view->Release();
    if (FAILED(hr)) return hr;
    IShellFolderViewDual* folder = nullptr;
    hr = background->QueryInterface(IID_PPV_ARGS(&folder));
    background->Release();
    if (FAILED(hr)) return hr;
    IDispatch* app = nullptr;
    hr = folder->get_Application(&app);
    folder->Release();
    if (FAILED(hr)) return hr;
    IShellDispatch2* shell = nullptr;
    hr = app->QueryInterface(IID_PPV_ARGS(&shell));
    app->Release();
    if (FAILED(hr)) return hr;

    BSTR file = SysAllocString(path.c_str());
    VARIANT folderArg, show;
    VariantInit(&folderArg);
    VariantInit(&show);
    folderArg.vt = VT_BSTR;
    folderArg.bstrVal = SysAllocString(dir.c_str());
    show.vt = VT_I4;
    show.lVal = SW_SHOWNORMAL;
    hr = shell->ShellExecute(file, empty, folderArg, empty, show);
    VariantClear(&folderArg);
    SysFreeString(file);
    shell->Release();
    return hr;
}

// ClosedRGB_GUI.exe next to this program.
bool GuiPath(std::wstring& path, std::wstring& dir) {
    wchar_t self[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, self, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return false;
    dir.assign(self, n);
    const size_t slash = dir.find_last_of(L'\\');
    if (slash == std::wstring::npos) return false;
    dir.resize(slash);
    path = dir + L"\\ClosedRGB_GUI.exe";
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}
}  // namespace

struct TrayIcon::Impl {
    explicit Impl(TrayIcon& o) : owner(o) {}

    TrayIcon& owner;
    std::thread thread;
    HWND hwnd = nullptr;
    HICON icon = nullptr;
    UINT taskbarCreated = 0;

    NOTIFYICONDATAW Data() const {
        NOTIFYICONDATAW d{};
        d.cbSize = sizeof(d);
        d.hWnd = hwnd;
        d.uID = kIconId;
        return d;
    }

    void Add() {
        NOTIFYICONDATAW d = Data();
        d.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
        d.uCallbackMessage = kCallback;
        d.hIcon = icon;
        wcscpy_s(d.szTip, L"ClosedRGB");
        if (Shell_NotifyIconW(NIM_ADD, &d)) {
            d.uVersion = NOTIFYICON_VERSION_4;
            Shell_NotifyIconW(NIM_SETVERSION, &d);
            KillTimer(hwnd, kRetryTimer);
        } else {
            SetTimer(hwnd, kRetryTimer, 5000, nullptr);  // the taskbar may not be ready at login
        }
    }

    void Open() {
        if (TrayIcon::ShowGuiWindow()) return;
        std::wstring path, dir;
        if (!GuiPath(path, dir)) {
            LOG_WARN("Tray: ClosedRGB_GUI.exe is not next to this program");
            owner.Notify("ClosedRGB", "The ClosedRGB window is not installed. Run install.bat again to add it.");
            return;
        }
        AllowSetForegroundWindow(ASFW_ANY);  // let the new window come to the front
        const HRESULT hr = LaunchAsUser(path, dir);
        if (FAILED(hr)) {
            LOG_WARN("Tray: could not open the ClosedRGB window (error 0x" << std::hex << hr << std::dec << ")");
            owner.Notify("ClosedRGB", "Could not open the ClosedRGB window.");
        }
    }

    void Menu(int x, int y) {
        HMENU menu = CreatePopupMenu();
        if (!menu) return;
        AppendMenuW(menu, MF_STRING, kOpen, L"Open ClosedRGB");
        AppendMenuW(menu, MF_STRING, kReconnect, L"Reconnect devices");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, kExit, L"Exit (stops the lighting until next login)");
        SetMenuDefaultItem(menu, kOpen, FALSE);
        SetForegroundWindow(hwnd);  // or the menu stays open when clicking elsewhere
        const UINT align = GetSystemMetrics(SM_MENUDROPALIGNMENT) ? TPM_RIGHTALIGN : TPM_LEFTALIGN;
        const int cmd = TrackPopupMenuEx(menu, align | TPM_BOTTOMALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY,
                                         x, y, hwnd, nullptr);
        PostMessageW(hwnd, WM_NULL, 0, 0);
        DestroyMenu(menu);
        if (cmd == kOpen) Open();
        else if (cmd == kReconnect) owner.reconnect_ = true;
        else if (cmd == kExit) owner.exit_ = true;
    }

    static LRESULT CALLBACK Proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
        auto* self = reinterpret_cast<Impl*>(GetWindowLongPtrW(h, GWLP_USERDATA));
        if (self) {
            if (msg == kCallback) {
                switch (LOWORD(l)) {
                    case NIN_SELECT:
                    case NIN_KEYSELECT: self->Open(); break;
                    case WM_CONTEXTMENU: self->Menu(GET_X_LPARAM(w), GET_Y_LPARAM(w)); break;
                    default: break;
                }
                return 0;
            }
            if (msg == self->taskbarCreated || (msg == WM_TIMER && w == kRetryTimer)) {
                self->Add();  // Explorer restarted, or was not ready
                return 0;
            }
            if (msg == WM_POWERBROADCAST && w == PBT_APMRESUMEAUTOMATIC) self->owner.resumed_ = true;
            if (msg == WM_DESTROY) {
                NOTIFYICONDATAW d = self->Data();
                Shell_NotifyIconW(NIM_DELETE, &d);
                PostQuitMessage(0);
                return 0;
            }
        }
        return DefWindowProcW(h, msg, w, l);
    }

    void Run(std::promise<bool> started) {
        const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        WNDCLASSW wc{};
        wc.lpfnWndProc = Proc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = kClassName;
        RegisterClassW(&wc);
        // A hidden normal window: message-only ones get no broadcasts.
        hwnd = CreateWindowExW(WS_EX_TOOLWINDOW, kClassName, L"ClosedRGB tray", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr,
                               wc.hInstance, nullptr);
        const bool ok = hwnd != nullptr;
        if (ok) {
            taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
            // Explorer has fewer rights than an elevated copy: let these two through.
            ChangeWindowMessageFilterEx(hwnd, taskbarCreated, MSGFLT_ALLOW, nullptr);
            ChangeWindowMessageFilterEx(hwnd, kCallback, MSGFLT_ALLOW, nullptr);
            icon = MakeIcon(GetSystemMetrics(SM_CXSMICON));
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
            Add();
        }
        started.set_value(ok);
        MSG m;
        while (ok && GetMessageW(&m, nullptr, 0, 0) > 0) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        if (icon) DestroyIcon(icon);
        if (SUCCEEDED(com)) CoUninitialize();
    }
};

TrayIcon::TrayIcon() = default;

TrayIcon::~TrayIcon() {
    if (!impl_) return;
    if (impl_->hwnd) PostMessageW(impl_->hwnd, WM_CLOSE, 0, 0);
    if (impl_->thread.joinable()) impl_->thread.join();
}

bool TrayIcon::Start() {
    if (impl_) return impl_->hwnd != nullptr;
    impl_ = std::make_unique<Impl>(*this);
    std::promise<bool> started;
    auto result = started.get_future();
    impl_->thread = std::thread(&Impl::Run, impl_.get(), std::move(started));
    const bool ok = result.get();
    if (!ok) LOG_WARN("Could not create the tray icon");
    return ok;
}

void TrayIcon::Notify(const std::string& title, const std::string& text) {
    if (!impl_ || !impl_->hwnd) return;
    NOTIFYICONDATAW d = impl_->Data();
    d.uFlags = NIF_INFO;
    d.dwInfoFlags = NIIF_NONE | NIIF_NOSOUND | NIIF_RESPECT_QUIET_TIME;
    wcsncpy_s(d.szInfoTitle, Widen(title).c_str(), _TRUNCATE);
    wcsncpy_s(d.szInfo, Widen(text).c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &d);
}

bool TrayIcon::ShowGuiWindow() {
    HWND h = FindWindowW(L"GLFW30", L"ClosedRGB");  // GLFW's window class
    if (!h) return false;
    if (IsIconic(h)) ShowWindowAsync(h, SW_RESTORE);
    SetForegroundWindow(h);
    return true;
}

#else

struct TrayIcon::Impl {};
TrayIcon::TrayIcon() = default;
TrayIcon::~TrayIcon() = default;
bool TrayIcon::Start() { return false; }
void TrayIcon::Notify(const std::string&, const std::string&) {}
bool TrayIcon::ShowGuiWindow() { return false; }

#endif
