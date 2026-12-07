import cv2

from utils import load_image

image = load_image()
(h, w) = image.shape[:2]
(cX, cY) = (w // 2, h // 2)

image[0:cY, 0:cX] = (255, 0, 0)  

cv2.imshow("Lewa górna ćwiartka na niebiesko", image)
cv2.waitKey(0)
cv2.destroyAllWindows()
