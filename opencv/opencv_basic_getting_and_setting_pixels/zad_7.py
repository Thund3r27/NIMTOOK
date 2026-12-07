import cv2

from utils import load_image

image = load_image()
(h, w) = image.shape[:2]

y1, y2 = h // 3, 2 * h // 3
x1, x2 = w // 3, 2 * w // 3

center = image[y1:y2, x1:x2]
print(f"Środkowy fragment: x {x1}..{x2 - 1}, y {y1}..{y2 - 1}, rozmiar {center.shape[1]}x{center.shape[0]}")

cv2.imshow("Oryginal", image)
cv2.imshow("Srodkowy fragment", center)
cv2.waitKey(0)
cv2.destroyAllWindows()
