from utils import load_image

image = load_image()

(x1, y1), (x2, y2) = (50, 50), (200, 200)
b1, g1, r1 = (int(v) for v in image[y1, x1]) 
b2, g2, r2 = (int(v) for v in image[y2, x2])

print(f"Pixel ({x1}, {y1}) - R: {r1}, G: {g1}, B: {b1}")
print(f"Pixel ({x2}, {y2}) - R: {r2}, G: {g2}, B: {b2}")
print(f"Różnica (drugi - pierwszy): dR = {r2 - r1}, dG = {g2 - g1}, dB = {b2 - b1}")
print(f"Różnica bezwzględna:        |dR| = {abs(r2 - r1)}, |dG| = {abs(g2 - g1)}, |dB| = {abs(b2 - b1)}")
