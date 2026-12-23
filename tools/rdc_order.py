# clos2-nx (2026-12-23): the visible pass's draws in order, to see whether they come front to back. One line a draw: event, pixel shader,
# vertex shader, vertices, pixels shaded, samples that passed, the nearest and farthest view depth (w) of its vertices, and its state.
# Run by tools/rdc_run.ps1: RDC_IN = capture, RDC_OUT = folder for order.txt.
import os
import struct
import traceback

import renderdoc as rd

log = open(os.path.join(os.environ["RDC_OUT"], "order.txt"), "w")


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
    want = [rd.GPUCounter.PSInvocations, rd.GPUCounter.SamplesPassed, rd.GPUCounter.VSInvocations]
    v = {}
    for x in c.FetchCounters(want):
        v[(x.eventId, rd.GPUCounter(x.counter))] = x.value.u64
    n = 0
    for a in flatten(c.GetRootActions(), []):
        if not a.flags & rd.ActionFlags.Drawcall or a.outputs[0] not in tex:
            continue
        t = tex[a.outputs[0]]
        if (t.width, t.height) != (1280, 512) or a.depthOut == rd.ResourceId.Null():
            continue
        c.SetFrameEvent(a.eventId, False)
        p = c.GetPipelineState()
        m = c.GetPostVSData(0, 0, rd.MeshDataStage.VSOut)
        lo, hi = 1e9, -1e9
        if m.vertexResourceId != rd.ResourceId.Null() and m.numIndices:
            size = min(m.numIndices * m.vertexByteStride, 4 << 20)
            data = c.GetBufferData(m.vertexResourceId, m.vertexByteOffset, size)
            for i in range(0, len(data) - 15, m.vertexByteStride * max(1, len(data) // m.vertexByteStride // 400)):
                w = struct.unpack_from("<f", data, i + 12)[0]
                lo, hi = min(lo, w), max(hi, w)
        vk = c.GetVulkanPipelineState()
        ds = vk.depthStencil
        blend = p.GetColorBlends()[0].enabled if p.GetColorBlends() else False
        log.write("%d %s %s %d %d %d %d %.1f %.1f test%d write%d %s blend%d sten%d cull %s\n" % (
            a.eventId, str(p.GetShader(rd.ShaderStage.Pixel)).split("::")[-1], str(p.GetShader(rd.ShaderStage.Vertex)).split("::")[-1],
            a.numIndices, v.get((a.eventId, want[2]), 0), v.get((a.eventId, want[0]), 0), v.get((a.eventId, want[1]), 0), lo, hi,
            ds.depthTestEnable, ds.depthWriteEnable, str(ds.depthFunction).split(".")[-1], blend, ds.stencilTestEnable,
            str(vk.rasterizer.cullMode).split(".")[-1]))
        n += 1
    log.write("done %d\n" % n)
except Exception:
    log.write(traceback.format_exc())
log.flush()
os._exit(0)
