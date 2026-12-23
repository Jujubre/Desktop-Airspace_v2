"""Build the offline Natural Earth II texture (requires Pillow only to regenerate)."""
import argparse
from pathlib import Path
import struct
import zlib
from PIL import Image

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image',type=Path,help='Natural Earth II NE2_50M_SR_W.tif')
    parser.add_argument('--output',type=Path,default=Path(__file__).resolve().parents[1]/'assets/flight/atlas.bin')
    args=parser.parse_args()
    with Image.open(args.image) as image:
        indexed=image.convert('RGB').resize((1024,512),Image.Resampling.LANCZOS).quantize(colors=256,method=Image.Quantize.MEDIANCUT)
    colors=indexed.getpalette()
    palette=b''.join(struct.pack('<H',((colors[i]>>3)<<11)|((colors[i+1]>>2)<<5)|(colors[i+2]>>3)) for i in range(0,768,3))
    payload=palette+indexed.tobytes()
    binary=b'MRATLAS1'+struct.pack('<HHI',1024,512,zlib.crc32(payload))+payload
    args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_bytes(binary)
    print(f'{args.output}: {len(binary)} bytes')

if __name__=='__main__':main()
