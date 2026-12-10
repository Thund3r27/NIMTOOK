#!/usr/bin/env python3
"""Eksport YOLOv8n (Ultralytics) do OpenVINO IR: FP32 i INT8.

Uzycie:
    pip install ultralytics openvino nncf
    python scripts/export_models.py                 # yolov8n, 640
    python scripts/export_models.py --weights yolo11n.pt --imgsz 416 --data moj_zbior.yaml

Wynik: models/<nazwa>_fp32/ oraz models/<nazwa>_int8/ (pliki .xml, .bin, metadata.yaml).
INT8 wymaga kalibracji - domyslnie coco8 (8 obrazow, tylko do testow!). Dla wlasnych klas
podaj --data z wlasnym zbiorem, inaczej dokladnosc INT8 moze wyraznie spasc.
"""
import argparse
import shutil
from pathlib import Path

from ultralytics import YOLO


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--weights", default="yolov8n.pt")
    ap.add_argument("--imgsz", type=int, default=640)
    ap.add_argument("--data", default="coco8.yaml", help="zbior kalibracyjny dla INT8")
    ap.add_argument("--out", default="models")
    a = ap.parse_args()

    name = Path(a.weights).stem
    out = Path(a.out)
    out.mkdir(exist_ok=True)

    # FP32 (half=False - jawnie, zeby wejscie modelu zostalo f32)
    fp32 = Path(YOLO(a.weights).export(format="openvino", imgsz=a.imgsz, half=False))
    # INT8 (NNCF, post-training quantization)
    int8 = Path(YOLO(a.weights).export(format="openvino", imgsz=a.imgsz, int8=True, data=a.data))

    for src, tag in ((fp32, "fp32"), (int8, "int8")):
        dst = out / f"{name}_{tag}"
        if dst.exists():
            shutil.rmtree(dst)
        shutil.move(str(src), str(dst))
        print("OK:", dst)


if __name__ == "__main__":
    main()
