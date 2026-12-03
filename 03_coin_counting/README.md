# 03_coin_counting · 硬币计数

对应题号：课堂 1-2｜已完成

![结果](results/03_result.png)

## 1 任务

统计 `images/coins.png` 中深色背景上的硬币数量，逐枚绘制最小外接圆并编号。图中含一枚明显偏暗的硬币，需一并检出。

## 2 环境与编译

Visual Studio 2022（C++ 桌面开发）、OpenCV 4.6.0 x64、C++17、CMake。

```
build.bat 03_coin_counting
```

手动执行：

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\Release\main.exe
```

## 3 算法

1. `cvtColor` 转灰度，`GaussianBlur` 5×5 平滑。
2. Otsu 正向阈值，亮硬币落在白色一侧。
3. 9×9 椭圆核闭运算填补币面反光孔洞，3×3 椭圆核开运算去除噪点。
4. `findContours(RETR_EXTERNAL)`，按面积占比过滤。
5. `minEnclosingCircle` 绘制外接圆并编号。
6. 以外接矩形生成掩码，用 `mean` 计算每枚硬币的平均灰度，用于核对暗币是否检出。

## 4 参数

| 项 | 取值 |
|---|---|
| 高斯核 | 5×5 |
| 阈值 | Otsu，实测 133 |
| 形态学运算 | 闭 9×9，开 3×3 |
| 面积占比 | 0.5% 至 10% |

## 5 结果

输入 691×572。目标像素占比 31.23%。候选 10 个，最终 10 枚。

| 项 | 数值 |
|---|---|
| 偏暗硬币编号 | 7 |
| 该枚平均灰度 | 127 |
| 其余硬币平均灰度 | 170 以上 |

输出文件：`results/03_mask.png`、`results/03_result.png`。

## 6 说明

全局 Otsu 的阈值随图像整体亮度自动调整，可覆盖偏暗目标；改用固定的高阈值会使该枚硬币漏检。币面反光孔洞未闭合时轮廓为空心，外接圆半径偏大。区域灰度统计的掩码须为 CV_8U，因此以外接矩形生成掩码，不直接传轮廓点集。
