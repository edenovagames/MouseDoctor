// 레지스트리 설정, 저장 폴더, 자동 실행, 예전 이름의 설정 이어받기 (main.cpp 에 포함되는 파일)
#pragma once
// ---------- 설정 저장 ----------
// 검사용 저장 공간의 이름 끝: --test 는 -Test, --test2, 3 은 -Test2, 3 (여러 검사를 동시에 돌릴 때)
static std::wstring g_nameSuffix;

static const wchar_t* runName() {
    static const std::wstring s = L"MouseDoctor" + g_nameSuffix;
    return s.c_str();
}

static const wchar_t* regKey() {
    static const std::wstring s = std::wstring(L"Software\\") + runName();
    return s.c_str();
}

static const wchar_t* const kOld[] = {L"MouseMend", L"WheelFix"};  // 예전 이름들 (최근 것부터)

static std::wstring oldName(int i) { return kOld[i] + g_nameSuffix; }

static const wchar_t* kRun = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* kApproved = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";

static DWORD getDword(const wchar_t* n, DWORD def) {
    DWORD v, cb = sizeof v;
    return RegGetValueW(HKEY_CURRENT_USER, regKey(), n, RRF_RT_REG_DWORD, nullptr, &v, &cb) == ERROR_SUCCESS ? v : def;
}

static void setDword(const wchar_t* n, DWORD v) {
    RegSetKeyValueW(HKEY_CURRENT_USER, regKey(), n, REG_DWORD, &v, sizeof v);
}

static void savePlace();

static void saveAll() {
    savePlace();
    setDword(L"Enabled", g_enabled);
    setDword(L"Strength", g_strength);
    setDword(L"Theme", (DWORD)g_theme);
    setDword(L"Lang", (DWORD)g_langId);
    const Settings& c = g_settings;
    setDword(L"Sens", (DWORD)std::lround(c.scroll.sens * 100));
    setDword(L"Accel", (DWORD)(c.scroll.accel + 5));
    setDword(L"Whole", c.scroll.whole);
    setDword(L"Manual", c.manual);
    setDword(L"Trig", (DWORD)c.trig);
    setDword(L"TrigKey", (DWORD)c.key);
    setDword(L"Click", c.click.on);
    setDword(L"ClickAuto", c.clickAuto);
    setDword(L"ClickMs", (DWORD)c.clickMs);
    setDword(L"Drag", c.click.drag);
    setDword(L"Still", c.ptr.still);
    setDword(L"StillPx", (DWORD)c.ptr.px);
    setDword(L"Spike", c.ptr.spike);
    DWORD v[BTN_COUNT * 3], sm[kSamples];
    unsigned n = std::min(g_sampleHead.load(), kSamples);
    for (int b = 0; b < BTN_COUNT; ++b) {
        v[b] = (DWORD)c.map[b];
        v[BTN_COUNT + b] = g_clickFixed[b];
        v[2 * BTN_COUNT + b] = g_clickBroken[b];
    }
    for (unsigned i = 0; i < n; ++i) sm[i] = g_sample[i];
    RegSetKeyValueW(HKEY_CURRENT_USER, regKey(), L"Buttons", REG_BINARY, v, sizeof v);
    RegSetKeyValueW(HKEY_CURRENT_USER, regKey(), L"ClickSamples", REG_BINARY, sm, n * sizeof(DWORD));
    unsigned long long f = g_fixed;
    RegSetKeyValueW(HKEY_CURRENT_USER, regKey(), L"Fixed", REG_QWORD, &f, sizeof f);
    f = g_ptrFixed;
    RegSetKeyValueW(HKEY_CURRENT_USER, regKey(), L"PtrFixed", REG_QWORD, &f, sizeof f);
}

static void loadAll() {
    Settings& c = g_settings;
    auto in = [](const wchar_t* n, int d, int lo, int hi) {
        return std::min(hi, std::max(lo, (int)getDword(n, (DWORD)d)));
    };
    c.scroll.sens = in(L"Sens", 100, 25, 400) / 100.;
    c.scroll.accel = in(L"Accel", 5, 0, 10) - 5;
    c.scroll.whole = in(L"Whole", 0, 0, 1) != 0;
    c.manual = in(L"Manual", 0, 0, 1) != 0;
    c.key = in(L"TrigKey", VK_F1, 1, 0xFFF);
    c.trig = in(L"Trig", 0, 0, 2);
    c.click.on = in(L"Click", 1, 0, 1) != 0;
    c.clickAuto = in(L"ClickAuto", 1, 0, 1) != 0;
    c.clickMs = in(L"ClickMs", 50, ClickFilter::kMinMs, ClickFilter::kMaxMs);
    c.click.drag = in(L"Drag", 0, 0, 1) != 0;
    c.ptr.still = in(L"Still", 0, 0, 1) != 0;
    c.ptr.px = in(L"StillPx", 3, 1, 10);
    c.ptr.spike = in(L"Spike", 0, 0, 1) != 0;
    DWORD v[BTN_COUNT * 3], sm[kSamples], sz = sizeof v;
    if (RegGetValueW(HKEY_CURRENT_USER, regKey(), L"Buttons", RRF_RT_REG_BINARY, nullptr, v, &sz) == ERROR_SUCCESS &&
        sz == sizeof v)
        for (int b = 0; b < BTN_COUNT; ++b) {
            c.map[b] = b >= BTN_M && v[b] <= 6 ? (int)v[b] : 0;
            g_clickFixed[b] = v[BTN_COUNT + b];
            g_clickBroken[b] = v[2 * BTN_COUNT + b];
        }
    sz = sizeof sm;
    if (RegGetValueW(HKEY_CURRENT_USER, regKey(), L"ClickSamples", RRF_RT_REG_BINARY, nullptr, sm, &sz) ==
        ERROR_SUCCESS) {
        for (unsigned i = 0; i < sz / 4; ++i) g_sample[i] = sm[i];
        g_sampleHead = sz / 4;
    }
    g_enabled = getDword(L"Enabled", 1) != 0;
    g_theme = in(L"Theme", 0, 0, 2);
    setLang((int)getDword(L"Lang", 0));
    DWORD ver = getDword(L"AlgoVer", 1);
    if (ver < 2) setDword(L"Strength", 1);
    // 이전 알고리즘의 값 정리
    if (ver < 3) {
        setDword(L"AlgoVer", 3);
        for (auto* n : {L"NoiseE4", L"CleanRun", L"ErrMid", L"ErrAfter", L"ErrStart"})
            RegDeleteKeyValueW(HKEY_CURRENT_USER, regKey(), n);
    }
    g_strength = std::min<int>(2, getDword(L"Strength", 1));
    unsigned long long f = 0;
    DWORD cb = sizeof f;
    if (RegGetValueW(HKEY_CURRENT_USER, regKey(), L"Fixed", RRF_RT_REG_QWORD, nullptr, &f, &cb) == ERROR_SUCCESS)
        g_fixed = f;
    cb = sizeof f;
    if (RegGetValueW(HKEY_CURRENT_USER, regKey(), L"PtrFixed", RRF_RT_REG_QWORD, nullptr, &f, &cb) == ERROR_SUCCESS)
        g_ptrFixed = f;
}

// ---------- 저장 폴더 ----------
static std::wstring dataDir() {
    wchar_t d[MAX_PATH];
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, d))) return L"";
    std::wstring r = std::wstring(d) + L"\\" + runName();
    CreateDirectoryW(r.c_str(), nullptr);
    return r;
}

// 1.1.0 까지 휠을 배우느라 남긴 파일을 지운다
static void dropLearned() {
    const std::wstring d = dataDir();
    if (d.empty()) return;
    for (auto* n : {L"\\model.dat", L"\\model.tmp", L"\\history.csv", L"\\history-old.csv"})
        DeleteFileW((d + n).c_str());
}

static void applySettings() {
    Settings& c = g_settings;
    c.click.ms = c.clickMs;
    c.click.dbl = GetDoubleClickTime();
    if (c.clickAuto) {
        std::vector<ClickSample> v;
        unsigned n = std::min(g_sampleHead.load(std::memory_order_acquire), kSamples);
        for (unsigned i = 0; i < n; ++i) {
            unsigned x = g_sample[i];
            v.push_back({(int)(x >> 16), (int)(x & 0xFFFF)});
        }
        c.click.ms = autoClickMs(v);
    }
    if (!g_hookWnd) return;
    auto* copy = new Settings(c);
    copy->manual &= !g_pause;
    if (!PostMessageW(g_hookWnd, WM_SETTINGS, 0, (LPARAM)copy)) delete copy;
}

// 클릭을 새로 쟀으면 기준 시간을 다시 맞춘다
static void fitClicks() {
    static unsigned seen = 0;
    unsigned n = g_sampleHead;
    if (n != seen) {
        seen = n;
        applySettings();
    }
}

static std::wstring autorunCommand() {
    wchar_t p[32768];
    GetModuleFileNameW(nullptr, p, 32768);
    return L"\"" + std::wstring(p) + L"\" --tray";
}

static bool autorunOn() {
    if (RegGetValueW(HKEY_CURRENT_USER, kRun, runName(), RRF_RT_REG_SZ, nullptr, nullptr, nullptr) != ERROR_SUCCESS)
        return false;
    // 작업 관리자 '시작 앱'에서 끈 상태인지
    BYTE b[64];
    DWORD cb = sizeof b;
    if (RegGetValueW(HKEY_CURRENT_USER, kApproved, runName(), RRF_RT_REG_BINARY, nullptr, b, &cb) == ERROR_SUCCESS &&
        cb && (b[0] & 1))
        return false;
    return true;
}

static void setAutorun(bool on) {
    if (on) {
        std::wstring c = autorunCommand();
        RegSetKeyValueW(
            HKEY_CURRENT_USER, kRun, runName(), REG_SZ, c.c_str(), (DWORD)((c.size() + 1) * sizeof(wchar_t)));
    } else
        RegDeleteKeyValueW(HKEY_CURRENT_USER, kRun, runName());
    RegDeleteKeyValueW(HKEY_CURRENT_USER, kApproved, runName());
}

// 예전 이름의 설정과 자동 실행 상태를 한 번만 이어받는다. 원본은 지우지 않는다
static void migrate() {
    HKEY from = nullptr, to;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, regKey(), 0, KEY_READ, &to) == ERROR_SUCCESS) {
        RegCloseKey(to);
        return;
    }
    std::wstring old;
    for (int i = 0; i < 2 && !from; ++i) {
        old = oldName(i);
        if (RegOpenKeyExW(HKEY_CURRENT_USER, (L"Software\\" + old).c_str(), 0, KEY_READ, &from) != ERROR_SUCCESS)
            from = nullptr;
    }
    if (!from) return;
    BYTE b[64];
    DWORD cb = sizeof b;
    if (RegGetValueW(HKEY_CURRENT_USER, kRun, old.c_str(), RRF_RT_REG_SZ, nullptr, nullptr, nullptr) == ERROR_SUCCESS) {
        setAutorun(true);  // 작업 관리자에서 꺼 두었으면 그 상태도 옮긴다
        if (RegGetValueW(HKEY_CURRENT_USER, kApproved, old.c_str(), RRF_RT_REG_BINARY, nullptr, b, &cb) ==
            ERROR_SUCCESS)
            RegSetKeyValueW(HKEY_CURRENT_USER, kApproved, runName(), REG_BINARY, b, cb);
    }
    for (int i = 0; i < 2; ++i) {
        RegDeleteKeyValueW(HKEY_CURRENT_USER, kRun, oldName(i).c_str());
        RegDeleteKeyValueW(HKEY_CURRENT_USER, kApproved, oldName(i).c_str());
    }
    if (RegCreateKeyExW(HKEY_CURRENT_USER, regKey(), 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &to, nullptr) ==
        ERROR_SUCCESS) {
        RegCopyTreeW(from, nullptr, to);
        RegCloseKey(to);
    }
    RegCloseKey(from);
}

static void initAutorun() {
    if (!getDword(L"AutorunInit", 0)) {
        setAutorun(true);
        setDword(L"AutorunInit", 1);
    } else if (RegGetValueW(HKEY_CURRENT_USER, kRun, runName(), RRF_RT_REG_SZ, nullptr, nullptr, nullptr) ==
               ERROR_SUCCESS) {
        std::wstring c = autorunCommand();  // 실행 파일을 옮겼으면 경로만 갱신
        RegSetKeyValueW(
            HKEY_CURRENT_USER, kRun, runName(), REG_SZ, c.c_str(), (DWORD)((c.size() + 1) * sizeof(wchar_t)));
    }
}
