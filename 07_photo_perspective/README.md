# 07_photo_perspective · 照片摆正

对应题号：课后 2-3｜已完成

![结果](results/07_result.png)

## 1 任务

将 `images/photo.png` 中斜放的照片从白纸上分离出来，求四个角点，做透视校正，输出与原图同尺寸的 628×628 摆正图。

## 2 环境与编译

Visual Studio 2022（C++ 桌面开发）、OpenCV 4.6.0 x64、C++17、CMake。

```
build.bat 07_photo_perspective
```

手动执行：

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\Release\main.exe
```

## 3 算法

1. `cvtColor` 转 HSV，取饱和度通道阈值 40。白纸饱和度接近 0，照片有颜色。
2. 15×15 闭运算、5×5 开运算，取最大连通轮廓。
3. `approxPolyDP` 逼近，epsilon 自 1% 周长起逐步调整，直至顶点数为 4。
4. 角点按 x+y 与 x−y 排序为左上、右上、右下、左下。
5. `getPerspectiveTransform` 与 `warpPerspective` 做透视校正，双三次插值，边界以 `BORDER_REPLICATE` 填充。
6. 缩放到 628×628。

## 4 参数

| 项 | 取值 |
|---|---|
| 饱和度阈值 | 40 |
| 形态学运算 | 闭 15×15，开 5×5 |
| epsilon | 1% 周长起，逐步调整 |
| 插值 | `INTER_CUBIC` |
| 边界填充 | `BORDER_REPLICATE` |
| 输出尺寸 | 628×628 |

## 5 结果

| 项 | 数值 |
|---|---|
| 照片轮廓面积占比 | 75.26% |
| 角点 | (89, 0)、(627, 85)、(539, 627)、(0, 541) |
| 上边倾角 | 8.98° |
| 输出尺寸 | 628×628 |

输出文件：`results/07_mask.png`、`results/07_result.png`。

## 6 说明

原图中照片的四角已被画布裁切，检出的角点位于图像边界上，摆正后可能残留 1° 至 2° 倾斜，边缘存在窄条复制像素。灰度阈值无法分离白纸与照片亮部，故以饱和度作为分割依据。仅用 `warpAffine` 无法消除透视，须使用 `warpPerspective`。
