// honmaru-data.exe: the Vita's data from the player's disc, on Windows, in one file with a window: choose the image, press the button.
//   honmaru-data.exe [<disc image> [<folder>]]          both filled in already (an image dropped on the program's icon)
//   honmaru-data.exe --auto <disc image> <folder>       begins at once and closes itself: 0 if all is well, and what it did in <folder>\honmaru-data.log

#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <atomic>
#include <cstdio>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>

#include "common/files.h"
#include "packer/steps.h"

using namespace honmaru;
using t4r::u64;

namespace {

enum Id { kDisc = 100, kFindDisc, kFolder, kFindFolder, kGo, kOpen, kBar, kState, kDiscState };
constexpr UINT kDone = WM_APP + 1;
constexpr u64 kRoom = 800'000'000; // what the data takes, and a little
constexpr int kWide = 560, kHigh = 372;

HWND g_window;
HFONT g_font, g_large;
std::thread g_work;
std::atomic<bool> g_stop{false}, g_busy{false};
std::atomic<int> g_part{0}; // of a thousand
std::mutex g_lock;
std::string g_doing, g_wrong;
std::string g_made; // the folder with the data
bool g_auto = false;
int g_result = 1;

std::wstring wide(const std::string& s) {
    std::wstring w(size_t(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0)), 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), int(w.size()));
    return w;
}
std::string utf8(const std::wstring& w) {
    std::string s(size_t(WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr)), 0);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), int(s.size()), nullptr, nullptr);
    return s;
}
HWND item(int id) { return GetDlgItem(g_window, id); }
std::string text(int id) {
    std::wstring w(size_t(GetWindowTextLengthW(item(id))) + 1, 0);
    w.resize(size_t(GetWindowTextW(item(id), w.data(), int(w.size()))));
    while (!w.empty() && (w.back() == L' ' || w.back() == L'"'))
        w.pop_back();
    while (!w.empty() && (w.front() == L' ' || w.front() == L'"'))
        w.erase(w.begin());
    return utf8(w);
}
void say(int id, const std::string& s) { SetWindowTextW(item(id), wide(s).c_str()); }

// The disc, or why it is not one the game can be made from, in words for who has never heard of ISO 9660.
std::string open_image(t4r::Disc& disc, const std::string& path) {
    std::error_code bad;
    if (path.empty() || !std::filesystem::is_regular_file(path, bad))
        return "There is no such file.";
    std::string err;
    try {
        if (!open_disc(disc, path, err)) {
            if (err.starts_with("cannot open"))
                return "The file cannot be opened. Is another program using it?";
            return err.starts_with("no TEKKEN") || err.starts_with("no SYSTEM") ? "This is a disc image, but not of Tekken 4."
                                                                                : "This is not a disc image in the ISO format. (.zip, .7z, .chd and .bin files must be turned into an .iso first.)";
        }
        if (disc.boot_elf_name() != "SLUS_203.28")
            return "This is another release of Tekken 4 (" + disc.boot_elf_name() + "). Only the American one works: SLUS-20328.";
    } catch (const std::exception&) {
        return "The disc image is damaged or not complete.";
    }
    return {};
}

void doing(const std::string& what) {
    const std::lock_guard l(g_lock);
    g_doing = what;
}

std::string all_steps(const std::string& image, const std::string& folder) {
    namespace fs = std::filesystem;
    t4r::Disc disc;
    if (std::string why = open_image(disc, image); !why.empty())
        return why;
    const std::string to = (fs::path(folder) / "honmaru").string(), pak = to + "/tekken4.pak";
    std::error_code bad;
    fs::create_directories(to + "/films", bad);
    if (bad)
        return "Cannot make the folder " + to;
    u64 there = 0;
    for (fs::recursive_directory_iterator it(to, bad), end; !bad && it != end; it.increment(bad))
        if (std::error_code e; it->is_regular_file(e))
            there += it->file_size(e);
    if (const auto room = fs::space(to, bad); !bad && room.available + there < kRoom)
        return "There is not enough room on that disk: 800 MB are needed, and " + std::to_string(room.available / 1'000'000) + " MB are free.";
    const auto from_to = [](double a, double b) {
        return [=](double x) { return g_part = int(1000 * (a + (b - a) * x)), !g_stop; };
    };
    std::string why;
    doing("Checking what is there already...");
    if (!fs::exists(pak, bad) || !check_data(disc, pak, from_to(0, 0.02)).empty()) {
        if (g_stop)
            return kStopped;
        doing("Copying the fighters, the stages and the sound...");
        if (why = pack_data(disc, pak + ".part", false, from_to(0.02, 0.07)); why.empty()) {
            doing("Comparing the copy with your disc...");
            why = check_data(disc, pak + ".part", from_to(0.07, 0.10));
        }
        if (why.empty())
            if (fs::rename(pak + ".part", pak, bad); bad)
                why = "Cannot write " + pak;
        if (!why.empty())
            return fs::remove(pak + ".part", bad), why;
    }
    doing("Making the moving pictures of the menus...");
    from_to(0.10, 0.10)(0);
    if (why = make_waves(disc, to + "/waves.bin"); !why.empty())
        return why;
    if (why = make_backdrops(disc, to); !why.empty() || g_stop)
        return g_stop ? kStopped : why;
    doing("Converting the films. This is the long part...");
    return make_films(disc, to + "/films", from_to(0.12, 1));
}

void work(const std::string image, const std::string folder) {
    SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED); // the PC does not go to sleep over it
    std::string why;
    try {
        why = all_steps(image, folder);
    } catch (const std::bad_alloc&) {
        why = "The PC has too little memory free. Close some programs and try again.";
    } catch (const std::exception& e) {
        why = std::string("Something went wrong: ") + e.what();
    }
    SetThreadExecutionState(ES_CONTINUOUS);
    {
        const std::lock_guard l(g_lock);
        g_wrong = why;
    }
    PostMessageW(g_window, kDone, 0, 0);
}

void look_at_disc() {
    const std::string path = text(kDisc);
    if (path.empty())
        return say(kDiscState, "");
    t4r::Disc disc;
    const std::string why = open_image(disc, path);
    say(kDiscState, why.empty() ? "Tekken 4, NTSC-U: this is the right disc." : why);
    if (why.empty() && text(kFolder).empty())
        say(kFolder, std::filesystem::path(path).parent_path().string());
}

void show_busy(bool busy) {
    g_busy = busy;
    for (const int id : {kDisc, kFindDisc, kFolder, kFindFolder})
        EnableWindow(item(id), !busy);
    say(kGo, busy ? "Cancel" : "Make the data");
    EnableWindow(item(kGo), TRUE);
    ShowWindow(item(kBar), busy ? SW_SHOW : SW_HIDE);
}

void go() {
    if (g_busy) {
        g_stop = true;
        EnableWindow(item(kGo), FALSE);
        return say(kState, "Stopping...");
    }
    const std::string image = text(kDisc), folder = text(kFolder);
    ShowWindow(item(kOpen), SW_HIDE);
    t4r::Disc disc;
    if (const std::string why = image.empty() ? "Choose your disc image first." : folder.empty() ? "Choose where to save the data first." : open_image(disc, image); !why.empty()) {
        if (g_auto)
            return g_wrong = why, void(PostMessageW(g_window, kDone, 0, 0));
        return void(MessageBoxW(g_window, wide(why).c_str(), L"honmaru", MB_ICONINFORMATION));
    }
    g_made = (std::filesystem::path(folder) / "honmaru").string();
    g_stop = false, g_part = 0, g_doing.clear();
    show_busy(true);
    SetTimer(g_window, 1, 200, nullptr);
    g_work = std::thread(work, image, folder);
}

void finished() {
    KillTimer(g_window, 1);
    if (g_work.joinable())
        g_work.join();
    show_busy(false);
    g_result = g_wrong.empty() ? 0 : 1;
    if (g_auto) {
        if (std::FILE* f = std::fopen((text(kFolder) + "/honmaru-data.log").c_str(), "w"))
            std::fprintf(f, "%s\n", g_wrong.empty() ? "all is well" : g_wrong.c_str()), std::fclose(f);
        return void(DestroyWindow(g_window));
    }
    if (g_wrong.empty()) {
        say(kState, "Done! Now copy the folder \"honmaru\" to ux0:data/ on your Vita, with VitaShell.");
        ShowWindow(item(kOpen), SW_SHOW);
        FlashWindow(g_window, TRUE);
    } else if (g_wrong == kStopped) {
        say(kState, "Stopped. Start again at any time: what is finished is kept.");
    } else {
        say(kState, "It did not work.");
        MessageBoxW(g_window, wide(g_wrong).c_str(), L"honmaru", MB_ICONERROR);
    }
}

void choose(bool folder) {
    IFileOpenDialog* d = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d))))
        return;
    DWORD how = 0;
    d->GetOptions(&how);
    d->SetOptions(how | FOS_FORCEFILESYSTEM | (folder ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST));
    const COMDLG_FILTERSPEC kinds[] = {{L"Disc images (*.iso)", L"*.iso"}, {L"All files", L"*.*"}};
    if (!folder)
        d->SetFileTypes(2, kinds);
    d->SetTitle(folder ? L"Where to save the data" : L"Your image of the Tekken 4 disc");
    IShellItem* it = nullptr;
    if (SUCCEEDED(d->Show(g_window)) && SUCCEEDED(d->GetResult(&it))) {
        if (PWSTR path = nullptr; SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
            SetWindowTextW(item(folder ? kFolder : kDisc), path);
            CoTaskMemFree(path);
            if (!folder)
                look_at_disc();
        }
        it->Release();
    }
    d->Release();
}

void build(HWND w) {
    const int dpi = GetDeviceCaps(GetDC(nullptr), LOGPIXELSX);
    const auto px = [&](int x) { return MulDiv(x, dpi, 96); };
    const auto font = [&](int size, int weight) {
        return CreateFontW(-px(size), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    };
    g_font = font(13, FW_NORMAL), g_large = font(22, FW_SEMIBOLD);
    const auto add = [&](const wchar_t* kind, const wchar_t* says, int id, DWORD style, int x, int y, int across, int down, HFONT f = nullptr) {
        const DWORD edge = std::wstring(kind) == L"EDIT" ? WS_EX_CLIENTEDGE : 0;
        const HWND h = CreateWindowExW(edge, kind, says, WS_CHILD | WS_VISIBLE | style, px(x), px(y), px(across), px(down), w, reinterpret_cast<HMENU>(intptr_t(id)), GetModuleHandleW(nullptr), nullptr);
        SendMessageW(h, WM_SETFONT, WPARAM(f ? f : g_font), TRUE);
        return h;
    };
    const int in = kWide - 40;
    add(L"STATIC", L"Tekken 4 for the PS Vita", 0, 0, 20, 14, in, 30, g_large);
    add(L"STATIC", L"Makes the data the Vita needs from your own disc.", 0, 0, 20, 46, in, 20);
    add(L"STATIC", L"1.  Your disc image (.iso). You can also drop it on this window.", 0, 0, 20, 82, in, 20);
    add(L"EDIT", L"", kDisc, WS_TABSTOP | ES_AUTOHSCROLL, 20, 104, in - 110, 25);
    add(L"BUTTON", L"Choose...", kFindDisc, WS_TABSTOP, kWide - 120, 103, 100, 27);
    add(L"STATIC", L"", kDiscState, 0, 20, 133, in, 36);
    add(L"STATIC", L"2.  Where to save the data. It takes about 730 MB.", 0, 0, 20, 176, in, 20);
    add(L"EDIT", L"", kFolder, WS_TABSTOP | ES_AUTOHSCROLL, 20, 198, in - 110, 25);
    add(L"BUTTON", L"Choose...", kFindFolder, WS_TABSTOP, kWide - 120, 197, 100, 27);
    add(L"BUTTON", L"Make the data", kGo, WS_TABSTOP | BS_DEFPUSHBUTTON, 20, 244, 150, 34);
    add(L"BUTTON", L"Open the folder", kOpen, WS_TABSTOP, 180, 244, 150, 34);
    add(PROGRESS_CLASSW, L"", kBar, 0, 20, 292, in, 18);
    add(L"STATIC", L"", kState, 0, 20, 318, in, 40);
    SendDlgItemMessageW(w, kBar, PBM_SETRANGE32, 0, 1000);
    ShowWindow(GetDlgItem(w, kBar), SW_HIDE), ShowWindow(GetDlgItem(w, kOpen), SW_HIDE);
}

LRESULT CALLBACK on(HWND w, UINT m, WPARAM a, LPARAM b) {
    switch (m) {
    case WM_CREATE:
        g_window = w;
        build(w);
        DragAcceptFiles(w, TRUE);
        return 0;
    case WM_COMMAND:
        switch (LOWORD(a)) {
        case kFindDisc: choose(false); break;
        case kFindFolder: choose(true); break;
        case kGo: go(); break;
        case IDOK: go(); break;
        case kOpen: ShellExecuteW(w, L"explore", wide(text(kFolder)).c_str(), nullptr, nullptr, SW_SHOWNORMAL); break;
        case kDisc:
            if (HIWORD(a) == EN_KILLFOCUS)
                look_at_disc();
            break;
        }
        return 0;
    case WM_DROPFILES:
        if (!g_busy) {
            wchar_t path[4096] = {};
            if (DragQueryFileW(HDROP(a), 0, path, 4096))
                SetWindowTextW(item(kDisc), path), look_at_disc();
        }
        DragFinish(HDROP(a));
        return 0;
    case WM_TIMER: {
        const std::lock_guard l(g_lock);
        SendDlgItemMessageW(w, kBar, PBM_SETPOS, WPARAM(int(g_part)), 0);
        if (!g_stop && !g_doing.empty())
            say(kState, g_doing + "  " + std::to_string(g_part / 10) + "%");
        return 0;
    }
    case kDone: finished(); return 0;
    case WM_CTLCOLORSTATIC:
        SetBkMode(HDC(a), TRANSPARENT);
        return LRESULT(GetSysColorBrush(COLOR_WINDOW));
    case WM_CLOSE:
        if (g_busy && MessageBoxW(w, L"The data is not finished. Stop and close?", L"honmaru", MB_YESNO | MB_ICONQUESTION) != IDYES)
            return 0;
        DestroyWindow(w);
        return 0;
    case WM_DESTROY:
        g_stop = true;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(w, m, a, b);
}

} // namespace

int WINAPI WinMain(HINSTANCE self, HINSTANCE, LPSTR, int show) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS); // the PC stays usable meanwhile
    INITCOMMONCONTROLSEX parts{sizeof parts, ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&parts);
    int n = 0;
    wchar_t** const words = CommandLineToArgvW(GetCommandLineW(), &n);
    std::vector<std::wstring> given(words + 1, words + n);
    if (!given.empty() && given[0] == L"--auto")
        g_auto = true, given.erase(given.begin());
    WNDCLASSW c{};
    c.lpfnWndProc = on, c.hInstance = self, c.lpszClassName = L"honmaru-data", c.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW), c.hIcon = LoadIconW(self, MAKEINTRESOURCEW(1));
    RegisterClassW(&c);
    const int dpi = GetDeviceCaps(GetDC(nullptr), LOGPIXELSX);
    RECT r{0, 0, MulDiv(kWide, dpi, 96), MulDiv(kHigh, dpi, 96)};
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    AdjustWindowRect(&r, style, FALSE);
    const HWND w = CreateWindowExW(0, c.lpszClassName, L"honmaru: Tekken 4 for the PS Vita", style, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, nullptr, nullptr, self, nullptr);
    if (given.size() > 1)
        SetWindowTextW(item(kFolder), given[1].c_str());
    if (!given.empty())
        SetWindowTextW(item(kDisc), given[0].c_str()), look_at_disc();
    ShowWindow(w, show);
    if (g_auto)
        go();
    for (MSG m; GetMessageW(&m, nullptr, 0, 0) > 0;)
        if (!IsDialogMessageW(w, &m))
            TranslateMessage(&m), DispatchMessageW(&m);
    if (g_work.joinable())
        g_work.join();
    return g_result;
}
