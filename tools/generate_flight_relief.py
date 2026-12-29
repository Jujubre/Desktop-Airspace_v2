"""Pack Natural Earth II fine relief separately so the existing atlas stays installed."""
from pathlib import Path
import struct
import sys
import zlib
from PIL import Image, ImageFilter

with Image.open(sys.argv[1]) as source:
    gray=source.convert('L').resize((2688,1344),Image.Resampling.LANCZOS)
blur=gray.filter(ImageFilter.GaussianBlur(1.7))
payload=bytearray(2688*1344//8)
for i,(a,b) in enumerate(zip(gray.tobytes(),blur.tobytes())):
    # A flat tile contributes nothing after reconstruction. Keep the gradient sign.
    if a>b+2:payload[i//8]|=1<<(i%8)
out=Path(__file__).resolve().parents[1]/'assets/flight/relief.bin'
out.write_bytes(b'MRRELIEF'+struct.pack('<HHI',2688,1344,zlib.crc32(payload))+payload)
