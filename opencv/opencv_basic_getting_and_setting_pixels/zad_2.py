import cv2

from utils import load_image

image = load_image()
(h, w) = image.shape[:2]
before = image.copy()  

image[h - 1, w - 1] = (0, 0, 255)  
print(f"Piksel ({w - 1}, {h - 1}) po zmianie (BGR):", image[h - 1, w - 1])

cv2.imshow("Przed", before)
cv2.imshow("Po (czerwony piksel w prawym dolnym rogu)", image)
cv2.waitKey(0)
cv2.destroyAllWindows()
