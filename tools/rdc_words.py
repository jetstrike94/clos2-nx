import os, traceback, struct
import renderdoc as rd
OUT=os.environ["RDC_OUT"]; log=open(os.path.join(OUT,"words.txt"),"w")
try:
    cap=rd.OpenCaptureFile(); cap.OpenFile(os.environ["RDC_IN"],"",None)
    r=cap.OpenCapture(rd.ReplayOptions(),None); st,c=r if isinstance(r,tuple) else (0,r)
    tex={int(str(t.resourceId).split('::')[-1]):t for t in c.GetTextures()}
    pts=[tuple(map(int,p.split(','))) for p in os.environ["RDC_PTS"].split(';')]
    for e in map(int,os.environ["RDC_EVENTS"].split(',')):
        c.SetFrameEvent(e,True)
        for t in map(int,os.environ["RDC_TEX"].split(',')):
            T=tex[t]; d=c.GetTextureData(T.resourceId,rd.Subresource(0,0,0)); n=len(d)//(T.width*T.height)
            log.write("event %d tex %d %dx%d bpp %d\n"%(e,t,T.width,T.height,n))
            for x,y in pts:
                o=(y*T.width+x)*n; b=d[o:o+n]
                log.write("  %d,%d %s%s\n"%(x,y,b.hex()," float %.7f"%struct.unpack('<f',b[:4])[0] if n>=4 else ""))
    c.Shutdown()
except Exception: log.write(traceback.format_exc())
log.close(); os._exit(0)
