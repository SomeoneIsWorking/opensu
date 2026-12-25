// windows_request_program — a Windows game that asks for a file or folder, for a run of
// `tools.file_requests --wine`: each of the ways Windows has, and what the program was told, as one
// JSON object on stdout. While the dialog is up a second thread sends the game's window messages,
// so a game that hangs meanwhile shows,
// and looks for a dialog of Wine's own. Built by the tool with llvm-mingw, 32 and 64 bit.
#ifndef UNICODE
#define UNICODE
#endif
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cwchar>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <windows.h>

#include <cderr.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>

namespace {

using Text = std::wstring;

constexpr wchar_t usage[] =
    L"windows_request_program [options] open-w|open-a|save-w|save-a|item-open|item-save|"
    L"item-folder|browse-w|browse-a\n"
    L"  --title TEXT --start DIR --name NAME --extension EXT --index N\n"
    L"  --filter NAME=PATTERNS     may be repeated\n"
    L"  --buffer N                 characters the answer may take (default 4096)\n"
    L"  --several --explorer --must-exist --ask-replace --ask-create --keep-directory\n"
    L"  --hook                     a hook procedure, as MFC sets\n"
    L"  --template                 a dialog template of the program's own\n"
    L"  --quit-after MS            the program quits while it asks\n";

struct Options {
    Text kind;
    Text title;
    Text start;
    Text name;
    Text extension;
    /// Pairs of name and patterns, as Windows wants them: each ended with a zero.
    Text filters;
    DWORD index{1};
    DWORD buffer{4096};
    DWORD quitAfter{};
    std::map<Text, bool> flags;

    [[nodiscard]] bool has(const wchar_t* flag) const {
        return flags.contains(flag);
    }
};

Options parse(int count, wchar_t** words) {
    Options out;
    for (int at = 1; at < count; ++at) {
        const Text word = words[at];
        const auto value = [&] {
            if (++at >= count) {
                throw std::invalid_argument{"an option lacks its value"};
            }
            return Text{words[at]};
        };
        if (!word.starts_with(L"--")) {
            out.kind = word;
        } else if (word == L"--title") {
            out.title = value();
        } else if (word == L"--start") {
            out.start = value();
        } else if (word == L"--name") {
            out.name = value();
        } else if (word == L"--extension") {
            out.extension = value();
        } else if (word == L"--index") {
            out.index = std::stoul(value());
        } else if (word == L"--buffer") {
            out.buffer = std::stoul(value());
        } else if (word == L"--quit-after") {
            out.quitAfter = std::stoul(value());
        } else if (word == L"--filter") {
            Text filter = value();
            std::ranges::replace(filter, L'=', L'\0');
            out.filters += filter + L'\0';
        } else {
            out.flags[word.substr(2)] = true;
        }
    }
    return out;
}

std::string narrow(std::wstring_view text, UINT page) {
    const int length = static_cast<int>(text.size());
    std::string out(WideCharToMultiByte(page, 0, text.data(), length, nullptr, 0, nullptr, nullptr),
                    '\0');
    WideCharToMultiByte(page, 0, text.data(), length, out.data(), static_cast<int>(out.size()),
                        nullptr, nullptr);
    return out;
}

Text widen(std::string_view text) {
    const int length = static_cast<int>(text.size());
    Text out(MultiByteToWideChar(CP_ACP, 0, text.data(), length, nullptr, 0), L'\0');
    MultiByteToWideChar(CP_ACP, 0, text.data(), length, out.data(), static_cast<int>(out.size()));
    return out;
}

/// What the program was told, printed as JSON.
class Report {
  public:
    void text(const char* name, std::wstring_view value) {
        add(name, quoted(value));
    }
    void number(const char* name, long long value) {
        add(name, std::to_string(value));
    }
    void list(const char* name, const std::vector<Text>& values) {
        std::string out;
        for (const Text& value : values) {
            out += (out.empty() ? "" : ", ") + quoted(value);
        }
        add(name, "[" + out + "]");
    }
    void print() const {
        std::printf("{%s}\n", fields_.c_str());
        std::fflush(stdout);
    }

  private:
    static std::string quoted(std::wstring_view value) {
        std::string out = "\"";
        for (const char c : narrow(value, CP_UTF8)) {
            if (c == '"' || c == '\\') {
                out += '\\';
                out += c;
            } else if (static_cast<unsigned char>(c) < ' ') {
                char code[8];
                std::snprintf(code, sizeof code, "\\u%04x", c);
                out += code;
            } else {
                out += c;
            }
        }
        return out + "\"";
    }
    void add(const char* name, const std::string& value) {
        fields_ += (fields_.empty() ? "\"" : ", \"") + std::string{name} + "\": " + value;
    }

    std::string fields_;
};

/// The game's window, which counts its timer while it asks.
class Game {
  public:
    static constexpr UINT_PTR timer = 1;
    static constexpr UINT_PTR quitTimer = 2;

    explicit Game(DWORD quitAfter) {
        WNDCLASSW kind{};
        kind.lpfnWndProc = procedure;
        kind.hInstance = GetModuleHandleW(nullptr);
        kind.hbrBackground = CreateSolidBrush(RGB(32, 74, 58));
        kind.lpszClassName = L"windows_request_program";
        RegisterClassW(&kind);
        window_ = CreateWindowExW(0, kind.lpszClassName, L"Windows request program",
                                  WS_POPUP | WS_VISIBLE, 0, 0, GetSystemMetrics(SM_CXSCREEN),
                                  GetSystemMetrics(SM_CYSCREEN), nullptr, nullptr, kind.hInstance,
                                  nullptr);
        SetWindowLongPtrW(window_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        SetForegroundWindow(window_);
        SetFocus(window_);
        SetTimer(window_, timer, 50, nullptr);
        if (quitAfter != 0) {
            SetTimer(window_, quitTimer, quitAfter, nullptr);
        }
        // Shown before it asks, as a game is.
        for (const DWORD start = GetTickCount(); GetTickCount() - start < 1000;) {
            turn();
            Sleep(10);
        }
    }

    [[nodiscard]] HWND window() const {
        return window_;
    }
    /// Asks through `ask` and says how the window did meanwhile.
    template <typename Ask> void during(Report& report, const Ask& ask) {
        ticks_ = 0;
        std::atomic<bool> asking{true};
        std::atomic<long long> dialogAfter{-1};
        const DWORD start = GetTickCount();
        std::thread sender{[&, thread = GetCurrentThreadId()] {
            while (asking) {
                if (dialogAfter < 0 && showsDialog(thread)) {
                    dialogAfter = GetTickCount() - start;
                }
                DWORD_PTR answer = 0;
                const bool answered =
                    SendMessageTimeoutW(window_, WM_APP, 0, 0, SMTO_NORMAL, 1000, &answer) != 0;
                (answered && answer == 1 ? answered_ : unanswered_) += 1;
                disabled_ = disabled_ || !IsWindowEnabled(window_);
                Sleep(50);
            }
        }};
        ask();
        asking = false;
        // The sender may wait for this thread to take its message.
        while (WaitForSingleObject(sender.native_handle(), 0) != WAIT_OBJECT_0) {
            turn();
        }
        sender.join();
        report.number("dialogAfter", dialogAfter);
        report.number("ticks", ticks_);
        report.number("answered", answered_);
        report.number("unanswered", unanswered_);
        report.number("disabledMeanwhile", disabled_ ? 1 : 0);
        report.number("enabledAfter", IsWindowEnabled(window_) ? 1 : 0);
        report.number("focusedAfter", GetFocus() == window_ ? 1 : 0);
        report.number("quit", quit_ ? 1 : 0);
    }

  private:
    static BOOL CALLBACK noteDialog(HWND window, LPARAM into) {
        wchar_t kind[16] = {};
        GetClassNameW(window, kind, 16);
        if (IsWindowVisible(window) && std::wstring_view{kind} == L"#32770") {
            *reinterpret_cast<bool*>(into) = true;
        }
        return TRUE;
    }
    /// Whether Wine shows a dialog of its own on `thread`.
    static bool showsDialog(DWORD thread) {
        bool found = false;
        EnumThreadWindows(thread, noteDialog, reinterpret_cast<LPARAM>(&found));
        return found;
    }
    static LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM word, LPARAM value) {
        auto* game = reinterpret_cast<Game*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        if (message == WM_APP) {
            return 1;
        }
        if (message == WM_TIMER && game != nullptr) {
            if (word == quitTimer) {
                KillTimer(window, quitTimer);
                PostQuitMessage(0);
            } else {
                ++game->ticks_;
            }
            return 0;
        }
        return DefWindowProcW(window, message, word, value);
    }
    void turn() {
        for (MSG message; PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE) != 0;) {
            quit_ = quit_ || message.message == WM_QUIT;
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }

    HWND window_{};
    int ticks_{};
    std::atomic<int> answered_{};
    std::atomic<int> unanswered_{};
    std::atomic<bool> disabled_{};
    bool quit_{};
};

UINT_PTR CALLBACK hook(HWND /*dialog*/, UINT /*message*/, WPARAM /*word*/, LPARAM /*value*/) {
    return 0;
}

/// An empty child dialog, as a program adds its own controls with.
const DLGTEMPLATE* emptyTemplate() {
    alignas(4) static constexpr struct {
        DLGTEMPLATE dialog;
        WORD menu;
        WORD kind;
        WORD title;
    } made{{WS_CHILD | WS_CLIPSIBLINGS, 0, 0, 0, 0, 10, 10}, 0, 0, 0};
    return &made.dialog;
}

DWORD fileFlags(const Options& options) {
    constexpr std::pair<const wchar_t*, DWORD> known[] = {
        {L"several", OFN_ALLOWMULTISELECT}, {L"explorer", OFN_EXPLORER},
        {L"must-exist", OFN_FILEMUSTEXIST}, {L"ask-replace", OFN_OVERWRITEPROMPT},
        {L"ask-create", OFN_CREATEPROMPT},  {L"keep-directory", OFN_NOCHANGEDIR},
        {L"hook", OFN_ENABLEHOOK},          {L"template", OFN_ENABLETEMPLATEHANDLE},
    };
    DWORD out = OFN_HIDEREADONLY;
    for (const auto& [name, flag] : known) {
        out |= options.has(name) ? flag : 0;
    }
    return out;
}

const wchar_t* orNull(const Text& text) {
    return text.empty() ? nullptr : text.c_str();
}
const char* orNull(const std::string& text) {
    return text.empty() ? nullptr : text.c_str();
}

/// GetOpenFileName or GetSaveFileName, in the program's characters.
template <typename Structure, typename Character>
void askForName(Game& game, const Options& options, Report& report,
                BOOL(WINAPI* function)(Structure*)) {
    constexpr bool wide = sizeof(Character) == sizeof(wchar_t);
    const auto own = [](const Text& text) {
        if constexpr (wide) {
            return text;
        } else {
            return narrow(text, CP_ACP);
        }
    };
    const auto title = own(options.title);
    const auto start = own(options.start);
    const auto extension = own(options.extension);
    const auto filters = own(options.filters);
    const auto name = own(options.name);
    // What is past the size told stays as it is.
    std::vector<Character> file(options.buffer + 8, Character{'#'});
    std::ranges::copy(name, file.begin());
    file[name.size()] = 0;
    std::vector<Character> fileTitle(MAX_PATH);

    Structure asked{};
    asked.lStructSize = sizeof asked;
    asked.hwndOwner = game.window();
    asked.lpstrFilter = orNull(filters);
    asked.nFilterIndex = options.index;
    asked.lpstrFile = file.data();
    asked.nMaxFile = options.buffer;
    asked.lpstrFileTitle = fileTitle.data();
    asked.nMaxFileTitle = MAX_PATH;
    asked.lpstrInitialDir = orNull(start);
    asked.lpstrTitle = orNull(title);
    asked.lpstrDefExt = orNull(extension);
    asked.Flags = fileFlags(options);
    asked.lpfnHook = options.has(L"hook") ? hook : nullptr;
    if (options.has(L"template")) {
        asked.hInstance =
            const_cast<HINSTANCE>(reinterpret_cast<const HINSTANCE__*>(emptyTemplate()));
    }

    BOOL chosen = FALSE;
    game.during(report, [&] {
        chosen = function(&asked);
    });
    const DWORD error = CommDlgExtendedError();
    report.text("response", chosen ? L"chosen" : error == 0 ? L"cancelled" : L"failed");
    report.number("error", error);
    report.number("filter", asked.nFilterIndex);
    report.number("nameOffset", asked.nFileOffset);
    report.number("extensionOffset", asked.nFileExtension);
    report.number("extensionDiffers", (asked.Flags & OFN_EXTENSIONDIFFERENT) != 0 ? 1 : 0);
    report.number("overrun", file[options.buffer] == Character{'#'} ? 0 : 1);
    if (error == FNERR_BUFFERTOOSMALL) {
        report.number("needed", *reinterpret_cast<const WORD*>(file.data()));
    }
    const auto shown = [](const Character* text) {
        if constexpr (wide) {
            return Text{text};
        } else {
            return widen(text);
        }
    };
    std::vector<Text> parts;
    if (chosen) {
        const Character* at = file.data();
        do {
            parts.push_back(shown(at));
            at += std::char_traits<Character>::length(at) + 1;
        } while (options.has(L"several") && options.has(L"explorer") && *at != 0);
    }
    report.list("parts", parts);
    report.text("fileTitle", shown(fileTitle.data()));
}

/// COM's own pointer, held.
template <typename Interface> class Held {
  public:
    Held() = default;
    ~Held() {
        if (held_ != nullptr) {
            held_->Release();
        }
    }
    Held(const Held&) = delete;
    Held& operator=(const Held&) = delete;
    Held(Held&&) = delete;
    Held& operator=(Held&&) = delete;

    Interface** put() {
        return &held_;
    }
    Interface* operator->() const {
        return held_;
    }
    Interface* get() const {
        return held_;
    }

  private:
    Interface* held_{};
};

Text pathOf(IShellItem* item) {
    wchar_t* path = nullptr;
    if (item == nullptr || FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
        return {};
    }
    Text out = path;
    CoTaskMemFree(path);
    return out;
}

void askForItem(Game& game, const Options& options, Report& report) {
    const bool save = options.kind == L"item-save";
    Held<IFileDialog> dialog;
    if (FAILED(CoCreateInstance(save ? CLSID_FileSaveDialog : CLSID_FileOpenDialog, nullptr,
                                CLSCTX_INPROC_SERVER, IID_IFileDialog,
                                reinterpret_cast<void**>(dialog.put())))) {
        throw std::runtime_error{"no file dialog"};
    }
    DWORD flags = 0;
    dialog->GetOptions(&flags);
    flags |= options.kind == L"item-folder" ? FOS_PICKFOLDERS : 0;
    flags |= options.has(L"several") ? FOS_ALLOWMULTISELECT : 0;
    dialog->SetOptions(flags);
    if (!options.title.empty()) {
        dialog->SetTitle(options.title.c_str());
    }
    std::vector<COMDLG_FILTERSPEC> filters;
    for (const wchar_t* at = options.filters.c_str(); *at != 0;) {
        const wchar_t* patterns = at + std::wcslen(at) + 1;
        filters.push_back({at, patterns});
        at = patterns + std::wcslen(patterns) + 1;
    }
    if (!filters.empty()) {
        dialog->SetFileTypes(static_cast<UINT>(filters.size()), filters.data());
        dialog->SetFileTypeIndex(options.index);
    }
    if (!options.extension.empty()) {
        dialog->SetDefaultExtension(options.extension.c_str());
    }
    if (!options.name.empty()) {
        dialog->SetFileName(options.name.c_str());
    }
    if (Held<IShellItem> start;
        !options.start.empty() &&
        SUCCEEDED(SHCreateItemFromParsingName(options.start.c_str(), nullptr, IID_IShellItem,
                                              reinterpret_cast<void**>(start.put())))) {
        dialog->SetFolder(start.get());
    }

    HRESULT shown = S_OK;
    game.during(report, [&] {
        shown = dialog->Show(game.window());
    });
    report.text("response", SUCCEEDED(shown)                               ? L"chosen"
                            : shown == HRESULT_FROM_WIN32(ERROR_CANCELLED) ? L"cancelled"
                                                                           : L"failed");
    report.number("error", static_cast<DWORD>(shown));
    UINT index = 0;
    dialog->GetFileTypeIndex(&index);
    report.number("filter", index);
    std::vector<Text> parts;
    if (SUCCEEDED(shown) && save) {
        Held<IShellItem> item;
        dialog->GetResult(item.put());
        parts.push_back(pathOf(item.get()));
    } else if (SUCCEEDED(shown)) {
        Held<IFileOpenDialog> open;
        Held<IShellItemArray> items;
        DWORD count = 0;
        dialog->QueryInterface(IID_IFileOpenDialog, reinterpret_cast<void**>(open.put()));
        if (SUCCEEDED(open->GetResults(items.put()))) {
            items->GetCount(&count);
        }
        for (DWORD at = 0; at < count; ++at) {
            Held<IShellItem> item;
            items->GetItemAt(at, item.put());
            parts.push_back(pathOf(item.get()));
        }
        Held<IShellItem> folder;
        dialog->GetFolder(folder.put());
        report.text("folder", pathOf(folder.get()));
    }
    report.list("parts", parts);
}

/// Starts the folder dialog at the folder asked for, the way programs do it.
int CALLBACK browsing(HWND dialog, UINT message, LPARAM /*value*/, LPARAM own) {
    const auto& options = *reinterpret_cast<const Options*>(own);
    if (message == BFFM_INITIALIZED && !options.start.empty()) {
        if (options.kind == L"browse-a") {
            SendMessageA(dialog, BFFM_SETSELECTIONA, TRUE,
                         reinterpret_cast<LPARAM>(narrow(options.start, CP_ACP).c_str()));
        } else {
            SendMessageW(dialog, BFFM_SETSELECTIONW, TRUE,
                         reinterpret_cast<LPARAM>(options.start.c_str()));
        }
    }
    return 0;
}

void browse(Game& game, const Options& options, Report& report) {
    PIDLIST_ABSOLUTE chosen = nullptr;
    const std::string title = narrow(options.title, CP_ACP);
    game.during(report, [&] {
        if (options.kind == L"browse-a") {
            BROWSEINFOA asked{};
            asked.hwndOwner = game.window();
            asked.lpszTitle = title.c_str();
            asked.ulFlags = BIF_RETURNONLYFSDIRS;
            asked.lpfn = browsing;
            asked.lParam = reinterpret_cast<LPARAM>(&options);
            chosen = SHBrowseForFolderA(&asked);
        } else {
            BROWSEINFOW asked{};
            asked.hwndOwner = game.window();
            asked.lpszTitle = options.title.c_str();
            asked.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
            asked.lpfn = browsing;
            asked.lParam = reinterpret_cast<LPARAM>(&options);
            chosen = SHBrowseForFolderW(&asked);
        }
    });
    wchar_t path[MAX_PATH] = {};
    report.text("response", chosen != nullptr ? L"chosen" : L"cancelled");
    if (chosen != nullptr) {
        SHGetPathFromIDListW(chosen, path);
        ILFree(chosen);
    }
    report.list("parts", chosen != nullptr ? std::vector<Text>{path} : std::vector<Text>{});
}

void run(const Options& options) {
    Game game{options.quitAfter};
    Report report;
    report.text("request", options.kind);
    if (options.kind == L"open-w") {
        askForName<OPENFILENAMEW, wchar_t>(game, options, report, GetOpenFileNameW);
    } else if (options.kind == L"open-a") {
        askForName<OPENFILENAMEA, char>(game, options, report, GetOpenFileNameA);
    } else if (options.kind == L"save-w") {
        askForName<OPENFILENAMEW, wchar_t>(game, options, report, GetSaveFileNameW);
    } else if (options.kind == L"save-a") {
        askForName<OPENFILENAMEA, char>(game, options, report, GetSaveFileNameA);
    } else if (options.kind.starts_with(L"item-")) {
        askForItem(game, options, report);
    } else if (options.kind.starts_with(L"browse-")) {
        browse(game, options, report);
    } else {
        throw std::invalid_argument{"no such kind of request"};
    }
    wchar_t directory[MAX_PATH] = {};
    GetCurrentDirectoryW(MAX_PATH, directory);
    report.text("directory", directory);
    report.print();
}

} // namespace

int main() try {
    int count = 0;
    wchar_t** words = CommandLineToArgvW(GetCommandLineW(), &count);
    const Options options = parse(count, words);
    if (options.kind.empty() || options.has(L"help")) {
        std::fputs(narrow(usage, CP_UTF8).c_str(), stdout);
        return 0;
    }
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    run(options);
    return 0;
} catch (const std::exception& error) {
    std::fprintf(stderr, "windows_request_program: %s\n", error.what());
    return 2;
}
