"""Install the offline globe texture without replacing settings, maps or firmware."""
import argparse
from pathlib import Path
import struct
import urllib.request
from urllib.parse import urlsplit
import zlib
import json
import time

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('device',help='http://LOCAL-DEVICE-IP')
    parser.add_argument('--atlas',type=Path,default=Path(__file__).resolve().parents[1]/'assets/flight/atlas.bin')
    args=parser.parse_args();url=urlsplit(args.device)
    if url.scheme!='http' or url.username or url.password or url.query or url.fragment or url.path not in ('','/'):
        parser.error('Use the local HTTP address of the radar')
    data=args.atlas.read_bytes()
    if len(data)!=524816 or data[:8]!=b'MRATLAS1' or struct.unpack('<HH',data[8:12])!=(1024,512) or struct.unpack('<I',data[12:16])[0]!=zlib.crc32(data[16:]):
        parser.error('Invalid atlas file')
    request=urllib.request.Request(f'http://{url.netloc}/api/flight/atlas',data=data,headers={'Content-Type':'application/octet-stream'},method='POST')
    with urllib.request.urlopen(request,timeout=120) as response:
        result=json.load(response);print(result,flush=True)
    if not result.get('ok'):raise RuntimeError('Atlas upload rejected')
    for attempt in range(120):
        with urllib.request.urlopen(f'http://{url.netloc}/api/flight/atlas',timeout=10) as response:status=json.load(response)
        if status['state']==4 and not status['busy']:break
        if status['state'] in (5,6):raise RuntimeError('Atlas validation or storage failed; previous atlas retained')
        time.sleep(1)
    else:raise TimeoutError('Atlas installation did not complete')
    print('Restart the module to load the texture. Settings and existing maps are preserved.')

if __name__=='__main__':main()
