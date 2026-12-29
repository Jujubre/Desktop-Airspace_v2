"""Build the offline Natural Earth II texture (requires Pillow only to regenerate)."""
import argparse
from pathlib import Path
import struct
import zlib
from PIL import Image, ImageFilter

def relief(image):
    # Keep coastal shelves bright and deepen offshore blues on the backlit LCD.
    sharp=image.filter(ImageFilter.UnsharpMask(radius=1.2,percent=115,threshold=2))
    def color(rgb):
        r,g,b=rgb
        if b>r+28 and b>g+8:
            return (max(4,r-72),max(36,round(g*1.45-111)),max(70,round(b*1.4-118)))
        return (max(0,round(r*1.14-37)),min(255,round(g*1.12-27)),max(0,round(b*1.1-24)))
    pixels=sharp.get_flattened_data() if hasattr(sharp,"get_flattened_data") else sharp.getdata()
    sharp.putdata([color(pixel) for pixel in pixels])
    return sharp


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image',type=Path,help='Natural Earth II NE2_50M_SR_W.tif')
    parser.add_argument('--output',type=Path,default=Path(__file__).resolve().parents[1]/'assets/flight/atlas.bin')
    args=parser.parse_args()
    with Image.open(args.image) as image:
        surface=relief(image.convert('RGB').resize((2048,1024),Image.Resampling.LANCZOS))
    indexed=surface.quantize(colors=256,method=Image.Quantize.MEDIANCUT)
    colors=indexed.getpalette()
    palette=b''.join(struct.pack('<H',((colors[i]>>3)<<11)|((colors[i+1]>>2)<<5)|(colors[i+2]>>3)) for i in range(0,768,3))
    # Each 8×8 tile selects four of the global colours and packs four pixels per byte.
    blocks=bytearray()
    for y in range(0,1024,8):
        for x in range(0,2048,8):
            tile=surface.crop((x,y,x+8,y+8)).quantize(colors=4,method=Image.Quantize.MEDIANCUT)
            paletteImage=Image.new('RGB',(4,1))
            paletteImage.putdata([tuple((tile.getpalette()+[0]*12)[i:i+3]) for i in range(0,12,3)])
            blocks.extend(paletteImage.quantize(palette=indexed,dither=Image.Dither.NONE).tobytes())
            raw=tile.tobytes()
            for i in range(0,64,4):
                blocks.append(raw[i]|raw[i+1]<<2|raw[i+2]<<4|raw[i+3]<<6)
    payload=palette+blocks
    binary=b'MRATLAS3'+struct.pack('<HHI',2048,1024,zlib.crc32(payload))+payload
    args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_bytes(binary)
    print(f'{args.output}: {len(binary)} bytes')

if __name__=='__main__':main()
