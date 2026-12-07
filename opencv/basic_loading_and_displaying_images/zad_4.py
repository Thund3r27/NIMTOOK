import cv2

image_gray = cv2.imread("example.jpg", cv2.IMREAD_GRAYSCALE)

if image_gray is None:
    raise SystemExit("Błąd: nie można wczytać obrazu!")

output_path = "example_gray.jpg"
saved = cv2.imwrite(str(output_path), image_gray) 
print("Zapisano:" if saved else "Nie udało się zapisać:", output_path)
