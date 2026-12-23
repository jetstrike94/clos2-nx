# clos2-nx (2026-12-24): the value range of every depth slice of a volume texture of a RenderDoc capture (run inside
# qrenderdoc, like rdc_passes.py): a volume whose upload filled only some slices.
#   RDC_IN = capture, RDC_OUT = folder for slices.txt, RDC_TEXTURES = "id;id;...", RDC_EVENT = event to look at,
#   RDC_MIP = mip level (default 0)
import os
import traceback

import renderdoc as rd

log = open(os.path.join(os.environ["RDC_OUT"], "slices.txt"), "w")


def say(*parts):
    log.write(" ".join(str(p) for p in parts) + "\n")
    log.flush()


try:
    cap = rd.OpenCaptureFile()
    cap.OpenFile(os.environ["RDC_IN"], "", None)
    result, c = cap.OpenCapture(rd.ReplayOptions(), None)
    c.SetFrameEvent(int(os.environ.get("RDC_EVENT", "0")), True)
    mip = int(os.environ.get("RDC_MIP", "0"))
    wanted = [t.strip() for t in os.environ["RDC_TEXTURES"].split(";") if t.strip()]
    for t in c.GetTextures():
        if str(t.resourceId).split("::")[-1] not in wanted:
            continue
        say(t.resourceId, t.width, t.height, t.depth, t.format.Name(), "mip", mip)
        for z in range(max(1, t.depth >> mip)):
            sub = rd.Subresource(mip, z, 0)
            lo, hi = c.GetMinMax(t.resourceId, sub, rd.CompType.Typeless)
            data = bytes(c.GetTextureData(t.resourceId, sub))
            n = max(1, len(data) // max(1, t.depth >> mip)) if len(data) > (t.width >> mip) * (t.height >> mip) * 4 else len(data)
            part = data[z * n:(z + 1) * n] if n != len(data) else data
            say("  slice", z, "min %.3f max %.3f" % (lo.floatValue[0], hi.floatValue[0]), "bytes", len(data), "mean %.1f" % (sum(part[:4096]) / max(1, len(part[:4096]))),
                "zero" if not any(part) else "")
    c.Shutdown()
except Exception:
    say(traceback.format_exc())
say("done")
log.close()
os._exit(0)
