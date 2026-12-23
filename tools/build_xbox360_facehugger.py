"""Converte os PNGs do ataque para o pacote FHG1 de texturas ARGB do Xbox 360."""
import argparse
import os
from pathlib import Path
from struct import pack
from tempfile import NamedTemporaryFile
from zipfile import ZipFile

from PIL import Image


def build(source: Path, originals_path: Path, target: Path) -> None:
    scale = 8
    size = (126 * scale, 96 * scale)
    frames = []

    with ZipFile(originals_path) as originals:
        for index in range(1, 5):
            name = f"{index:02d}"
            with originals.open(f"Quadros montados/{name}.png") as png:
                reference = Image.open(png).convert("RGBA")
            with Image.open(source / f"{name} remaster.png") as png:
                artwork = png.convert("RGBA")

            silhouette = artwork.getchannel("A").point(lambda value: 255 if value >= 128 else 0)
            source_bounds = silhouette.getbbox()
            reference_bounds = reference.getbbox()
            if not source_bounds or not reference_bounds or reference.size != (126, 96):
                raise ValueError(f"Quadro {name} vazio ou referência incompatível")

            left, top, right, bottom = reference_bounds
            inside = ((right - left) * scale, (bottom - top) * scale)
            resized = artwork.crop(source_bounds).resize(inside, Image.Resampling.LANCZOS)
            frame = Image.new("RGBA", size)
            frame.paste(resized, (left * scale, top * scale))
            red, green, blue, alpha = frame.split()
            if alpha.getextrema() != (0, 255):
                raise ValueError(f"Quadro {name} precisa de áreas transparentes e opacas")
            frames.append(Image.merge("RGBA", (alpha, red, green, blue)).tobytes())

    with NamedTemporaryFile(dir=target.parent, delete=False) as temporary:
        path = Path(temporary.name)
        try:
            temporary.write(pack(">4sHH", b"FHG1", *size))
            temporary.writelines(frames)
            temporary.close()
            os.replace(path, target)
        finally:
            path.unlink(missing_ok=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="pasta dos quatro PNGs NN remaster.png")
    parser.add_argument("originals", type=Path, help="ZIP com os quadros montados originais")
    parser.add_argument("target", type=Path, help="destino facehugger360.bin")
    args = parser.parse_args()
    build(args.source, args.originals, args.target)

