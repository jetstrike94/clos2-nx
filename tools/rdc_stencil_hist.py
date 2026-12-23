# da2-nx (2026-12-22): how many texels of a depth-words texture (8_8_8_8 view of a depth resolve) hold each stencil value
# (the word's low byte), to see which bits a restore has to bring back. RDC_EVENTS, RDC_TEX as rdc_words.py; hist.txt
import os, traceback, collections
import renderdoc as rd
OUT=os.environ["RDC_OUT"]; log=open(os.path.join(OUT,"hist.txt"),"w")
try:
    cap=rd.OpenCaptureFile(); cap.OpenFile(os.environ["RDC_IN"],"",None)
    r=cap.OpenCapture(rd.ReplayOptions(),None); st,c=r if isinstance(r,tuple) else (0,r)
    tex={int(str(t.resourceId).split('::')[-1]):t for t in c.GetTextures()}
    for e in map(int,os.environ["RDC_EVENTS"].split(',')):
        c.SetFrameEvent(e,True)
        for t in map(int,os.environ["RDC_TEX"].split(',')):
            T=tex[t]; d=c.GetTextureData(T.resourceId,rd.Subresource(0,0,0))
            log.write("event %d tex %d %dx%d: %s\n"%(e,t,T.width,T.height,sorted(collections.Counter(d[0::4]).items())))
    c.Shutdown()
except Exception: log.write(traceback.format_exc())
log.close(); os._exit(0)
