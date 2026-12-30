// 연결된 마우스 찾기와 휠마다 배운 값의 저장 (main.cpp 에 포함되는 파일, UI 스레드에서만 쓴다)
#pragma once
static const std::wstring& wheelsKey() {
    static const std::wstring s = std::wstring(regKey()) + L"\\Wheels";
    return s;
}

static std::wstring hex(WheelBank::Key k) {
    wchar_t b[20];
    swprintf_s(b, L"%016llx", k);
    return b;
}

static WheelBank::Key hashName(const std::wstring& s) {
    WheelBank::Key h = 14695981039346656037ull;  // FNV-1a
    for (wchar_t c : s) h = (h ^ (WheelBank::Key)towlower(c)) * 1099511628211ull;
    return h ? h : 1;
}

static void saveWheels() {
    for (auto& n : g_notes) {
        const WheelBank::Key k = n.key;
        const float v[3] = {n.bounce, n.turn, n.twin};
        if (k) RegSetKeyValueW(HKEY_CURRENT_USER, wheelsKey().c_str(), hex(k).c_str(), REG_BINARY, v, sizeof v);
    }
}

// 저장한 적이 없거나 값이 이상하면 처음 값
static WheelHealth loadWheel(WheelBank::Key k) {
    WheelHealth h;
    float v[3];
    DWORD cb = sizeof v;
    if (RegGetValueW(HKEY_CURRENT_USER, wheelsKey().c_str(), hex(k).c_str(), RRF_RT_REG_BINARY, nullptr, v, &cb) ==
            ERROR_SUCCESS &&
        cb == sizeof v)
        h.restore(v[0], v[1], v[2]);
    return h;
}

// 연결된 마우스를 훅 스레드에 알린다
static void scanMice() {
    auto* list = new Mice;
    std::vector<RAWINPUTDEVICELIST> all(64);
    UINT n = (UINT)all.size();
    if (GetRawInputDeviceList(nullptr, &n, sizeof all[0]) != (UINT)-1 && n > all.size()) all.resize(n + 8);
    n = (UINT)all.size();
    n = GetRawInputDeviceList(all.data(), &n, sizeof all[0]);
    if (n == (UINT)-1) n = 0;
    std::vector<std::wstring> model;
    std::vector<std::wstring> path;
    for (UINT i = 0; i < n && list->n < Mice::kMax; ++i) {
        wchar_t name[512] = L"";
        UINT cb = 512;
        if (all[i].dwType != RIM_TYPEMOUSE ||
            GetRawInputDeviceInfoW(all[i].hDevice, RIDI_DEVICENAME, name, &cb) == (UINT)-1 || wcsstr(name, L"RDP_MOU"))
            continue;
        // \\?\HID#VID_046D&PID_C092&MI_00#(꽂은 자리)#{...}: 가운데가 모델이다. 다른 자리에 꽂아도 같은 마우스로 본다
        const std::wstring s = name;
        const size_t a = s.find(L'#'), b = a == std::wstring::npos ? a : s.find(L'#', a + 1);
        model.push_back(b == std::wstring::npos ? s : s.substr(a, b - a));
        path.push_back(s);
        list->m[list->n++].dev = all[i].hDevice;
    }
    if (g_testMice) {
        list->n = 2;
        model = {L"test1", L"test2"};
        path = model;
        list->m[0].dev = (HANDLE)kTagTestIn;
        list->m[1].dev = (HANDLE)kTagTestIn2;
    }
    for (int i = 0; i < list->n; ++i) {
        // 같은 모델이 둘이면 꽂은 자리로 가른다
        const bool twin = std::count(model.begin(), model.end(), model[i]) > 1;
        list->m[i].key = hashName(twin ? path[i] : model[i]);
        list->m[i].health = loadWheel(list->m[i].key);
    }
    if (!PostMessageW(g_hookWnd, WM_MICE, 0, (LPARAM)list)) delete list;
}
