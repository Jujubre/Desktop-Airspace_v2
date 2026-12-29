"""Append Natural Earth 1:50m lines and places to the bundled raster, offline."""
import json
import struct
import sys
import unicodedata
import zlib
from pathlib import Path

source=Path(sys.argv[1])
atlas=Path(__file__).resolve().parents[1]/'assets/flight/atlas.bin'

def features(layer):
    return json.loads((source/f'ne_50m_{layer}.geojson').read_text())['features']

def simplify(points,tolerance):
    x,y=points[0]
    dx,dy=points[-1][0]-x,points[-1][1]-y
    length=dx*dx+dy*dy or 1
    best,index=tolerance**2,0
    for i,(a,b) in enumerate(points[1:-1],1):
        t=max(0,min(1,((a-x)*dx+(b-y)*dy)/length))
        distance=(a-x-dx*t)**2+(b-y-dy*t)**2
        if distance>best:
            best,index=distance,i
    if not index:
        return [points[0],points[-1]]
    return simplify(points[:index+1],tolerance)[:-1]+simplify(points[index:],tolerance)

def lines(layer):
    output=bytearray()
    for f in features(layer):
        g=f['geometry']
        for line in ([g['coordinates']] if g['type']=='LineString' else g['coordinates']):
            for i in range(0,len(line)-1,96):
                path=simplify(line[i:i+97],.075)
                if len(path)==2 and path[0]==path[1]:continue
                coords=[(round(y*100),round(x*100)) for x,y in path]
                output+=struct.pack('<Hhhhh',len(path),min(y for y,x in coords),max(y for y,x in coords),min(x for y,x in coords),max(x for y,x in coords))
                for y,x in coords:output+=struct.pack('<hh',y,x)
    return output

coasts=lines('coastline')
borders=lines('admin_0_boundary_lines_land')
cities=bytearray()
for f in sorted(features('populated_places_simple'),key=lambda f:-f['properties']['pop_max']):
    x,y=f['geometry']['coordinates']
    name=unicodedata.normalize('NFKD',f['properties']['nameascii'] or f['properties']['name']).encode('ascii','ignore')
    if 1<=len(name)<=18:
        cities+=struct.pack('<hh19s',round(y*100),round(x*100),name)
base=atlas.read_bytes()
assert base[:8]==b'MRATLAS3'
payload=base[16:655888]+struct.pack('<III',len(coasts),len(borders),len(cities))+coasts+borders+cities
print(len(coasts),len(borders),len(cities)//23,len(payload)+16)
assert len(payload)+16<=850000
atlas.write_bytes(b'MRATLAS3'+struct.pack('<HHI',2048,1024,zlib.crc32(payload))+payload)
