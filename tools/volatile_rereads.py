#!/usr/bin/env python3
"""da2-nx (2026-12-22): the guest's deliberate second reads stay reads (a post-codegen step, right after loop_barriers.py;
REQUIRED with pch_no_volatile.py, for the same reason).

pch_no_volatile.py makes guest loads plain, and loop_barriers.py keeps a loop from reusing a load of the turn before. What
was left: two loads of the same word inside ONE turn. The host's compiler merges them. The game's compiler would have done
so too, so where its code reads a word again with no store or call in between, the word was volatile and another thread
writes it. Found in Dragon Age II: the render job (sub_825513F8) ends with

    if (count > 0) {draw; continue;}        // lwz r11,0(r29)
    if (!frame_finished) continue;          // lbz r11,36(r31)
    if (count > 0) continue;                // lwz r11,0(r29), once more

and both hosts tested the first count again (clang: `bswapl %r11d; testl %r11d`). A command added between the two reads was
left over, the next frame ran one command too many, an old one, and that drew with an object freed since: a crash or a
render thread that never came back, after one to ten minutes of play.

1. The re-reads. Forward over the function's labels and gotos (never along a backward one: that is loop_barriers.py's), a
   load `op rX,D(rB)` that may follow the same load, with rB unchanged and no call, fence, atomic, REX_LOOP_BARRIER or store
   through another register in between, gets REX_LOOP_BARRIER() in front of it (a compiler barrier: no instruction). Integer
   loads only; r1 (the stack) and r13 (the thread's own block) are not shared.

2. The order (--order FILE, optional: app/config/guest_order.txt). The barrier does not order the processor's own reads and
   writes. The Xbox 360's cores run in order; the A57 does not. A line names an instruction in front of which the
   PowerPC's lwsync goes (REX_GUEST_LWSYNC(): `dmb ishld` + `dmb ishst` on AArch64, no instruction on x86):

       825513F8 2 lwz r11,0(r29)      # function, which one of the instructions with this text (from 1), the text

   A line that matches nothing is an error: the list is this game's, by its own code's text.

  python tools/volatile_rereads.py --gen app/generated [--order app/config/guest_order.txt] [--check] [--undo]
Idempotent (its lines carry a mark). RENUT_VOLATILE_REREADS=0 in the environment: nothing but the order list.
"""
import argparse
import collections
import glob
import os
import re
import sys

# The mark is a line of its own above the statement: the later steps know the bare REX_LOOP_BARRIER(); only.
# clos2-nx (2026-12-25): without the space after the slashes. The code generator writes each guest instruction as `// lwz r11,0(r3)`,
# and the readers of the tree (leaf_dead_stores.py's COMMENT and with it dead_ctx_defs, reg_liveness, stack_stores, lr_preserve,
# r1_preserve; localize_native, hot_insns, near_exact, frame_traffic, stack_forward) took `// (tools/...)` for an instruction they do not
# know: one that reads every register. 3,661 functions of this game carry a mark, so every function that reaches one of them read
# everything on entry, and so did every indirect call.
MARK = '\t//(tools/volatile_rereads.py)'
OLD_MARK = '\t// (tools/volatile_rereads.py)'
BARRIER = (MARK, '\tREX_LOOP_BARRIER();')
FENCE = (MARK, '\tREX_GUEST_LWSYNC();')
FUNC = re.compile(r'^DEFINE_REX_FUNC\((sub_[0-9A-F]{8})\) \{')
LABEL = re.compile(r'^(loc_[0-9A-F]{8}):')
GOTO = re.compile(r'\bgoto (loc_[0-9A-F]{8});')
ONLY_GOTO = re.compile(r'^\s*goto loc_[0-9A-F]{8};')
RETURN = re.compile(r'^\s*(?:\{ .*)?return\b')
INSN = re.compile(r'^\t// ([a-z][\w.]*)(?:\s+(.*?))?\s*$')
LOAD = re.compile(r'^(-?\d+)\((r\d+)\)$')
LOADS = {'lbz', 'lhz', 'lha', 'lwz', 'lwa', 'ld'}
BRANCH = re.compile(r'^b(?:eq|ne|lt|gt|le|ge|so|ns|un|nu|dnz|dz)')
SYNC = {'sync', 'lwsync', 'eieio', 'isync', 'lwarx', 'ldarx', 'stwcx.', 'stdcx.', 'mtmsrd', 'mtmsr', 'sc', 'dcbz', 'dcbz128'}
NO_DEST = re.compile(r'^(?:st|cmp|fcmp|vcmp|b|tw|td|dcb|icb|mt|cr|nop)')
STATEMENT_KILL = re.compile(r'\(ctx, base[,)]|REX_CALL_INDIRECT_|REX_GUEST_CAS|__sync_|atomic_|REX_LOOP_BARRIER|REX_GUEST_(?:LW|EIE|S)')


def rereads(body):
    """The lines of one function (its text's lines) in front of which a barrier has to go."""
    pending = {}  # label -> keys that may have been read on a forward way to it
    seen = set()
    live = True  # the line can be reached from the one above
    out = []
    for i, line in enumerate(body):
        m = LABEL.match(line)
        if m:
            seen = (seen if live else set()) | pending.pop(m.group(1), set())
            live = True
            continue
        m = INSN.match(line)
        if m:
            op, args = m.group(1), (m.group(2) or '').replace(' ', '')
            parts = args.split(',')
            if op in LOADS and len(parts) == 2:
                g = LOAD.match(parts[1])
                if g and g.group(2) not in ('r1', 'r13'):
                    key = (op, g.group(1), g.group(2))
                    if key in seen:
                        out.append(i)
                        seen = set()  # the barrier: every word is read anew after it
                    if parts[0] != g.group(2):
                        seen = {k for k in seen if k[2] != parts[0]} | {key}
                    else:
                        seen = {k for k in seen if k[2] != parts[0]}
                    continue
            if op in SYNC or op in ('bl', 'bctrl', 'bctr', 'blr', 'bla') or op.endswith('lrl'):
                seen = set()
            elif op.startswith('st'):
                g = re.search(r'\((r\d+)\)$', args)
                base = g.group(1) if g and 'x' not in op[2:] else None
                seen = {k for k in seen if k[2] == base} if base else set()
                if base and op.endswith('u'):
                    seen = set()
            elif not BRANCH.match(op) and op != 'b':
                if not NO_DEST.match(op) and parts and re.fullmatch(r'r\d+', parts[0]):
                    seen = {k for k in seen if k[2] != parts[0]}
                g = re.search(r'\((r\d+)\)$', args)
                if g and op.endswith('u'):  # an update form writes its base too
                    seen = {k for k in seen if k[2] != g.group(1)}
            continue
        if line.lstrip().startswith('//'):
            continue
        if STATEMENT_KILL.search(line):
            seen = set()
        for target in GOTO.findall(line):
            pending[target] = pending.get(target, set()) | seen
        if ONLY_GOTO.match(line) or RETURN.match(line):
            live = False
            seen = set()
    return out


def read_order(path):
    order = collections.defaultdict(list)
    if path and os.path.exists(path):
        for n, line in enumerate(open(path, encoding='utf-8'), 1):
            line = line.split('#')[0].strip()
            if not line:
                continue
            m = re.match(r'^([0-9A-Fa-f]{8})\s+(\d+)\s+(\S.*)$', line)
            if not m:
                sys.exit(f'volatile_rereads: {path}:{n}: not a line of the order list: {line}')
            order['sub_' + m.group(1).upper()].append((int(m.group(2)), re.sub(r'\s+', ' ', m.group(3))))
    return order


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--gen', required=True)
    ap.add_argument('--order', default='')
    ap.add_argument('--check', action='store_true', help='count only')
    ap.add_argument('--undo', action='store_true')
    a = ap.parse_args()
    order = {} if a.undo else read_order(a.order)
    wanted = sum(len(v) for v in order.values())
    on = os.environ.get('RENUT_VOLATILE_REREADS', '1') != '0' and not a.undo
    sites = functions = fences = files = 0
    for path in sorted(glob.glob(os.path.join(a.gen, '*_recomp.*.cpp'))):
        with open(path, encoding='utf-8', newline='') as f:
            text = f.read()
        nl = '\r\n' if '\r\n' in text else '\n'
        old = text.split(nl)
        lines = [l for k, l in enumerate(old) if l not in (MARK, OLD_MARK) and not (k and old[k - 1] in (MARK, OLD_MARK))]
        new = []
        i = 0
        while i < len(lines):
            m = FUNC.match(lines[i])
            if not m:
                new.append(lines[i])
                i += 1
                continue
            end = next(k for k in range(i, len(lines)) if lines[k] == '}')
            body = lines[i:end + 1]
            at = collections.defaultdict(list)
            if on:
                found = rereads(body)
                for k in found:
                    at[k] += BARRIER
                sites += len(found)
                functions += bool(found)
            todo = {(n, t) for n, t in order.get(m.group(1), ())}
            if todo:
                count = collections.Counter()
                for k, line in enumerate(body):
                    g = INSN.match(line)
                    if g:
                        t = re.sub(r'\s+', ' ', line[4:].strip())
                        count[t] += 1
                        if (count[t], t) in todo:
                            todo.discard((count[t], t))
                            at[k] += FENCE
                            fences += 1
                if todo:
                    sys.exit(f'volatile_rereads: {m.group(1)} has no {sorted(todo)}')
            for k, line in enumerate(body):
                new += at.get(k, [])
                new.append(line)
            i = end + 1
        result = nl.join(new)
        if result != text:
            files += 1
            if not a.check:
                with open(path, 'w', encoding='utf-8', newline='') as f:
                    f.write(result)
    if fences != wanted:
        sys.exit(f'volatile_rereads: {fences} of the order list\'s {wanted} places found')
    print(f'volatile_rereads: {sites} second reads of a word in {functions} functions kept as reads; {fences} places with '
          f'the PowerPC\'s lwsync; {files} files {"would change" if a.check else "changed"}')


if __name__ == '__main__':
    main()
