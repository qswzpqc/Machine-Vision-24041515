// 02 · 散落回形针自动计数
// 思路：灰度 → Otsu(自动极性) → 形态学 → 连通域 → 面积/长宽比/填充度三重过滤
// 目标：13 个
#include <opencv2/opencv.hpp>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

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

static std::vector<fs::path> list_images(const fs::path& root) {
    std::vector<fs::path> files;
    const std::string dir = (root / "images").string();
    if (!fs::is_directory(dir)) return files;
    for (const auto& e : fs::directory_iterator(dir)) {
        if (!e.is_regular_file()) continue;
        std::string ext = e.path().extension().string();
        for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".tif" || ext == ".tiff")
            files.push_back(e.path());
    }
    std::sort(files.begin(), files.end());
    return files;
}

int main(int argc, char** argv) {
    bool show_gui = true;
    for (int i = 1; i < argc; ++i) if (std::string(argv[i]) == "nogui") show_gui = false;

    fs::path root = find_task_root();
    auto files = list_images(root);
    if (files.empty()) { std::cerr << "[错误] images/ 里没有图片\n"; return 1; }

    cv::Mat src = cv::imread(files[0].string(), cv::IMREAD_COLOR);
    if (src.empty()) { std::cerr << "[错误] 读入失败\n"; return 1; }
    std::cout << "读入：" << files[0].string() << "  " << src.cols << " x " << src.rows << "\n";

    // 1 灰度 + 高斯
    cv::Mat gray;
    cv::cvtColor(src, gray, cv::COLOR_BGR2GRAY);
    cv::GaussianBlur(gray, gray, cv::Size(3, 3), 0);

    // 2 Otsu 自动阈值
    cv::Mat bin;
    const double otsu = cv::threshold(gray, bin, 0, 255, cv::THRESH_BINARY | cv::THRESH_OTSU);

    // 3 自动极性：白底黑物时 Otsu 会把背景判为白，按白色占比决定是否取反
    const double white_ratio = cv::countNonZero(bin) / static_cast<double>(bin.total());
    const bool inverted = white_ratio > 0.5;
    if (inverted) cv::bitwise_not(bin, bin);
    std::cout << "Otsu 阈值：" << static_cast<int>(otsu)
              << "，白色占比：" << cv::format("%.2f", white_ratio * 100) << "%"
              << (inverted ? "（目标比背景暗，已取反）" : "（目标比背景亮）") << "\n";

    // 4 形态学：开运算去噪点，闭运算把细缝连上
    cv::Mat k3 = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(3, 3));
    cv::Mat k7 = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(7, 7));
    cv::morphologyEx(bin, bin, cv::MORPH_OPEN, k3);
    cv::morphologyEx(bin, bin, cv::MORPH_CLOSE, k7);

    // 5 连通域（只要最外层轮廓）
    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(bin, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

    // 6 三重过滤
    const double img_area = static_cast<double>(src.total());
    const double area_min = 0.003 * img_area;
    const double area_max = 0.15 * img_area;
    const double aspect_max = 6.0;
    const double fill_min = 0.25;

    cv::Mat result = src.clone();
    int count = 0;
    int passed_area = 0;
    for (size_t i = 0; i < contours.size(); ++i) {
        const double area = cv::contourArea(contours[i]);
        if (area < area_min || area > area_max) continue;
        ++passed_area;

        cv::RotatedRect rr = cv::minAreaRect(contours[i]);
        const double w = rr.size.width > 0 ? rr.size.width : 1.0;
        const double h = rr.size.height > 0 ? rr.size.height : 1.0;
        const double aspect = std::max(w, h) / std::min(w, h);
        const double fill = area / (w * h);

        std::cout << cv::format("  候选 #%d  面积=%.2f%%  长宽比=%.2f  填充度=%.2f\n", (int)i,
                                area * 100 / img_area, aspect, fill);

        if (aspect > aspect_max) continue;
        if (fill < fill_min) continue;

        ++count;
        cv::Point2f pts[4];
        rr.points(pts);
        for (int k = 0; k < 4; ++k) cv::line(result, pts[k], pts[(k + 1) % 4], cv::Scalar(0, 255, 0), 2);
        cv::Point2f c = rr.center;
        cv::circle(result, c, 3, cv::Scalar(0, 0, 255), -1);
        cv::putText(result, std::to_string(count), cv::Point((int)c.x - 8, (int)c.y + 6),
                    cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(0, 0, 255), 2);
    }

    std::cout << "面积过滤后候选：" << passed_area << " 个 → 最终计数：" << count << " 个\n";

    cv::imwrite((root / "results" / "02_mask.png").string(), bin);
    cv::imwrite((root / "results" / "02_result.png").string(), result);

    if (show_gui) {
        cv::imshow("1 mask", bin);
        cv::imshow("2 result", result);
        cv::waitKey(0);
        cv::destroyAllWindows();
    } else {
        std::cout << "（nogui 模式）\n";
    }
    return 0;
}
