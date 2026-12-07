import cv2

from utils import load_image

image = load_image()
ROW = 100

if ROW >= image.shape[0]:
    raise SystemExit(f"Błąd: obraz ma tylko {image.shape[0]} wierszy.")

before = image.copy()
image[ROW, :] = (0, 255, 0)  

cv2.imshow("Przed", before)
cv2.imshow("Po (zielony wiersz)", image)
cv2.waitKey(0)
cv2.destroyAllWindows()
