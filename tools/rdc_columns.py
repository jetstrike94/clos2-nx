# clos2-nx (2026-12-24): what the unused columns of the game's targets hold, in a RenderDoc capture (run inside qrenderdoc,
# tools/rdc_run.ps1). For each colour target wider than RDC_COLUMNS: the values right of that column after its last draws.
#   RDC_IN = capture, RDC_OUT = folder for columns.txt, RDC_COLUMNS = "1024" (the first unused column), RDC_WIDTH = "1040",
#   RDC_LAST = "8" (so many of the last draws of each target)
import os
import traceback

import renderdoc as rd

IN = os.environ.get("RDC_IN")
OUT = os.environ.get("RDC_OUT")
FIRST = int(os.environ.get("RDC_COLUMNS", "1024"))
WIDTH = int(os.environ.get("RDC_WIDTH", "1040"))
LAST = int(os.environ.get("RDC_LAST", "8"))
log = open(os.path.join(OUT, "columns.txt"), "w")


def say(*parts):
    log.write(" ".join(str(p) for p in parts) + "\n")
    log.flush()


def main():
    cap = rd.OpenCaptureFile()
    cap.OpenFile(IN, "", None)
    result, controller = cap.OpenCapture(rd.ReplayOptions(), None)
    for t in controller.GetTextures():
        if t.width != WIDTH or t.format.Name().startswith("D"):
            continue
        writes = [u.eventId for u in controller.GetUsage(t.resourceId) if u.usage == rd.ResourceUsage.ColorTarget]
        say("== tex", int(t.resourceId), t.width, t.height, t.format.Name(), "drawn", len(writes), "times")
        size = t.format.compCount * t.format.compByteWidth
        for event in writes[-LAST:]:
            controller.SetFrameEvent(event, True)
            shader = controller.GetPipelineState().GetShader(rd.ShaderStage.Pixel)
            raw = controller.GetTextureData(t.resourceId, rd.Subresource())
            pitch = len(raw) // t.height
            size = pitch // t.width
            kinds = {}
            for y in range(t.height):
                row = raw[y * pitch + FIRST * size:(y + 1) * pitch]
                for i in range(0, len(row), size):
                    kinds[row[i:i + size]] = kinds.get(row[i:i + size], 0) + 1
            say("  event", event, "ps", int(shader), "unused columns:", len(kinds), "values,",
                [(k.hex(), n) for k, n in sorted(kinds.items(), key=lambda v: -v[1])[:4]])
            if event == writes[-1]:
                for y in (60, 270, 500):
                    p = y * pitch + (FIRST - 3) * size
                    say("    row", y, "columns", FIRST - 3, "to", FIRST + 3, [raw[p + i * size:p + (i + 1) * size].hex() for i in range(7)])
    controller.Shutdown()
    cap.Shutdown()


try:
    main()
except Exception:
    say(traceback.format_exc())
say("done")
os._exit(0)
