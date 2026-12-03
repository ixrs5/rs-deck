"""Convert user-uploaded images into SSD1306 128x64 monochrome bitmaps."""
from __future__ import annotations

from pathlib import Path

OLED_WIDTH = 128
OLED_HEIGHT = 64
OLED_BYTES = OLED_WIDTH * OLED_HEIGHT // 8
CHUNK_BYTES = 48
DEFAULT_DISPLAY_MS = 1600


def image_to_oled_bitmap(image_path: str | Path) -> bytes:
    """Convert an image to a centered 1-bit 128x64 OLED bitmap."""
    try:
        from PySide6.QtCore import Qt
        from PySide6.QtGui import QImage
    except ImportError as exc:
        raise RuntimeError("PySide6 is required to convert an OLED logo.") from exc

    source = QImage(str(image_path))
    if source.isNull():
        raise ValueError("This image format could not be opened. Try PNG, JPG, BMP or GIF.")
    image = source.scaled(OLED_WIDTH - 8, OLED_HEIGHT - 8,
                          Qt.AspectRatioMode.KeepAspectRatio,
                          Qt.TransformationMode.SmoothTransformation)
    width, height = image.width(), image.height()
    visible_brightness = []
    border_brightness = []
    has_transparency = False
    raw_pixels = []

    for y in range(height):
        for x in range(width):
            color = image.pixelColor(x, y)
            alpha = color.alpha()
            brightness = (299 * color.red() + 587 * color.green() + 114 * color.blue()) // 1000
            raw_pixels.append((brightness, alpha))
            if alpha < 250:
                has_transparency = True
            if alpha >= 16:
                visible_brightness.append(brightness)
                if x == 0 or y == 0 or x == width - 1 or y == height - 1:
                    border_brightness.append(brightness)

    if not visible_brightness:
        raise ValueError("The selected image is fully transparent or empty.")
    if has_transparency:
        invert = (sum(visible_brightness) / len(visible_brightness)) < 118
    else:
        edge_mean = (sum(border_brightness) / len(border_brightness)) if border_brightness else 0
        invert = edge_mean > 145

    corrected = [255 - value if invert else value for value in visible_brightness]
    low, high = min(corrected), max(corrected)
    canvas = bytearray(OLED_BYTES)
    x_offset = (OLED_WIDTH - width) // 2
    y_offset = (OLED_HEIGHT - height) // 2
    for y in range(height):
        for x in range(width):
            brightness, alpha = raw_pixels[y * width + x]
            if alpha < 16:
                continue
            value = 255 - brightness if invert else brightness
            if high - low < 8:
                value = 255 if value >= 128 else 0
            else:
                value = max(0, min(255, ((value - low) * 255) // (high - low)))
            value = (value * alpha) // 255
            if value >= 112:
                px, py = x_offset + x, y_offset + y
                canvas[py * (OLED_WIDTH // 8) + (px // 8)] |= 0x80 >> (px & 7)
    if len(canvas) != OLED_BYTES:
        raise ValueError("The converted OLED image has an invalid size.")
    return bytes(canvas)


def logo_transfer_frames(bitmap: bytes, display_ms: int = DEFAULT_DISPLAY_MS):
    """Yield newline-delimited protocol-v1 frames for one OLED bitmap."""
    data = bytes(bitmap)
    if len(data) != OLED_BYTES:
        raise ValueError(f"Expected exactly {OLED_BYTES} bytes for a 128x64 monochrome logo.")
    duration = max(400, min(6000, int(display_ms)))
    chunks = [data[offset:offset + CHUNK_BYTES] for offset in range(0, len(data), CHUNK_BYTES)]
    yield f"LOGO_BEGIN|1|{duration}|{len(chunks)}"
    for index, chunk in enumerate(chunks):
        yield f"LOGO_DATA|1|{index}|{chunk.hex()}"
    yield "LOGO_END|1"
