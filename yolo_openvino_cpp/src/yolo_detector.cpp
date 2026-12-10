#include "yolo_detector.hpp"

#include <opencv2/dnn.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>

namespace {

using Clock = std::chrono::steady_clock;

double ms_since(Clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

const char* const kCocoNames[80] = {
    "person", "bicycle", "car", "motorcycle", "airplane", "bus", "train", "truck", "boat",
    "traffic light", "fire hydrant", "stop sign", "parking meter", "bench", "bird", "cat",
    "dog", "horse", "sheep", "cow", "elephant", "bear", "zebra", "giraffe", "backpack",
    "umbrella", "handbag", "tie", "suitcase", "frisbee", "skis", "snowboard", "sports ball",
    "kite", "baseball bat", "baseball glove", "skateboard", "surfboard", "tennis racket",
    "bottle", "wine glass", "cup", "fork", "knife", "spoon", "bowl", "banana", "apple",
    "sandwich", "orange", "broccoli", "carrot", "hot dog", "pizza", "donut", "cake", "chair",
    "couch", "potted plant", "bed", "dining table", "toilet", "tv", "laptop", "mouse",
    "remote", "keyboard", "cell phone", "microwave", "oven", "toaster", "sink",
    "refrigerator", "book", "clock", "vase", "scissors", "teddy bear", "hair drier",
    "toothbrush"};

constexpr size_t kMaxDet = 300;

}  // namespace

const char* coco_name(int id) {
    return (id >= 0 && id < 80) ? kCocoNames[id] : "?";
}

YoloDetector::YoloDetector(const DetectorConfig& cfg) : cfg_(cfg) {
    const auto t0 = Clock::now();

    if (!cfg_.cache_dir.empty()) core_.set_property(ov::cache_dir(cfg_.cache_dir));

    auto model = core_.read_model(cfg_.model_path);

    if (model->input().get_partial_shape().is_dynamic())
        model->reshape(ov::PartialShape{1, 3, cfg_.imgsz, cfg_.imgsz});

    const auto in_shape = model->input().get_shape();   // {1,3,H,W}
    if (in_shape.size() != 4 || in_shape[2] != in_shape[3])
        throw std::runtime_error("Oczekiwano wejscia [1,3,S,S]");
    size_ = static_cast<int>(in_shape[2]);

    ov::AnyMap props;
    props.insert(ov::hint::performance_mode(cfg_.hint == "throughput"
                                                ? ov::hint::PerformanceMode::THROUGHPUT
                                                : ov::hint::PerformanceMode::LATENCY));
    if (cfg_.threads > 0) props.insert(ov::inference_num_threads(cfg_.threads));
    // "auto": OpenVINO sam wybiera (na CPU z AMX/AVX512-BF16 modele FP32 sa domyslnie liczone w BF16!)
    if (cfg_.precision == "f32") props.insert(ov::hint::inference_precision(ov::element::f32));
    else if (cfg_.precision == "bf16") props.insert(ov::hint::inference_precision(ov::element::bf16));
    else if (cfg_.precision == "f16") props.insert(ov::hint::inference_precision(ov::element::f16));
    else if (cfg_.precision != "auto") throw std::runtime_error("--precision: auto|f32|bf16|f16");

    compiled_ = core_.compile_model(model, cfg_.device, props);
    req_ = compiled_.create_infer_request();

    if (compiled_.input().get_element_type() != ov::element::f32)
        throw std::runtime_error("Wejscie modelu nie jest f32");

    const auto out_shape = compiled_.output().get_shape();   // {1, 4+nc, N}
    if (out_shape.size() != 3 || out_shape[1] > out_shape[2])
        throw std::runtime_error(
            "Nieobslugiwany format wyjscia (oczekiwano [1,4+nc,N] jak w YOLOv8/YOLO11)");
    nc_ = static_cast<int>(out_shape[1]) - 4;
    best_.resize(out_shape[2]);
    best_cls_.resize(out_shape[2]);

    // Bufory przygotowane raz. Plaszczyzny R,G,B to widoki bezposrednio na tensor wejsciowy,
    // wiec preprocessing zapisuje dane od razu tam, gdzie czyta je OpenVINO (bez kopii).
    canvas_.create(size_, size_, CV_8UC3);
    f32_.create(size_, size_, CV_32FC3);
    ov::Tensor in = req_.get_input_tensor();
    float* p = in.data<float>();
    const size_t plane = static_cast<size_t>(size_) * size_;
    for (int c = 0; c < 3; ++c) planes_.emplace_back(size_, size_, CV_32F, p + c * plane);

    // pierwsze wywolanie bywa wolne (alokacje, inicjalizacja watkow) - robimy je tu
    req_.infer();

    load_ms_ = ms_since(t0);
}

void YoloDetector::preprocess(const cv::Mat& bgr) {
    const int S = size_;
    scale_ = std::min(static_cast<float>(S) / bgr.rows, static_cast<float>(S) / bgr.cols);
    const int nw = static_cast<int>(std::round(bgr.cols * scale_));
    const int nh = static_cast<int>(std::round(bgr.rows * scale_));
    // identycznie jak letterbox w Ultralytics
    padx_ = static_cast<int>(std::round((S - nw) / 2.f - 0.1f));
    pady_ = static_cast<int>(std::round((S - nh) / 2.f - 0.1f));

    canvas_.setTo(cv::Scalar(114, 114, 114));
    cv::Mat roi = canvas_(cv::Rect(padx_, pady_, nw, nh));
    cv::resize(bgr, roi, cv::Size(nw, nh), 0, 0, cv::INTER_LINEAR);

    canvas_.convertTo(f32_, CV_32FC3, 1.0 / 255.0);

    // BGR (HWC) -> RGB (CHW) wprost do tensora: B->kanal 2, G->1, R->0
    const int from_to[] = {0, 2, 1, 1, 2, 0};
    cv::mixChannels(&f32_, 1, planes_.data(), 3, from_to, 3);
}

std::vector<Detection> YoloDetector::postprocess(const ov::Tensor& out, int img_w, int img_h) {
    const auto shape = out.get_shape();
    const int ch = static_cast<int>(shape[1]);
    const int n = static_cast<int>(shape[2]);
    const float* d = out.data<float>();

    // najlepsza klasa dla kazdej kotwicy; petla po klasach jest ciagla w pamieci
    std::fill(best_.begin(), best_.end(), 0.f);
    std::fill(best_cls_.begin(), best_cls_.end(), 0);
    for (int c = 4; c < ch; ++c) {
        const float* row = d + static_cast<size_t>(c) * n;
        for (int i = 0; i < n; ++i) {
            if (row[i] > best_[i]) {
                best_[i] = row[i];
                best_cls_[i] = c - 4;
            }
        }
    }

    std::vector<cv::Rect2d> boxes;
    std::vector<float> scores;
    std::vector<int> classes;
    const double W = img_w, H = img_h;
    for (int i = 0; i < n; ++i) {
        if (best_[i] <= cfg_.conf_thr) continue;
        const float cx = d[i], cy = d[n + i], w = d[2 * n + i], h = d[3 * n + i];
        double x1 = (cx - w / 2 - padx_) / scale_;
        double y1 = (cy - h / 2 - pady_) / scale_;
        double x2 = (cx + w / 2 - padx_) / scale_;
        double y2 = (cy + h / 2 - pady_) / scale_;
        x1 = std::clamp(x1, 0.0, W);
        x2 = std::clamp(x2, 0.0, W);
        y1 = std::clamp(y1, 0.0, H);
        y2 = std::clamp(y2, 0.0, H);
        boxes.emplace_back(x1, y1, x2 - x1, y2 - y1);
        scores.push_back(best_[i]);
        classes.push_back(best_cls_[i]);
    }

    // NMS osobno dla kazdej klasy (tak jak w Ultralytics): ramki roznych klas przesuwamy
    // o duzy offset, wiec nigdy sie nie nakladaja. Dziala w kazdej wersji OpenCV
    // (cv::dnn::NMSBoxesBatched jest dopiero od 4.7).
    std::vector<cv::Rect2d> shifted(boxes);
    const double kClassOffset = 4.0 * std::max(W, H) + 1.0;
    for (size_t i = 0; i < shifted.size(); ++i) shifted[i].x += classes[i] * kClassOffset;
    std::vector<int> keep;
    cv::dnn::NMSBoxes(shifted, scores, cfg_.conf_thr, cfg_.iou_thr, keep);

    std::vector<Detection> dets;
    dets.reserve(keep.size());
    for (int k : keep) dets.push_back({boxes[k], scores[k], classes[k]});
    std::sort(dets.begin(), dets.end(),
              [](const Detection& a, const Detection& b) { return a.conf > b.conf; });
    if (dets.size() > kMaxDet) dets.resize(kMaxDet);
    return dets;
}

std::vector<Detection> YoloDetector::detect(const cv::Mat& bgr, Timings* t) {
    if (bgr.empty() || bgr.type() != CV_8UC3) throw std::runtime_error("Oczekiwano obrazu BGR 8UC3");

    auto t0 = Clock::now();
    preprocess(bgr);
    const double pre = ms_since(t0);

    t0 = Clock::now();
    req_.infer();
    const double inf = ms_since(t0);

    t0 = Clock::now();
    auto dets = postprocess(req_.get_output_tensor(), bgr.cols, bgr.rows);
    const double post = ms_since(t0);

    if (t) *t = {pre, inf, post};
    return dets;
}
