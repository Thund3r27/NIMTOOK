import cv2

from utils import load_image

image = load_image()
(h, w) = image.shape[:2]
(cX, cY) = (w // 2, h // 2)

half = 50
image[cY - half:cY + half, cX - half:cX + half] = (0, 0, 255) 
print(f"Środek: ({cX}, {cY}); kwadrat: x {cX - half}..{cX + half - 1}, y {cY - half}..{cY + half - 1}")

cv2.imshow("Czerwony kwadrat 100x100", image)
cv2.waitKey(0)
cv2.destroyAllWindows()
