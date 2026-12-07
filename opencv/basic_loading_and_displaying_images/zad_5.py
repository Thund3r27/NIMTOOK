import cv2

windows = {
    "Obraz 1": cv2.imread("example.jpg"),
    "Obraz 2": cv2.imread("example2.jpg"),
}

for title, img in windows.items():
    if img is None:
        raise SystemExit(f"Błąd: nie można wczytać obrazu dla okna '{title}'!")
    cv2.imshow(title, img)

open_windows = set(windows)
while open_windows:
    key = cv2.waitKey(50) & 0xFF
    if key in (ord("q"), 27):
        break
    for title in list(open_windows):
        if cv2.getWindowProperty(title, cv2.WND_PROP_VISIBLE) < 1:
            open_windows.discard(title)

cv2.destroyAllWindows()
