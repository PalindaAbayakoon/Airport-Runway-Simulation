# Generates the 24-bit BMP texture images used by the Airport Runway Simulation.
# Run once:  python tools/make_textures.py   (writes into ../textures/)
import os
import numpy as np

SIZE = 256
OUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "textures")
rng = np.random.default_rng(2025)


def value_noise(size, cells):
    """Smooth tileable value noise (bilinear interpolation of a random lattice)."""
    lattice = rng.random((cells, cells))
    coords = np.arange(size) * cells / size
    i0 = np.floor(coords).astype(int)
    t = coords - i0
    t = t * t * (3 - 2 * t)
    i1 = (i0 + 1) % cells
    a = lattice[i0][:, i0]
    b = lattice[i0][:, i1]
    c = lattice[i1][:, i0]
    d = lattice[i1][:, i1]
    tx = t[None, :]
    ty = t[:, None]
    return (a * (1 - tx) + b * tx) * (1 - ty) + (c * (1 - tx) + d * tx) * ty


def fractal_noise(size, octaves=5):
    total = np.zeros((size, size))
    amp, norm = 1.0, 0.0
    for o in range(octaves):
        total += value_noise(size, 4 * 2 ** o) * amp
        norm += amp
        amp *= 0.5
    return total / norm


def save_bmp(name, rgb):
    rgb = np.clip(rgb, 0, 255).astype(np.uint8)
    h, w, _ = rgb.shape
    row_size = (w * 3 + 3) & ~3
    data = bytearray()
    for y in range(h - 1, -1, -1):            # BMP stores rows bottom-up
        row = rgb[y][:, ::-1].tobytes()         # RGB -> BGR
        data += row + b"\x00" * (row_size - w * 3)
    header = bytearray(b"BM")
    header += (54 + len(data)).to_bytes(4, "little") + b"\x00\x00\x00\x00" + (54).to_bytes(4, "little")
    header += (40).to_bytes(4, "little") + w.to_bytes(4, "little") + h.to_bytes(4, "little")
    header += (1).to_bytes(2, "little") + (24).to_bytes(2, "little") + (0).to_bytes(4, "little")
    header += len(data).to_bytes(4, "little") + (2835).to_bytes(4, "little") * 2 + (0).to_bytes(4, "little") * 2
    with open(os.path.join(OUT_DIR, name), "wb") as f:
        f.write(header + data)
    print("wrote", name)


def grass():
    n = fractal_noise(SIZE)
    blades = rng.random((SIZE, SIZE)) * 0.35
    base = np.stack([60 + 50 * n, 120 + 70 * n, 40 + 30 * n], axis=-1)
    base *= (0.8 + blades)[..., None]
    return base


def asphalt():
    n = fractal_noise(SIZE, 4)
    speck = rng.random((SIZE, SIZE))
    v = 55 + 25 * n + np.where(speck > 0.93, 45, 0) - np.where(speck < 0.05, 20, 0)
    return np.stack([v, v, v * 1.05], axis=-1)


def concrete():
    n = fractal_noise(SIZE, 4)
    v = 150 + 40 * n + rng.random((SIZE, SIZE)) * 12
    joint = np.zeros((SIZE, SIZE), bool)
    joint[::128, :] = True
    joint[:, ::128] = True
    joint[1::128, :] = True
    joint[:, 1::128] = True
    v[joint] = 90
    return np.stack([v, v * 0.98, v * 0.94], axis=-1)


def facade():
    img = np.zeros((SIZE, SIZE, 3))
    img[:] = (150, 152, 158)                     # concrete frame
    n = fractal_noise(SIZE, 3)
    for wy in range(0, SIZE, 32):
        for wx in range(0, SIZE, 32):
            glass = np.array([60, 95, 130]) + rng.random() * 40
            img[wy + 6: wy + 26, wx + 5: wx + 27] = glass
            img[wy + 6: wy + 12, wx + 5: wx + 27] += 35   # sky reflection
    img *= (0.85 + 0.3 * n)[..., None]
    return img


def glass_wall():
    img = np.zeros((SIZE, SIZE, 3))
    y = np.linspace(0, 1, SIZE)[:, None]
    img[..., 0] = 70 + 60 * (1 - y)
    img[..., 1] = 120 + 70 * (1 - y)
    img[..., 2] = 150 + 70 * (1 - y)
    img[::64, :] = (40, 45, 50)                 # mullions
    img[:, ::32] = (40, 45, 50)
    img[1::64, :] = (40, 45, 50)
    img[:, 1::32] = (40, 45, 50)
    return img


def hangar_metal():
    x = np.arange(SIZE)
    ribs = 0.75 + 0.25 * np.sin(x * 2 * np.pi / 16)
    n = fractal_noise(SIZE, 4)
    v = (120 + 60 * ribs[None, :]) * (0.85 + 0.3 * n)
    return np.stack([v * 0.95, v, v * 1.05], axis=-1)


if __name__ == "__main__":
    os.makedirs(OUT_DIR, exist_ok=True)
    save_bmp("grass.bmp", grass())
    save_bmp("asphalt.bmp", asphalt())
    save_bmp("concrete.bmp", concrete())
    save_bmp("facade.bmp", facade())
    save_bmp("glass.bmp", glass_wall())
    save_bmp("hangar.bmp", hangar_metal())
