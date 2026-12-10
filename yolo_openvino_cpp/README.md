# YOLOv8 (Ultralytics) + OpenVINO w C++

Detekcja obiektów modelem YOLOv8/YOLO11 uruchamianym przez **Intel OpenVINO Runtime** w czystym C++
(bez Pythona w czasie działania), z wbudowanym benchmarkiem FP32 vs INT8.

Schemat: **Ultralytics (Python, jednorazowo) → eksport do OpenVINO IR → C++ ładuje `.xml/.bin`**.
Pre- i postprocessing, który w Pythonie robi Ultralytics (letterbox, dekodowanie, NMS), jest tu napisany w C++.

## Struktura

```
CMakeLists.txt
src/yolo_detector.{hpp,cpp}   klasa YoloDetector (OpenVINO + preprocessing + NMS)
src/main.cpp                  CLI, rysowanie, benchmark, CSV
scripts/export_models.py      eksport .pt -> OpenVINO FP32 i INT8
models/yolov8n_fp32/          gotowy model FP32
models/yolov8n_int8/          gotowy model INT8 (kalibracja na coco8 - tylko do testów)
images/                       dwa obrazy testowe (z coco8)
results/                      przykładowy CSV z benchmarku i obraz z detekcjami
```

## Budowanie

Wymagania: kompilator C++17, CMake ≥ 3.15, OpenCV (core, imgproc, imgcodecs, dnn), OpenVINO Runtime.

```bash
# Ubuntu: OpenCV
sudo apt install libopencv-dev

# OpenVINO najprościej przez pip (zawiera nagłówki i konfigurację CMake)
pip install openvino
OVD=$(python3 -c "import openvino,os;print(os.path.join(os.path.dirname(openvino.__file__),'cmake'))")

cmake -B build -DOpenVINO_DIR=$OVD -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Jeśli masz OpenVINO z archiwum Intela: `source /opt/intel/openvino/setupvars.sh`
i wtedy wystarczy `cmake -B build`.

## Użycie

```bash
# pojedyncza detekcja
./build/yolo_ov --model models/yolov8n_fp32/yolov8n.xml --image images/test1.jpg

# benchmark FP32 vs INT8 (100 pomiarów po 10 rozgrzewkowych), wynik też do CSV
./build/yolo_ov --model models/yolov8n_fp32/yolov8n.xml \
                --model models/yolov8n_int8/yolov8n.xml \
                --image images/test1.jpg --bench 100 --precision f32 --csv wyniki.csv
```

Najważniejsze opcje: `--device CPU|GPU|AUTO`, `--threads N`, `--hint latency|throughput`,
`--precision auto|f32|bf16|f16`, `--conf`, `--iou`, `--cache DIR`. Pełna lista: `./build/yolo_ov --help`.

Benchmark rozbija czas na `pre` (letterbox + normalizacja), `infer` (OpenVINO) i `post` (dekodowanie + NMS)
i podaje średnią, p50, p95, p99 oraz FPS.

## Własny model / inne klasy

```bash
pip install ultralytics openvino nncf
python scripts/export_models.py --weights moj_model.pt --imgsz 640 --data moj_zbior.yaml
```

- Kod obsługuje wyjście `[1, 4+nc, N]` (YOLOv8, YOLO11, detekcja). YOLOv10 (wbudowany NMS), segmentacja
  i pose mają inny format wyjścia i wymagają zmian w `postprocess`.
- Nazwy klas są wpisane na stałe dla COCO (80) w `yolo_detector.cpp` (`kCocoNames`). Dla własnych klas
  podmień tę tablicę na nazwy z `metadata.yaml` swojego modelu.
- INT8 skalibrowane na `coco8` (8 obrazów) służy tylko do testów. Dla własnych danych użyj reprezentatywnego
  zbioru, inaczej dokładność może spaść.

## Wyniki przykładowe (UWAGA: to nie jest słaby CPU)

Zmierzone na maszynie wirtualnej: 1 vCPU Intel Xeon 2.1 GHz **z AMX i AVX512-VNNI**, obraz 500×381, wejście 640,
100 pomiarów, `--hint latency`:

| model | precision | infer [ms] | total [ms] | p95 [ms] | FPS |
|---|---|---|---|---|---|
| FP32 | f32 | 98.5 | 102.1 | 138.1 | 9.8 |
| INT8 | f32 | 40.4 | 44.1 | 53.9 | 22.7 |
| FP32 | auto (→ BF16 przez AMX) | 33.9 | 37.7 | 45.8 | 26.5 |
| INT8 | auto | 37.2 | 40.9 | 51.5 | 24.4 |

Wnioski:

1. **INT8 przyspiesza ~2,3–2,6× względem prawdziwego FP32.** Taki zysk spodziewaj się na CPU bez AMX
   (starsze Core/Atom/Xeon, większość laptopów), czyli na „słabym” sprzęcie.
2. **Pułapka w benchmarkach:** na CPU z AMX/AVX512-BF16 OpenVINO przy `precision=auto` liczy model „FP32”
   w **BF16**, więc jest równie szybki jak INT8 (a nawet szybszy). Dlatego do uczciwego porównania FP32 z INT8
   używaj `--precision f32`.
3. Czas wczytania INT8 jest dłuższy (kompilacja kwantyzowanych operacji); `--cache DIR` to skraca przy kolejnych startach.
4. Wyniki z tej maszyny są tylko poglądowe. Prawdziwe liczby dla Twojego procesora zmierzysz tym samym poleceniem.

Weryfikacja poprawności: wyniki C++ (FP32) na obrazach testowych pokrywają się z predykcją Ultralytics
(`YOLO("yolov8n_openvino_model/")(...)`): te same klasy i pewności, ramki z dokładnością do ~1 px.

## Dalsze optymalizacje na słabym CPU

- mniejszy rozmiar wejścia (`imgsz=320/416` przy eksporcie), mniejszy model (`yolov8n`/`yolo11n`),
- `--threads` = liczba fizycznych rdzeni (przetestuj kilka wartości), `--hint throughput` + wiele `InferRequest` dla strumienia,
- `--device GPU` na Intelach z iGPU, `AUTO` dla automatycznego wyboru,
- `benchmark_app -m yolov8n.xml -d CPU -hint latency` (narzędzie OpenVINO) jako punkt odniesienia.
