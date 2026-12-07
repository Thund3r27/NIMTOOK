import cv2

IMAGE_PATH = "dog.jpg"


def load_image(path=IMAGE_PATH):
    image = cv2.imread(str(path))
    if image is None:
        raise SystemExit(f"Błąd: nie można wczytać obrazu! ({path})")
    return image
