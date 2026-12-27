// 설치와 제거. 작업 스레드에서 돈다 (setup.cpp 에 포함되는 파일)
#pragma once
// ---------- 설치와 제거 (작업 스레드) ----------
// 진행률(%), 지금 하는 일, 실패한 까닭
static std::atomic<int> g_goal{0};
static std::atomic<const wchar_t*> g_doing{L""};
static Str g_error;

static void at(int percent, const wchar_t* what) {
    g_goal = percent;
    g_doing = what;
}

// 켜져 있는 앱에 끝내 달라고 하고 기다린다
static bool stopApp() {
    for (int i = 0; i < 3; ++i) {
        HWND w = findWindow(L"MouseDoctorMain", g_test);
        if (!w) return true;
        DWORD pid = 0;
        GetWindowThreadProcessId(w, &pid);
        HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, pid);
        PostMessageW(w, WM_COMMAND, 107 /* 앱의 ID_EXIT */, 0);
        bool gone = p ? WaitForSingleObject(p, 6000) == WAIT_OBJECT_0 : false;
        if (p) CloseHandle(p);
        if (!gone) return false;
    }
    return !findWindow(L"MouseDoctorMain", g_test);
}

// 다 쓴 뒤에 바꿔치기해, 도중에 실패해도 쓰던 파일이 깨지지 않는다
static bool place(const Str& to, const void* data, DWORD size) {
    Str tmp = to + L".new";
    HANDLE f = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0;
    bool ok = WriteFile(f, data, size, &n, nullptr) && n == size && FlushFileBuffers(f);
    CloseHandle(f);
    // 막 끝난 앱의 파일이 풀리기를 잠깐 기다린다
    for (int i = 0; ok && i < 20; ++i) {
        if (MoveFileExW(tmp.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING)) return true;
        Sleep(100);
    }
    DeleteFileW(tmp.c_str());
    return false;
}

static Str linkIn(REFKNOWNFOLDERID f, int lang) {
    Str d = known(f);
    return d.empty() ? d : d + L"\\" + labelIn(lang) + L".lnk";
}

static bool hasLink(REFKNOWNFOLDERID f) {
    for (int i = 0; i < kLangCount; ++i)
        if (isFile(linkIn(f, i))) return true;
    return false;
}

static bool makeLink(const Str& file) {
    IShellLinkW* l = nullptr;
    IPersistFile* p = nullptr;
    const Str exe = g_dir + L"\\MouseDoctor.exe";
    if (file.empty()) return false;
    bool ok = SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l))) &&
              SUCCEEDED(l->SetPath(exe.c_str())) && SUCCEEDED(l->SetWorkingDirectory(g_dir.c_str())) &&
              SUCCEEDED(l->SetDescription(T(L"고장 난 마우스를 바로잡습니다"))) &&
              SUCCEEDED(l->SetIconLocation(exe.c_str(), 0)) && SUCCEEDED(l->QueryInterface(IID_PPV_ARGS(&p))) &&
              SUCCEEDED(p->Save(file.c_str(), TRUE));
    drop(p);
    drop(l);
    return ok;
}

// 이 앱을 가리키는 바로 가기만 지운다
static void dropLink(const Str& file) {
    // 막 만든 바로 가기는 Windows 가 잠깐 열어 두기도 하므로 풀리기를 기다린다
    for (int i = 0; i < 20 && !file.empty() && isFile(file); ++i) {
        if (i) Sleep(100);
        IShellLinkW* l = nullptr;
        IPersistFile* p = nullptr;
        wchar_t to[1024] = L"";
        bool read = SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l))) &&
                    SUCCEEDED(l->QueryInterface(IID_PPV_ARGS(&p))) && SUCCEEDED(p->Load(file.c_str(), STGM_READ)) &&
                    SUCCEEDED(l->GetPath(to, 1024, nullptr, SLGP_RAWPATH));
        drop(p);
        drop(l);
        if (!read) continue;
        if (lstrcmpiW(to, (g_dir + L"\\MouseDoctor.exe").c_str())) return;
        if (!DeleteFileW(file.c_str())) continue;
        SHChangeNotify(SHCNE_DELETE, SHCNF_PATHW, file.c_str(), nullptr);
        return;
    }
}

// 언어를 바꿔 다시 설치하면 이름이 달라지므로 모든 언어의 이름으로 찾는다. keep: 남길 언어
static void dropLinks(REFKNOWNFOLDERID f, int keep = -1) {
    for (int i = 0; i < kLangCount; ++i)
        if (i != keep) dropLink(linkIn(f, i));
}

// 설치한 앱을 실행한다. wait: 끝날 때까지 기다릴 시간(ms), 0 이면 기다리지 않는다
static bool launch(const Str& args, DWORD wait) {
    Str c = L"\"" + g_dir + L"\\MouseDoctor.exe\"" + args + (g_test ? L" --test4" : L"");
    STARTUPINFOW si = {sizeof si};
    PROCESS_INFORMATION pi;
    if (!CreateProcessW((g_dir + L"\\MouseDoctor.exe").c_str(), c.data(), nullptr, nullptr, FALSE, 0, nullptr,
            g_dir.c_str(), &si, &pi))
        return false;
    DWORD code = 0;
    if (wait) {
        if (WaitForSingleObject(pi.hProcess, wait) != WAIT_OBJECT_0)
            code = 1;
        else
            GetExitCodeProcess(pi.hProcess, &code);
    } else
        AllowSetForegroundWindow(pi.dwProcessId);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return !code;
}

static bool install() {
    const Str exe = g_dir + L"\\MouseDoctor.exe", un = g_dir + L"\\Uninstall.exe", key = kUninstall + id();
    auto fail = [&](const wchar_t* why) {
        g_error = why;
        if (!g_have) {
            DeleteFileW(exe.c_str());
            DeleteFileW(un.c_str());
            RemoveDirectoryW(g_dir.c_str());
        }
        return false;
    };
    at(10, L"실행 중인 마우스닥터를 확인하는 중");
    if (!stopApp())
        return fail(
            L"실행 중인 마우스닥터를 끝내지 못했습니다. 트레이 아이콘을 우클릭해 '완전히 끝내기'를 누른 뒤 다시 시도하세요.");
    at(35, L"프로그램을 복사하는 중");
    SHCreateDirectoryExW(nullptr, g_dir.c_str(), nullptr);
    HRSRC r = FindResourceW(g_inst, MAKEINTRESOURCEW(100), RT_RCDATA);
    const void* data = r ? LockResource(LoadResource(g_inst, r)) : nullptr;
    const DWORD size = r ? SizeofResource(g_inst, r) : 0;
    if (!data || !place(exe, data, size))
        return fail(L"이 위치에 파일을 쓸 수 없습니다. 다른 설치 위치를 고른 뒤 다시 시도하세요.");
    DWORD all = size;
    {
        HANDLE f = CreateFileW(
            g_exe.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
        DWORD n = f != INVALID_HANDLE_VALUE ? GetFileSize(f, nullptr) : 0, got = 0;
        std::vector<char> b(n);
        bool ok = n && ReadFile(f, b.data(), n, &got, nullptr) && got == n;
        if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
        if (!ok || (lstrcmpiW(g_exe.c_str(), un.c_str()) && !place(un, b.data(), n)))
            return fail(L"제거 프로그램을 만들지 못했습니다. 잠시 뒤 다시 시도하세요.");
        all += n;
    }
    at(65, L"바로 가기를 만드는 중");
    if (!makeLink(linkIn(FOLDERID_Programs, g_lang)))
        return fail(L"시작 메뉴에 바로 가기를 만들지 못했습니다. 잠시 뒤 다시 시도하세요.");
    if (g_desktop) makeLink(linkIn(FOLDERID_Desktop, g_lang));
    dropLinks(FOLDERID_Programs, g_lang);
    dropLinks(FOLDERID_Desktop, g_desktop ? g_lang : -1);
    at(80, L"설정을 준비하는 중");
    Str args0 = g_autorun ? L" --setup=1" : L" --setup=0";
    for (auto& l : kLangs)
        if (l.id == g_langPick) args0 += Str(L" --lang=") + l.code;
    if (!launch(args0, 15000))
        return fail(L"설치한 프로그램을 실행하지 못했습니다. 백신 프로그램이 막고 있는지 확인한 뒤 다시 시도하세요.");
    auto put = [&](const wchar_t* n, const Str& v) {
        RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), n, REG_SZ, v.c_str(), (DWORD)((v.size() + 1) * 2));
    };
    auto word = [&](const wchar_t* n, DWORD v) {
        RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), n, REG_DWORD, &v, sizeof v);
    };
    const Str args = g_test ? L" --test" : L"";
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t day[16];
    swprintf_s(day, L"%04d%02d%02d", t.wYear, t.wMonth, t.wDay);
    put(L"DisplayName", label());
    put(L"DisplayVersion", kVersion);
    put(L"Publisher", L"Edenova Games");
    put(L"DisplayIcon", exe);
    put(L"InstallLocation", g_dir);
    put(L"InstallDate", day);
    put(L"URLInfoAbout", L"https://edenovagames.com/");
    put(L"UninstallString", L"\"" + un + L"\"" + args);
    put(L"QuietUninstallString", L"\"" + un + L"\" --silent" + args);
    word(L"EstimatedSize", all / 1024);
    word(L"NoModify", 1);
    word(L"NoRepair", 1);
    // 바뀐 앱 아이콘이 바로 보이게 한다
    at(100, L"마무리하는 중");
    if (g_have && !g_test) SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    return true;
}

static Str g_leave;  // 끝난 뒤 지울 제거 프로그램

static bool uninstall() {
    at(15, L"실행 중인 마우스닥터를 확인하는 중");
    if (!stopApp()) {
        g_error =
            L"실행 중인 마우스닥터를 끝내지 못했습니다. 트레이 아이콘을 우클릭해 '완전히 끝내기'를 누른 뒤 다시 시도하세요.";
        return false;
    }
    at(40, L"프로그램을 지우는 중");
    const Str exe = g_dir + L"\\MouseDoctor.exe";
    bool ok = false;
    for (int i = 0; i < 20 && !ok; ++i) {
        ok = DeleteFileW(exe.c_str()) || !isFile(exe);
        if (!ok) Sleep(100);
    }
    if (!ok) {
        g_error = L"프로그램 파일을 지우지 못했습니다. 마우스닥터가 켜져 있는지 확인한 뒤 다시 시도하세요.";
        return false;
    }
    at(65, L"바로 가기와 자동 실행을 지우는 중");
    dropLinks(FOLDERID_Programs);
    dropLinks(FOLDERID_Desktop);
    RegDeleteKeyValueW(HKEY_CURRENT_USER, kRunKey, id().c_str());
    RegDeleteKeyValueW(HKEY_CURRENT_USER, kApproved, id().c_str());
    // 앱이 만드는 파일만 이름으로 지운다. 폴더는 비었을 때만 없어진다
    if (g_wipe) {
        at(80, L"설정과 학습한 내용을 지우는 중");
        Str d = known(FOLDERID_LocalAppData) + L"\\" + id();
        for (auto* n : {L"\\model.dat", L"\\model.tmp", L"\\history.csv", L"\\history-old.csv", L"\\wheel-log.csv"})
            DeleteFileW((d + n).c_str());
        RemoveDirectoryW(d.c_str());
        RegDeleteTreeW(HKEY_CURRENT_USER, (L"Software\\" + id()).c_str());
    }
    RegDeleteTreeW(HKEY_CURRENT_USER, (kUninstall + id()).c_str());
    // 실행 중인 자신은 지울 수 없으므로 임시 폴더로 옮겨 두고, 끝난 뒤에 지운다
    const Str un = g_dir + L"\\Uninstall.exe";
    if (!lstrcmpiW(g_exe.c_str(), un.c_str())) {
        wchar_t t[MAX_PATH + 1];
        GetTempPathW(MAX_PATH, t);
        g_leave = Str(t) + L"MouseDoctor-Uninstall-" + std::to_wstring(GetCurrentProcessId()) + L".exe";
        if (!MoveFileExW(un.c_str(), g_leave.c_str(), 0)) g_leave = un;
    } else
        DeleteFileW(un.c_str());
    RemoveDirectoryW(g_dir.c_str());
    at(100, L"마무리하는 중");
    return true;
}

// 옮겨 둔 제거 프로그램 지우기. 폴더는 비어 있을 때만 지워진다
static void leave() {
    if (g_leave.empty()) return;
    wchar_t sys[MAX_PATH], tmp[MAX_PATH + 1];
    GetSystemDirectoryW(sys, MAX_PATH);
    GetTempPathW(MAX_PATH, tmp);
    Str cmd = Str(sys) + L"\\cmd.exe", c = L"\"" + cmd + L"\" /d /s /c \"\"" + sys +
                                           L"\\ping.exe\" -n 3 127.0.0.1 >nul & del /q \"" + g_leave +
                                           L"\" & rmdir \"" + g_dir + L"\"\"";
    STARTUPINFOW si = {sizeof si};
    PROCESS_INFORMATION pi;
    if (CreateProcessW(cmd.c_str(), c.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, tmp, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}
