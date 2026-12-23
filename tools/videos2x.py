"""Ampliação offline dos vídeos do disco. Requer FFmpeg, numpy e opencv-contrib."""
from pathlib import Path
import struct,sys,subprocess
import cv2,numpy as np
cv2.setNumThreads(6)
net=cv2.dnn_superres.DnnSuperResImpl_create()
net.readModel(sys.argv[1])
net.setModel('fsrcnn',2)
root=Path(__file__).resolve().parents[1]
out=root/'platform/xbox360/out/Movies2x'
out.mkdir(exist_ok=True)
for p in sorted((root/'GameData/PS1/Movies').glob('*.STR')):
    target=out/(p.stem+'.v2x')
    raw=p.read_bytes()
    starts=[i for i in range(0,len(raw),2352) if raw[i+24:i+30]==b'\x60\x01\x01\x80\0\0' and not raw[i+18]&4]
    w,h=struct.unpack_from('<HH',raw,starts[0]+40)
    header=struct.pack('>4sIII',b'V2X1',w,h,len(starts))
    if target.exists() and target.stat().st_size==16+6*w*h*len(starts):continue
    tmp=target.with_suffix('.part')
    with tmp.open('wb') as f,subprocess.Popen(['ffmpeg','-v','error','-i',str(p),'-an','-fps_mode','passthrough','-pix_fmt','bgr24','-f','rawvideo','-'],stdout=subprocess.PIPE) as proc:
        f.write(header)
        count=0
        while frame:=proc.stdout.read(w*h*3):
            im=np.frombuffer(frame,dtype=np.uint8).reshape((h,w,3))
            hd=net.upsample(im)
            f.write(cv2.cvtColor(hd,cv2.COLOR_BGR2YUV_I420).tobytes())
            count+=1
        if proc.wait() or count!=len(starts):
            print('Divergência',p.name,count,len(starts),flush=True)
            continue
    tmp.replace(target)
    print(target.name,count,flush=True)
