from utils import load_image

image = load_image()
(h, w) = image.shape[:2]
(cX, cY) = (w // 2, h // 2)
(b, g, r) = image[cY, cX]

print(f"Środek obrazu: (x={cX}, y={cY})")
print(f"Pixel at ({cX}, {cY}) - Red: {r}, Green: {g}, Blue: {b}")
