import sys

import cv2

from utils import load_image

image = load_image()
(h, w) = image.shape[:2]


def read_coordinates():
    if len(sys.argv) == 3:
        raw_x, raw_y = sys.argv[1], sys.argv[2]
    else:
        raw_x = input(f"Podaj x (0-{w - 1}): ")
        raw_y = input(f"Podaj y (0-{h - 1}): ")
    try:
        return int(raw_x), int(raw_y)
    except ValueError:
        raise SystemExit("Błąd: współrzędne muszą być liczbami całkowitymi.")


x, y = read_coordinates()

if not (0 <= x < w and 0 <= y < h):
    raise SystemExit(f"Błąd: ({x}, {y}) wychodzi poza obraz o wymiarach {w}x{h}.")

print("Przed (BGR):", image[y, x])
image[y, x] = (0, 0, 0)
print("Po (BGR):   ", image[y, x])

cv2.imshow("Piksel ustawiony na czarny", image)
cv2.waitKey(0)
cv2.destroyAllWindows()
