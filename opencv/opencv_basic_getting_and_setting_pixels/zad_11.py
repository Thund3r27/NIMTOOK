import cv2

from utils import load_image

image = load_image()

gray = cv2.cvtColor(image, cv2.COLOR_BGR2GRAY)
_, max_val, _, (x, y) = cv2.minMaxLoc(gray)

(b, g, r) = image[y, x]
print(f"Najjaśniejszy piksel: (x={x}, y={y}), jasność = {int(max_val)}")
print(f"Wartość koloru - Red: {r}, Green: {g}, Blue: {b}")
print("Uwaga: jeśli kilka pikseli ma tę samą jasność, zwracany jest pierwszy znaleziony.")
