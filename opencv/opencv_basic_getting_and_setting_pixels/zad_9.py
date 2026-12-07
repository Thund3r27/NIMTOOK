import cv2

from utils import load_image

image = load_image()
before = image.copy()

image[50:100, 50:100] = (255, 255, 255)

cv2.imshow("Przed", before)
cv2.imshow("Po (bialy obszar)", image)
cv2.waitKey(0)
cv2.destroyAllWindows()
