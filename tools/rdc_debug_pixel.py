# shadow-nx (2026-12-14): RenderDoc's shader debugger on one pixel of one draw (run inside qrenderdoc; tools/rdc_run.ps1
# sets the environment): the values the pixel shader's SPIR-V ids take, as the replay computes them with the draw's
# real bindings (dynamic offsets included). For constants a stage reads where the descriptor views disagree.
#   RDC_IN = capture, RDC_OUT = folder for debug_pixel.txt, RDC_EVENT = event, RDC_PIXEL = "x,y",
#   RDC_VARS = "_157,_256" (ids to print; empty: every id written, last value)
import os
import traceback

import renderdoc as rd

IN = os.environ.get("RDC_IN")
OUT = os.environ.get("RDC_OUT")
EVENT = int(os.environ.get("RDC_EVENT", "0"))
X, Y = [int(v) for v in os.environ.get("RDC_PIXEL", "0,0").split(",")]
VARS = [v for v in os.environ.get("RDC_VARS", "").split(",") if v.strip()]
log = open(os.path.join(OUT, "debug_pixel.txt"), "w")


def say(*parts):
    log.write(" ".join(str(p) for p in parts) + "\n")
    log.flush()


def show(var):
    n = var.columns * max(var.rows, 1)
    if var.type in (rd.VarType.Float, rd.VarType.Half, rd.VarType.Double):
        vals = list(var.value.f32v[:n])
    elif var.type in (rd.VarType.SInt,):
        vals = list(var.value.s32v[:n])
    else:
        vals = list(var.value.u32v[:n])
    return " ".join("%.6g" % v if isinstance(v, float) else str(v) for v in vals)


try:
    cap = rd.OpenCaptureFile()
    if cap.OpenFile(IN, "", None) != rd.ResultCode.Succeeded:
        raise RuntimeError("open file")
    result = cap.OpenCapture(rd.ReplayOptions(), None)
    status, controller = result if isinstance(result, tuple) else (rd.ResultCode.Succeeded, result)
    controller.SetFrameEvent(EVENT, True)
    inputs = rd.DebugPixelInputs()
    trace = controller.DebugPixel(X, Y, inputs)
    if trace is None or trace.debugger is None:
        say("no trace (pixel not covered, or debugging not supported)")
    else:
        last = {}
        steps = 0
        while True:
            states = controller.ContinueDebug(trace.debugger)
            if not states:
                break
            for s in states:
                steps += 1
                for ch in s.changes:
                    v = ch.after
                    if v.name:
                        last[v.name] = show(v)
        say("event %d pixel %d,%d: %d steps, %d ids" % (EVENT, X, Y, steps, len(last)))
        names = VARS if VARS else sorted(last)
        for name in names:
            say("  %s = %s" % (name, last.get(name, "(not written)")))
        controller.FreeTrace(trace)
    controller.Shutdown()
    cap.Shutdown()
    say("done")
except Exception:
    say("ERROR", traceback.format_exc())
log.close()
os._exit(0)
