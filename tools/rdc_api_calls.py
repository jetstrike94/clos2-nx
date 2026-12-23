# shadow-nx (2026-12-14): the API calls recorded between two events of a RenderDoc capture, with their parameters
# (run inside qrenderdoc; tools/rdc_run.ps1 sets the environment). For following which descriptor sets and dynamic
# offsets a draw really had bound (vkCmdBindDescriptorSets) when the pipeline-state views disagree.
#   RDC_IN = capture, RDC_OUT = folder for api_calls.txt, RDC_FIRST / RDC_LAST = events, RDC_MATCH = "BindDescriptor"
#   (substring of the call names to print; empty: all)
import os
import traceback

import renderdoc as rd

IN = os.environ.get("RDC_IN")
OUT = os.environ.get("RDC_OUT")
FIRST = int(os.environ.get("RDC_FIRST", "0"))
LAST = int(os.environ.get("RDC_LAST", "1000000000"))
MATCH = os.environ.get("RDC_MATCH", "")
log = open(os.path.join(OUT, "api_calls.txt"), "w")


def say(*parts):
    log.write(" ".join(str(p) for p in parts) + "\n")
    log.flush()


def flat(obj, depth=0):
    """A structured object's value as one short string."""
    if obj.NumChildren() == 0:
        try:
            if obj.type.basetype in (rd.SDBasic.UnsignedInteger, rd.SDBasic.Enum):
                return str(obj.AsInt())
            if obj.type.basetype == rd.SDBasic.SignedInteger:
                return str(obj.AsInt())
            if obj.type.basetype == rd.SDBasic.Float:
                return "%g" % obj.AsFloat()
            if obj.type.basetype == rd.SDBasic.Resource:
                return "res%d" % int(obj.AsResourceId())
            if obj.type.basetype == rd.SDBasic.String:
                return obj.AsString()
        except Exception:
            pass
        return obj.type.name
    if depth > 2:
        return "{...}"
    return "{" + ", ".join("%s=%s" % (obj.GetChild(i).name, flat(obj.GetChild(i), depth + 1))
                           for i in range(obj.NumChildren())) + "}"


try:
    cap = rd.OpenCaptureFile()
    if cap.OpenFile(IN, "", None) != rd.ResultCode.Succeeded:
        raise RuntimeError("open file")
    result = cap.OpenCapture(rd.ReplayOptions(), None)
    status, controller = result if isinstance(result, tuple) else (rd.ResultCode.Succeeded, result)
    sf = controller.GetStructuredFile()

    def walk(actions):
        for a in actions:
            if FIRST <= a.eventId <= LAST:
                for ev in a.events:
                    if ev.eventId < FIRST or ev.eventId > LAST:
                        continue
                    chunk = sf.chunks[ev.chunkIndex]
                    if MATCH and MATCH not in chunk.name:
                        continue
                    args = ", ".join("%s=%s" % (chunk.GetChild(i).name, flat(chunk.GetChild(i)))
                                     for i in range(chunk.NumChildren()))
                    say("event %d %s(%s)" % (ev.eventId, chunk.name, args))
            walk(a.children)

    walk(controller.GetRootActions())
    controller.Shutdown()
    cap.Shutdown()
    say("done")
except Exception:
    say("ERROR", traceback.format_exc())
log.close()
os._exit(0)
