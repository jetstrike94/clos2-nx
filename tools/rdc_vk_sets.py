# shadow-nx (2026-12-14): the Vulkan descriptor sets bound at chosen events of a RenderDoc capture, with each buffer
# descriptor's resource, offset and size as the replay resolves them (dynamic offsets included), and the first
# registers' floats read there. For the case where GetConstantBlocks shows two stages' constant sets at one offset:
# whether they are one buffer region or the replay's view of a dynamic one.
#   RDC_IN = capture, RDC_OUT = folder for vk_sets.txt, RDC_EVENTS = "e1,e2,...", RDC_REGS = "254,255,26" (registers)
import os
import struct
import traceback

import renderdoc as rd

IN = os.environ.get("RDC_IN")
OUT = os.environ.get("RDC_OUT")
EVENTS = [int(e) for e in os.environ.get("RDC_EVENTS", "").split(",") if e.strip()]
REGS = [int(r) for r in os.environ.get("RDC_REGS", "254,255").split(",") if r.strip()]
log = open(os.path.join(OUT, "vk_sets.txt"), "w")


def say(*parts):
    log.write(" ".join(str(p) for p in parts) + "\n")
    log.flush()


try:
    cap = rd.OpenCaptureFile()
    if cap.OpenFile(IN, "", None) != rd.ResultCode.Succeeded:
        raise RuntimeError("open file")
    result = cap.OpenCapture(rd.ReplayOptions(), None)
    status, controller = result if isinstance(result, tuple) else (rd.ResultCode.Succeeded, result)
    for ev in EVENTS:
        controller.SetFrameEvent(ev, True)
        st = controller.GetPipelineState()
        say("event", ev)
        for stage, label in ((rd.ShaderStage.Vertex, "vs"), (rd.ShaderStage.Pixel, "ps")):
            refl = st.GetShaderReflection(stage)
            if refl is None:
                continue
            for i, cb in enumerate(refl.constantBlocks):
                say("  %s block %d name %s set %d binding %d" % (label, i, cb.name, cb.fixedBindSetOrSpace,
                                                                  cb.fixedBindNumber))
        # Every descriptor the pipeline can read, as the replay resolves it.
        try:
            accesses = controller.GetDescriptorAccess()
        except Exception as e:
            accesses = []
            say("  GetDescriptorAccess ?", e)
        for a in accesses:
            if a.type not in (rd.DescriptorType.ConstantBuffer,):
                continue
            descs = controller.GetDescriptors(a.descriptorStore, [rd.DescriptorRange(a)])
            for d in descs:
                say("  access stage %s index %d store %d -> resource %d offset %d size %d" %
                    (str(a.stage), a.index, int(a.descriptorStore), int(d.resource), d.byteOffset, d.byteSize))
                for r in REGS:
                    try:
                        raw = controller.GetBufferData(d.resource, d.byteOffset + r * 16, 16)
                        say("      c%d = %s" % (r, " ".join("%.6g" % v for v in struct.unpack("<4f", raw))))
                    except Exception as e:
                        say("      c%d ? %s" % (r, e))
    controller.Shutdown()
    cap.Shutdown()
    say("done")
except Exception:
    say("ERROR", traceback.format_exc())
log.close()
os._exit(0)
