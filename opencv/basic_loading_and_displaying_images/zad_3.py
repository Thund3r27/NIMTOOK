import cv2

image_gray = cv2.imread("example.jpg", cv2.IMREAD_GRAYSCALE)

if image_gray is None:
    raise SystemExit("Błąd: nie można wczytać obrazu!")

print("shape:", image_gray.shape)
h, w = image_gray.shape[:2]
channels = 1 if image_gray.ndim == 2 else image_gray.shape[2]
print(f"width: {w} pixels")
print(f"height: {h} pixels")
print(f"channels: {channels}")
