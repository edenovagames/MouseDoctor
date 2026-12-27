// 처음 켰을 때의 사용 안내
#pragma once

static bool diagPending() { return !getDword(L"DiagSeen", 0); }  // 아직 마우스 진단을 해 보지 않았음

static void guide() {
    struct Item {
        const wchar_t *head, *body;
    };

    static const wchar_t* head[] = {L"고장 난 마우스를 바로잡습니다", L"휠 튐은 이렇게 고칩니다",
        L"쓸수록 내 마우스에 맞춰집니다", L"클릭과 포인터도 고칩니다", L"알아 두면 좋은 점"};
    static const Item item[kGuidePages][4] = {
        {{L"아래로 굴렸는데 순간 위로 올라가나요?",
            L"휠 안의 부품이 닳으면 굴리는 도중에 반대 방향 신호가 섞입니다. 마우스닥터는 이 신호를 골라 바로잡습니다."}},
        {{L"튄 신호는 걸러 냅니다", L"반대 신호가 잠깐 섞여도 스크롤이 되돌아가지 않게 막아 줍니다."},
            {L"방향을 바꿀 때는 쭉 굴려 주세요",
                L"둘째 칸부터 새 방향으로 따라가고 3칸이면 완전히 바뀝니다. 그동안 덜 움직인 만큼은 이어서 조금씩 채워 줍니다."},
            {L"잠깐 쉬었다 굴리면 바로 바뀝니다",
                L"0.8초 넘게 쉬었다면 반대로 한 칸만 굴려도 그 방향으로 움직입니다."}},
        {{L"500칸마다 스스로 배웁니다",
             L"튐과 진짜 방향 전환이 어떻게 다른지 내 휠 기록에서 배웁니다. 약 5,000칸이면 학습이 거의 끝납니다."},
            {L"방향 전환을 점점 빨리 따라갑니다", L"튐이 적은 마우스일수록 새 마우스처럼 첫 칸부터 그대로 움직입니다."},
            {L"배운 기록은 바로 지웁니다",
                L"칸 간격과 방향만 이 PC에 잠시 모았다가 지웁니다. 인터넷으로 보내지 않습니다."}},
        {{L"한 번 눌렀는데 두 번 눌리나요?",
             L"내 클릭을 재서 기준 시간을 맞춥니다. 일부러 한 더블클릭은 거의 그대로 됩니다."},
            {L"드래그하다가 놓치나요?", L"더블 클릭 방지 화면에서 '드래그 끊김 방지'를 켜세요."},
            {L"포인터가 떨리거나 버튼이 고장 났나요?",
                L"포인터 떨림 보정과 버튼 역할 바꾸기 화면에서 고칠 수 있습니다."},
            {L"스크롤이 너무 빠르거나 느린가요?", L"스크롤 속도 화면에서 감도와 가속을 조절하세요."}},
        {{L"창을 닫아도 계속 보정합니다",
             L"트레이 아이콘을 누르면 창이 다시 열립니다. 완전히 끝내려면 아이콘을 우클릭하세요."},
            {L"보정되지 않는 곳이 있습니다",
                L"관리자 권한 창과, 마우스 신호를 직접 읽는 일부 게임에는 적용되지 않습니다."},
            {L"부품을 고치는 것은 아닙니다",
                L"아예 눌리지 않는 버튼이나 아주 심한 고장은 보정으로 살릴 수 없습니다."}}};
    g_hits.clear();
    dim();
    RF r = box((kW - 580) / 2, (kH - 496) / 2, 580, 496);
    glass(r, r, 16);
    neon(r, 16, P.tint, .55f);
    int p = g_guide - 1;
    float x = r.left + 36, w = 580 - 72, y = r.top + 84;
    text(head[p], {x, r.top + 32, r.right - 36, r.bottom}, 22, 700, P.text);
    for (auto& i : item[p])
        if (i.head) {
            dot(x + 4, y + 11, 4, P.tint);
            text(i.head, {x + 20, y, r.right - 36, r.bottom}, 14.5f, 600, P.text);
            y += 26 + text(i.body, {x + 20, y + 25, r.right - 36, r.bottom}, 13, 400, P.sub) + 15;
        }
    if (!p) {
        std::vector<Ev> ev;
        for (int i = 0; i < 24; ++i) {
            bool b = i == 6 || i == 15 || i == 16;
            ev.push_back({i * 238., b ? 1 : -1, -1, true, b ? .4f : 1.f});
        }
        text(L"튀는 마우스가 보내는 신호", box(x, y + 8, w, 20), 12.5f, 400, P.sub);
        stripBack(box(x, y + 32, w, 66));
        strip(box(x, y + 32, w, 66), true, ev, 5800);
        text(L"마우스닥터를 거친 스크롤", box(x, y + 112, w, 20), 12.5f, 400, P.sub);
        stripBack(box(x, y + 136, w, 66));
        strip(box(x, y + 136, w, 66), false, ev, 5800);
    }
    for (int i = 0; i < kGuidePages; ++i) {
        float t = anim(3000 + i, i == p);
        fill(box(kW / 2 - 38 + i * 16.f - 3 * t, r.bottom - 47, 8 + 6 * t, 8), 4, mix(P.line, P.tint, t));
    }
    if (p) button(ID_PREV, {x, r.bottom - 62, x + 96, r.bottom - 26}, L"이전");
    button(ID_NEXT, {r.right - 36 - 110, r.bottom - 62, r.right - 36, r.bottom - 26},
        g_guide < kGuidePages ? L"다음"
        : diagPending()       ? L"진단하기"
                              : L"시작하기",
        1);
}
