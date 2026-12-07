import cv2

image = cv2.imread("example.jpg")

if image is None:
    raise SystemExit("Błąd: nie można wczytać obrazu!")

(h, w, c) = image.shape[:3]
print(f"width: {w} pixels")
print(f"height: {h} pixels")
print(f"channels: {c}") 
