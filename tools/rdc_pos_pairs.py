# da2-nx (2026-12-22): every mesh a frame draws more than once with different vertex shaders: are its positions the same, bit
# for bit? (A later pass with LESSEQUAL or EQUAL needs them so.) Run inside qrenderdoc like rdc_passes.py: RDC_IN, RDC_OUT;
# RDC_MIN = the fewest indices of a mesh looked at (default 300), RDC_MAX = meshes looked at (default 60). -> pospairs.txt
import os, struct, traceback
import renderdoc as rd
OUT = os.environ["RDC_OUT"]
log = open(os.path.join(OUT, "pospairs.txt"), "w")
MIN, MAX = int(os.environ.get("RDC_MIN", "300")), int(os.environ.get("RDC_MAX", "60"))


def flat(actions, out):
    for a in actions:
        out.append(a)
        flat(a.children, out)


try:
    cap = rd.OpenCaptureFile()
    cap.OpenFile(os.environ["RDC_IN"], "", None)
    r = cap.OpenCapture(rd.ReplayOptions(), None)
    c = r[1] if isinstance(r, tuple) else r
    acts = []
    flat(c.GetRootActions(), acts)
    # First by what the action itself says (no replay); only those that come twice are looked at in the pipeline.
    first = {}
    for a in acts:
        if (a.flags & rd.ActionFlags.Drawcall) and a.numIndices >= MIN:
            first.setdefault((a.numIndices, a.indexOffset, a.baseVertex), []).append(a)
    groups = {}
    todo = sorted((v for v in first.values() if len(v) > 1), key=lambda v: -v[0].numIndices)[:MAX]
    for v in todo:
        for a in v[:6]:
            c.SetFrameEvent(a.eventId, False)
            p = c.GetPipelineState()
            key = (a.numIndices, a.indexOffset, a.baseVertex, str(p.GetIBuffer().resourceId), p.GetIBuffer().byteOffset)
            groups.setdefault(key, []).append((a.eventId, str(p.GetShader(rd.ShaderStage.Vertex)), p.GetViewport(0).width))
    log.write("%d draws, %d sizes that come twice, %d looked at\n" % (len(acts), sum(len(v) > 1 for v in first.values()), len(todo)))
    log.flush()
    looked = bad_pairs = same = 0
    for key, evs in sorted(groups.items(), key=lambda kv: -kv[0][0]):
        # One event a (shader, viewport width): the shadow passes' positions are another camera's.
        seen = {}
        for e, vs, w in evs:
            seen.setdefault((w, vs), e)
        by_width = {}
        for (w, vs), e in seen.items():
            by_width.setdefault(w, []).append((e, vs))
        for w, lst in by_width.items():
            if len(lst) < 2 or looked >= MAX:
                continue
            looked += 1
            pos = []
            for e, vs in lst:
                c.SetFrameEvent(e, True)
                m = c.GetPostVSData(0, 0, rd.MeshDataStage.VSOut)
                d = bytes(c.GetBufferData(m.vertexResourceId, m.vertexByteOffset, 0))
                s = m.vertexByteStride
                pos.append([d[i * s:i * s + 16] for i in range(len(d) // s)] if s else [])
            for k in range(1, len(pos)):
                n = min(len(pos[0]), len(pos[k]))
                bad = [i for i in range(n) if pos[0][i] != pos[k][i]]
                far = 0
                for i in bad:
                    x, y = struct.unpack('<4f', pos[0][i]), struct.unpack('<4f', pos[k][i])
                    if max(abs(u - v) for u, v in zip(x, y)) > 1e-3 * max(1.0, abs(x[3])):
                        far += 1
                if n and far > n // 2:
                    log.write("%d indices, events %d %d: another camera or pose\n" % (key[0], lst[0][0], lst[k][0]))
                    continue
                same += not bad
                bad_pairs += bool(bad)
                log.write("%d indices, events %d %d (%s %s): %d of %d vertices differ\n" % (
                    key[0], lst[0][0], lst[k][0], lst[0][1], lst[k][1], len(bad), n))
    log.write("%d meshes looked at: %d pairs the same, %d differ\n" % (looked, same, bad_pairs))
    c.Shutdown()
except Exception:
    log.write(traceback.format_exc())
log.close()
os._exit(0)
