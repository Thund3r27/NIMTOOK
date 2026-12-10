#include "yolo_detector.hpp"

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <string>
#include <vector>

namespace fs = std::filesystem;

struct Args {
    std::vector<std::string> models;
    std::string image = "images/test1.jpg";
    std::string out = "result.jpg";
    std::string csv;
    DetectorConfig cfg;
    int bench = 0;     // liczba pomiarow; 0 = tylko detekcja
    int warmup = 10;
};

static void usage(const char* prog) {
    std::cout <<
        "Uzycie: " << prog << " --model <model.xml> [--model <drugi.xml> ...] [opcje]\n\n"
        "  --model PATH     plik .xml modelu OpenVINO IR (mozna podac kilka, np. FP32 i INT8)\n"
        "  --image PATH     obraz wejsciowy (domyslnie images/test1.jpg)\n"
        "  --out PATH       zapis obrazu z detekcjami (domyslnie result.jpg)\n"
        "  --device NAME    CPU | GPU | AUTO (domyslnie CPU)\n"
        "  --threads N      liczba watkow inferencji, 0 = auto (domyslnie 0)\n"
        "  --hint MODE      latency | throughput (domyslnie latency)\n"
        "  --precision P    auto | f32 | bf16 | f16 - precyzja obliczen (domyslnie auto)\n"
        "  --conf X         prog pewnosci (domyslnie 0.25)\n"
        "  --iou X          prog IoU dla NMS (domyslnie 0.45)\n"
        "  --imgsz N        rozmiar wejscia, tylko dla modeli z dynamicznym wejsciem\n"
        "  --cache DIR      katalog cache kompilacji modelu\n"
        "  --bench N        po detekcji wykonaj N pomiarow i wypisz statystyki\n"
        "  --warmup N       liczba rozgrzewkowych inferencji przed pomiarem (domyslnie 10)\n"
        "  --csv PATH       dopisz wyniki benchmarku do pliku CSV\n";
}

static bool parse(int argc, char** argv, Args& a) {
    auto need = [&](int& i) -> const char* {
        if (i + 1 >= argc) { std::cerr << "Brak wartosci dla " << argv[i] << "\n"; std::exit(2); }
        return argv[++i];
    };
    for (int i = 1; i < argc; ++i) {
        const std::string k = argv[i];
        if (k == "-h" || k == "--help") return false;
        else if (k == "--model") a.models.push_back(need(i));
        else if (k == "--image") a.image = need(i);
        else if (k == "--out") a.out = need(i);
        else if (k == "--device") a.cfg.device = need(i);
        else if (k == "--threads") a.cfg.threads = std::atoi(need(i));
        else if (k == "--hint") a.cfg.hint = need(i);
        else if (k == "--precision") a.cfg.precision = need(i);
        else if (k == "--conf") a.cfg.conf_thr = static_cast<float>(std::atof(need(i)));
        else if (k == "--iou") a.cfg.iou_thr = static_cast<float>(std::atof(need(i)));
        else if (k == "--imgsz") a.cfg.imgsz = std::atoi(need(i));
        else if (k == "--cache") a.cfg.cache_dir = need(i);
        else if (k == "--bench") a.bench = std::atoi(need(i));
        else if (k == "--warmup") a.warmup = std::atoi(need(i));
        else if (k == "--csv") a.csv = need(i);
        else { std::cerr << "Nieznana opcja: " << k << "\n"; return false; }
    }
    return !a.models.empty();
}

struct Stats { double mean, p50, p95, p99, min, max; };

static Stats stats(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    auto pct = [&](double p) { return v[static_cast<size_t>(p / 100.0 * (v.size() - 1) + 0.5)]; };
    const double mean = std::accumulate(v.begin(), v.end(), 0.0) / v.size();
    return {mean, pct(50), pct(95), pct(99), v.front(), v.back()};
}

static void draw(cv::Mat& img, const std::vector<Detection>& dets) {
    for (const auto& d : dets) {
        const cv::Scalar color(40 + (d.cls * 67) % 200, 60 + (d.cls * 131) % 190, 80 + (d.cls * 29) % 170);
        cv::Rect r(cvRound(d.box.x), cvRound(d.box.y), cvRound(d.box.width), cvRound(d.box.height));
        cv::rectangle(img, r, color, 2);
        char buf[64];
        std::snprintf(buf, sizeof buf, "%s %.2f", coco_name(d.cls), d.conf);
        int base = 0;
        const cv::Size ts = cv::getTextSize(buf, cv::FONT_HERSHEY_SIMPLEX, 0.5, 1, &base);
        const int ty = std::max(r.y, ts.height + 4);
        cv::rectangle(img, cv::Rect(r.x, ty - ts.height - 4, ts.width + 4, ts.height + 6), color, cv::FILLED);
        cv::putText(img, buf, {r.x + 2, ty - 2}, cv::FONT_HERSHEY_SIMPLEX, 0.5, {255, 255, 255}, 1, cv::LINE_AA);
    }
}

static std::string out_name(const std::string& base, const std::string& model, bool multi) {
    if (!multi) return base;
    const fs::path b(base);
    const std::string tag = fs::path(model).parent_path().filename().string();
    return (b.parent_path() / (b.stem().string() + "_" + tag + b.extension().string())).string();
}

int main(int argc, char** argv) {
    Args a;
    if (!parse(argc, argv, a)) { usage(argv[0]); return 1; }

    cv::Mat img = cv::imread(a.image, cv::IMREAD_COLOR);
    if (img.empty()) { std::cerr << "Nie mozna wczytac obrazu: " << a.image << "\n"; return 1; }

    struct Row { std::string name; double load; Stats pre, inf, post, total; };
    std::vector<Row> rows;
    const bool multi = a.models.size() > 1;

    for (const auto& model_path : a.models) {
        DetectorConfig cfg = a.cfg;
        cfg.model_path = model_path;

        std::cout << "\n=== " << model_path << " ===\n";
        try {
            YoloDetector det(cfg);
            std::cout << "urzadzenie=" << cfg.device << " hint=" << cfg.hint << " precision=" << cfg.precision
                      << " watki=" << (cfg.threads > 0 ? std::to_string(cfg.threads) : "auto")
                      << " wejscie=" << det.input_size() << " klasy=" << det.num_classes()
                      << " wczytanie=" << std::fixed << std::setprecision(1) << det.load_ms() << " ms\n";

            Timings t;
            auto dets = det.detect(img, &t);
            std::cout << "wykryto: " << dets.size() << " obiektow  (pre " << std::setprecision(2) << t.pre_ms
                      << " ms, infer " << t.infer_ms << " ms, post " << t.post_ms << " ms)\n";
            for (const auto& d : dets)
                std::cout << "  " << std::setw(14) << std::left << coco_name(d.cls) << std::right
                          << " id=" << std::setw(2) << d.cls << " conf=" << std::setprecision(3) << d.conf
                          << " box=[" << std::setprecision(0) << d.box.x << ", " << d.box.y << ", "
                          << d.box.x + d.box.width << ", " << d.box.y + d.box.height << "]\n";

            cv::Mat vis = img.clone();
            draw(vis, dets);
            const std::string out = out_name(a.out, model_path, multi);
            cv::imwrite(out, vis);
            std::cout << "zapisano: " << out << "\n";

            if (a.bench > 0) {
                for (int i = 0; i < a.warmup; ++i) det.detect(img);
                std::vector<double> pre, inf, post, tot;
                for (int i = 0; i < a.bench; ++i) {
                    det.detect(img, &t);
                    pre.push_back(t.pre_ms); inf.push_back(t.infer_ms);
                    post.push_back(t.post_ms); tot.push_back(t.total());
                }
                Row r{model_path, det.load_ms(), stats(pre), stats(inf), stats(post), stats(tot)};
                std::cout << std::fixed << std::setprecision(2)
                          << "benchmark (" << a.bench << " pomiarow): total mean=" << r.total.mean
                          << " p50=" << r.total.p50 << " p95=" << r.total.p95
                          << " p99=" << r.total.p99 << " ms, FPS=" << 1000.0 / r.total.mean << "\n";
                rows.push_back(r);
            }
        } catch (const std::exception& e) {
            std::cerr << "Blad: " << e.what() << "\n";
            return 1;
        }
    }

    if (!rows.empty()) {
        std::cout << "\n" << std::string(96, '-') << "\n"
                  << std::left << std::setw(34) << "model" << std::right
                  << std::setw(9) << "load[ms]" << std::setw(9) << "pre" << std::setw(9) << "infer"
                  << std::setw(9) << "post" << std::setw(9) << "mean" << std::setw(9) << "p95"
                  << std::setw(9) << "FPS" << "\n" << std::string(96, '-') << "\n";
        for (const auto& r : rows) {
            std::string label = fs::path(r.name).parent_path().filename().string();
            if (label.empty()) label = r.name;
            std::cout << std::left << std::setw(34) << label << std::right << std::fixed << std::setprecision(2)
                      << std::setw(9) << r.load << std::setw(9) << r.pre.mean << std::setw(9) << r.inf.mean
                      << std::setw(9) << r.post.mean << std::setw(9) << r.total.mean << std::setw(9)
                      << r.total.p95 << std::setw(9) << 1000.0 / r.total.mean << "\n";
        }
        if (rows.size() == 2)
            std::cout << "\nprzyspieszenie " << fs::path(rows[1].name).parent_path().filename().string()
                      << " wzgledem " << fs::path(rows[0].name).parent_path().filename().string() << ": x"
                      << std::setprecision(2) << rows[0].total.mean / rows[1].total.mean << " (total), x"
                      << rows[0].inf.mean / rows[1].inf.mean << " (sama inferencja)\n";

        if (!a.csv.empty()) {
            const bool exists = fs::exists(a.csv);
            std::ofstream f(a.csv, std::ios::app);
            if (!exists)
                f << "model,device,hint,precision,threads,iterations,load_ms,pre_ms,infer_ms,post_ms,"
                     "mean_ms,p50_ms,p95_ms,p99_ms,min_ms,max_ms,fps\n";
            for (const auto& r : rows)
                f << r.name << ',' << a.cfg.device << ',' << a.cfg.hint << ',' << a.cfg.precision << ',' << a.cfg.threads << ','
                  << a.bench << ',' << r.load << ',' << r.pre.mean << ',' << r.inf.mean << ','
                  << r.post.mean << ',' << r.total.mean << ',' << r.total.p50 << ',' << r.total.p95
                  << ',' << r.total.p99 << ',' << r.total.min << ',' << r.total.max << ','
                  << 1000.0 / r.total.mean << '\n';
            std::cout << "wyniki dopisano do " << a.csv << "\n";
        }
    }
    return 0;
}
