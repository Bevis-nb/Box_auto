// ============================================================
// auto_aim_demo.cpp — 视觉追踪学习 Demo (Vision Tracking Learning Demo)
//
// 配合 target_range.exe（自研靶场）使用。完整流程：
//   屏幕/窗口捕获 -> 目标检测 -> 平滑控制 -> 鼠标移动
//
// 本 demo 只用于在"你自己设置的靶场"里学习以下技术：
//   1. 窗口画面捕获        （对应 ScreenCapturer，进阶：DXGI Desktop Duplication）
//   2. 目标检测与定位      （对应 ObjectDetector，进阶：ONNX Runtime 部署 YOLO）
//   3. 误差控制与平滑      （对应 AimAssistant 的平滑/增益思路，进阶：PID、卡尔曼）
//   4. 标准输入合成        （SendInput，进阶：无障碍输入自动化）
//
// 安全边界（故意保留，学习时请勿移除）：
//   - 只识别"纯红色圆形靶标"，在任何真实游戏中都无效
//   - 仅使用标准 SendInput API，不做任何驱动级注入 / 反作弊规避
//   - 仅当靶场窗口在前台时才工作；按 F6 开/关，默认关闭
//
// 编译方法见 build.bat（MSVC / MinGW 均可）。
// ============================================================
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include <cmath>
#include <chrono>
#include <thread>
#include <algorithm>

static const char* kRangeTitle = "MY TARGET RANGE";

// ---------------- 抓屏模块 (Capture) ----------------
// 用 PrintWindow 把靶场窗口内容抓成 32 位位图（顶向下 DIB）。
// 学习进阶：可替换为 BitBlt(屏幕区域) 或 DXGI Desktop Duplication（GPU 零拷贝）。
struct Capture {
    int w = 0, h = 0;
    std::vector<uint8_t> bgrx; // 4 字节/像素, 顺序 B,G,R,X
    HDC hdcMem = nullptr;
    HBITMAP hBmp = nullptr;
    HGDIOBJ hOld = nullptr;
    bool ready = false;

    bool EnsureSize(HWND hwnd) {
        RECT rc;
        if (!GetClientRect(hwnd, &rc)) return false;
        int nw = rc.right - rc.left, nh = rc.bottom - rc.top;
        if (nw <= 0 || nh <= 0) return false;
        if (ready && nw == w && nh == h) return true;

        Cleanup();
        w = nw; h = nh;
        bgrx.assign((size_t)w * h * 4, 0);

        BITMAPINFO bmi = {};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = w;
        bmi.bmiHeader.biHeight = -h; // 顶向下
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        void* bits = nullptr;
        hdcMem = CreateCompatibleDC(nullptr);
        hBmp = CreateDIBSection(hdcMem, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!hdcMem || !hBmp) { Cleanup(); return false; }
        hOld = SelectObject(hdcMem, hBmp);
        pBits = (uint8_t*)bits;
        ready = true;
        return true;
    }

    bool Grab(HWND hwnd) {
        if (!EnsureSize(hwnd)) return false;
        // PW_RENDERFULLCONTENT: 抓取窗口完整内容（Win8.1+）
        if (!PrintWindow(hwnd, hdcMem, PW_RENDERFULLCONTENT)) return false;
        std::memcpy(bgrx.data(), pBits, (size_t)w * h * 4);
        return true;
    }

    void Cleanup() {
        if (hOld && hdcMem) SelectObject(hdcMem, hOld);
        if (hBmp) DeleteObject(hBmp);
        if (hdcMem) DeleteDC(hdcMem);
        hdcMem = nullptr; hBmp = nullptr; hOld = nullptr; pBits = nullptr;
        ready = false;
    }

    uint8_t* pBits = nullptr;
    ~Capture() { Cleanup(); }
};

// ---------------- 检测模块 (Detect) ----------------
// 颜色阈值 + 8 连通域标记 + 质心。学习进阶：
//   - 替换为 YOLO 等 ONNX 模型推理（预处理 letterbox -> 推理 -> NMS 后处理）
//   - 本 demo 的"模型"就是一条颜色规则：R>170 且 G<100 且 B<100
struct Blob {
    float cx, cy;   // 质心
    int   pixels;   // 像素数
    int   minx, miny, maxx, maxy;
};

static std::vector<Blob> DetectRedBlobs(const Capture& cap) {
    const int w = cap.w, h = cap.h;
    std::vector<uint8_t> mask((size_t)w * h, 0);

    // 1) 阈值分割：标记"红色"像素
    for (int y = 0; y < h; ++y) {
        const uint8_t* row = &cap.bgrx[(size_t)y * w * 4];
        for (int x = 0; x < w; ++x) {
            const uint8_t* px = row + (size_t)x * 4;
            uint8_t b = px[0], g = px[1], r = px[2];
            if (r > 170 && g < 100 && b < 100) mask[(size_t)y * w + x] = 1;
        }
    }

    // 2) 连通域标记（显式栈的洪水填充，避免递归爆栈）
    std::vector<Blob> blobs;
    std::vector<int> stack;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int idx = y * w + x;
            if (!mask[idx]) continue;
            Blob bl{};
            bl.minx = bl.maxx = x; bl.miny = bl.maxy = y;
            double sx = 0, sy = 0;
            int n = 0;
            stack.clear();
            stack.push_back(idx);
            mask[idx] = 0;
            while (!stack.empty()) {
                int cur = stack.back(); stack.pop_back();
                int cxp = cur % w, cyp = cur / w;
                sx += cxp; sy += cyp; ++n;
                if (cxp < bl.minx) bl.minx = cxp;
                if (cxp > bl.maxx) bl.maxx = cxp;
                if (cyp < bl.miny) bl.miny = cyp;
                if (cyp > bl.maxy) bl.maxy = cyp;
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        int nx = cxp + dx, ny = cyp + dy;
                        if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
                        int nidx = ny * w + nx;
                        if (mask[nidx]) { mask[nidx] = 0; stack.push_back(nidx); }
                    }
                }
            }
            if (n >= 250) { // 过滤噪点
                bl.cx = (float)(sx / n);
                bl.cy = (float)(sy / n);
                bl.pixels = n;
                blobs.push_back(bl);
            }
        }
    }
    return blobs;
}

// ---------------- 控制模块 (Control) ----------------
// 比例控制 + 平滑 + 死区，把"目标-准星"的像素误差变成鼠标移动量。
// 学习进阶：加入 PID（积分消除稳态误差）、目标运动预测（卡尔曼）等。
// 注意：SendInput 相对移动会受系统鼠标速度/加速度设置影响，演示用途足够。
static void MoveMouseRelative(int dx, int dy) {
    if (dx == 0 && dy == 0) return;
    INPUT in = {};
    in.type = INPUT_MOUSE;
    in.mi.dx = dx;
    in.mi.dy = dy;
    in.mi.dwFlags = MOUSEEVENTF_MOVE;
    SendInput(1, &in, sizeof(INPUT));
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    printf("=== Vision Tracking Learning Demo ===\n");
    printf("Companion: target_range.exe (your own shooting range)\n\n");
    printf("  F6 : toggle tracking ON/OFF (default OFF)\n");
    printf("  F7 : quit\n");
    printf("  Tracking only runs while the range window is the foreground window.\n");
    printf("  Detection rule: bright-red pixels (works ONLY in the practice range).\n\n");

    // ---- 等待靶场窗口出现 ----
    HWND hwndRange = nullptr;
    while (!(hwndRange = FindWindowA(nullptr, kRangeTitle))) {
        printf("Waiting for window \"%s\" ... (start target_range.exe first)\n", kRangeTitle);
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    printf("Range window found. Press F6 to enable tracking.\n\n");

    Capture cap;
    bool tracking = false;
    const double gain = 0.30;      // 比例增益（对应原项目 aim_smoothing 的思路）
    const int    deadzone = 3;     // 像素死区，防止抖动
    const int    maxStep = 30;     // 单帧最大移动量，保证"平滑"
    const double maxLockDist = 400.0; // 只追踪准星附近的靶标

    auto tPrev = std::chrono::steady_clock::now();
    auto tStat = tPrev;
    int frames = 0;
    double sumDist = 0.0;
    int blobsSeen = 0;

    while (IsWindow(hwndRange)) {
        // ---- 热键 ----
        if (GetAsyncKeyState(VK_F6) & 1) {
            tracking = !tracking;
            printf(tracking ? "[tracking] ON\n" : "[tracking] OFF\n");
        }
        if (GetAsyncKeyState(VK_F7) & 1) break;

        // ---- 只在靶场窗口位于前台时工作 ----
        if (!tracking || GetForegroundWindow() != hwndRange) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }

        // ---- 1. 抓屏 ----
        if (!cap.Grab(hwndRange)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            continue;
        }

        // ---- 2. 检测 ----
        std::vector<Blob> blobs = DetectRedBlobs(cap);
        float cx = cap.w * 0.5f, cy = cap.h * 0.5f; // 准星 = 画面中心

        // ---- 3. 选目标：距离准星最近且在锁定范围内 ----
        const Blob* best = nullptr;
        double bestDist = 1e9;
        for (const auto& b : blobs) {
            double d = std::hypot(b.cx - cx, b.cy - cy);
            if (d < bestDist) { bestDist = d; best = &b; }
        }

        // ---- 4. 控制：误差 -> 平滑移动 ----
        if (best && bestDist <= maxLockDist) {
            double ex = best->cx - cx;
            double ey = best->cy - cy;
            double dist = std::hypot(ex, ey);
            if (dist > deadzone) {
                int dx = (int)std::lround(ex * gain);
                int dy = (int)std::lround(ey * gain);
                dx = std::clamp(dx, -maxStep, maxStep);
                dy = std::clamp(dy, -maxStep, maxStep);
                MoveMouseRelative(dx, dy);
            }
            sumDist += bestDist;
            ++blobsSeen;
        }

        // ---- 5. 统计输出 ----
        ++frames;
        auto now = std::chrono::steady_clock::now();
        double dt = std::chrono::duration<double>(now - tStat).count();
        if (dt >= 1.0) {
            double fps = frames / dt;
            double avgDist = blobsSeen ? sumDist / blobsSeen : 0.0;
            printf("[stats] fps=%.1f  targets=%d  avg_dist=%.1f px  %s\n",
                   fps, (int)blobs.size(), avgDist,
                   best ? "tracking" : "no target in range");
            frames = 0; sumDist = 0.0; blobsSeen = 0;
            tStat = now;
        }

        // ~60 FPS 上限
        auto elapsed = std::chrono::duration<double>(now - tPrev).count();
        if (elapsed < 1.0 / 60.0)
            std::this_thread::sleep_for(std::chrono::duration<double>(1.0 / 60.0 - elapsed));
        tPrev = std::chrono::steady_clock::now();
    }

    printf("Bye.\n");
    return 0;
}
