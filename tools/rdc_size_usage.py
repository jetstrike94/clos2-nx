# clos2-nx (2026-12-24): every use of the textures of chosen sizes in a RenderDoc capture (run inside qrenderdoc, like
# rdc_bindings.py; tools/rdc_run.ps1 sets the environment), and what the pixel shader of chosen draws reads.
#   RDC_IN = capture, RDC_OUT = folder for size_usage.txt, RDC_SIZES = "1040x720,..." (none: every size once),
#   RDC_EVENTS = "332,..." (the pixel shader's textures at those draws, by RenderDoc's descriptor accesses)
import os
import traceback

import renderdoc as rd

IN = os.environ.get("RDC_IN")
OUT = os.environ.get("RDC_OUT")
SIZES = {s.strip() for s in os.environ.get("RDC_SIZES", "").split(",") if s.strip()}
EVENTS = [int(e) for e in os.environ.get("RDC_EVENTS", "").split(",") if e.strip()]
log = open(os.path.join(OUT, "size_usage.txt"), "w")


def say(*parts):
    log.write(" ".join(str(p) for p in parts) + "\n")
    log.flush()


def main():
    cap = rd.OpenCaptureFile()
    cap.OpenFile(IN, "", None)
    result, controller = cap.OpenCapture(rd.ReplayOptions(), None)
    names = {}

    def walk(actions):
        for a in actions:
            names[a.eventId] = "%s idx %d outs %s" % (a.GetName(controller.GetStructuredFile()), a.numIndices,
                                                      [int(o) for o in a.outputs if int(o)])
            walk(a.children)

    walk(controller.GetRootActions())
    textures = {t.resourceId: t for t in controller.GetTextures()}
    if not SIZES:
        sizes = {}
        for t in textures.values():
            sizes["%dx%d %s" % (t.width, t.height, t.format.Name())] = sizes.get("%dx%d %s" % (t.width, t.height, t.format.Name()), 0) + 1
        for s, n in sorted(sizes.items()):
            say(n, s)
    for rid, t in textures.items():
        if "%dx%d" % (t.width, t.height) not in SIZES:
            continue
        say("== tex %d %dx%d %s mips %d" % (int(rid), t.width, t.height, t.format.Name(), t.mips))
        for u in controller.GetUsage(rid):
            say("   ", u.eventId, str(u.usage), names.get(u.eventId, ""))
    for e in EVENTS:
        controller.SetFrameEvent(e, True)
        say("-- event", e, names.get(e, ""))
        state = controller.GetPipelineState()
        for d in state.GetReadOnlyResources(rd.ShaderStage.Pixel, True):
            r = getattr(d, "descriptor", d)
            rid = getattr(r, "resource", None)
            t = textures.get(rid)
            if t is not None:
                say("    reads tex %d %dx%d %s" % (int(rid), t.width, t.height, t.format.Name()))
        for d in state.GetSamplers(rd.ShaderStage.Pixel, True):
            smp = getattr(d, "sampler", None)
            if smp is not None:
                say("    sampler", smp.filter.minify, smp.filter.magnify, smp.filter.mip, smp.addressU, smp.addressV)
        vp = state.GetViewport(0)
        sc = state.GetScissor(0)
        say("    viewport", vp.x, vp.y, vp.width, vp.height, "scissor", sc.x, sc.y, sc.width, sc.height)
        try:
            mesh = controller.GetPostVSData(0, 0, rd.MeshDataStage.VSOut)
            import struct
            data = controller.GetBufferData(mesh.vertexResourceId, mesh.vertexByteOffset, mesh.vertexByteStride * 6)
            for i in range(min(6, len(data) // max(1, mesh.vertexByteStride))):
                n = min(24, mesh.vertexByteStride // 4)
                say("    out", ["%.6f" % v for v in struct.unpack_from("%df" % n, data, i * mesh.vertexByteStride)])
        except Exception:
            say(traceback.format_exc())
    controller.Shutdown()
    cap.Shutdown()
    say("done")


try:
    main()
except Exception:
    say(traceback.format_exc())
os._exit(0)
