# 机器视觉技术与应用 课程作业

华木子煦 / 24041515 / 24186011

环境：Visual Studio 2022（C++ 桌面开发）、OpenCV 4.6.0 x64、C++17、CMake。

## 作业索引

| 目录 | 题号 | 内容 | 结果 |
|---|---|---|---|
| [00_pixel_ops](00_pixel_ops) | 实验 01 | BGR 通道减半 | 两种实现差异 0 像素 |
| [02_paperclip_counting](02_paperclip_counting) | 课堂 1-1 | 回形针计数 | 13 个 |
| [03_coin_counting](03_coin_counting) | 课堂 1-2 | 硬币计数 | 10 枚 |
| [04_hole_counting](04_hole_counting) | 课堂 1-3 | 完整圆孔计数 | 4 个 |
| [05_edge_two_lines](05_edge_two_lines) | 课后 2-1 | 工件最外侧两条长边 | 2 条，平均倾角 6.97° |
| [06_five_lines](06_five_lines) | 课后 2-2 | 工件 5 条结构线 | 5 条 |
| [07_photo_perspective](07_photo_perspective) | 课后 2-3 | 倾斜照片摆正 | 628×628 |
| [08_book_perspective](08_book_perspective) | 课后 2-4 | 书本透视摆正 | 960×1280 |

课程作业共 7 道，对应 02 至 08。00_pixel_ops 为前置的通道操作实验，不占作业编号。

## 素材

| 目录 | 文件 | 尺寸 | 内容 |
|---|---|---|---|
| 00 | `sample.jpg` | 960×1280 | 蓝皮书封面，与 08 共用 |
| 02 | `clips.png` | 802×796 | 白底散落回形针 |
| 03 | `coins.png` | 691×572 | 深底硬币，含一枚偏暗 |
| 04 | `holes.png` | 818×614 | 法兰盘，含刻字「4 S 10bZ」 |
| 05 | `part_slide.png` | 2122×1168 | 课件截图「练习 3」，含黄色参考答案线 |
| 06 | `part_slide.png` | 2122×1168 | 课件截图「练习 4」，含 5 条黄色参考答案线 |
| 07 | `photo.png` | 628×628 | Lena 照片斜放于白纸 |
| 08 | `book.jpg` | 960×1280 | 木纹桌面上的蓝皮书 |

05、06 的输入为课件截图，需先定位工件、去除黄色标注，步骤见对应目录第 3 节。如使用教师提供的原始图片，覆盖 `images/` 下同名文件即可，代码无需修改。

## 目录结构

```
NN_task_name/
├── src/main.cpp
├── images/
├── results/
├── CMakeLists.txt
└── README.md
```

根目录另含 `README.md`、`.gitignore`、`build.bat`、`templates/`。

## 编译与运行

```
build.bat 02_paperclip_counting
```

或手动执行：

```
cd 02_paperclip_counting
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\Release\main.exe
```

`main.exe` 加 `nogui` 参数时只在命令行输出数值，不显示窗口。

前置条件：Visual Studio 2022 安装「使用 C++ 的桌面开发」组件，OpenCV 4.6.0 解压于 `D:\opencv`。路径不同时修改 `templates/CMakeLists.txt` 中的 `MV_OPENCV_ROOT`，并同步到各题目录。

## README 结构

每题 README 分六节：任务、环境与编译、算法、参数、结果、说明。参数一节记录实际取值，结果一节记录实测数值与输出文件。

## 提交

```
git add .
git commit -m "..."
git push
```
