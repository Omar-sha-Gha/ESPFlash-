from pathlib import Path
import struct
def chunk(name,data):return name.encode()+struct.pack('>I',len(data)+8)+data
items={'icp4':16,'icp5':32,'icp6':64,'ic07':128,'ic08':256,'ic09':512,'ic10':1024,'ic11':32,'ic12':64,'ic13':256,'ic14':512}
Path('outputs/ESPFlash/mac/ESPFlash.icns').write_bytes(chunk('icns',b''.join(chunk(k,Path(f'work/{v}.png').read_bytes()) for k,v in items.items())))
