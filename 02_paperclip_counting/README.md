# 02_paperclip_counting · 回形针计数

对应题号：课堂 1-1｜已完成

![结果](results/02_result.png)

## 1 任务

统计 `images/clips.png` 中散落回形针的数量，逐个标注编号框，输出结果图与二值掩码。

## 2 环境与编译

Visual Studio 2022（C++ 桌面开发）、OpenCV 4.6.0 x64、C++17、CMake。

```
build.bat 02_paperclip_counting
```

手动执行：

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\Release\main.exe
```

## 3 算法

1. `cvtColor` 转灰度，`GaussianBlur` 3×3 平滑。
2. `threshold` 配合 `THRESH_OTSU` 求全局阈值。
3. 统计白色像素占比，超过 50% 判为背景，整幅取反。
4. 3×3 椭圆核开运算去噪点，7×7 椭圆核闭运算填补回形针中缝。
5. `findContours(RETR_EXTERNAL)` 取最外层轮廓。
6. 按面积占比、长宽比、填充度过滤。
7. `minAreaRect` 绘制外接框并编号。

## 4 参数

| 项 | 取值 |
|---|---|
| 高斯核 | 3×3 |
| 阈值 | Otsu，实测 118 |
| 极性判据 | 白色像素占比 > 50% |
| 形态学运算 | 开 3×3，闭 7×7 |
| 面积占比 | 0.3% 至 15% |
| 长宽比 | 1.0 至 6.0 |
| 填充度 | ≥ 0.25 |

## 5 结果

输入 802×796。白色像素占比 85.27%，取反后目标占 14.73%。候选 14 个，最终 13 个。

| 项 | 数值 |
|---|---|
| 目标面积占比 | 1.67% 至 1.77% |
| 长宽比 | 约 3.1 |
| 填充度 | 0.87 至 0.90 |

被剔除的候选位于画面上边缘，面积 0.39%，长宽比 79.5。

输出文件：`results/02_mask.png`、`results/02_result.png`。

## 6 说明

极性由像素占比自动判定，可适应亮底与暗底两类图片。闭运算核小于 7×7 时，回形针中缝会使单个目标分裂为两个轮廓，导致计数偏大。
