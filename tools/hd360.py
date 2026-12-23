"""Converte o pacote de ElectronicRave no ZIP de PC para o Xenos. Uso: python tools/hd360.py arquivo.zip"""
from pathlib import Path
from PIL import Image
from io import BytesIO
import sys, struct, zipfile
import numpy as np

def convert(z, target):
    names = {Path(n).name.lower():n for n in z.namelist() if '/textures/' in n}
    rows = [l.split() for l in (Path(__file__).resolve().parents[1]/'textures/index.txt').read_text().splitlines() if l and not l.startswith('#')]
    with target.open('wb') as f:
        f.write(struct.pack('>4sI', b'HD02',len(rows)))
        offset = 8+len(rows)*24
        for i,(key,x,y,w,h,name) in enumerate(rows):
            x,y,w,h = map(int,(x,y,w,h))
            assert w>0 and h>0 and x+w<=256 and y+h<=256
            im=Image.open(BytesIO(z.read(names[name.lower()]))).convert('RGBA')
            im=im.resize((2*w,2*h),Image.Resampling.LANCZOS)
            a=np.asarray(im)
            # Manter a cor ao redor do recorte para evitar bordas pretas no filtro bilinear.
            alpha=a[:,:,3]>=128
            rgb=a[:,:,:3].copy()
            if not alpha.all():
                pad=np.pad(alpha,1)
                colors=np.pad(rgb*alpha[:,:,None],((1,1),(1,1),(0,0)))
                sums=np.zeros_like(rgb,dtype=np.uint16)
                count=np.zeros_like(alpha,dtype=np.uint16)
                for dy in range(3):
                    for dx in range(3):
                        sums+=colors[dy:dy+2*h,dx:dx+2*w]
                        count+=pad[dy:dy+2*h,dx:dx+2*w]
                rgb[~alpha]=sums[~alpha]//np.maximum(count[~alpha,None],1)
            pixels=np.dstack((alpha.astype(np.uint8)*255,rgb)).tobytes()
            f.seek(8+i*24)
            f.write(struct.pack('>Q4HII',int(key,16),x,y,w,h,offset,int(name.startswith('texupload'))))
            f.seek(offset)
            f.write(pixels)
            offset+=len(pixels)
    print(len(rows),offset)

if __name__=='__main__':
    with zipfile.ZipFile(sys.argv[1]) as z:
        out=Path(__file__).resolve().parents[1]/'platform/xbox360/out'
        out.mkdir(parents=True,exist_ok=True)
        convert(z,out/'hd360.bin')
        for name in z.namelist():
            if name.endswith('ElectronicRave/Readme.txt'):
                (out/'HD-Readme.txt').write_bytes(z.read(name))
                break

