import cv2

image = cv2.imread("example.jpg")

if image is None:
    raise SystemExit("Błąd: nie można wczytać obrazu!")

window_name = "Obraz - zmienny rozmiar"
cv2.namedWindow(window_name, cv2.WINDOW_NORMAL)
cv2.resizeWindow(window_name, 800, 600)  
cv2.imshow(window_name, image)
cv2.waitKey(0)
cv2.destroyAllWindows()
