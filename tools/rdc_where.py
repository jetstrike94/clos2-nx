# clos2-nx (2026-12-23): where draws that pass no sample land: the clip-space box of a sample of them (post-VS positions).
# RDC_IN = capture, RDC_OUT = folder that already has hidden_draws.txt (tools/rdc_hidden.py); writes where.txt.
import os
import struct
import traceback

import renderdoc as rd

out = os.environ["RDC_OUT"]
log = open(os.path.join(out, "where.txt"), "w")
try:
    cap = rd.OpenCaptureFile()
    cap.OpenFile(os.environ["RDC_IN"], "", None)
    r = cap.OpenCapture(rd.ReplayOptions(), None)
    c = r[1] if isinstance(r, tuple) else r
    rows = [l.split() for l in open(os.path.join(out, "hidden_draws.txt"))]
    big = {}
    for l in rows:
        big.setdefault((l[1], l[2]), []).append(l)
    main = max(big.values(), key=lambda q: sum(int(l[6]) for l in q))
    zero = [l for l in main if l[-1] == "0"]
    seen = [l for l in main if l[-1] != "0"]
    step = max(1, len(zero) // 120)
    tally = {}
    for name, part in (("hidden", zero[::step]), ("seen", seen[:: max(1, len(seen) // 30)])):
        for l in part:
            ev = int(l[0])
            c.SetFrameEvent(ev, False)
            m = c.GetPostVSData(0, 0, rd.MeshDataStage.VSOut)
            if m.vertexResourceId == rd.ResourceId.Null() or m.numIndices == 0:
                tally[(name, "no data")] = tally.get((name, "no data"), 0) + 1
                continue
            if m.indexResourceId != rd.ResourceId.Null() and m.indexByteStride:
                ib = bytes(c.GetBufferData(m.indexResourceId, m.indexByteOffset, m.numIndices * m.indexByteStride))
                f = "<%d%s" % (len(ib) // m.indexByteStride, "H" if m.indexByteStride == 2 else "I")
                idx = sorted(set(struct.unpack(f, ib)))
                idx = [i for i in idx if i not in (0xFFFF, 0xFFFFFFFF)]
            else:
                idx = list(range(m.numIndices))
            hi = max(idx)
            data = bytes(c.GetBufferData(m.vertexResourceId, m.vertexByteOffset, (hi + 1 + max(0, m.baseVertex)) * m.vertexByteStride))
            pos = []
            for i in idx[:: max(1, len(idx) // 400)]:
                o = (i + m.baseVertex) * m.vertexByteStride
                if 0 <= o and o + 16 <= len(data):
                    pos.append(struct.unpack_from("<4f", data, o))
            if not pos:
                continue
            w = "on screen"
            if all(p[0] < -p[3] for p in pos): w = "left"
            elif all(p[0] > p[3] for p in pos): w = "right"
            elif all(p[1] < -p[3] for p in pos): w = "one side in y-"
            elif all(p[1] > p[3] for p in pos): w = "one side in y+"
            elif all(p[3] <= 0 for p in pos): w = "behind"
            elif all(p[2] < 0 for p in pos): w = "z before 0"
            elif all(p[2] > p[3] for p in pos): w = "z beyond far"
            tally[(name, w)] = tally.get((name, w), 0) + 1
            n = [p for p in pos if p[3] > 0]
            b = [min(p[0] / p[3] for p in n), max(p[0] / p[3] for p in n), min(p[1] / p[3] for p in n), max(p[1] / p[3] for p in n),
                 min(p[2] / p[3] for p in n), max(p[2] / p[3] for p in n), min(p[3] for p in n), max(p[3] for p in n)] if n else []
            log.write("%s ev %d vs %s prim %s samples %s: %s | %s\n" % (name, ev, l[6], l[8], l[10], w, " ".join("%.3g" % q for q in b)))
    log.write("%s\n" % sorted(tally.items()))
except Exception:
    log.write(traceback.format_exc())
log.flush()
os._exit(0)
