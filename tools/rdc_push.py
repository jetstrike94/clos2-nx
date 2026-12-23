import os, struct, renderdoc as rd
log=open(os.path.join(os.environ["RDC_OUT"],"push.txt"),"w")
cap=rd.OpenCaptureFile(); cap.OpenFile(os.environ["RDC_IN"],"",None); r=cap.OpenCapture(rd.ReplayOptions(),None); c=r[1] if isinstance(r,tuple) else r
tex={t.resourceId:t for t in c.GetTextures()}
def fl(a,o):
    for x in a: o.append(x); fl(x.children,o)
    return o
for a in fl(c.GetRootActions(),[]):
    if a.flags & rd.ActionFlags.Drawcall and a.numIndices==3:
        c.SetFrameEvent(a.eventId,False); vk=c.GetVulkanPipelineState()
        b=bytes(vk.pushconsts)
        t=tex.get(a.outputs[0]) or tex.get(a.depthOut)
        log.write("%d %s %s depth=%d %s\n"%(a.eventId,"%dx%d"%(t.width,t.height) if t else "-",t.format.Name() if t else "",a.outputs[0] not in tex,struct.unpack_from("<4f2I2f",b) if len(b)>=32 else len(b)))
log.close(); os._exit(0)
