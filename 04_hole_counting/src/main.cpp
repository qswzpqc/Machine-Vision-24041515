// 04 · 零件上的完整圆孔计数
// 本题核心不是"检测"而是"资格判断"：面积上限 + 圆度 + 填充度 + 完整性(不贴图像边界)
// 目标：4 个（顶部有一枚被画面上边界截断，必须剔除；左侧阴影区与右侧中心大孔也不能计入）
#include <opencv2/opencv.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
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

    cv::Mat gray;
    cv::cvtColor(src, gray, cv::COLOR_BGR2GRAY);
    cv::GaussianBlur(gray, gray, cv::Size(5, 5), 0);

    // 孔比背景暗 → 逆 Otsu，让孔变成白色前景
    cv::Mat bin;
    const double otsu = cv::threshold(gray, bin, 0, 255, cv::THRESH_BINARY_INV | cv::THRESH_OTSU);
    std::cout << "Otsu 阈值：" << static_cast<int>(otsu) << "（逆阈值，暗区为前景）\n";

    cv::Mat k3 = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(3, 3));
    cv::morphologyEx(bin, bin, cv::MORPH_OPEN, k3);
    cv::morphologyEx(bin, bin, cv::MORPH_CLOSE, k3);

    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(bin, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

    const double img_area = static_cast<double>(src.total());
    const double diag_min = 0.0015 * img_area;  // 诊断门槛，只为把大块暗区也打出来
    const double area_min = 0.002 * img_area;
    const double area_max = 0.030 * img_area;
    const double aspect_min = 1.0, aspect_max = 1.6;
    const double circularity_min = 0.70;
    const double fill_min = 0.55;
    const int border_margin = 1;

    cv::Mat result = src.clone();
    int count = 0;
    std::cout << "--- 候选诊断（面积 ≥ 0.15%）---\n";
    for (size_t i = 0; i < contours.size(); ++i) {
        const double area = cv::contourArea(contours[i]);
        if (area < diag_min) continue;

        cv::Rect br = cv::boundingRect(contours[i]);
        const double w = br.width > 0 ? br.width : 1.0;
        const double h = br.height > 0 ? br.height : 1.0;
        const double aspect = std::max(w, h) / std::min(w, h);

        const double perim = cv::arcLength(contours[i], true);
        const double circularity = perim > 0 ? 4.0 * CV_PI * area / (perim * perim) : 0.0;

        cv::RotatedRect rr = cv::minAreaRect(contours[i]);
        const double rw = rr.size.width > 0 ? rr.size.width : 1.0;
        const double rh = rr.size.height > 0 ? rr.size.height : 1.0;
        const double fill = area / (rw * rh);

        const bool complete = br.x > border_margin && br.y > border_margin &&
                              br.x + br.width < src.cols - border_margin &&
                              br.y + br.height < src.rows - border_margin;

        // 逐级判断，记录究竟死在哪一条规则上
        std::string reason = "通过";
        if (area > area_max)          reason = "面积超限(大暗区)";
        else if (area < area_min)     reason = "面积过小(噪点)";
        else if (aspect < aspect_min || aspect > aspect_max) reason = "长宽比不合";
        else if (circularity < circularity_min) reason = "圆度不足";
        else if (fill < fill_min)     reason = "填充度不足";
        else if (!complete)           reason = "贴边(截断)";

        std::cout << cv::format("  #%d 面积=%.2f%% bbox=(%d,%d,%dx%d) 长宽比=%.2f 圆度=%.2f 填充度=%.2f → %s\n",
                                (int)i, area * 100 / img_area, br.x, br.y, br.width, br.height,
                                aspect, circularity, fill, reason.c_str());

        if (reason != "通过") continue;

        ++count;
        cv::Point2f c;
        float r = 0;
        cv::minEnclosingCircle(contours[i], c, r);
        cv::circle(result, c, static_cast<int>(r + 2), cv::Scalar(0, 255, 0), 2);
        cv::circle(result, c, 3, cv::Scalar(0, 0, 255), -1);
        cv::putText(result, std::to_string(count), cv::Point((int)c.x - 8, (int)c.y + 6),
                    cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(0, 0, 255), 2);
    }

    std::cout << "最终计数：" << count << " 个完整圆孔\n";

    cv::imwrite((root / "results" / "04_mask.png").string(), bin);
    cv::imwrite((root / "results" / "04_result.png").string(), result);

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
