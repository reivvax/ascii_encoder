#include <iostream>
#include <opencv2/opencv.hpp>
#include <opencv2/freetype.hpp>
#include <unistd.h>
#include <numeric>


int main() {
    // cv::Mat img = cv::imread("../resources/bierstadt.png");
    // if (img.empty()) {
    //     std::cerr << "Error: Could not load image." << std::endl;
    //     return -1;
    // }

    // float pixelization_factor = 0.1f;
    // int width = img.cols, height = img.rows;
    // int w = static_cast<int>(width * pixelization_factor);
    // int h = static_cast<int>(height * pixelization_factor);

    // cv::Mat small;
    // cv::resize(img, small, cv::Size(w, h), 0, 0, cv::INTER_LINEAR);

    // // cv::Mat pixelated;
    // // cv::resize(small, pixelated, cv::Size(width, height), 0, 0, cv::INTER_NEAREST);

    // cv::imshow("Original Image", img);
    // cv::waitKey(0);

    auto ft2 = cv::freetype::createFreeType2();
    ft2->loadFontData("../fonts/CascadiaMono-Regular.ttf", 0);
    double fontScale = 1.0;
    int thickness = -1;
    int start_char = 32;
    int end_char = 126;
    std::vector<char> characters(end_char - start_char + 1);
    std::iota(characters.begin(), characters.end(), start_char);
    std::vector<std::pair<float, char>> ink_ratios;

    for (char character : characters) {
        int imgSize = 128;
        cv::Mat img(imgSize, imgSize, CV_8UC3, cv::Scalar(255, 255, 255));

        int baseline = 0;
        int fontHeight = 64;
        cv::Scalar color(0, 0, 0);
        cv::Point org(20, 90);

        ft2->putText(img, std::string(1, character), org, fontHeight, color, thickness, cv::LINE_AA, true);

        // convert img to 1channel grayspace
        cv::cvtColor(img, img, cv::COLOR_BGR2GRAY);
        cv::imshow("Character: " + std::string(1, character), img);
        cv::Mat mask;
        cv::threshold(img, mask, 128, 255, cv::THRESH_BINARY_INV);

        int ink_pixels = cv::countNonZero(mask);
        int total_pixels = mask.rows * mask.cols;
        float ink_ratio = static_cast<float>(ink_pixels) / total_pixels;
        ink_ratios.push_back({ink_ratio, character});
    }
    std::sort(ink_ratios.begin(), ink_ratios.end());
    for (const auto& pair : ink_ratios) {
        std::cout << "Character: " << pair.second << " | Ink ratio = " << pair.first << std::endl;
    }
    // usleep(10000000);
    cv::waitKey(0);
    cv::destroyAllWindows();
    

    return 0;

}
