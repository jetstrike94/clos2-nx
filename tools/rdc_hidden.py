# clos2-nx (2026-12-23): draws that show nothing. Per pass (colour target + depth target) of a capture: draws, vertices and
# primitives, and how much of them belongs to draws with no sample passed. Run by tools/rdc_run.ps1.
# RDC_IN = capture, RDC_OUT = folder for hidden.txt (totals) and hidden_draws.txt (one line a draw).
import os
import traceback

import renderdoc as rd

out = os.environ["RDC_OUT"]
log = open(os.path.join(out, "hidden.txt"), "w")
each = open(os.path.join(out, "hidden_draws.txt"), "w")


def flatten(actions, to):
    for a in actions:
        to.append(a)
        flatten(a.children, to)
    return to


try:
    cap = rd.OpenCaptureFile()
    cap.OpenFile(os.environ["RDC_IN"], "", None)
    r = cap.OpenCapture(rd.ReplayOptions(), None)
    c = r[1] if isinstance(r, tuple) else r
    want = [rd.GPUCounter.SamplesPassed, rd.GPUCounter.VSInvocations, rd.GPUCounter.RasterizedPrimitives]
    have = list(c.EnumerateCounters())
    want = [w for w in want if w in have]
    desc = {w: c.DescribeCounter(w) for w in want}
    v = {}
    for x in c.FetchCounters(want):
        k = rd.GPUCounter(x.counter)
        v[(x.eventId, k)] = x.value.u64 if desc[k].resultByteWidth == 8 else x.value.u32
    passes = {}
    for a in flatten(c.GetRootActions(), []):
        if not a.flags & rd.ActionFlags.Drawcall:
            continue
        key = ("%s" % [str(o) for o in a.outputs if o != rd.ResourceId.Null()], str(a.depthOut))
        s = v.get((a.eventId, rd.GPUCounter.SamplesPassed), 0)
        n = v.get((a.eventId, rd.GPUCounter.VSInvocations), 0)
        p = v.get((a.eventId, rd.GPUCounter.RasterizedPrimitives), 0)
        t = passes.setdefault(key, [a.eventId, 0, 0, 0, 0, 0, 0, 0])
        t[7] = a.eventId
        t[1] += 1
        t[2] += n
        t[3] += p
        if s == 0:
            t[4] += 1
            t[5] += n
            t[6] += p
        each.write("%d %s %s idx %d vs %d prim %d samples %d\n" % (a.eventId, key[0].replace(" ", ""), key[1].replace(" ", ""), a.numIndices, n, p, s))
    for k, t in sorted(passes.items(), key=lambda i: -i[1][2]):
        log.write("ev %d-%d %s depth %s: draws %d vs %d prims %d | no sample: draws %d vs %d prims %d (%.0f%% of vs)\n"
                  % (t[0], t[7], k[0], k[1], t[1], t[2], t[3], t[4], t[5], t[6], 100.0 * t[5] / max(1, t[2])))
except Exception:
    log.write(traceback.format_exc())
log.flush()
each.flush()
os._exit(0)
