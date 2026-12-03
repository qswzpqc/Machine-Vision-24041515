// 07 · 倾斜照片旋转摆正
// 思路：分离"彩色照片区"与白纸 → 最大轮廓 → 四角点 → 透视变换 → 输出 628x628
// 目标：628 x 628 的摆正照片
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

// 四角点排序：0=左上 1=右上 2=右下 3=左下（经典 sum/diff 判据）
static std::vector<cv::Point2f> order_corners(const std::vector<cv::Point2f>& in) {
    std::vector<cv::Point2f> pts = in;
    std::vector<cv::Point2f> out(4);
    auto sum_cmp = [](const cv::Point2f& a, const cv::Point2f& b) { return a.x + a.y < b.x + b.y; };
    auto diff_cmp = [](const cv::Point2f& a, const cv::Point2f& b) { return a.x - a.y < b.x - b.y; };
    std::sort(pts.begin(), pts.end(), sum_cmp);
    out[0] = pts.front();   // 最小 x+y → 左上
    out[2] = pts.back();    // 最大 x+y → 右下
    std::sort(pts.begin(), pts.end(), diff_cmp);
    out[3] = pts.front();   // 最小 x-y → 左下
    out[1] = pts.back();    // 最大 x-y → 右上
    return out;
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

    // 1 灰度 + 轻微模糊
    cv::Mat gray;
    cv::cvtColor(src, gray, cv::COLOR_BGR2GRAY);
    cv::GaussianBlur(gray, gray, cv::Size(5, 5), 0);

    // 2 用饱和度分割：白纸几乎无彩（S≈0），照片是彩色的（S 高）
    // 比按灰度阈值可靠得多 —— 灰度阈值在这张图上会把整幅都判成前景
    cv::Mat hsv, s_ch;
    cv::cvtColor(src, hsv, cv::COLOR_BGR2HSV);
    std::vector<cv::Mat> hsv_ch;
    cv::split(hsv, hsv_ch);
    s_ch = hsv_ch[1];
    cv::Mat bin;
    cv::threshold(s_ch, bin, 40, 255, cv::THRESH_BINARY);

    // 3 填掉照片内部的高光小块，去掉纸面的细碎噪点
    cv::Mat k5 = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(5, 5));
    cv::Mat k15 = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(15, 15));
    cv::morphologyEx(bin, bin, cv::MORPH_CLOSE, k15);
    cv::morphologyEx(bin, bin, cv::MORPH_OPEN, k5);

    // 4 最大轮廓
    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(bin, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
    if (contours.empty()) { std::cerr << "[错误] 没找到照片轮廓\n"; return 1; }
    auto it = std::max_element(contours.begin(), contours.end(),
                               [](const std::vector<cv::Point>& a, const std::vector<cv::Point>& b) {
                                   return cv::contourArea(a) < cv::contourArea(b);
                               });
    std::vector<cv::Point> big = *it;
    std::cout << "照片轮廓面积占比：" << cv::format("%.2f%%", cv::contourArea(big) * 100 / src.total()) << "\n";

    // 5 凸包 + 自适应 epsilon 的多边形逼近，直到逼近成 4 个角
    std::vector<cv::Point> hull;
    cv::convexHull(big, hull);
    const double perim = cv::arcLength(hull, true);

    std::vector<cv::Point> poly;
    double eps_used = 0.0;
    for (double eps = 0.01; eps <= 0.10; eps += 0.01) {
        std::vector<cv::Point> tmp;
        cv::approxPolyDP(hull, tmp, eps * perim, true);
        if (tmp.size() == 4 || tmp.size() == 3) { poly = tmp; eps_used = eps; break; }
        poly = tmp;
        eps_used = eps;
    }
    std::cout << cv::format("逼近结果：%zu 个角点（epsilon=%.0f%% 周长）\n", poly.size(), eps_used * 100);

    std::vector<cv::Point2f> corners;
    if (poly.size() == 4) {
        for (const auto& p : poly) corners.push_back(cv::Point2f(static_cast<float>(p.x), static_cast<float>(p.y)));
    } else {
        // 兜底：用最小外接矩形代替
        cv::RotatedRect rr = cv::minAreaRect(big);
        cv::Point2f pts[4];
        rr.points(pts);
        for (int i = 0; i < 4; ++i) corners.push_back(pts[i]);
        std::cout << "[提示] 非四边形，退回最小外接矩形\n";
    }
    corners = order_corners(corners);

    // 上边倾角，用于报告
    const double tilt = std::atan2(corners[1].y - corners[0].y, corners[1].x - corners[0].x) * 180.0 / CV_PI;
    std::cout << cv::format("上边倾角：%.2f 度\n", tilt);
    std::cout << cv::format("四角点：(%.0f,%.0f) (%.0f,%.0f) (%.0f,%.0f) (%.0f,%.0f)\n",
                            corners[0].x, corners[0].y, corners[1].x, corners[1].y,
                            corners[2].x, corners[2].y, corners[3].x, corners[3].y);

    // 6 透视变换：把四角映射到与目标同尺寸的矩形
    const float W = 628.0f, H = 628.0f;
    std::vector<cv::Point2f> dst = {{0, 0}, {W - 1, 0}, {W - 1, H - 1}, {0, H - 1}};
    cv::Mat Hm = cv::getPerspectiveTransform(corners, dst);
    cv::Mat warped;
    cv::warpPerspective(src, warped, Hm, cv::Size(static_cast<int>(W), static_cast<int>(H)), cv::INTER_CUBIC,
                        cv::BORDER_REPLICATE);

    std::cout << "输出尺寸：" << warped.cols << " x " << warped.rows << "\n";

    cv::imwrite((root / "results" / "07_mask.png").string(), bin);
    cv::imwrite((root / "results" / "07_result.png").string(), warped);

    if (show_gui) {
        cv::imshow("1 mask", bin);
        cv::imshow("2 result", warped);
        cv::waitKey(0);
        cv::destroyAllWindows();
    } else {
        std::cout << "（nogui 模式）\n";
    }
    return 0;
}
