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
    cv::Mat frame_mat;
    uint32_t rows_count;
    uint32_t cols_count;
    uint32_t font_size = 20;
    uint32_t char_height;
    uint32_t char_width;
    std::unordered_map<char, cv::Mat> glyphs;
    cv::Ptr<cv::freetype::FreeType2> ft = cv::freetype::createFreeType2();
    std::string width_char = " "; // widest char in cv for mono fonts
    std::string ascii_chars_ordered = std::string(ASCII_BY_INK.begin(), ASCII_BY_INK.end());

    void update_renderer_params() {
        int baseline = 0;
        cv::Size size = ft->getTextSize(ascii_chars_ordered, font_size, -1, &baseline);
        char_height = size.height + baseline;
        char_width = ft->getTextSize(width_char, font_size, -1, 0).width;  // from different string
        rows_count = mat_size.height / char_height;
        cols_count = mat_size.width / char_width;

        for (char c : ascii_chars_ordered) {
            cv::Mat glyph(char_height, char_width, CV_8UC3, cv::Scalar(0, 0, 0));
            ft->putText(
                glyph,
                std::string(1, c),
                cv::Point(0, size.height),
                font_size,
                cv::Scalar(255, 255, 255),
                cv::FILLED,
                cv::LINE_AA, true
            );

            glyph.convertTo(glyph, CV_32FC3, 1.0 / 255.0);
            glyphs[c] = glyph;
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

        frame_mat = cv::Mat(mat_size.height, mat_size.width, CV_32FC3, cv::Scalar(0, 0, 0));

        ft->loadFontData(font_path, 0);
        update_renderer_params();
    }

    std::vector<std::vector<int>> floyd_steinberg_dither(cv::Mat& gray, int levels_count) {
        int h = gray.rows;
        int w = gray.cols;
        
        // for error accumulation
        cv::Mat fgray;
        gray.convertTo(fgray, CV_32F); // gray mat is small, not expensive

        std::vector<std::vector<int>> res_levels(h, std::vector<int>(w));

        float scale = (levels_count - 1) / 255.0;

        for (int row = 0; row < h; row++) {
            for (int col = 0; col < w; col++) {
                float old_val = fgray.at<float>(row, col);
                int idx = int(old_val * scale + 0.5f);
                idx = std::max(0, std::min(idx, levels_count - 1)); // clamp
                res_levels[row][col] = idx;
    
                float new_val = idx / scale;
                float err = old_val - new_val;

                if (col + 1 < w)
                    fgray.at<float>(row, col + 1) += err * 7.0f / 16.0f;
                if (row + 1 < h) {
                    if (col > 0)
                        fgray.at<float>(row + 1, col - 1) += err * 3.0f / 16.0f;
                    fgray.at<float>(row + 1, col) += err * 5.0f / 16.0f;
                    if (col + 1 < w) 
                        fgray.at<float>(row + 1, col + 1) += err * 1.0f / 16.0f;
                }
            }
        }
        return res_levels;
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

        std::vector<std::vector<int>> levels = floyd_steinberg_dither(gray_small, ascii_chars_ordered.size());

        frame_mat.setTo(0);
        cv::Mat colored_glyph;
        for (int row = 0; row < rows_count; row++) {
            for (int col = 0; col < cols_count; col++) {
                cv::Vec3b entry = small.at<cv::Vec3b>(row, col);
                cv::Scalar color(entry[0], entry[1], entry[2]);
                color = color / 255.0;

                // uint8_t brightness = gray_small.at<uint8_t>(row, col);
                // int idx = brightness * (chars_count - 1) / 255;
                int idx = levels[row][col];
                char c = ascii_chars_ordered[idx];

                cv::Rect roi(static_cast<double>(col) / cols_count * mat_size.width, row * char_height, char_width, char_height); // top left corner
                cv::Mat destROI = frame_mat(roi);
                cv::multiply(glyphs[c], color, destROI);
            }
        }
        cv::imshow(window_name, frame_mat);
        cv::imshow("gray small", gray_small);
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
