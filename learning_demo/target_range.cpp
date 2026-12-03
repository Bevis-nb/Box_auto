// ============================================================
// target_range.cpp — 自研靶场 (My Own Target Range)
//
// 一个完全独立的练习窗口：几个红色圆形"靶标"和灰色干扰物在窗口里
// 弹跳移动。纯 Win32 + GDI 实现，不依赖任何第三方库。
//
// 这就是"你自己设置的靶场"：不涉及任何游戏，
// 打开两个 exe（本程序 + auto_aim_demo.exe）即可做视觉追踪实验。
//
// 编译方法见 build.bat（MSVC / MinGW 均可）。
// ============================================================
#include <windows.h>
#include <vector>
#include <cstdlib>
#include <cmath>
#include <cstring>

static const char* kClassName  = "TargetRangeClass";
static const char* kWindowTitle = "MY TARGET RANGE";   // auto_aim_demo 按此标题查找窗口
static const int   kWidth  = 960;
static const int   kHeight = 540;

struct Target {
    float x, y;       // 圆心
    float vx, vy;     // 速度 (像素/帧)
    float r;          // 半径
    COLORREF fill;    // 颜色
    bool isRed;       // 是否为打击目标（红色）
    bool isCircle;
};

static std::vector<Target> g_targets;

static float Rnd(float a, float b) {
    return a + (b - a) * (rand() / (float)RAND_MAX);
}

// 初始化 3 个红色圆形靶标 + 3 个灰色方形干扰物
static void InitTargets() {
    srand(42); // 固定随机种子，便于复现实验
    for (int i = 0; i < 3; ++i) {
        Target t{};
        t.x = Rnd(120.0f, kWidth - 120.0f);
        t.y = Rnd(120.0f, kHeight - 120.0f);
        t.vx = Rnd(-3.0f, 3.0f);
        t.vy = Rnd(-3.0f, 3.0f);
        if (std::fabs(t.vx) < 1.3f) t.vx = (t.vx < 0) ? -1.3f : 1.3f;
        if (std::fabs(t.vy) < 1.3f) t.vy = (t.vy < 0) ? -1.3f : 1.3f;
        t.r = 30.0f;
        t.fill = RGB(225, 45, 45);
        t.isRed = true;
        t.isCircle = true;
        g_targets.push_back(t);
    }
    for (int i = 0; i < 3; ++i) {
        Target t{};
        t.x = Rnd(120.0f, kWidth - 120.0f);
        t.y = Rnd(120.0f, kHeight - 120.0f);
        t.vx = Rnd(-3.0f, 3.0f);
        t.vy = Rnd(-3.0f, 3.0f);
        if (std::fabs(t.vx) < 1.1f) t.vx = (t.vx < 0) ? -1.1f : 1.1f;
        if (std::fabs(t.vy) < 1.1f) t.vy = (t.vy < 0) ? -1.1f : 1.1f;
        t.r = 26.0f;
        t.fill = RGB(120, 122, 130);
        t.isRed = false;
        t.isCircle = false;
        g_targets.push_back(t);
    }
}

// 每帧物理更新：移动 + 边界反弹
static void UpdateTargets() {
    for (auto& t : g_targets) {
        t.x += t.vx;
        t.y += t.vy;
        if (t.x - t.r < 0)      { t.x = t.r;            t.vx = -t.vx; }
        if (t.x + t.r > kWidth) { t.x = kWidth - t.r;   t.vx = -t.vx; }
        if (t.y - t.r < 0)      { t.y = t.r;            t.vy = -t.vy; }
        if (t.y + t.r > kHeight){ t.y = kHeight - t.r;  t.vy = -t.vy; }
    }
}

// 双缓冲绘制，避免闪烁
static void Render(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);

    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, kWidth, kHeight);
    HGDIOBJ old = SelectObject(mem, bmp);

    // 背景：深灰蓝色（不要偏红，方便颜色阈值分割）
    RECT rc = {0, 0, kWidth, kHeight};
    HBRUSH bg = CreateSolidBrush(RGB(26, 28, 34));
    FillRect(mem, &rc, bg);
    DeleteObject(bg);

    // 浅浅的网格线，增加"屏幕画面"感
    HPEN gridPen = CreatePen(PS_SOLID, 1, RGB(38, 42, 52));
    HGDIOBJ oldPen = SelectObject(mem, gridPen);
    for (int x = 0; x < kWidth; x += 60) { MoveToEx(mem, x, 0, NULL); LineTo(mem, x, kHeight); }
    for (int y = 0; y < kHeight; y += 60) { MoveToEx(mem, 0, y, NULL); LineTo(mem, kWidth, y); }
    SelectObject(mem, oldPen);
    DeleteObject(gridPen);

    // 画靶标
    for (const auto& t : g_targets) {
        HBRUSH fill = CreateSolidBrush(t.fill);
        HGDIOBJ oldBrush = SelectObject(mem, fill);
        HPEN edge = CreatePen(PS_SOLID, 2, RGB(255, 255, 255));
        HGDIOBJ oldEdgePen = SelectObject(mem, edge);
        if (t.isCircle) {
            Ellipse(mem, (int)(t.x - t.r), (int)(t.y - t.r), (int)(t.x + t.r), (int)(t.y + t.r));
        } else {
            Rectangle(mem, (int)(t.x - t.r), (int)(t.y - t.r), (int)(t.x + t.r), (int)(t.y + t.r));
        }
        SelectObject(mem, oldEdgePen);
        DeleteObject(edge);
        SelectObject(mem, oldBrush);
        DeleteObject(fill);
    }

    // 屏幕中心画一个十字准星（auto_aim_demo 以画面中心为"准星"进行追踪）
    HPEN crossPen = CreatePen(PS_SOLID, 2, RGB(120, 200, 255));
    HGDIOBJ oldCrossPen = SelectObject(mem, crossPen);
    int cx = kWidth / 2, cy = kHeight / 2;
    MoveToEx(mem, cx - 14, cy, NULL); LineTo(mem, cx + 14, cy);
    MoveToEx(mem, cx, cy - 14, NULL); LineTo(mem, cx, cy + 14);
    SelectObject(mem, oldCrossPen);
    DeleteObject(crossPen);

    // 顶部说明文字
    SetBkMode(mem, TRANSPARENT);
    SetTextColor(mem, RGB(170, 180, 195));
    const char* hint = "MY TARGET RANGE  -  red circles: targets / gray squares: distractors / ESC: quit";
    TextOutA(mem, 16, 12, hint, (int)strlen(hint));

    BitBlt(hdc, 0, 0, kWidth, kHeight, mem, 0, 0, SRCCOPY);

    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
        SetTimer(hwnd, 1, 16, NULL); // ~60 FPS 更新
        return 0;
    case WM_TIMER:
        UpdateTargets();
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_PAINT:
        Render(hwnd);
        return 0;
    case WM_ERASEBKGND:
        return 1; // 双缓冲，无需擦除背景
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, 1);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmdShow) {
    InitTargets();

    WNDCLASSA wc = {};
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInst;
    wc.lpszClassName = kClassName;
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    RegisterClassA(&wc);

    // 调整到客户区恰好 960x540
    RECT want = {0, 0, kWidth, kHeight};
    AdjustWindowRect(&want, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);

    HWND hwnd = CreateWindowA(kClassName, kWindowTitle,
                              WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                              CW_USEDEFAULT, CW_USEDEFAULT,
                              want.right - want.left, want.bottom - want.top,
                              NULL, NULL, hInst, NULL);
    if (!hwnd) return 1;

    // 窗口居中
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    SetWindowPos(hwnd, HWND_TOP, (sw - (want.right - want.left)) / 2,
                 (sh - (want.bottom - want.top)) / 2, 0, 0, SWP_NOSIZE);

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return (int)msg.wParam;
}
