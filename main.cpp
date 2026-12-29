#define UNICODE
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>

#include <wincodec.h>
#include <MddBootstrap.h>
#include <microsoft.ui.xaml.window.h>
#undef GetCurrentTime
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.UI.Xaml.Interop.h>
#include <winrt/Microsoft.UI.Xaml.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>
#include <winrt/Microsoft.UI.Xaml.Markup.h>
#include <winrt/Microsoft.UI.Xaml.XamlTypeInfo.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include <filesystem>
#include <vector>
#include <algorithm>
#include <string>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
namespace fs = std::filesystem;
using std::wstring;
using Paths = std::vector<wstring>;

constexpr wchar_t settings[] = L"Software\\PathPaste";
constexpr wchar_t startup[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t className[] = L"PathPaste.Listener.1";
constexpr UINT trayEvent = WM_APP + 1;
constexpr UINT readTimer = 1, inputTimer = 2;
const UINT taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
constexpr UINT modifiers[] = {MOD_CONTROL | MOD_ALT, MOD_CONTROL | MOD_SHIFT,
                              MOD_ALT | MOD_SHIFT, MOD_CONTROL | MOD_ALT | MOD_SHIFT};
constexpr wchar_t keys[] = L"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
constexpr wchar_t const* separators[] = {L" ", L"\r\n", L", "};

int option(const wchar_t* name, int fallback, DWORD limit = 2)
{
    DWORD value{}, size = sizeof(value);
    if (RegGetValueW(HKEY_CURRENT_USER, settings, name, RRF_RT_REG_DWORD,
                     nullptr, &value, &size) || value >= limit)
        return fallback;
    return int(value);
}

bool save(const wchar_t* name, DWORD value)
{
    return RegSetKeyValueW(HKEY_CURRENT_USER, settings, name, REG_DWORD,
                           &value, sizeof(value)) == ERROR_SUCCESS;
}

constexpr wchar_t taskName[] = L"PathPaste";

bool elevated()
{
    HANDLE token{};
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    TOKEN_ELEVATION info{};
    DWORD size{};
    auto ok = GetTokenInformation(token, TokenElevation, &info, sizeof(info), &size);
    CloseHandle(token);
    return ok && info.TokenIsElevated;
}

bool runHidden(wstring const& command)
{
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, const_cast<wchar_t*>(command.c_str()), nullptr, nullptr,
                        FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
        return false;
    WaitForSingleObject(pi.hProcess, 15000);
    DWORD code{};
    auto ok = GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return ok && code == 0;
}

bool schtasks(wstring const& args)
{
    wchar_t system[32768]{};
    auto length = GetSystemDirectoryW(system, ARRAYSIZE(system));
    if (!length || length >= ARRAYSIZE(system)) return false;
    return runHidden(L"\"" + wstring(system) + L"\\schtasks.exe\" " + args);
}

bool legacyStartup()
{
    return RegGetValueW(HKEY_CURRENT_USER, startup, L"PathPaste", RRF_RT_REG_SZ,
                        nullptr, nullptr, nullptr) == ERROR_SUCCESS;
}

bool taskExists()
{
    return schtasks(L"/Query /TN \"" + wstring(taskName) + L"\"");
}

bool createTask()
{
    wchar_t exe[32768]{};
    if (!GetModuleFileNameW(nullptr, exe, ARRAYSIZE(exe))) return false;
    return schtasks(L"/Create /TN \"" + wstring(taskName) + L"\" /TR \"\\\"" + exe +
                    L"\\\" --tray\" /SC ONLOGON /RL HIGHEST /F");
}

// Runs elevated: register a highest-privilege logon task so startup never prompts UAC.
bool updateStartup(bool on)
{
    if (!elevated()) {
        if (!on) {
            auto error = RegDeleteKeyValueW(HKEY_CURRENT_USER, startup, L"PathPaste");
            return error == ERROR_SUCCESS || error == ERROR_FILE_NOT_FOUND;
        }
        wchar_t exe[32768]{};
        GetModuleFileNameW(nullptr, exe, ARRAYSIZE(exe));
        auto command = L"\"" + wstring(exe) + L"\" --tray";
        return RegSetKeyValueW(HKEY_CURRENT_USER, startup, L"PathPaste", REG_SZ,
                               command.c_str(), DWORD((command.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
    }
    if (!on) {
        schtasks(L"/Delete /TN \"" + wstring(taskName) + L"\" /F");
        RegDeleteKeyValueW(HKEY_CURRENT_USER, startup, L"PathPaste");
        return !taskExists() && !legacyStartup();
    }
    if (!createTask()) return false;
    RegDeleteKeyValueW(HKEY_CURRENT_USER, startup, L"PathPaste");
    return true;
}

fs::path cacheDir()
{
    wchar_t exe[32768]{};
    DWORD length = GetModuleFileNameW(nullptr, exe, ARRAYSIZE(exe));
    check_bool(length && length < ARRAYSIZE(exe));
    return fs::path(exe).parent_path() / L"Images";
}

wstring saveImage(IWICBitmapSource* source, IWICImagingFactory* factory)
{
    auto dir = cacheDir();
    fs::create_directories(dir);
    GUID id{};
    check_hresult(CoCreateGuid(&id));
    wchar_t name[40]{};
    StringFromGUID2(id, name, 40);
    auto file = dir / (wstring(name) + L".png");
    try {
        com_ptr<IWICStream> stream;
        check_hresult(factory->CreateStream(stream.put()));
        check_hresult(stream->InitializeFromFilename(file.c_str(), GENERIC_WRITE));
        com_ptr<IWICBitmapEncoder> encoder;
        check_hresult(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, encoder.put()));
        check_hresult(encoder->Initialize(stream.get(), WICBitmapEncoderNoCache));
        com_ptr<IWICBitmapFrameEncode> frame;
        check_hresult(encoder->CreateNewFrame(frame.put(), nullptr));
        check_hresult(frame->Initialize(nullptr));
        check_hresult(frame->WriteSource(source, nullptr));
        check_hresult(frame->Commit());
        check_hresult(encoder->Commit());
    } catch (...) {
        std::error_code error;
        fs::remove(file, error);
        throw;
    }
    return file.wstring();
}

struct ClipboardLock {
    bool opened;
    ~ClipboardLock() { if (opened) CloseClipboard(); }
};

Paths readPaths(HDROP drop)
{
    Paths result;
    UINT count = DragQueryFileW(drop, 0xffffffff, nullptr, 0);
    for (UINT i = 0; i < count; ++i) {
        UINT length = DragQueryFileW(drop, i, nullptr, 0);
        wstring path(length + 1, 0);
        if (!length || DragQueryFileW(drop, i, path.data(), length + 1) != length)
            throw hresult_error(E_FAIL);
        path.resize(length);
        result.push_back(std::move(path));
    }
    return result;
}

wstring formatPaths(Paths const& paths, int separator, bool quote, bool slash)
{
    wstring result;
    for (auto const& path : paths) {
        if (!result.empty()) result += separators[separator];
        if (quote) result += L'"';
        result += path;
        if (quote) result += L'"';
    }
    if (slash) std::replace(result.begin(), result.end(), L'\\', L'/');
    return result;
}

bool typeText(wstring const& value)
{
    std::vector<INPUT> events;
    for (wchar_t ch : value) {
        if (ch == L'\r') continue;
        INPUT input{};
        input.type = INPUT_KEYBOARD;
        if (ch == L'\n') input.ki.wVk = VK_RETURN;
        else {
            input.ki.wScan = ch;
            input.ki.dwFlags = KEYEVENTF_UNICODE;
        }
        events.push_back(input);
        input.ki.dwFlags |= KEYEVENTF_KEYUP;
        events.push_back(input);
    }
    return SendInput(UINT(events.size()), events.data(), sizeof(INPUT)) == events.size();
}

#include "panel.h"

struct App : ApplicationT<App, Markup::IXamlMetadataProvider>
{
    XamlTypeInfo::XamlControlsXamlMetaDataProvider metadata;
    Markup::IXamlType GetXamlType(Windows::UI::Xaml::Interop::TypeName const& type)
    { return metadata.GetXamlType(type); }
    Markup::IXamlType GetXamlType(hstring const& name)
    { return metadata.GetXamlType(name); }
    auto GetXmlnsDefinitions() { return metadata.GetXmlnsDefinitions(); }

    Window window{nullptr};
    FrameworkElement root{nullptr};
    HWND listener{}, mainWindow{}, target{};
    NOTIFYICONDATAW tray{sizeof(tray)};
    int mod = option(L"Modifiers", 0, 4);
    int key = option(L"Key", 21, 36);
    int separator = option(L"Separator", 0, 3);
    bool quote = option(L"Quote", 1);
    bool slash = option(L"Slash", 0);
    bool images = option(L"Images", 0);
    bool listening{}, exiting{};
    int hotkey{}, retries{}, ticks{};
    DWORD sequence{};
    Paths paths;

    template<class T> T control(wchar_t const* name)
    { return root.FindName(name).as<T>(); }

    void status(wstring const& message)
    { control<TextBlock>(L"Status").Text(message); }

    void alert(wchar_t const* message)
    {
        status(message);
        tray.uFlags = NIF_INFO;
        wcscpy_s(tray.szInfoTitle, L"PathPaste");
        wcscpy_s(tray.szInfo, message);
        tray.dwInfoFlags = NIIF_WARNING;
        Shell_NotifyIconW(NIM_MODIFY, &tray);
    }

    void installTray()
    {
        tray.hWnd = listener;
        tray.uID = 1;
        tray.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
        tray.uCallbackMessage = trayEvent;
        if (!tray.hIcon) {
            SHSTOCKICONINFO icon{sizeof(icon)};
            check_hresult(SHGetStockIconInfo(SIID_FOLDEROPEN, SHGSI_ICON | SHGSI_SMALLICON, &icon));
            tray.hIcon = icon.hIcon;
        }
        wcscpy_s(tray.szTip, L"PathPaste · 路径粘贴");
        check_bool(Shell_NotifyIconW(NIM_ADD, &tray));
    }

    void preview()
    {
        auto text = formatPaths(paths, separator, quote, slash);
        control<TextBlock>(L"Preview").Text(text.empty() ? L"在资源管理器中复制文件或文件夹" : text);
        control<TextBlock>(L"Count").Text(std::to_wstring(paths.size()) + L" 项");
    }

    void capture()
    {
        if (!listening || GetClipboardSequenceNumber() == sequence) return;
        ClipboardLock lock{OpenClipboard(listener) != FALSE};
        if (!lock.opened) {
            if (++retries < 12) SetTimer(listener, readTimer, 50, nullptr);
            else alert(L"剪贴板正忙，请重新复制文件。");
            return;
        }
        Paths next;
        com_ptr<IWICImagingFactory> factory;
        com_ptr<IWICBitmap> bitmap;
        if (IsClipboardFormatAvailable(CF_HDROP)) {
            auto drop = static_cast<HDROP>(GetClipboardData(CF_HDROP));
            check_bool(drop != nullptr);
            next = readPaths(drop);
        } else if (images && IsClipboardFormatAvailable(CF_BITMAP)) {
            auto handle = static_cast<HBITMAP>(GetClipboardData(CF_BITMAP));
            check_bool(handle != nullptr);
            check_hresult(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(factory.put())));
            check_hresult(factory->CreateBitmapFromHBITMAP(handle, nullptr, WICBitmapIgnoreAlpha, bitmap.put()));
        }
        sequence = GetClipboardSequenceNumber();
        CloseClipboard();
        lock.opened = false;
        if (bitmap) next.push_back(saveImage(bitmap.get(), factory.get()));
        if (!next.empty()) {
            paths = std::move(next);
            preview();
            if (hotkey) status(L"路径已更新");
        }
    }

    void setListening(bool enable)
    {
        if (enable == listening) return;
        if (enable) {
            sequence = GetClipboardSequenceNumber();
            check_bool(AddClipboardFormatListener(listener));
        } else {
            RemoveClipboardFormatListener(listener);
            KillTimer(listener, readTimer);
        }
        listening = enable;
        status(enable ? L"正在监听剪贴板" : L"已暂停监听");
    }

    void applyKey()
    {
        int m = control<ComboBox>(L"Modifiers").SelectedIndex();
        int k = control<ComboBox>(L"Key").SelectedIndex();
        if (m < 0 || k < 0) return;
        if (!hotkey || m != mod || k != key) {
            int id = hotkey == 1 ? 2 : 1;
            if (!RegisterHotKey(listener, id, modifiers[m] | MOD_NOREPEAT, keys[k])) {
                control<ComboBox>(L"Modifiers").SelectedIndex(mod);
                control<ComboBox>(L"Key").SelectedIndex(key);
                status(hotkey ? L"快捷键被占用，已恢复原快捷键" : L"快捷键被占用，请更换组合后保存");
                return;
            }
            if (hotkey) UnregisterHotKey(listener, hotkey);
            hotkey = id;
            mod = m;
            key = k;
        }
        status(save(L"Modifiers", mod) && save(L"Key", key) ?
               (listening ? L"正在监听剪贴板" : L"已暂停监听") : L"快捷键设置保存失败");
    }

    void paste()
    {
        if (!target || GetForegroundWindow() != target) return;
        for (int vk : {VK_CONTROL, VK_MENU, VK_SHIFT, VK_LWIN, VK_RWIN, int(keys[key])}) {
            if (GetAsyncKeyState(vk) & 0x8000) {
                if (++ticks < 150) SetTimer(listener, inputTimer, 16, nullptr);
                return;
            }
        }
        if (listening && GetClipboardSequenceNumber() != sequence) capture();
        if (paths.empty()) alert(L"请先复制文件或文件夹。");
        else if (!typeText(formatPaths(paths, separator, quote, slash)))
            alert(L"输入失败，请检查目标窗口权限。");
    }

    void show()
    {
        window.Activate();
        ShowWindow(mainWindow, IsIconic(mainWindow) ? SW_RESTORE : SW_SHOW);
        SetForegroundWindow(mainWindow);
    }

    void menu()
    {
        HMENU popup = CreatePopupMenu();
        AppendMenuW(popup, MF_STRING, 1, L"打开 PathPaste");
        AppendMenuW(popup, MF_STRING, 2, listening ? L"暂停监听" : L"恢复监听");
        AppendMenuW(popup, MF_STRING, 3, L"退出");
        POINT pos{};
        GetCursorPos(&pos);
        SetForegroundWindow(listener);
        int choice = TrackPopupMenu(popup, TPM_RETURNCMD | TPM_RIGHTBUTTON,
                                    pos.x, pos.y, 0, listener, nullptr);
        DestroyMenu(popup);
        PostMessageW(listener, WM_NULL, 0, 0);
        if (choice == 1) show();
        if (choice == 2) control<ToggleSwitch>(L"Listen").IsOn(!listening);
        if (choice == 3) {
            exiting = true;
            window.Close();
        }
    }

    static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
    {
        auto self = reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (!self) return DefWindowProcW(hwnd, msg, wp, lp);
        try {
            if (msg == WM_CLIPBOARDUPDATE) {
                self->retries = 0;
                SetTimer(hwnd, readTimer, 45, nullptr);
            } else if (msg == WM_HOTKEY && wp == self->hotkey) {
                self->target = GetForegroundWindow();
                self->ticks = 0;
                self->paste();
            } else if (msg == WM_TIMER) {
                KillTimer(hwnd, wp);
                if (wp == readTimer) self->capture();
                if (wp == inputTimer) self->paste();
            } else if (msg == trayEvent) {
                if (lp == WM_LBUTTONUP) self->show();
                if (lp == WM_RBUTTONUP) self->menu();
            } else if (msg == WM_APP + 2) self->show();
            else if (msg == taskbarCreated) self->installTray();
            else return DefWindowProcW(hwnd, msg, wp, lp);
        } catch (...) {
            self->alert(L"操作失败，请检查文件或重新复制。");
        }
        return 0;
    }

    void bindSwitch(const wchar_t* name, bool& value)
    {
        auto toggle = control<ToggleSwitch>(name);
        toggle.IsOn(value);
        toggle.Toggled([this, name, &value](auto const& sender, auto const&) {
            value = sender.template as<ToggleSwitch>().IsOn();
            if (!save(name, value)) status(L"设置保存失败");
            preview();
        });
    }

    void setup()
    {
        auto mods = control<ComboBox>(L"Modifiers");
        auto letters = control<ComboBox>(L"Key");
        for (auto label : {L"Ctrl + Alt", L"Ctrl + Shift", L"Alt + Shift", L"Ctrl + Alt + Shift"})
            mods.Items().Append(box_value(hstring(label)));
        for (auto ch : wstring(keys)) letters.Items().Append(box_value(hstring(wstring(1, ch))));
        mods.SelectedIndex(mod);
        letters.SelectedIndex(key);
        control<Button>(L"Apply").Click([this](auto&&, auto&&) { applyKey(); });
        auto sep = control<ComboBox>(L"Separator");
        for (auto label : {L"空格", L"换行（终端可能提交）", L"逗号"})
            sep.Items().Append(box_value(hstring(label)));
        sep.SelectedIndex(separator);
        sep.SelectionChanged([this](auto&&, auto&&) {
            separator = control<ComboBox>(L"Separator").SelectedIndex();
            if (!save(L"Separator", separator)) status(L"设置保存失败");
            preview();
        });
        bindSwitch(L"Quote", quote);
        bindSwitch(L"Slash", slash);
        bindSwitch(L"Images", images);
        control<Button>(L"Folder").Click([this](auto&&, auto&&) {
            try {
                auto folder = cacheDir();
                fs::create_directories(folder);
                if (INT_PTR(ShellExecuteW(nullptr, L"open", folder.c_str(), nullptr, nullptr, SW_SHOW)) <= 32)
                    status(L"无法打开缓存目录");
            } catch (...) { status(L"无法创建缓存目录"); }
        });
        if (elevated() && legacyStartup() && createTask())
            RegDeleteKeyValueW(HKEY_CURRENT_USER, startup, L"PathPaste");
        auto start = control<ToggleSwitch>(L"Startup");
        start.IsOn(taskExists() || legacyStartup());
        start.Toggled([this](auto&&, auto&&) {
            if (!updateStartup(control<ToggleSwitch>(L"Startup").IsOn()))
                status(L"无法更新开机启动设置");
        });
        setListening(true);
        control<ToggleSwitch>(L"Listen").Toggled([this](auto&&, auto&&) {
            setListening(control<ToggleSwitch>(L"Listen").IsOn());
        });
        applyKey();
        preview();
    }

    void OnLaunched(LaunchActivatedEventArgs const&)
    {
        try {
            Resources().MergedDictionaries().Append(XamlControlsResources());
            window = Window();
            window.Title(L"PathPaste");
            check_hresult(window.as<IWindowNative>()->get_WindowHandle(&mainWindow));
            window.SystemBackdrop(Media::MicaBackdrop());
            root = Markup::XamlReader::Load(panel).as<FrameworkElement>();
            window.Content(root);
            int dpi = GetDpiForWindow(mainWindow);
            SetWindowPos(mainWindow, nullptr, 0, 0, MulDiv(625,dpi,96), MulDiv(730,dpi,96),
                         SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
            WNDCLASSW wc{};
            wc.hInstance = GetModuleHandleW(nullptr);
            wc.lpfnWndProc = proc;
            wc.lpszClassName = className;
            check_bool(RegisterClassW(&wc));
            listener = CreateWindowW(className, L"", WS_POPUP, 0,0,0,0,
                                     nullptr, nullptr, wc.hInstance, nullptr);
            check_bool(listener != nullptr);
            SetWindowLongPtrW(listener, GWLP_USERDATA, LONG_PTR(this));
            setup();
            installTray();
            window.Closed([this](auto&&, WindowEventArgs const& args) {
                if (!exiting) {
                    args.Handled(true);
                    ShowWindow(mainWindow, SW_HIDE);
                    return;
                }
                Shell_NotifyIconW(NIM_DELETE, &tray);
                DestroyIcon(tray.hIcon);
                if (hotkey) UnregisterHotKey(listener, hotkey);
                if (listening) RemoveClipboardFormatListener(listener);
                DestroyWindow(listener);
            });
            if (!hotkey || !wcsstr(GetCommandLineW(), L" --tray")) show();
        } catch (...) {
            MessageBoxW(nullptr, to_message().c_str(), L"PathPaste 启动失败", MB_ICONERROR);
            Exit();
        }
    }
};

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    auto mutex = CreateMutexW(nullptr, FALSE, L"Local\\PathPaste.Instance.1");
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        if (auto hwnd = FindWindowW(className, nullptr)) PostMessageW(hwnd, WM_APP+2, 0, 0);
        return 0;
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    init_apartment(apartment_type::single_threaded);
    if (FAILED(MddBootstrapInitialize(0x00010008, nullptr, {})) &&
        FAILED(MddBootstrapInitialize(0x00010006, nullptr, {})) &&
        FAILED(MddBootstrapInitialize(0x00010004, nullptr, {}))) {
        MessageBoxW(nullptr, L"无法加载 Windows App Runtime 1.4、1.6 或 1.8 x64，请检查运行时安装。", L"PathPaste", MB_ICONERROR);
        return 1;
    }
    Application::Start([](auto&&) { make<App>(); });
    MddBootstrapShutdown();
    return 0;
}
