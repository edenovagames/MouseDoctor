// 큰 창의 움직이는 배경. 그래픽카드로 따로 그려 창 위에 얹는다 (main.cpp 에 포함되는 파일)
//  조작 화면은 ui.h 가 평소처럼 g_back 에 그리고, 여기서는 바뀐 부분만 가져다 배경과 합친다.
//  그래픽카드를 쓸 수 없으면 아무 일도 하지 않는다. 그때는 GDI 로 그린 조작 화면과 단색 바탕이 그대로 보인다.
#pragma once
#include <d3d11.h>
#include <dcomp.h>
#include <dxgi1_3.h>
#include "../obj/scene_vs.h"
#include "../obj/scene_ps.h"

static CRITICAL_SECTION g_sceneCs;  // 아래 값과 g_back 의 픽셀을 지킨다

static struct {
    SIZE client;
    RECT panel, dirty;
    const BYTE* bits;
    int pitch;
    UINT bg, tint;
    float power, scale;
    bool dark;
} g_scene;

static HANDLE g_sceneThread, g_sceneWake;
static std::atomic<bool> g_sceneQuit{false}, g_still{false};
// g_testCur: 검사할 때의 커서 위치
static std::atomic<LONG> g_testCur{-1};
static std::atomic<unsigned> g_frames{0};
// g_liveRule: 검사 중에도 실제 규칙(보고 있을 때만)을 쓴다
static bool g_liveRule;

struct SceneConst {
    float res[2], time, scale, lag[2], halo, dark, panel[4], bg[4], tint[4];
};

static void color(float* o, UINT c, float a) {
    o[0] = (c >> 16) / 255.f;
    o[1] = (c >> 8 & 255) / 255.f;
    o[2] = (c & 255) / 255.f;
    o[3] = a;
}

// 보고 있을 때만 움직인다
static bool sceneLive() {
    if (g_still || IsIconic(g_wnd)) return false;
    if (g_test && !g_liveRule) return true;
    LASTINPUTINFO li = {sizeof li};
    if (GetLastInputInfo(&li) && GetTickCount() - li.dwTime > 60000) return false;
    if (GetForegroundWindow() == g_wnd) return true;
    POINT p;
    return GetCursorPos(&p) && WindowFromPoint(p) == g_wnd;
}

static DWORD WINAPI sceneThread(void*) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    IDXGIDevice1* xd = nullptr;
    IDXGIAdapter* ad = nullptr;
    IDXGIFactory2* fac = nullptr;
    IDXGISwapChain1* sc = nullptr;
    ID3D11VertexShader* vs = nullptr;
    ID3D11PixelShader* ps = nullptr;
    ID3D11Buffer* cb = nullptr;
    ID3D11RenderTargetView* rtv = nullptr;
    ID3D11Texture2D* tex = nullptr;
    ID3D11ShaderResourceView* srv = nullptr;
    IDCompositionDevice* dc = nullptr;
    IDCompositionTarget* target = nullptr;
    IDCompositionVisual* vis = nullptr;
    D3D11_BUFFER_DESC bd = {sizeof(SceneConst), D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER};
    bool ok = SUCCEEDED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
                  D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_SINGLETHREADED, nullptr, 0, D3D11_SDK_VERSION,
                  &dev, nullptr, &ctx)) &&
              SUCCEEDED(dev->QueryInterface(IID_PPV_ARGS(&xd))) && SUCCEEDED(xd->GetAdapter(&ad)) &&
              SUCCEEDED(ad->GetParent(IID_PPV_ARGS(&fac))) &&
              SUCCEEDED(dev->CreateVertexShader(g_vsCode, sizeof g_vsCode, nullptr, &vs)) &&
              SUCCEEDED(dev->CreatePixelShader(g_psCode, sizeof g_psCode, nullptr, &ps)) &&
              SUCCEEDED(dev->CreateBuffer(&bd, nullptr, &cb)) &&
              SUCCEEDED(DCompositionCreateDevice(xd, IID_PPV_ARGS(&dc))) &&
              SUCCEEDED(dc->CreateTargetForHwnd(g_wnd, TRUE, &target)) && SUCCEEDED(dc->CreateVisual(&vis)) &&
              SUCCEEDED(target->SetRoot(vis));
    if (ok) xd->SetMaximumFrameLatency(1);
    SIZE have = {}, th = {};
    SceneConst k = {};
    double last = nowMs(), clock = 0;
    float speed = g_still ? 0.f : 1.f, cur[2] = {};
    bool shown = false, first = true;
    UINT sync = 1;
    while (ok && !g_sceneQuit) {
        bool live = sceneLive(), dirty = false;
        double now = nowMs();
        float dt = (float)std::min(.05, (now - last) / 1000);
        last = now;
        // 부드럽게 멈추고 부드럽게 다시 움직인다
        speed += ((live ? 1.f : 0.f) - speed) * (1 - std::exp(-dt * 4));
        if (!live && speed < .02f) speed = 0;
        EnterCriticalSection(&g_sceneCs);
        SIZE c = g_scene.client;
        RECT p = g_scene.panel;
        int pw = p.right - p.left, ph = p.bottom - p.top;
        if (!g_scene.bits || c.cx < 1 || c.cy < 1 || pw < 1 || ph < 1) {
            LeaveCriticalSection(&g_sceneCs);
            WaitForSingleObject(g_sceneWake, 100);
            continue;
        }
        if (!tex || th.cx != pw || th.cy != ph) {
            drop(srv);
            drop(tex);
            D3D11_TEXTURE2D_DESC td = {(UINT)pw, (UINT)ph, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, {1, 0},
                D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE};
            ok = SUCCEEDED(dev->CreateTexture2D(&td, nullptr, &tex)) &&
                 SUCCEEDED(dev->CreateShaderResourceView(tex, nullptr, &srv));
            th = {pw, ph};
            g_scene.dirty = {0, 0, pw, ph};
        }
        RECT u = g_scene.dirty, whole = {0, 0, pw, ph};
        if (ok && IntersectRect(&u, &u, &whole)) {
            D3D11_BOX b = {(UINT)u.left, (UINT)u.top, 0, (UINT)u.right, (UINT)u.bottom, 1};
            ctx->UpdateSubresource(tex, 0, &b, g_scene.bits + u.top * g_scene.pitch + u.left * 4, g_scene.pitch, 0);
            dirty = true;
        }
        g_scene.dirty = {};
        color(k.bg, g_scene.bg, 1);
        color(k.tint, g_scene.tint, g_scene.power);
        k.scale = g_scene.scale;
        k.dark = g_scene.dark;
        LeaveCriticalSection(&g_sceneCs);
        if (ok && (!sc || have.cx != c.cx || have.cy != c.cy)) {
            drop(rtv);
            ctx->ClearState();
            ID3D11Texture2D* bb = nullptr;
            if (!sc) {
                DXGI_SWAP_CHAIN_DESC1 d = {(UINT)c.cx, (UINT)c.cy, DXGI_FORMAT_B8G8R8A8_UNORM, FALSE, {1, 0},
                    DXGI_USAGE_RENDER_TARGET_OUTPUT, 2, DXGI_SCALING_STRETCH, DXGI_SWAP_EFFECT_FLIP_DISCARD,
                    DXGI_ALPHA_MODE_IGNORE, 0};
                ok = SUCCEEDED(fac->CreateSwapChainForComposition(dev, &d, nullptr, &sc)) &&
                     SUCCEEDED(vis->SetContent(sc));
            } else
                ok = SUCCEEDED(sc->ResizeBuffers(0, c.cx, c.cy, DXGI_FORMAT_UNKNOWN, 0));
            ok = ok && SUCCEEDED(sc->GetBuffer(0, IID_PPV_ARGS(&bb))) &&
                 SUCCEEDED(dev->CreateRenderTargetView(bb, nullptr, &rtv));
            drop(bb);
            have = c;
            dirty = true;
            // 빠른 모니터에서도 초당 60번 안팎만 그린다
            MONITORINFOEXW mi;
            mi.cbSize = sizeof mi;
            DEVMODEW dm = {};
            dm.dmSize = sizeof dm;
            if (GetMonitorInfoW(MonitorFromWindow(g_wnd, MONITOR_DEFAULTTONEAREST), &mi) &&
                EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency > 1)
                sync = std::min(4u, std::max(1u, (UINT)std::lround(dm.dmDisplayFrequency / 60.)));
        }
        if (!ok) break;
        // 멈춰 있으면 아무것도 그리지 않는다
        if (speed == 0 && !dirty && shown) {
            WaitForSingleObject(g_sceneWake, 150);
            continue;
        }
        POINT m = {};
        bool in;
        if (g_test) {
            LONG t = g_testCur;
            in = t != -1;
            m = {GET_X_LPARAM(t), GET_Y_LPARAM(t)};
        } else
            in = GetCursorPos(&m) && ScreenToClient(g_wnd, &m) && m.x >= 0 && m.y >= 0 && m.x < c.cx && m.y < c.cy;
        if (g_still) in = false;
        if (in) {
            cur[0] = (float)m.x;
            cur[1] = (float)m.y;
            if (first || k.halo < .02f) {
                k.lag[0] = cur[0];
                k.lag[1] = cur[1];
                first = false;
            }
        }
        float f = 1 - std::exp(-dt * 6.5f);
        for (int i = 0; i < 2; ++i) k.lag[i] += (cur[i] - k.lag[i]) * f;
        k.halo += ((in ? 1.f : 0.f) - k.halo) * (1 - std::exp(-dt * 3.5f));
        clock += dt * speed;
        k.time = (float)clock;
        k.res[0] = (float)c.cx;
        k.res[1] = (float)c.cy;
        k.panel[0] = (float)p.left;
        k.panel[1] = (float)p.top;
        k.panel[2] = (float)pw;
        k.panel[3] = (float)ph;
        ctx->UpdateSubresource(cb, 0, nullptr, &k, 0, 0);
        D3D11_VIEWPORT vp = {0, 0, (float)c.cx, (float)c.cy, 0, 1};
        ctx->OMSetRenderTargets(1, &rtv, nullptr);
        ctx->RSSetViewports(1, &vp);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vs, nullptr, 0);
        ctx->PSSetShader(ps, nullptr, 0);
        ctx->PSSetConstantBuffers(0, 1, &cb);
        ctx->PSSetShaderResources(0, 1, &srv);
        ctx->Draw(3, 0);
        // 검사는 숨은 화면에서 하므로 실제와 비슷한 빠르기로 그려 부하를 잰다
        HRESULT hr = sc->Present(sync, 0);
        ++g_frames;
        if (FAILED(hr)) break;
        if (hr == DXGI_STATUS_OCCLUDED) Sleep(g_test ? 15 : 100);
        if (!shown) {
            shown = true;
            dc->Commit();
        }
    }
    if (target) {
        target->SetRoot(nullptr);
        dc->Commit();
    }
    if (ctx) ctx->ClearState();
    drop(vis);
    drop(target);
    drop(dc);
    drop(srv);
    drop(tex);
    drop(rtv);
    drop(cb);
    drop(ps);
    drop(vs);
    drop(sc);
    drop(fac);
    drop(ad);
    drop(xd);
    drop(ctx);
    drop(dev);
    return 0;
}

static void stopScene() {
    if (!g_sceneThread) return;
    g_sceneQuit = true;
    SetEvent(g_sceneWake);
    WaitForSingleObject(g_sceneThread, INFINITE);
    CloseHandle(g_sceneThread);
    g_sceneThread = nullptr;
}

static void startScene() {
    if (g_sceneThread && WaitForSingleObject(g_sceneThread, 0) != WAIT_OBJECT_0) return;
    stopScene();
    if (!g_sceneWake) g_sceneWake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    g_sceneQuit = false;
    g_sceneThread = CreateThread(nullptr, 0, sceneThread, nullptr, 0, nullptr);
}
