// 08 · 木纹桌面上的蓝皮书透视摆正
// 思路：HSV 蓝色分割 + B-R 判据 → 最大轮廓 → 凸包 → 四角 → 透视变换 → 输出 960x1280
// 目标：960 x 1280 竖版正立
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

static std::vector<cv::Point2f> order_corners(const std::vector<cv::Point2f>& in) {
    std::vector<cv::Point2f> pts = in;
    std::vector<cv::Point2f> out(4);
    std::sort(pts.begin(), pts.end(), [](const cv::Point2f& a, const cv::Point2f& b) { return a.x + a.y < b.x + b.y; });
    out[0] = pts.front();
    out[2] = pts.back();
    std::sort(pts.begin(), pts.end(), [](const cv::Point2f& a, const cv::Point2f& b) { return a.x - a.y < b.x - b.y; });
    out[3] = pts.front();
    out[1] = pts.back();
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

    // 1 HSV 蓝色区间
    cv::Mat hsv;
    cv::cvtColor(src, hsv, cv::COLOR_BGR2HSV);
    cv::Mat mask_hsv;
    cv::inRange(hsv, cv::Scalar(100, 60, 30), cv::Scalar(130, 255, 255), mask_hsv);

    // 2 B-R 判据：蓝色封面的 B 显著大于 R，木纹桌面接近中性/偏红，用它补 HSV 的漏
    std::vector<cv::Mat> bgr;
    cv::split(src, bgr);
    cv::Mat b_minus_r;
    cv::subtract(bgr[0], bgr[2], b_minus_r);  // 饱和截断在 0
    cv::Mat mask_br;
    cv::threshold(b_minus_r, mask_br, 20, 255, cv::THRESH_BINARY);

    cv::Mat mask;
    cv::bitwise_or(mask_hsv, mask_br, mask);

    // 3 形态学：闭运算把白色文字/图案造成的小洞填平
    cv::Mat k5 = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(5, 5));
    cv::Mat k21 = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(21, 21));
    cv::morphologyEx(mask, mask, cv::MORPH_CLOSE, k21);
    cv::morphologyEx(mask, mask, cv::MORPH_OPEN, k5);

    // 4 最大轮廓 → 凸包
    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(mask, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
    if (contours.empty()) { std::cerr << "[错误] 没找到书本轮廓\n"; return 1; }
    auto it = std::max_element(contours.begin(), contours.end(),
                               [](const std::vector<cv::Point>& a, const std::vector<cv::Point>& b) {
                                   return cv::contourArea(a) < cv::contourArea(b);
                               });
    std::vector<cv::Point> big = *it;
    std::cout << "书本轮廓面积占比：" << cv::format("%.2f%%", cv::contourArea(big) * 100 / src.total()) << "\n";

    std::vector<cv::Point> hull;
    cv::convexHull(big, hull);

    // 5 凸包上做多边形逼近取四角
    std::vector<cv::Point> poly;
    cv::approxPolyDP(hull, poly, 0.03 * cv::arcLength(hull, true), true);
    std::cout << "逼近结果：" << poly.size() << " 个角点\n";

    std::vector<cv::Point2f> corners;
    if (poly.size() == 4) {
        for (const auto& p : poly) corners.push_back(cv::Point2f(static_cast<float>(p.x), static_cast<float>(p.y)));
    } else {
        cv::RotatedRect rr = cv::minAreaRect(big);
        cv::Point2f pts[4];
        rr.points(pts);
        for (int i = 0; i < 4; ++i) corners.push_back(pts[i]);
        std::cout << "[提示] 非四边形，退回最小外接矩形\n";
    }
    corners = order_corners(corners);

    // 上边（左上→右上）相对水平方向的倾角，就是书的旋转角
    const double tilt = std::atan2(corners[1].y - corners[0].y, corners[1].x - corners[0].x) * 180.0 / CV_PI;
    std::cout << cv::format("上边倾角：%.2f 度\n", tilt);

    // 6 透视变换到 960x1280
    const float W = 960.0f, H = 1280.0f;
    std::vector<cv::Point2f> dst = {{0, 0}, {W - 1, 0}, {W - 1, H - 1}, {0, H - 1}};
    cv::Mat Hm = cv::getPerspectiveTransform(corners, dst);
    cv::Mat warped;
    cv::warpPerspective(src, warped, Hm, cv::Size(static_cast<int>(W), static_cast<int>(H)), cv::INTER_CUBIC,
                        cv::BORDER_REPLICATE);

    std::cout << "输出尺寸：" << warped.cols << " x " << warped.rows << "\n";

    cv::imwrite((root / "results" / "08_mask.png").string(), mask);
    cv::imwrite((root / "results" / "08_result.png").string(), warped);

    if (show_gui) {
        cv::imshow("1 mask", mask);
        cv::imshow("2 result", warped);
        cv::waitKey(0);
        cv::destroyAllWindows();
    } else {
        std::cout << "（nogui 模式）\n";
    }
    return 0;
}
