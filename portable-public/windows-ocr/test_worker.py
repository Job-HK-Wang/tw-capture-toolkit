"""Exercise the Snow Shot 1.6.5 wire protocol using only generated test images."""
import argparse
import io
import math
import os
from pathlib import Path
import struct
import subprocess
import tempfile

from PIL import Image, ImageDraw, ImageFont


def string(value):
    encoded = str(value).encode("utf-8")
    return struct.pack("<I", len(encoded)) + encoded


def take_string(reader):
    length, = struct.unpack("<I", reader.read(4))
    return reader.read(length).decode("utf-8")


class Worker:
    def __init__(self, exe):
        # Snow Shot starts the worker without a console. Match that environment
        # so the paragraph subprocess does not inherit the test shell's code page.
        self.p = subprocess.Popen(
            [str(exe)], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            creationflags=subprocess.CREATE_NO_WINDOW,
        )

    def write(self, kind, token=0, data=b""):
        self.p.stdin.write(struct.pack("<4sHHQI", b"SOCR", 8, kind, token, len(data)) + data)
        self.p.stdin.flush()

    def expect(self, kind, token):
        header = self.p.stdout.read(20)
        assert len(header) == 20, (kind, self.p.poll(), header)
        magic, version, actual, received, size = struct.unpack("<4sHHQI", header)
        assert (magic, version, actual, received) == (b"SOCR", 8, kind, token)
        return self.p.stdout.read(size)

    def stage(self, image, token):
        width, height = image.size
        pixels = image.tobytes()
        slot = struct.pack("<Q6I", 1, 1, width, height, width * 4, len(pixels), 0x544F4C53) + pixels
        with tempfile.TemporaryDirectory() as d:
            path = Path(d, "test-image.bin")
            path.write_bytes(slot)
            self.write(12, token, string(path) + struct.pack("<Q", len(slot)))
            self.expect(13, token)
            self.write(3, token, struct.pack("<QIIIQ", token, width, height, width * 4, 1))
            assert self.expect(15, token) == struct.pack("<QQ", token, 1)
            self.write(16, token)
            self.expect(17, token)

    def recognize(self, image, token):
        self.stage(image, token)
        self.write(14, token)
        data = io.BytesIO(self.expect(5, token))
        status = data.read(1)
        message = take_string(data)
        assert status == b"\x01", message
        count, = struct.unpack("<I", data.read(4))
        lines = []
        for _ in range(count):
            text = take_string(data)
            confidence, *quad = struct.unpack("<9f", data.read(36))
            assert math.isnan(confidence) and max(quad[::2]) <= image.width and max(quad[1::2]) <= image.height
            lines.append((text, quad))
        assert not data.read()
        return lines


def sample(size=(1250, 250)):
    image = Image.new("RGBA", size, "white")
    draw = ImageDraw.Draw(image)
    font = ImageFont.truetype(str(Path(os.environ["WINDIR"], "Fonts", "msjh.ttc")), 64)
    draw.text((50, 15), "繁體中文 測試文件", font=font, fill="black")
    draw.text((50, 120), "Windows OCR 12345", font=font, fill="black")
    return image


def main(exe, paragraph_model):
    worker = Worker(exe)
    try:
        worker.write(1)
        hello = io.BytesIO(worker.expect(2, 0))
        assert hello.read(1) == b"\x01" and take_string(hello) == "Windows.Media.Ocr"
        assert take_string(hello) == "1.5.1" and hello.read() == struct.pack("<I", 8)
        worker.write(19, 0, b"\x00")
        worker.write(8, 1, b"\x00\x00\x00" + string("det") + string("rec") + string("dict"))
        assert worker.expect(9, 1) == b"\x01"
        img = sample()
        lines = worker.recognize(img, 10)
        text = "".join(t for t, _ in lines)
        print("Bilingual:", text, flush=True)
        compact = text.replace(" ", "")
        assert "繁體中文" in compact and "測試文件" in compact and "WindowsOCR12345" in compact
        assert all(min(q[::2]) < 100 and min(q[1::2]) < 210 for _, q in lines)
        if paragraph_model is not None:
            worker.stage(img, 11)
            quads = b"".join(struct.pack("<8f", *q) for _, q in lines)
            worker.write(21, 11, string(paragraph_model) + struct.pack("<BI", 0, len(lines)) + quads)
            reply = io.BytesIO(worker.expect(22, 11))
            status = reply.read(1)
            assert status == b"\x01", take_string(reply)
            groups, = struct.unpack("<I", reply.read(4))
            indices = []
            for _ in range(groups):
                members, = struct.unpack("<I", reply.read(4))
                indices.extend(struct.unpack("<" + "I" * members, reply.read(4 * members)))
            assert sorted(indices) == list(range(len(lines))) and not reply.read()
            print("PASS: explicitly supplied local paragraph model")
        assert not worker.recognize(Image.new("RGBA", (320, 120), "white"), 12)
        wide = worker.recognize(sample((4600, 300)), 13)
        assert "12345" in "".join(t for t, _ in wide).replace(" ", "")
        worker.stage(img, 14)
        worker.write(18, 14)
        worker.stage(img, 15)
        worker.write(14, 15)
        worker.write(4, 15)
        assert worker.expect(5, 15)[0] in (1, 2)
        worker.write(10, 2)
        worker.expect(11, 2)
        worker.write(6)
        worker.expect(7, 0)
        assert worker.p.wait(timeout=10) == 0
        print("PASS: handshake, mixed-language text, geometry, blank image, wide image, cancellation, shutdown")
    finally:
        if worker.p.poll() is None:
            worker.p.kill()
        worker.p.wait()


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("worker", type=Path)
    cli.add_argument("--paragraph-model", type=Path)
    args = cli.parse_args()
    paragraph_model = args.paragraph_model.resolve(strict=True) if args.paragraph_model else None
    main(args.worker.resolve(strict=True), paragraph_model)
