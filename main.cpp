#include <iostream>
#include <unistd.h>
#include <numeric>
#include <sys/ioctl.h>
#include <chrono>
#include <opencv2/opencv.hpp>
#include <opencv2/freetype.hpp>
#include "cxxopts.hpp"

#include "glyph_table.hpp"

static std::string font_path = "../fonts/CascadiaMono-Regular.ttf";
static std::string window_name = "ASCII video";

static uint32_t MAX_WIDTH = 1920;
static uint32_t MAX_HEIGHT = 1080;
static uint32_t MAX_FONT_SIZE = 100;
static uint32_t MIN_FONT_SIZE = 12;


class Renderer {
    cv::Size mat_size;
    uint32_t rows_count;
    uint32_t cols_count;
    uint32_t font_size = 20;
    uint32_t char_height;
    uint32_t char_width;
    // cv::Mat glyph;
    std::unordered_map<char, cv::Mat> glyphs;
    cv::Ptr<cv::freetype::FreeType2> ft = cv::freetype::createFreeType2();
    std::string width_char = " "; // widest char in cv for mono fonts
    std::string ascii_chars_ordered = std::string(ASCII_BY_INK.begin(), ASCII_BY_INK.end());

    void update_renderer_params() {
        // uint32_t target_actual_height = mat_size.height / rows_count; // actual size is the result of getTextSize().height
        // std::cout << "target_actual: " <<  target_actual_height << "\n";
        // uint32_t low = 5, high = (2 << 15) - 1; // interval for font_size [ )
        // cv::Size size;
        // int baseline = 0;
        // uint32_t mid;
        // while (low < high) {
        //     mid = (low + high) / 2;
        //     size = ft->getTextSize(ascii_chars_ordered, mid, -1, &baseline);
        //     uint32_t current_height = size.height + baseline;
        //     if (current_height > target_actual_height) {
        //         high = mid;
        //     } else if (current_height < target_actual_height) {
        //         low = mid + 1;
        //     } else {
        //         font_size = mid;
        //         break;
        //     }
        // }
        // font_size = low - 1;
        // size = ft->getTextSize(ascii_chars_ordered, font_size, -1, &baseline);
        std::cout << "==================\nfont_size=" << font_size << "\n";
        int baseline = 0;
        cv::Size size = ft->getTextSize(ascii_chars_ordered, font_size, -1, &baseline);
        char_height = size.height + baseline;
        char_width = ft->getTextSize(width_char, font_size, -1, 0).width;  // from different string
        rows_count = mat_size.height / char_height;
        cols_count = mat_size.width / char_width;
        std::cout << "char dims " << char_height << " " << char_width << "\n";
        std::cout << "rows and cols " << rows_count << " " << cols_count << "\n";

        for (char c : ascii_chars_ordered) {
            glyphs[c] = cv::Mat(char_height, char_width, CV_8UC3, cv::Scalar(0, 0, 0));
            ft->putText(
                glyphs[c],
                std::string(1, c),
                cv::Point(0, size.height),
                font_size,
                cv::Scalar(255, 255, 255),
                cv::FILLED,
                cv::LINE_AA, true
            );

        }
    }

    void init(cv::Size video_resolution) {
        double hw_ratio = static_cast<double>(video_resolution.height) / video_resolution.width;
        if (MAX_WIDTH * hw_ratio > MAX_HEIGHT) {
            mat_size.height = MAX_HEIGHT;
            mat_size.width = MAX_HEIGHT / hw_ratio;
        } else {
            mat_size.width = MAX_WIDTH;
            mat_size.height = MAX_WIDTH * hw_ratio;
        }

        ft->loadFontData(font_path, 0);
        update_renderer_params();
    }

public:
    Renderer() = default;

    Renderer(cv::Size video_resolution) {        
        init(video_resolution);
    }

    void set_font_size(uint32_t new_font_size) {
        if (new_font_size == font_size)
            return;
        font_size = new_font_size;
        std::cout << "new font_size: " << font_size << "\n";
        update_renderer_params();
    }

    void increase_font_size() {
        set_font_size(std::min(font_size + 1, MAX_FONT_SIZE));
    }

    void decrease_font_size() {
        set_font_size(std::max(font_size - 1, MIN_FONT_SIZE));
    }

    void render(cv::Mat &img_bgr) {
        cv::Mat small;
        cv::resize(img_bgr, small, cv::Size(cols_count, rows_count), 0, 0, rows_count < img_bgr.rows ? cv::INTER_AREA : cv::INTER_LINEAR);
        cv::Mat gray_small;
        cv::cvtColor(small, gray_small, cv::COLOR_BGR2GRAY);

        cv::Mat img(mat_size.height, mat_size.width, CV_8UC3, cv::Scalar(0, 0, 0));
        // std::cout << "mat dims: " << mat_size.height << "x" << mat_size.width << "\n";
        // std::cout << "max rect: " << rows_count * char_height << "x" << static_cast<double>(cols_count - 1) / cols_count * mat_size.width + char_width << "\n";
        
        int chars_count = ascii_chars_ordered.size();
        for (int row = 0; row < rows_count; row++) {
            for (int col = 0; col < cols_count; col++) {
                cv::Vec3b entry = small.at<cv::Vec3b>(row, col);
                int b = entry[0], g = entry[1], r = entry[2];
                cv::Scalar color(b, g, r);

                uint8_t brightness = gray_small.at<uint8_t>(row, col);
                int idx = brightness * (chars_count - 1) / 255;
                char c = ascii_chars_ordered[idx];

                cv::Rect roi(static_cast<double>(col) / cols_count * mat_size.width, row * char_height, char_width, char_height); // top left corner
                cv::Mat destROI = img(roi);
                cv::Mat colored;
                glyphs[c].convertTo(colored, CV_32FC3, 1.0 / 255.0);
                cv::multiply(colored, cv::Scalar(color[0]/255.0, color[1]/255.0, color[2]/255.0), colored);

                colored.convertTo(colored, CV_8UC3, 255.0);
                colored.copyTo(destROI);
            }
        }
        cv::imshow(window_name, img);
    }
};


class AsciiEncoder {
private:
    std::string file_path;
    cv::VideoCapture cap;
    Renderer renderer;
public:
    AsciiEncoder(const std::string& file_path) : file_path(file_path), cap(file_path) {
        if (!cap.isOpened())
            throw std::runtime_error("Could not open video");
        
        int width = static_cast<int>(cap.get(cv::CAP_PROP_FRAME_WIDTH));
        int height = static_cast<int>(cap.get(cv::CAP_PROP_FRAME_HEIGHT));
        renderer = Renderer(cv::Size(width, height));
    }

    int run() {
        double fps = cap.get(cv::CAP_PROP_FPS);
        int delay_ms = (fps > 0) ? static_cast<int>(1000.0 / fps) : 33;
        cv::Mat frame;
        auto start = std::chrono::high_resolution_clock::now();
        while (true) {
            cap >> frame;
            if (frame.empty()) 
                break;

            renderer.render(frame);
            auto elapsed = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::high_resolution_clock::now() - start).count());
            int wait_time = std::max(1, delay_ms - elapsed);
            auto key = cv::waitKey(wait_time);

            start = std::chrono::high_resolution_clock::now();
            bool br = false;
            switch (key) {
                case '+':
                    renderer.increase_font_size();
                    break;
                case '-':
                    renderer.decrease_font_size();
                    break;
                case 27:
                    br = true;
                    break;
            }
            if (br)
                break;
        }
        cv::destroyWindow(window_name);
        return 0;
    }
};


void test() {
    using namespace cv;
    // cv::Mat img(200, 200, CV_8UC3, cv::Scalar(0, 0, 0));

    cv::Ptr<cv::freetype::FreeType2> ft2;
    ft2 = cv::freetype::createFreeType2();

    // Load your TTF font
    ft2->loadFontData("../fonts/CascadiaMono-Regular.ttf", 0);

    // Draw text
    // std::string text = "p";
    // int fontHeight = 37;  // in pixels
    // cv::Scalar color(255, 255, 255); // BGR
    // int base_line = 0;
    // auto textSize = ft2->getTextSize(text, fontHeight, -1, &base_line);
    // std::cout << "Text width: " << textSize.width << std::endl;
    // std::cout << "Text height: " << textSize.height << std::endl;
    // std::cout << "baseline: " << base_line << "\n";

    // ft2->putText(img, text, cv::Point(0,0), fontHeight, color, cv::FILLED, cv::LINE_AA, true);
    // cv::imshow("ex", img);
    // cv::waitKey(0);

    String text = std::string(ASCII_BY_INK.begin(), ASCII_BY_INK.end());
    int fontHeight = 60;
    int thickness = -1;
    int linestyle = 8;
    Mat img(1000, 4000, CV_8UC3, Scalar::all(0));
    int baseline=0;
    Size textSize = ft2->getTextSize(text,
                                    fontHeight,
                                    thickness,
                                    &baseline);
    std::cout << baseline << "\n";
    // center the text
    Point textOrg((img.cols - textSize.width) / 2,
                (img.rows + textSize.height) / 2);
    // draw the box
    rectangle(img, textOrg + Point(0, baseline),
            textOrg + Point(textSize.width, -textSize.height),
            Scalar(0,255,0),1,8);
    // ... and the baseline first
    line(img, textOrg + Point(0, 0),
        textOrg + Point(textSize.width, 0),
        Scalar(0, 0, 255),1,8);
    // then put the text itself


    ft2->putText(img, text, textOrg, fontHeight,
                Scalar::all(255), thickness, linestyle, true);


    cv::imshow("test", img);
    cv::waitKey(0);

}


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
