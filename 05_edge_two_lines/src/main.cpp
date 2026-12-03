// 05 · 工件最外侧两条长直线边缘
// 输入是课件截图（练习3），流程：自动定位工件 → 抹掉黄色标注 → Canny → 标准霍夫
//                    → 平行族合并 → 按 rho 取最外侧两条
// 目标：2 条，倾角约 6.3 ~ 6.7 度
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

    // ---------------- 1 自动定位工件 ----------------
    // 工件是中性亮灰（三通道都亮），黄色标注的蓝通道很低，桌面壁纸虽亮但面积巨大且贴边。
    // 用 min(B,G,R) 当亮度，一举把黄线排除在外。
    std::vector<cv::Mat> bgr;
    cv::split(src, bgr);
    cv::Mat min_bgr;
    cv::min(cv::min(bgr[0], bgr[1]), bgr[2], min_bgr);
    cv::Mat bright;
    cv::threshold(min_bgr, bright, 150, 255, cv::THRESH_BINARY);

    cv::Mat k5 = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(5, 5));
    cv::morphologyEx(bright, bright, cv::MORPH_CLOSE, k5);

    // 注意：这里必须用连通域统计，不能用 findContours(RETR_EXTERNAL)。
    // 幻灯片白底会把中间窗口"包"进外轮廓，工件的坐标虽在里面，
    // 但轮廓面积算的是外边界围住的全部像素，工件根本不会被单独分离出来。
    cv::Mat labels, stats, centroids;
    const int n_labels = cv::connectedComponentsWithStats(bright, labels, stats, centroids, 8, CV_32S);
    const double total = static_cast<double>(src.total());
    cv::Rect part_rect;
    bool found = false;
    double best_area = 0;
    std::cout << "--- 亮块诊断（连通域）---\n";
    for (int i = 1; i < n_labels; ++i) {
        const int area = stats.at<int>(i, cv::CC_STAT_AREA);
        if (area < 0.0001 * total) continue;
        cv::Rect br(stats.at<int>(i, cv::CC_STAT_LEFT), stats.at<int>(i, cv::CC_STAT_TOP),
                    stats.at<int>(i, cv::CC_STAT_WIDTH), stats.at<int>(i, cv::CC_STAT_HEIGHT));
        const double aspect = std::max(br.width, br.height) / (double)std::min(br.width, br.height);
        std::cout << cv::format("  #%d bbox=(%d,%d,%dx%d) 面积=%.3f%% 长宽比=%.2f\n",
                                i, br.x, br.y, br.width, br.height, area * 100 / total, aspect);
        if (area < 0.0004 * total || area > 0.05 * total) continue;
        if (br.x + br.width >= src.cols - 2 || br.y + br.height >= src.rows - 2) continue;
        if (aspect < 1.5 || aspect > 8.0) continue;
        if (area > best_area) { best_area = area; part_rect = br; found = true; }
    }
    if (!found) { std::cerr << "[错误] 没找到工件区域\n"; return 1; }
    std::cout << "工件定位：x=" << part_rect.x << " y=" << part_rect.y
              << " w=" << part_rect.width << " h=" << part_rect.height << "\n";

    const int margin = 20;
    cv::Rect roi = (part_rect + cv::Point(-margin, -margin) + cv::Size(2 * margin, 2 * margin)) &
                   cv::Rect(0, 0, src.cols, src.rows);
    cv::Mat work = src(roi).clone();

    // ---------------- 2 抹掉黄色标注 ----------------
    cv::Mat hsv;
    cv::cvtColor(work, hsv, cv::COLOR_BGR2HSV);
    cv::Mat yellow;
    cv::inRange(hsv, cv::Scalar(20, 100, 120), cv::Scalar(38, 255, 255), yellow);
    const int yellow_px = cv::countNonZero(yellow);
    if (yellow_px > 0) {
        cv::dilate(yellow, yellow, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(5, 5)));
        cv::inpaint(work, yellow, work, 3, cv::INPAINT_TELEA);
    }
    std::cout << "黄色标注像素：" << yellow_px << "（已用 Telea 修复）\n";

    // ---------------- 3 Canny + 标准霍夫 ----------------
    cv::Mat gray, edges;
    cv::cvtColor(work, gray, cv::COLOR_BGR2GRAY);
    cv::GaussianBlur(gray, gray, cv::Size(3, 3), 0);
    cv::Canny(gray, edges, 30, 80);

    std::vector<cv::Vec2f> lines;
    cv::HoughLines(edges, lines, 1, CV_PI / 180, 30);
    std::cout << "霍夫原始直线：" << lines.size() << " 条\n";
    for (size_t i = 0; i < lines.size() && i < 20; ++i) {
        // cv::Vec2f 的顺序是 (rho, theta)，theta 单位是弧度
        const double th = lines[i][1] * 180.0 / CV_PI;
        std::cout << cv::format("  线#%d rho=%.1f theta=%.2f° 倾角=%.2f°\n",
                                (int)i, lines[i][0], th, th - 90.0);
    }

    // ---------------- 4 只保留近水平的一族，按 rho 取最外侧两条 ----------------
    struct L { double theta, rho, tilt, dist; };
    std::vector<L> horiz;
    for (const auto& l : lines) {
        const double rho = l[0], theta = l[1];  // 顺序：(rho, theta)
        const double tilt = theta * 180.0 / CV_PI - 90.0;  // theta≈90° 才是水平线
        if (std::abs(tilt) > 20.0) continue;               // 竖线和窗框边都会被丢掉
        // 该直线在 y 方向的代表位置：rho / sin(theta)
        const double dist = rho / std::sin(theta);
        horiz.push_back({theta, rho, tilt, dist});
    }
    std::cout << "近水平候选：" << horiz.size() << " 条\n";
    if (horiz.size() < 2) { std::cerr << "[错误] 近水平直线不足 2 条\n"; return 1; }

    // 4a 主方向：tilt 的中位数（中位数比平均值抗离群）
    std::sort(horiz.begin(), horiz.end(), [](const L& a, const L& b) { return a.tilt < b.tilt; });
    const double tilt_main = horiz[horiz.size() / 2].tilt;

    std::vector<L> fam;
    for (const auto& l : horiz) {
        if (std::abs(l.tilt - tilt_main) <= 2.5) fam.push_back(l);
    }
    std::cout << cv::format("主方向倾角 %.2f°，同族线 %zu 条\n", tilt_main, fam.size());
    if (fam.size() < 2) { std::cerr << "[错误] 同族直线不足 2 条\n"; return 1; }

    // 4b 按 rho 聚类：间隔 6px 以内视为同一条边
    std::sort(fam.begin(), fam.end(), [](const L& a, const L& b) { return a.rho < b.rho; });
    std::vector<std::vector<L>> groups;
    for (const auto& l : fam) {
        if (groups.empty() || l.rho - groups.back().back().rho > 6.0) groups.push_back({l});
        else groups.back().push_back(l);
    }
    std::cout << "rho 聚类：" << groups.size() << " 组\n";
    for (size_t gi = 0; gi < groups.size(); ++gi) {
        double s = 0;
        for (const auto& l : groups[gi]) s += l.rho;
        std::cout << cv::format("  组%zu  rho≈%.1f  线数=%zu\n", gi, s / groups[gi].size(), groups[gi].size());
    }
    if (groups.size() < 2) { std::cerr << "[错误] rho 聚类不足 2 组\n"; return 1; }

    // 4c 首尾两组 = 最外侧两条
    auto avg_line = [](const std::vector<L>& g) {
        double sr = 0, st = 0;
        for (const auto& l : g) { sr += l.rho; st += l.theta; }
        L r{};
        r.rho = sr / static_cast<double>(g.size());
        r.theta = st / static_cast<double>(g.size());
        r.tilt = r.theta * 180.0 / CV_PI - 90.0;
        r.dist = r.rho / std::sin(r.theta);
        return r;
    };
    const L top = avg_line(groups.front());
    const L bottom = avg_line(groups.back());
    std::cout << cv::format("最上边：rho≈%.1f 倾角=%.2f°　最下边：rho≈%.1f 倾角=%.2f°\n",
                            top.rho, top.tilt, bottom.rho, bottom.tilt);

    // ---------------- 5 画线（延伸到 ROI 边界） --------------
    cv::Mat result = work.clone();
    auto draw_line = [&](const L& ln, const cv::Scalar& color) {
        const double a = std::cos(ln.theta), b = std::sin(ln.theta);
        const double x0 = a * ln.rho, y0 = b * ln.rho;
        const double dx = -b * 1000, dy = a * 1000;
        cv::line(result, cv::Point(cvRound(x0 + dx), cvRound(y0 + dy)),
                 cv::Point(cvRound(x0 - dx), cvRound(y0 - dy)), color, 2);
    };
    draw_line(top, cv::Scalar(0, 255, 0));
    draw_line(bottom, cv::Scalar(0, 255, 0));

    const double mean_tilt = (top.tilt + bottom.tilt) / 2.0;
    std::cout << cv::format("检测到 2 条最外侧长边，平均倾角 %.2f 度\n", mean_tilt);

    cv::imwrite((root / "results" / "05_crop.png").string(), work);
    cv::imwrite((root / "results" / "05_canny.png").string(), edges);
    cv::imwrite((root / "results" / "05_lines.png").string(), result);

    if (show_gui) {
        cv::imshow("1 crop", work);
        cv::imshow("2 canny", edges);
        cv::imshow("3 lines", result);
        cv::waitKey(0);
        cv::destroyAllWindows();
    } else {
        std::cout << "（nogui 模式）\n";
    }
    return 0;
}
