// 화면 언어. 코드에는 한국어 원문을 쓰고, 보여 줄 때 고른 언어로 바꾼다
//  - text() 로 그리는 글은 저절로 바뀐다. 메뉴, 알림, 서식 문자열은 T() 나 say() 로 감싼다
//  - 새 언어: en.h 를 본떠 표를 만들고 아래 kLangs 에 한 줄 더한다. 표에 없는 글은 한국어로 보인다
#pragma once
#include <windows.h>
#include <cstdarg>
#include <string>
#include <string_view>
#include <unordered_map>

struct Word {
    const wchar_t *ko, *to;
};

#include "en.h"

struct Language {
    WORD id;  // Windows 의 언어 번호(LANG_*). 설정에 이 값으로 저장하므로 순서가 바뀌어도 된다
    const wchar_t *code, *name, *locale;
    const Word* words;
    size_t count;
    int changes;  // 업데이트 내역의 리소스 번호
};

// 첫 번째는 원문(한국어)
static const Language kLangs[] = {{LANG_KOREAN, L"ko", L"한국어", L"ko-KR", nullptr, 0, 11},
    {LANG_ENGLISH, L"en", L"English", L"en-US", kEnglish, _countof(kEnglish), 12}};
static const int kLangCount = _countof(kLangs);

static int g_lang = 0;  // 지금 언어. kLangs 의 순서
static int g_langId = 0;  // 고른 언어의 번호. 0 = Windows 를 따름
static std::unordered_map<std::wstring_view, const wchar_t*> g_words;

// Windows 언어. 아직 번역이 없는 언어면 영어
static int systemLang() {
    int id = PRIMARYLANGID(GetUserDefaultUILanguage()), en = 0;
    for (int i = 0; i < kLangCount; ++i) {
        if (kLangs[i].id == id) return i;
        if (kLangs[i].id == LANG_ENGLISH) en = i;
    }
    return en;
}

static void setLang(int id) {
    g_langId = 0;
    g_lang = systemLang();
    for (int i = 0; i < kLangCount; ++i)
        if (id && kLangs[i].id == id) {
            g_lang = i;
            g_langId = id;
        }
    g_words.clear();
    const Language& l = kLangs[g_lang];
    for (size_t i = 0; i < l.count; ++i) g_words[l.words[i].ko] = l.words[i].to;
}

// 명령줄의 --lang=en 같은 값. 없거나 모르는 언어면 0
static int langArg(const wchar_t* cmd) {
    const wchar_t* a = wcsstr(cmd, L"--lang=");
    for (auto& l : kLangs)
        if (a && !wcsncmp(a + 7, l.code, wcslen(l.code))) return l.id;
    return 0;
}

// 한국어 원문을 지금 언어로
static const wchar_t* T(const wchar_t* s) {
    if (!g_lang) return s;
    auto i = g_words.find(s);
    return i == g_words.end() ? s : i->second;
}

// 숫자나 이름을 끼워 넣는 글
static std::wstring say(const wchar_t* f, ...) {
    wchar_t b[320];
    va_list a;
    va_start(a, f);
    _vsnwprintf_s(b, _TRUNCATE, T(f), a);
    va_end(a);
    return b;
}

// 어느 언어로든 켜져 있는 창을 찾는다. 창 이름은 언어마다 다르므로 검사용(이름 끝이 Test)인지만 가린다
static HWND findWindow(const wchar_t* cls, bool test) {
    for (HWND w = nullptr; (w = FindWindowExW(nullptr, w, cls, nullptr)) != nullptr;) {
        wchar_t t[80] = L"";
        GetWindowTextW(w, t, 80);
        const size_t n = wcslen(t);
        if ((n > 5 && !wcscmp(t + n - 5, L" Test")) == test) return w;
    }
    return nullptr;
}
