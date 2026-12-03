// 实验 01 · BGR 通道减半与逐像素访问
// ------------------------------------------------------------------
// 目标：用两种方式把彩色图三个通道的数值各减半，并校验两种写法结果一致。
//   方式一：逐像素 at<cv::Vec3b> 遍历（教学重点，索引顺序是 (行, 列)）
//   方式二：split + convertScaleAbs + merge（向量化写法，工程里更常用）
// 约定：原图放 images/，结果存 results/。images/ 为空时自动生成一张合成测试图，
//       所以本程序不依赖老师发的素材，装完环境就能直接自检。
// ------------------------------------------------------------------
#include <opencv2/opencv.hpp>

#include <algorithm>
#include <chrono>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// exe 的工作目录可能是 build\Release，向上找几级定位到作业文件夹
static fs::path find_task_root() {
    const std::vector<fs::path> candidates = {"images", "../images", "../../images", "../../../images"};
    for (const auto& p : candidates) {
        if (fs::is_directory(p)) {
            fs::path root = p.parent_path();
            if (root.empty()) root = ".";
            fs::create_directories(root / "results");
            return root;
        }
    }
    return fs::path(".");
}

// 没有素材时生成一张合成图：横向渐变 + 纵向渐变 + 三个纯色块
static cv::Mat make_test_image() {
    cv::Mat img(400, 600, CV_8UC3);
    for (int y = 0; y < img.rows; ++y) {
        for (int x = 0; x < img.cols; ++x) {
            const uchar b = cv::saturate_cast<uchar>(x * 255.0 / (img.cols - 1));
            const uchar g = cv::saturate_cast<uchar>(y * 255.0 / (img.rows - 1));
            const uchar r = cv::saturate_cast<uchar>((x + y) * 255.0 / (img.cols + img.rows - 2));
            img.at<cv::Vec3b>(y, x) = cv::Vec3b(b, g, r);
        }
    }
    cv::rectangle(img, cv::Rect(40, 40, 120, 120), cv::Scalar(255, 0, 0), cv::FILLED);    // 纯蓝
    cv::rectangle(img, cv::Rect(240, 40, 120, 120), cv::Scalar(0, 255, 0), cv::FILLED);   // 纯绿
    cv::rectangle(img, cv::Rect(440, 40, 120, 120), cv::Scalar(0, 0, 255), cv::FILLED);   // 纯红
    return img;
}

// 方式一：逐像素遍历，三个通道各乘 0.5
// saturate_cast 不能省：直接赋值给 uchar 会溢出回绕，做放大操作时尤其致命
static cv::Mat halve_by_loop(const cv::Mat& src) {
    cv::Mat dst = src.clone();
    for (int y = 0; y < dst.rows; ++y) {
        for (int x = 0; x < dst.cols; ++x) {
            cv::Vec3b& px = dst.at<cv::Vec3b>(y, x);  // 顺序是 (row, col)，别写成 (x, y)
            for (int c = 0; c < 3; ++c) {
                px[c] = cv::saturate_cast<uchar>(px[c] * 0.5f);
            }
        }
    }
    return dst;
}

// 方式二：分离通道 → 每通道按比例缩放 → 合并
// convertScaleAbs 内部已经做饱和处理，等价于逐个 saturate_cast
static cv::Mat halve_by_split(const cv::Mat& src) {
    std::vector<cv::Mat> channels;
    cv::split(src, channels);
    for (auto& ch : channels) {
        // convertScaleAbs 是自由函数（作用在 Mat 上也能用，但没有同名成员函数）
        cv::convertScaleAbs(ch, ch, 0.5);
    }
    cv::Mat dst;
    cv::merge(channels, dst);
    return dst;
}

// 把 B / G / R 三个分量各自存成灰度图，方便肉眼对比
static void save_channel_maps(const cv::Mat& src, const fs::path& out_dir) {
    std::vector<cv::Mat> channels;
    cv::split(src, channels);
    cv::imwrite((out_dir / "00_channel_B.png").string(), channels[0]);
    cv::imwrite((out_dir / "00_channel_G.png").string(), channels[1]);
    cv::imwrite((out_dir / "00_channel_R.png").string(), channels[2]);
}

int main(int argc, char** argv) {
    // 加 nogui 参数可跳过弹窗，方便批量跑或远程验证
    bool show_gui = true;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "nogui") show_gui = false;
    }

    fs::path root = find_task_root();

    // 用 std::filesystem 枚举，不用 cv::glob
    // cv::glob 在中文父目录下会匹配失败（路径编码问题），这是实测踩到的坑
    std::vector<fs::path> files;
    const std::string img_dir = (root / "images").string();
    if (fs::is_directory(img_dir)) {
        for (const auto& entry : fs::directory_iterator(img_dir)) {
            if (!entry.is_regular_file()) continue;
            std::string ext = entry.path().extension().string();
            for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" ||
                ext == ".bmp" || ext == ".tif" || ext == ".tiff") {
                files.push_back(entry.path());
            }
        }
        std::sort(files.begin(), files.end());
    }

    cv::Mat src;
    if (files.empty()) {
        std::cout << "[提示] " << (root / "images").string()
                  << " 里没有图片，改用程序生成的合成测试图。\n";
        src = make_test_image();
    } else {
        src = cv::imread(files[0].string(), cv::IMREAD_COLOR);
        std::cout << "读入：" << files[0].string() << "\n";
    }
    if (src.empty()) {
        std::cerr << "[错误] 读入失败，检查文件是否损坏\n";
        return 1;
    }
    if (src.channels() != 3) {
        std::cerr << "[错误] 需要三通道彩色图，当前 channels = " << src.channels() << "\n";
        return 1;
    }
    std::cout << "尺寸：" << src.cols << " x " << src.rows
              << "，通道：" << src.channels()
              << "，类型 CV_8UC3，总像素 " << src.total() << "\n";

    // ---- 方式一 ----
    const auto t1 = std::chrono::high_resolution_clock::now();
    cv::Mat dst_loop = halve_by_loop(src);
    const auto t2 = std::chrono::high_resolution_clock::now();

    // ---- 方式二 ----
    cv::Mat dst_split = halve_by_split(src);
    const auto t3 = std::chrono::high_resolution_clock::now();

    auto ms = [](std::chrono::high_resolution_clock::time_point a,
                 std::chrono::high_resolution_clock::time_point b) {
        return std::chrono::duration<double, std::milli>(b - a).count();
    };
    std::cout << "逐像素遍历耗时：" << ms(t1, t2) << " ms\n";
    std::cout << "split/merge 耗时：" << ms(t2, t3) << " ms\n";

    // ---- 一致性校验：两种写法必须逐像素相同 ----
    cv::Mat diff;
    cv::absdiff(dst_loop, dst_split, diff);
    double max_diff = 0.0;
    cv::minMaxLoc(diff.reshape(1), nullptr, &max_diff);
    const int diff_pixels = cv::countNonZero(diff.reshape(1));

    std::cout << "两法差异像素数：" << diff_pixels << "，最大差值：" << static_cast<int>(max_diff) << "\n";
    if (diff_pixels == 0) {
        std::cout << "[校验通过] 两种实现逐像素完全一致\n";
    } else {
        std::cout << "[警告] 两法存在差异，检查 saturate_cast 是否漏用\n";
    }

    // ---- 存结果 ----
    cv::imwrite((root / "results" / "00_original.png").string(), src);
    cv::imwrite((root / "results" / "00_halved_loop.png").string(), dst_loop);
    cv::imwrite((root / "results" / "00_halved_split.png").string(), dst_split);
    save_channel_maps(src, root / "results");
    std::cout << "结果已保存到 " << (root / "results").string() << "\n";

    // 画面上看：原图 → 减半 → 单通道
    if (show_gui) {
        cv::imshow("1 original", src);
        cv::imshow("2 halved (0.5x BGR)", dst_loop);
        cv::Mat blue = cv::imread((root / "results" / "00_channel_B.png").string(), cv::IMREAD_GRAYSCALE);
        if (!blue.empty()) cv::imshow("3 blue channel", blue);
        std::cout << "按任意键关闭窗口...\n";
        cv::waitKey(0);
        cv::destroyAllWindows();
    } else {
        std::cout << "（nogui 模式，不弹窗）\n";
    }

    return 0;
}
