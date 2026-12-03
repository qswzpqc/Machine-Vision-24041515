# 05_edge_two_lines · 边缘与两条长边

对应题号：课后 2-1｜已完成

![结果](results/05_lines.png)

## 1 任务

在课件截图 `images/part_slide.png`（2122×1168，标题「练习 3」）中检测工件最外侧的两条长边。截图上已画有黄色参考答案线，需先去除。

## 2 环境与编译

Visual Studio 2022（C++ 桌面开发）、OpenCV 4.6.0 x64、C++17、CMake。

```
build.bat 05_edge_two_lines
```

手动执行：

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\Release\main.exe
```

## 3 算法

1. 取 `min(B, G, R) > 150` 的中性高亮区，黄色标注的蓝通道分量低，被自然排除；5×5 闭运算后用 `connectedComponentsWithStats` 求连通域。
2. 按面积占比、长宽比、是否接触图像边界三项筛出工件，记录外接框。
3. 按外接框外扩 15 px 裁出 ROI。
4. `cvtColor` 转 HSV，`inRange` 取黄色，5×5 膨胀后 `inpaint` 修复。
5. 灰度化，`GaussianBlur` 3×3，`Canny(30, 80)`。
6. `HoughLines` 提取直线，按 `tilt = θ − 90°` 计算相对水平方向的倾角。
7. 取倾角中位数为主方向，保留 ±2.5° 内的同族直线；族内按 rho 排序，间隔 6 px 聚类。
8. 取首、尾两组作为最外侧两条长边。

## 4 参数

| 项 | 取值 |
|---|---|
| 工件定位阈值 | `min(B, G, R) > 150` |
| 工件面积占比 | 0.04% 至 5% |
| 工件长宽比 | 1.5 至 8.0 |
| ROI 外扩 | 15 px |
| 黄色范围 | H 20 至 38，S ≥ 100，V ≥ 120 |
| 修复半径 | 3，`INPAINT_TELEA` |
| Canny | 30 / 80 |
| HoughLines 投票阈值 | 30 |
| 同族倾角容差 | ±2.5° |
| rho 聚类间隔 | 6 px |

## 5 结果

工件外接框 (1375, 626, 222, 89)。`HoughLines` 得 38 条直线，同族 22 条，rho 聚类 4 组。

| 组 | rho | 对应边 |
|---|---|---|
| 0 | 7.4 | 外侧上边 |
| 1 | 25.0 | 槽上边 |
| 2 | 62.4 | 槽下边 |
| 3 | 81.3 | 外侧下边 |

取首、尾两组，倾角分别为 6.80° 与 7.14°，平均 6.97°。

输出文件：`results/05_crop.png`、`results/05_canny.png`、`results/05_lines.png`。

## 6 说明

直接对整幅截图做边缘检测时，幻灯片边框与窗口标题栏的梯度强于工件，`findContours` 的外轮廓为整张幻灯片，故先定位工件再裁 ROI。同族过滤与 rho 聚类用于抑制离群直线：仅按 rho 取极值时，噪声线会使结果偏移。`HoughLines` 返回的 `Vec2f` 依次为 rho、theta，theta 以弧度计。
