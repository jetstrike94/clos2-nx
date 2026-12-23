# clos2-nx (2026-12-23): the visibility library's test boxes in a capture and how many samples each passed (run by tools/rdc_run.ps1).
# RDC_IN = capture, RDC_OUT = folder for boxes.txt. One line a draw of the depth-only pass: event, indices, instances, samples, VS, depth write.
import os
import traceback

import renderdoc as rd

log = open(os.path.join(os.environ["RDC_OUT"], "boxes.txt"), "w")


def flatten(actions, out):
    for a in actions:
        out.append(a)
        flatten(a.children, out)
    return out


try:
    cap = rd.OpenCaptureFile()
    cap.OpenFile(os.environ["RDC_IN"], "", None)
    r = cap.OpenCapture(rd.ReplayOptions(), None)
    c = r[1] if isinstance(r, tuple) else r
    want = [rd.GPUCounter.SamplesPassed, rd.GPUCounter.VSInvocations]
    desc = {w: c.DescribeCounter(w) for w in want}
    v = {}
    for x in c.FetchCounters(want):
        k = rd.GPUCounter(x.counter)
        v[(x.eventId, k)] = x.value.u64 if desc[k].resultByteWidth == 8 else x.value.u32
    n = 0
    for a in flatten(c.GetRootActions(), []):
        if not a.flags & rd.ActionFlags.Drawcall:
            continue
        colour = any(o != rd.ResourceId.Null() for o in a.outputs)
        if colour or a.depthOut == rd.ResourceId.Null():
            continue
        extra = ""
        if a.numIndices <= 60:
            c.SetFrameEvent(a.eventId, False)
            p = c.GetPipelineState()
            s = p.GetDepthTestState() if hasattr(p, "GetDepthTestState") else None
            if s is None:
                try:
                    s = c.GetVulkanPipelineState().depthStencil
                except Exception:
                    s = None
            if s is None or not hasattr(s, "depthWriteEnable"):
                try:
                    s = c.GetD3D12PipelineState().outputMerger.depthStencilState
                except Exception:
                    pass
            extra = "write %s func %s" % (getattr(s, "depthWriteEnable", getattr(s, "depthWrites", "?")), getattr(s, "depthFunction", "?"))
        log.write("%d %s idx %d inst %d samples %d vs %d %s\n" % (a.eventId, a.depthOut, a.numIndices, a.numInstances, v.get((a.eventId, want[0]), 0), v.get((a.eventId, want[1]), 0), extra))
        n += 1
    log.write("total %d\n" % n)
except Exception:
    log.write(traceback.format_exc())
log.flush()
os._exit(0)
