"""Use the clean LiveArea opening frame and the device renderer's sample session."""
from pathlib import Path
from tempfile import TemporaryDirectory
import sys

from PIL import Image, ImageDraw

w, h = 960, 544
out = Path("preview.gif")
with Image.open(out) as original:
    wall = original.convert("RGB")
assert wall.size == (w, h)
# The touch indicator belongs only to the walkthrough. Keep the first
# frame clear so the same public background can be reused on the next run.
pointer = Image.new("RGBA", (176, 176))
draw = ImageDraw.Draw(pointer)
draw.ellipse((6, 6, 169, 169), fill=(255, 255, 255, 46), outline=(4, 22, 53, 155), width=7)
draw.ellipse((13, 13, 162, 162), outline=(255, 255, 255, 246), width=11)
pointer = pointer.resize((44, 44), Image.Resampling.LANCZOS)
stream = sys.stdin.buffer
frames, times = [], []
while head := stream.readline():
    rows, duration, x, y = map(int, head.split())
    assert 0 <= rows <= h and (frames or not rows)
    frame = wall.copy()
    if rows:
        panel = Image.frombytes("RGBA", (w, rows), stream.read(rows * w * 4))
        frame.paste(panel, (0, 0))
    if x >= 0:
        frame.paste(pointer, (x - 22, y - 22), pointer)
    frames.append(frame)
    times.append(duration)
assert len(frames) > 2 and not rows

# Reserve a shared palette for the overlay so the background stays still.
samples = [wall] + [frame.crop((0, 0, w, 368)) for frame in frames[::4]]
atlas = Image.new("RGB", (240, 136 + 92 * (len(samples) - 1)))
y = 0
for sample in samples:
    thumb = sample.resize((240, sample.height // 4), Image.Resampling.NEAREST)
    atlas.paste(thumb, (0, y))
    y += thumb.height
colors = wall.quantize(colors=100).getpalette()[:300]
colors += atlas.quantize(colors=151).getpalette()[:453]
colors += list(bytes.fromhex("d44170 82ecd1 f8fbff 1085ff 31c967"))
assert len(colors) == 768
palette = Image.new("P", (1, 1))
palette.putpalette(colors)
for index, frame in enumerate(frames):
    frames[index] = frame.quantize(palette=palette, dither=Image.Dither.NONE)

with TemporaryDirectory(dir=out.parent) as tmp:
    path = Path(tmp) / out.name
    frames[0].save(path, save_all=True, append_images=frames[1:], loop=0, duration=times,
                   palette=bytes(colors), optimize=False, disposal=1)
    with Image.open(path) as result:
        assert result.n_frames > 2 and result.size == (w, h)
    path.replace(out)
