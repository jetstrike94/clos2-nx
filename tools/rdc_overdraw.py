# clos2-nx (2026-12-23): pixel shader invocations and vertices of each pass of a capture (run inside qrenderdoc by tools/rdc_run.ps1): what
# a depth pass saves the visible pass. RDC_IN = capture, RDC_OUT = folder for overdraw.txt.
import os
import traceback

import renderdoc as rd

log = open(os.path.join(os.environ["RDC_OUT"], "overdraw.txt"), "w")


def say(*p):
    log.write(" ".join(str(x) for x in p) + "\n")
    log.flush()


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
    tex = {t.resourceId: t for t in c.GetTextures()}
    want = [rd.GPUCounter.PSInvocations, rd.GPUCounter.SamplesPassed, rd.GPUCounter.VSInvocations, rd.GPUCounter.EventGPUDuration]
    have = c.EnumerateCounters()
    want = [w for w in want if w in have]
    desc = {w: c.DescribeCounter(w) for w in want}
    values = {}
    for v in c.FetchCounters(want):
        k = rd.GPUCounter(v.counter)
        d = desc[k]
        values[(v.eventId, k)] = v.value.d if d.resultType == rd.CompType.Float and d.resultByteWidth == 8 else v.value.f if d.resultType == rd.CompType.Float else v.value.u64 if d.resultByteWidth == 8 else v.value.u32
    groups = []
    for a in flatten(c.GetRootActions(), []):
        if a.flags & rd.ActionFlags.Drawcall:
            key = (tuple(o for o in a.outputs if o in tex), a.depthOut)
            if not groups or groups[-1][0] != key:
                groups.append((key, []))
            groups[-1][1].append(a.eventId)
    name = lambda i: "-" if i not in tex else "%dx%d %s" % (tex[i].width, tex[i].height, tex[i].format.Name())
    for key, evs in groups:
        s = {w: sum(values.get((e, w), 0) for e in evs) for w in want}
        say("%5d draws [%s] depth %s: " % (len(evs), ", ".join(name(o) for o in key[0]), name(key[1])) +
            ", ".join("%s %s" % (str(w).split(".")[-1], "%.3f ms" % (s[w] * 1000) if w == rd.GPUCounter.EventGPUDuration else "%d" % s[w]) for w in want))
except Exception:
    say(traceback.format_exc())
os._exit(0)
