# clos2-nx (2026-12-23): the passes of a capture with their depth state, and every use of each depth picture and of what is copied from
# it (run inside qrenderdoc by tools/rdc_run.ps1): what a depth-only pass is for. RDC_IN = capture, RDC_OUT = folder for depth_use.txt.
import collections
import os
import traceback

import renderdoc as rd

log = open(os.path.join(os.environ["RDC_OUT"], "depth_use.txt"), "w")


def say(*p):
    log.write(" ".join(str(x) for x in p) + "\n")
    log.flush()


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
    sf = c.GetStructuredFile()
    tex = {t.resourceId: t for t in c.GetTextures()}
    acts = flatten(c.GetRootActions(), [])
    name = lambda i: "-" if i not in tex else "%s %dx%dx%d %s" % (str(i).split("::")[-1], tex[i].width, tex[i].height, tex[i].msSamp, tex[i].format.Name())
    groups = []
    for a in acts:
        if a.flags & rd.ActionFlags.Drawcall:
            key = (tuple(o for o in a.outputs if o in tex), a.depthOut)
            if not groups or groups[-1][0] != key:
                groups.append((key, []))
            groups[-1][1].append(a)
        elif a.flags & (rd.ActionFlags.Copy | rd.ActionFlags.Resolve | rd.ActionFlags.Clear | rd.ActionFlags.Dispatch):
            groups.append((None, [a]))
    depth = set()
    for key, draws in groups:
        if key is None:
            a = draws[0]
            say("ev %d %s: %s -> %s" % (a.eventId, a.GetName(sf)[:50], name(a.copySource), name(a.copyDestination)))
            continue
        if key[1] in tex:
            depth.add(key[1])
        states = collections.Counter()
        step = max(1, len(draws) // 24)
        sampled = draws[::step]
        for a in sampled:
            c.SetFrameEvent(a.eventId, False)
            d = c.GetVulkanPipelineState().depthStencil
            states["test %d %s write %d" % (d.depthTestEnable, str(d.depthFunction).split(".")[-1], d.depthWriteEnable)] += 1
        reads = ""
        if len(draws) <= 4:
            reads = " reads " + ", ".join(sorted({name(u.descriptor.resource) for u in c.GetPipelineState().GetReadOnlyResources(rd.ShaderStage.Pixel, True) if u.descriptor.resource in tex}))
        say("ev %d-%d %d draws, colour [%s], depth %s; %s (of %d looked at)%s" % (draws[0].eventId, draws[-1].eventId, len(draws),
            ", ".join(name(o) for o in key[0]), name(key[1]), dict(states), len(sampled), reads))
    say("")
    for i, t in tex.items():
        if i in depth or t.format.type in (rd.ResourceFormatType.D24S8, rd.ResourceFormatType.D32S8, rd.ResourceFormatType.D16S8) or "D32" in t.format.Name() or "D24" in t.format.Name():
            runs = []
            for u in c.GetUsage(i):
                k = str(u.usage).split(".")[-1]
                if runs and runs[-1][0] == k:
                    runs[-1][2] = u.eventId
                    runs[-1][3] += 1
                else:
                    runs.append([k, u.eventId, u.eventId, 1])
            if runs:
                say("depth picture", name(i))
                for k, a, b, n in runs[:80]:
                    say("   %s ev %d-%d x%d" % (k, a, b, n))
except Exception:
    say(traceback.format_exc())
os._exit(0)
