# 08_book_perspective · 书本摆正

对应题号：课后 2-4｜已完成

![结果](results/08_result.png)

## 1 任务

从木纹桌面背景中分割蓝色封面的书，求四个角点做透视校正，裁剪至书体，输出 960×1280 竖版正立图。

## 2 环境与编译

Visual Studio 2022（C++ 桌面开发）、OpenCV 4.6.0 x64、C++17、CMake。

```
build.bat 08_book_perspective
```

手动执行：

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\Release\main.exe
```

## 3 算法

1. BGR 转 HSV，取蓝色范围 H 100 至 130、S ≥ 60、V ≥ 30；另以 B − R > 20 作为补充判据，两者取或。
2. 21×21 闭运算连通书脊文字与封面反光造成的孔洞，5×5 开运算去噪。
3. 取最大轮廓，`convexHull` 后 `approxPolyDP` 求 4 个角点。
4. 角点排序，`getPerspectiveTransform` 与 `warpPerspective` 做透视校正，双三次插值。
5. 缩放至 960×1280。

## 4 参数

| 项 | 取值 |
|---|---|
| 蓝色范围 | H 100 至 130，S ≥ 60，V ≥ 30 |
| 补充判据 | B − R > 20 |
| 形态学运算 | 闭 21×21，开 5×5 |
| 插值 | `INTER_CUBIC` |
| 输出尺寸 | 960×1280 |

## 5 结果

| 项 | 数值 |
|---|---|
| 书体轮廓面积占比 | 37.64% |
| 上边倾角 | −15.85° |
| 输出尺寸 | 960×1280 |

输出文件：`results/08_mask.png`、`results/08_result.png`。

## 6 说明

木纹桌面为暖色纹理，仅用 H 通道会漏检，故补充 B − R 判据。倾角以上边（第 1、2 角点）计算，改用左边会相差 90°。书脊文字与封面反光需 21×21 的闭运算才能闭合。
