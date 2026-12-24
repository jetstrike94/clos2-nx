# clos2-nx (2026-12-24): the pixel shader's (or vertex shader's) float constants of chosen draws, read at the dynamic offset of the
# vkCmdBindDescriptorSets in force at the draw. RenderDoc's constant views and shader debugger show both stages at one offset when both
# sets are the same descriptor set object (Renut's set 5 = vertex c0.., set 6 = pixel c0..). Run inside qrenderdoc by tools/rdc_run.ps1.
#   RDC_IN, RDC_OUT = folder for ps_consts.txt, RDC_EVENTS = "e1,e2,...", RDC_SET = 6 (default) or 5
import os
import struct
import traceback

import renderdoc as rd

IN, OUT = os.environ.get("RDC_IN"), os.environ.get("RDC_OUT")
EVENTS = [int(e) for e in os.environ.get("RDC_EVENTS", "").split(",") if e.strip()]
SET = int(os.environ.get("RDC_SET", "6"))
log = open(os.path.join(OUT, "ps_consts.txt"), "w")


def say(*parts):
    log.write(" ".join(str(p) for p in parts) + "\n")
    log.flush()


def flatten(actions, out):
    for a in actions:
        out.append(a)
        flatten(a.children, out)
    return out


try:
    cap = rd.OpenCaptureFile()
    if cap.OpenFile(IN, "", None) != rd.ResultCode.Succeeded:
        raise RuntimeError("open file")
    result = cap.OpenCapture(rd.ReplayOptions(), None)
    status, controller = result if isinstance(result, tuple) else (rd.ResultCode.Succeeded, result)
    sfile = controller.GetStructuredFile()
    events = {}
    for a in flatten(controller.GetRootActions(), []):
        for e in a.events:
            events[e.eventId] = e.chunkIndex
    buffers = {}
    for want in EVENTS:
        offset = None
        for e in sorted(k for k in events if k <= want):
            c = sfile.chunks[events[e]]
            if c.name != "vkCmdBindDescriptorSets":
                continue
            first = c.FindChild("firstSet").AsInt()
            count = c.FindChild("pDescriptorSets").NumChildren()
            dyn = c.FindChild("pDynamicOffsets")
            offs = [dyn.GetChild(i).AsInt() for i in range(dyn.NumChildren())]
            if first <= SET < first + count and offs:
                # one dynamic buffer a set from set 5 on
                i = SET - max(first, 5)
                if 0 <= i < len(offs):
                    offset, at, shown = offs[i], e, (first, count, offs)
        say("event", want, "set", SET, "offset", offset, "bound at event", at, "call", shown)
        controller.SetFrameEvent(want, True)
        state = controller.GetPipelineState()
        blocks = state.GetConstantBlocks(rd.ShaderStage.Vertex)
        res = blocks[0].descriptor.resource
        data = controller.GetBufferData(res, offset, 4096)
        for r in range(256):
            v = struct.unpack_from("<4f", data, r * 16)
            if any(v):
                say("  c%d = %.9g %.9g %.9g %.9g" % ((r,) + v))
    controller.Shutdown()
except Exception:
    say(traceback.format_exc())
say("done")
os._exit(0)
