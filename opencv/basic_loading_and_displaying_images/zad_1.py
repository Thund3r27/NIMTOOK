from pathlib import Path

import cv2

path = "example.jpg"

def load_image(path):
    image = cv2.imread(str(path))
    if image is None:
        print(f"Błąd: nie można wczytać obrazu! ({path})")
    else:
        print(f"Obraz wczytano poprawnie. ({path})")
    return image

image = load_image(path)

bad_image = load_image("nie_istnieje.jpg")
print("Wynik dla błędnej ścieżki:", bad_image)

if image is not None:
    cv2.imshow("Wyświetlony obraz", image)
    cv2.waitKey(0)
    cv2.destroyAllWindows()
