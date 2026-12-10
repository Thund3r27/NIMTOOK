#pragma once
#include <openvino/openvino.hpp>
#include <opencv2/core.hpp>
#include <string>
#include <vector>

struct Detection {
    cv::Rect2d box;   // x, y, w, h we wspolrzednych oryginalnego obrazu
    float conf;
    int cls;
};

struct DetectorConfig {
    std::string model_path;               // plik .xml (OpenVINO IR)
    std::string device = "CPU";           // CPU | GPU | AUTO | ...
    std::string hint = "latency";         // latency | throughput
    int threads = 0;                      // 0 = decyzja OpenVINO
    std::string precision = "auto";       // auto | f32 | bf16 | f16 (precyzja obliczen modelu FP)
    float conf_thr = 0.25f;
    float iou_thr = 0.45f;
    int imgsz = 640;                      // uzywane tylko przy dynamicznym wejsciu modelu
    std::string cache_dir;                // opcjonalny cache kompilacji
};

struct Timings {
    double pre_ms = 0, infer_ms = 0, post_ms = 0;
    double total() const { return pre_ms + infer_ms + post_ms; }
};

// Detektor YOLOv8 / YOLO11 (wyjscie [1, 4+nc, N]) na OpenVINO Runtime.
class YoloDetector {
public:
    explicit YoloDetector(const DetectorConfig& cfg);

    std::vector<Detection> detect(const cv::Mat& bgr, Timings* t = nullptr);

    double load_ms() const { return load_ms_; }
    int input_size() const { return size_; }
    int num_classes() const { return nc_; }

private:
    void preprocess(const cv::Mat& bgr);
    std::vector<Detection> postprocess(const ov::Tensor& out, int img_w, int img_h);

    DetectorConfig cfg_;
    ov::Core core_;                 // musi zyc dluzej niz compiled_
    ov::CompiledModel compiled_;
    ov::InferRequest req_;
    int size_ = 640;
    int nc_ = 0;
    double load_ms_ = 0;

    // bufory uzywane wielokrotnie (brak alokacji w petli)
    cv::Mat canvas_, f32_;
    std::vector<cv::Mat> planes_;   // 3 widoki na kanaly tensora wejsciowego (R,G,B)
    std::vector<float> best_;
    std::vector<int> best_cls_;

    // parametry ostatniego letterboxa
    float scale_ = 1.f;
    int padx_ = 0, pady_ = 0;
};

const char* coco_name(int id);
