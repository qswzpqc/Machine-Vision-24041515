// 06 · 工件上的 5 条结构线
// 输入是课件截图（练习4，上面已画好黄色标答线）
// 流程：自动定位工件 → 抹掉黄色标注 → Canny → 概率霍夫 → 按角度分两族
//        → 水平族按 rho 聚成 4 组（外上/槽上/槽下/外下）→ 垂直族取最右 1 组
// 目标：5 条，且线要贴真实边缘端点（不贯穿整幅图）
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

struct Line {
    double rho, theta;  // theta 弧度
    double tilt;        // 相对水平方向的倾角（度）= theta-90
    std::string label;
};

static Line avg_of(const std::vector<Line>& g) {
    double sr = 0, st = 0;
    for (const auto& l : g) { sr += l.rho; st += l.theta; }
    Line r{};
    r.rho = sr / static_cast<double>(g.size());
    r.theta = st / static_cast<double>(g.size());
    r.tilt = r.theta * 180.0 / CV_PI - 90.0;
    return r;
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

    // ---------- 1 定位工件（中性亮点；黄线蓝通道很低，天然排除）----------
    std::vector<cv::Mat> bgr;
    cv::split(src, bgr);
    cv::Mat min_bgr;
    cv::min(cv::min(bgr[0], bgr[1]), bgr[2], min_bgr);
    cv::Mat bright;
    cv::threshold(min_bgr, bright, 150, 255, cv::THRESH_BINARY);
    cv::morphologyEx(bright, bright, cv::MORPH_CLOSE,
                     cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(5, 5)));

    cv::Mat labels, stats, centroids;
    const int n_labels = cv::connectedComponentsWithStats(bright, labels, stats, centroids, 8, CV_32S);
    const double total = static_cast<double>(src.total());
    cv::Rect part_rect;
    bool found = false;
    double best_area = 0;
    for (int i = 1; i < n_labels; ++i) {
        const int area = stats.at<int>(i, cv::CC_STAT_AREA);
        if (area < 0.0004 * total || area > 0.05 * total) continue;
        cv::Rect br(stats.at<int>(i, cv::CC_STAT_LEFT), stats.at<int>(i, cv::CC_STAT_TOP),
                    stats.at<int>(i, cv::CC_STAT_WIDTH), stats.at<int>(i, cv::CC_STAT_HEIGHT));
        if (br.x + br.width >= src.cols - 2 || br.y + br.height >= src.rows - 2) continue;
        const double aspect = std::max(br.width, br.height) / (double)std::min(br.width, br.height);
        if (aspect < 1.5 || aspect > 8.0) continue;
        if (area > best_area) { best_area = area; part_rect = br; found = true; }
    }
    if (!found) { std::cerr << "[错误] 没找到工件区域\n"; return 1; }
    std::cout << "工件定位：x=" << part_rect.x << " y=" << part_rect.y
              << " w=" << part_rect.width << " h=" << part_rect.height << "\n";

    const int margin = 15;
    cv::Rect roi = (part_rect + cv::Point(-margin, -margin) + cv::Size(2 * margin, 2 * margin)) &
                   cv::Rect(0, 0, src.cols, src.rows);
    cv::Mat work = src(roi).clone();

    // ---------- 2 抹掉黄色标答线 ----------
    cv::Mat hsv, yellow;
    cv::cvtColor(work, hsv, cv::COLOR_BGR2HSV);
    cv::inRange(hsv, cv::Scalar(20, 100, 120), cv::Scalar(38, 255, 255), yellow);
    const int yellow_px = cv::countNonZero(yellow);
    if (yellow_px > 0) {
        cv::dilate(yellow, yellow, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(5, 5)));
        cv::inpaint(work, yellow, work, 3, cv::INPAINT_TELEA);
    }
    std::cout << "黄色标答线像素：" << yellow_px << "（已修复）\n";

    // ---------- 3 Canny + 概率霍夫 ----------
    cv::Mat gray, edges;
    cv::cvtColor(work, gray, cv::COLOR_BGR2GRAY);
    cv::GaussianBlur(gray, gray, cv::Size(3, 3), 0);
    cv::Canny(gray, edges, 30, 80);

    std::vector<cv::Vec4i> segs;
    cv::HoughLinesP(edges, segs, 1, CV_PI / 180, 25, 40, 8);
    std::cout << "概率霍夫线段：" << segs.size() << " 条\n";

    std::vector<Line> all;
    for (const auto& s : segs) {
        const double dx = s[2] - s[0], dy = s[3] - s[1];
        const double len = std::hypot(dx, dy);
        if (len < 25) continue;
        double theta = std::atan2(dy, dx) + CV_PI / 2;  // 法向角
        while (theta < 0) theta += CV_PI;
        while (theta >= CV_PI) theta -= CV_PI;
        const double rho = s[0] * std::cos(theta) + s[1] * std::sin(theta);
        Line l{};
        l.rho = rho;
        l.theta = theta;
        l.tilt = theta * 180.0 / CV_PI - 90.0;
        all.push_back(l);
    }
    std::cout << "有效线段：" << all.size() << " 条\n";

    // ---------- 4 分族 + 聚类 ----------
    std::vector<Line> hz, vt;
    for (const auto& l : all) {
        if (std::abs(l.tilt) <= 25.0) hz.push_back(l);
        else if (std::abs(std::abs(l.tilt) - 90.0) <= 25.0) vt.push_back(l);
    }
    std::cout << "水平族：" << hz.size() << " 条，垂直族：" << vt.size() << " 条\n";

    auto cluster = [](const std::vector<Line>& in, double gap) {
        std::vector<std::vector<Line>> out;
        std::vector<Line> s = in;
        std::sort(s.begin(), s.end(), [](const Line& a, const Line& b) { return a.rho < b.rho; });
        for (const auto& l : s) {
            if (out.empty() || std::abs(l.rho - out.back().back().rho) > gap) out.push_back({l});
            else out.back().push_back(l);
        }
        return out;
    };

    std::vector<Line> result_lines;

    // 4a 水平族 → 4 条
    if (hz.size() >= 4) {
        std::sort(hz.begin(), hz.end(), [](const Line& a, const Line& b) { return a.tilt < b.tilt; });
        const double tilt_main = hz[hz.size() / 2].tilt;
        std::vector<Line> fam;
        for (const auto& l : hz) if (std::abs(l.tilt - tilt_main) <= 3.0) fam.push_back(l);

        auto groups = cluster(fam, 8.0);
        std::cout << "水平族主方向 " << cv::format("%.2f", tilt_main) << "°，rho 聚类：" << groups.size() << " 组\n";
        for (size_t gi = 0; gi < groups.size(); ++gi) {
            std::cout << cv::format("  组%zu rho≈%.1f 线数=%zu\n", gi, avg_of(groups[gi]).rho, groups[gi].size());
        }

        if (groups.size() >= 4) {
            Line outer_top = avg_of(groups.front());
            Line outer_bottom = avg_of(groups.back());
            outer_top.label = "L1_top";
            outer_bottom.label = "L5_bottom";
            result_lines.push_back(outer_top);

            std::vector<std::vector<Line>> mid(groups.begin() + 1, groups.end() - 1);
            std::sort(mid.begin(), mid.end(),
                      [](const std::vector<Line>& a, const std::vector<Line>& b) { return a.size() > b.size(); });
            if (mid.size() >= 2) {
                Line slot_a = avg_of(mid[0]);
                Line slot_b = avg_of(mid[1]);
                slot_a.label = "L2_slotTop";
                slot_b.label = "L4_slotBottom";
                result_lines.push_back(slot_a);
                result_lines.push_back(slot_b);
            }
            result_lines.push_back(outer_bottom);
        }
    }

    // 4b 垂直族 → 1 条（最右）
    if (vt.size() >= 1) {
        std::sort(vt.begin(), vt.end(), [](const Line& a, const Line& b) { return a.tilt < b.tilt; });
        const double tilt_v = vt[vt.size() / 2].tilt;
        std::vector<Line> fam;
        for (const auto& l : vt) if (std::abs(l.tilt - tilt_v) <= 4.0) fam.push_back(l);
        auto groups = cluster(fam, 8.0);
        if (!groups.empty()) {
            double best_rho = -1e9;
            size_t best_i = 0;
            for (size_t i = 0; i < groups.size(); ++i) {
                const double r = avg_of(groups[i]).rho;
                if (r > best_rho) { best_rho = r; best_i = i; }
            }
            Line right = avg_of(groups[best_i]);
            right.label = "L3_right";
            result_lines.push_back(right);
            std::cout << cv::format("垂直族 rho 聚类 %zu 组，取最右 rho≈%.1f 倾角=%.2f°\n",
                                    groups.size(), right.rho, right.tilt);
        }
    }

    std::cout << "共检测到 " << result_lines.size() << " 条结构线\n";

    // ---------- 5 画线：只在工件范围内截取 ----------
    cv::Rect part_in_roi(part_rect.x - roi.x, part_rect.y - roi.y, part_rect.width, part_rect.height);
    cv::Mat result = work.clone();
    int idx = 0;
    const cv::Scalar colors[5] = {
        cv::Scalar(0, 255, 0), cv::Scalar(0, 200, 255), cv::Scalar(255, 128, 0),
        cv::Scalar(0, 200, 255), cv::Scalar(0, 255, 0)};
    for (const auto& l : result_lines) {
        const double c = std::cos(l.theta), s = std::sin(l.theta);
        const bool horizontal = std::abs(l.tilt) <= 45.0;
        double x1, y1, x2, y2;
        if (horizontal) {
            x1 = part_in_roi.x - 2;
            x2 = part_in_roi.x + part_in_roi.width + 2;
            y1 = (l.rho - x1 * c) / s;
            y2 = (l.rho - x2 * c) / s;
        } else {
            y1 = part_in_roi.y - 2;
            y2 = part_in_roi.y + part_in_roi.height + 2;
            x1 = (l.rho - y1 * s) / c;
            x2 = (l.rho - y2 * s) / c;
        }
        cv::line(result, cv::Point(cvRound(x1), cvRound(y1)), cv::Point(cvRound(x2), cvRound(y2)),
                 colors[idx % 5], 2);
        cv::putText(result, l.label, cv::Point(cvRound((x1 + x2) / 2) - 22, cvRound((y1 + y2) / 2) - 8),
                    cv::FONT_HERSHEY_SIMPLEX, 0.45, cv::Scalar(0, 0, 255), 1);
        std::cout << cv::format("  %-14s 倾角=%.2f 端点=(%.0f,%.0f)-(%.0f,%.0f)\n",
                                l.label.c_str(), l.tilt, x1, y1, x2, y2);
        ++idx;
    }

    cv::imwrite((root / "results" / "06_clean.png").string(), work);
    cv::imwrite((root / "results" / "06_edges.png").string(), edges);
    cv::imwrite((root / "results" / "06_lines.png").string(), result);
    cv::Mat zoom;
    cv::resize(result, zoom, cv::Size(), 4.0, 4.0, cv::INTER_NEAREST);
    cv::imwrite((root / "results" / "06_lines_zoom.png").string(), zoom);

    if (show_gui) {
        cv::imshow("1 clean", work);
        cv::imshow("2 edges", edges);
        cv::imshow("3 lines", result);
        cv::waitKey(0);
        cv::destroyAllWindows();
    } else {
        std::cout << "（nogui 模式）\n";
    }
    return 0;
}
