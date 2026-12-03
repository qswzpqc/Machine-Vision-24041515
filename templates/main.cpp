// 通用占位程序 —— 写成各题的实际实现时，只改 TODO 那一段即可
// 约定：原图放 images/，结果存 results/，代码里一律用相对路径
#include <opencv2/opencv.hpp>

#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// VS/CMake 生成的多配置工程，exe 的工作目录可能是 build/Release，
// 这里向上找几级，保证双击 exe 或在 VS 里调试都能读到 images/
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

int main() {
    fs::path root = find_task_root();

    // 自动收集 images/ 下的所有图片
    // 注意：不要用 cv::glob —— 在中文父目录下它会匹配失败（实测踩过），
    // 用 std::filesystem 枚举才可靠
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
    if (files.empty()) {
        std::cerr << "[错误] " << (root / "images").string() << " 里没有图片\n";
        return 1;
    }

    cv::Mat src = cv::imread(files[0].string(), cv::IMREAD_COLOR);
    if (src.empty()) {
        std::cerr << "[错误] 读入失败：" << files[0].string() << "\n";
        return 1;
    }
    std::cout << "读入：" << files[0].string() << "  " << src.cols << " x " << src.rows << "\n";

    // ==================== TODO：换成各题的实际算法 ====================
    cv::Mat gray;
    cv::cvtColor(src, gray, cv::COLOR_BGR2GRAY);
    // ===============================================================

    cv::imwrite((root / "results" / "01_gray.png").string(), gray);
    std::cout << "结果已保存到 results/01_gray.png\n";
    return 0;
}
