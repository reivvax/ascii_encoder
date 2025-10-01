#include <iostream>
#include <unistd.h>
#include <numeric>
#include <sys/ioctl.h>
#include <sstream>

#include <opencv2/opencv.hpp>
#include "cxxopts.hpp"

#include "utils.hpp"
#include "glyph_table.hpp"

void printMatToTerminal(const cv::Mat &img_bgr, const char output_char, bool clear_first = true) {
    int cols, rows;
    if (!get_terminal_size(cols, rows))
        throw std::runtime_error("Could not get terminal size");

    cv::Mat img_rgb;
    cv::cvtColor(img_bgr, img_rgb, cv::COLOR_BGR2RGB);

    cv::Mat small;
    cv::resize(img_rgb, small, cv::Size(cols, rows), 0, 0, rows < img_rgb.rows ? cv::INTER_AREA : cv::INTER_LINEAR);
    std::stringstream ss;

    for (int tr = 0; tr < rows; ++tr) {
        for (int tc = 0; tc < cols; ++tc) {

            cv::Vec3b entry = small.at<cv::Vec3b>(tr, tc);
            int r = entry[0], g = entry[1], b = entry[2];

            ss << "\033[" << tr + 1 << ";" << tc + 1 << "H" << set_fg_color_rgb(r, g, b) << output_char;
        }
        ss << reset() << "\n";
    }

    if (clear_first) std::cout << clear_screen();
    std::cout << ss.str() << std::flush;
    usleep(33000);
}


class AsciiEncoder {
private:
    std::string file_path;
    float factor = 0.2f;
    cv::VideoCapture cap;
public:
    AsciiEncoder(const std::string& file_path) : file_path(file_path), cap(file_path) {
        if (!cap.isOpened())
            throw std::runtime_error("Could not open video");
    }

    int run() {
        std::cout << hide_cursor();
        cv::Mat frame;
        while (true) {
            cap >> frame;  // read next frame
            if (frame.empty()) 
                break;

            printMatToTerminal(frame, '#', true);
            if (cv::waitKey(30) == 27)
                break;
        }
        std::cout << reset() << show_cursor() << std::flush;
        return 0;
    }

private:
    cv::Mat pixelate(const cv::Mat& img) {
        int width = img.cols, height = img.rows;
        int w = static_cast<int>(width * factor);
        int h = static_cast<int>(height * factor);

        cv::Mat small;
        cv::resize(img, small, cv::Size(w, h), 0, 0, cv::INTER_LINEAR);

        cv::Mat pixelated;
        cv::resize(small, pixelated, cv::Size(width, height), 0, 0, cv::INTER_NEAREST);
        return pixelated;
    }
};


int main(int argc, char** argv) {

    cxxopts::Options options("AsciiEncoder", "MP4 to ASCII converter");
    options.add_options()
        ("f,file", "Input file", cxxopts::value<std::string>());

    auto result = options.parse(argc, argv);
    if (!result.count("file")) {
        std::cerr << "Error: No input file specified." << std::endl;
        return 1;
    }

    AsciiEncoder encoder(result["file"].as<std::string>());
    return encoder.run();
}
