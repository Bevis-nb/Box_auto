# 靶场 + 视觉追踪学习项目（Target Range & Vision Tracking Learning Demo）

一个**完全独立、自包含**的学习项目：你自己设置的"靶场" + 一个在靶场内做
"画面捕获 → 目标检测 → 平滑控制 → 鼠标移动"完整流水线的实验程序。

> ⚠️ **使用范围**：本项目仅包含合成靶标（红圆/灰方块），检测规则是纯颜色阈值，
> 在任何真实游戏中都无效；输入采用标准 `SendInput` API，不做任何驱动级注入或
> 反作弊规避。请只在自己的靶场 / 单机环境中学习使用。

## 两个程序

| 程序 | 作用 |
|---|---|
| `target_range.exe` | 自研靶场窗口：3 个红色圆形靶标 + 3 个灰色干扰物在窗口中弹跳移动 |
| `auto_aim_demo.exe` | 学习用追踪程序：抓取靶场画面、检测红色靶标、平滑地把鼠标移向最近的靶标 |

## 运行方法

1. 先启动 `target_range.exe`（出现 "MY TARGET RANGE" 窗口）
2. 再启动 `auto_aim_demo.exe`（控制台会显示统计信息）
3. 让靶场窗口处于**前台**，按 **F6** 开启追踪 —— 鼠标会平滑移向红色靶标
4. **F7** 退出追踪程序，**ESC** 关闭靶场

## 编译方法

- Windows：双击或在命令行运行 `build.bat`（自动识别 MSVC / MinGW）
- Linux 交叉编译（生成 Windows exe，本仓库即用此方式）：

```bash
zig c++ -target x86_64-windows-gnu -std=c++17 -O2 target_range.cpp -o target_range.exe -mwindows -lgdi32 -luser32
zig c++ -target x86_64-windows-gnu -std=c++17 -O2 auto_aim_demo.cpp -o auto_aim_demo.exe -lgdi32 -luser32
```

## 技术点对照（学习路线）

| 本 demo 模块 | 技术点 | 进一步学习方向 |
|---|---|---|
| `target_range.cpp` 绘图/动画 | GDI 双缓冲绘图、定时器动画循环 | Direct2D / Direct3D 渲染 |
| `Capture`（PrintWindow 抓窗口画面） | 窗口捕获、DIB 位图 | BitBlt 屏幕区域、**DXGI Desktop Duplication**（GPU 零拷贝抓屏）、抓屏性能优化 |
| `DetectRedBlobs`（阈值 + 连通域 + 质心） | 图像分割、连通域标记、目标定位 | **ONNX Runtime** 部署 YOLO 目标检测、letterbox 预处理、NMS 后处理、模型量化加速 |
| `Control`（比例增益 + 平滑 + 死区） | 闭环控制、误差收敛、抖动抑制 | PID 控制、目标运动预测（卡尔曼滤波）、灵敏度/FOV 换算 |
| `MoveMouseRelative`（SendInput） | Win32 标准输入合成 | 无障碍输入自动化、UI 自动化测试 |

## 文件说明

```
learning_demo/
├── target_range.cpp   # 靶场窗口（纯 Win32 + GDI，无第三方依赖）
├── auto_aim_demo.cpp  # 追踪学习程序（抓屏/检测/控制/输入四模块）
├── build.bat          # Windows 一键编译（MSVC 或 MinGW）
└── README.md          # 本文件
```

## 合法学习用途

- 计算机视觉入门：从零实现一个"检测 + 反馈控制"的最小闭环系统
- 屏幕捕获与图像处理：理解像素格式、位图、连通域算法
- 自动化与无障碍技术：标准输入合成的原理（为残障人士辅助输入、软件 UI 测试等服务）

请勿将本项目技术用于联网对战游戏——那会破坏其他人的体验，违反游戏条款，
并可能触犯法律（在许多国家和地区制作/传播游戏外挂属违法行为）。
