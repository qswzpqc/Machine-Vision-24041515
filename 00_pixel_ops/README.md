# 00_pixel_ops · 像素操作

对应题号：实验 01（前置实验）｜已完成

![结果](results/00_halved_split.png)

## 1 任务

读入 `images/sample.jpg`，将 B、G、R 三个通道的像素值各减半后合并；输出原图、单通道图与两种实现的减半结果，并校验两种实现是否一致。

## 2 环境与编译

Visual Studio 2022（C++ 桌面开发）、OpenCV 4.6.0 x64、C++17、CMake。

```
build.bat 00_pixel_ops
```

手动执行：

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\Release\main.exe
```

## 3 算法

1. `imread` 读入彩色图，得到 960×1280、CV_8UC3 的 Mat。
2. 实现 A：双层循环遍历每个像素，用 `at<Vec3b>` 取出 B、G、R，各右移一位后写回。
3. 实现 B：`split` 拆分三通道，对每个通道调用 `convertScaleAbs(src, dst, 0.5)`，再用 `merge` 合成。
4. `absdiff` 比较两幅结果，统计差异像素数与最大通道差值。
5. `split` 另存 B、G、R 单通道图。

## 4 参数

| 项 | 取值 |
|---|---|
| 缩放系数 | 0.5 |
| 像素访问方式 | `at<Vec3b>`；`split` + `merge` |
| 输出格式 | PNG |

## 5 结果

| 项 | 数值 |
|---|---|
| 总像素数 | 1228800 |
| 两法差异像素数 | 0 |
| 最大通道差值 | 0 |
| 实现 A 耗时 | 2.84 ms |
| 实现 B 耗时 | 1.79 ms |

输出文件：`00_original.png`、`00_halved_loop.png`、`00_halved_split.png`、`00_channel_B.png`、`00_channel_G.png`、`00_channel_R.png`。

## 6 说明

两种实现逐像素等价，耗时差异来自通道拆分与合并时的额外拷贝。`convertScaleAbs` 是自由函数，不能作为 Mat 的成员函数调用。
