# da2-nx (2026-12-22): do two draws of the same mesh give the same positions, bit for bit? RDC_EVENTS = "e1,e2"; posdiff.txt
import os, struct, traceback
import renderdoc as rd
OUT=os.environ["RDC_OUT"]; log=open(os.path.join(OUT,"posdiff.txt"),"w")
try:
    cap=rd.OpenCaptureFile(); cap.OpenFile(os.environ["RDC_IN"],"",None)
    r=cap.OpenCapture(rd.ReplayOptions(),None); st,c=r if isinstance(r,tuple) else (0,r)
    pos=[]
    for e in [int(x) for x in os.environ["RDC_EVENTS"].split(",")]:
        c.SetFrameEvent(e,True)
        p=c.GetPipelineState(); m=c.GetPostVSData(0,0,rd.MeshDataStage.VSOut)
        d=c.GetBufferData(m.vertexResourceId,m.vertexByteOffset,0)
        n=len(d)//m.vertexByteStride; pos.append([d[i*m.vertexByteStride:i*m.vertexByteStride+16] for i in range(n)])
        vp=p.GetViewport(0)
        log.write("event %d: %d vertices, stride %d, vs %s, viewport %s %s %s %s z %s %s\n"%(e,n,m.vertexByteStride,p.GetShader(rd.ShaderStage.Vertex),vp.x,vp.y,vp.width,vp.height,vp.minDepth,vp.maxDepth))
    n=min(map(len,pos)); bad=[i for i in range(n) if pos[0][i]!=pos[1][i]]
    log.write("%d of %d vertices differ\n"%(len(bad),n))
    for i in bad[:6]: log.write("  %d %s | %s\n"%(i,struct.unpack('<4f',pos[0][i]),struct.unpack('<4f',pos[1][i])))
    c.Shutdown()
except Exception: log.write(traceback.format_exc())
log.close(); os._exit(0)
