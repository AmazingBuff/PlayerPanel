"""selector_walk_probe.py — offline prototype of the v138 graph-data walk.

Parses the behavior-graph dump text (the same structures the runtime walker will
read from the live hkbBehaviorGraphData) into a selector inventory:

  - SM selectors:  `SM <path> ... startStateId=S` + `BIND sm[<path>] startStateId -> var[I]=NAME`
                   + child `STATE <path>/<name> id=ID ... generator=Clip[<anim>]`
  - MSG selectors: `STATE <path> ... gen=hkbManualSelectorGenerator`
                   + `BIND gen[<path>]... member=selectedGeneratorIndex var[I]=NAME`
                   + `MSG <path> selected=N n=M` + child `CLIP <path>/... anim=<anim>`

and answers the v138 step-1 validation questions:
  1. which selectors offer the per-type equip/unequip clips, and which variable drives each
  2. the state-id -> clip mapping (type-code convention)
  3. the candidate superset the panel would query per (equip|unequip, weapon type)
  4. ground-truth checks against the F7 captures (Axe_Equip / Axe_Unequip)

Run:  python -I tools/selector_walk_probe.py [dump.txt ...]
Defaults to build/hkx-audit/0_master_v3.txt.
"""
import collections
import re
import sys
from pathlib import Path

SM_RE = re.compile(r"^SM (\S+) states=(\d+) wildcard=(\d+) startStateId=(-?\d+)")
BIND_SM_RE = re.compile(r"^BIND sm\[(\S+)\] startStateId -> var\[(\d+)\]=(\S+) type=(-?\d+) bit=(-?\d+)")
BIND_GEN_RE = re.compile(
    r"^BIND gen\[(\S+)\]\S* member=selectedGeneratorIndex var\[(\d+)\]=(\S+) type=(-?\d+) bit=(-?\d+)")
STATE_RE = re.compile(r"^\s*STATE (\S+) id=(-?\d+) enable=\S+ (?:generator|gen)=(\S+)")
MSG_RE = re.compile(r"^\s*MSG (\S+) selected=(-?\d+)(?: n| generators)=(\d+)")
CLIP_RE = re.compile(r"^CLIP (\S+) anim=(\S+)")


class SmSelector:
    def __init__(self, path, states, start_default):
        self.path = path
        self.states = states
        self.start_default = start_default
        self.var_index = None
        self.var_name = None
        self.candidates = {}  # state id -> clip anim

    @property
    def kind(self):
        return "SM"


class MsgSelector:
    def __init__(self, path):
        self.path = path
        self.var_index = None
        self.var_name = None
        self.selected = None
        self.count = None
        self.candidates = []  # (anim, clip path) in generator array order

    @property
    def kind(self):
        return "MSG"


def parse(dump_path, sm_selectors, msg_selectors):
    open_sms = []  # most recent SM records, for prefix attribution
    open_msgs = []
    for raw in Path(dump_path).read_text(encoding="utf-8", errors="replace").splitlines():
        line = raw.rstrip("\r")
        m = SM_RE.match(line)
        if m:
            rec = SmSelector(m.group(1), int(m.group(2)), int(m.group(4)))
            sm_selectors.append(rec)
            open_sms = [r for r in open_sms if r.path != rec.path] + [rec]
            continue
        m = BIND_SM_RE.match(line)
        if m:
            for rec in reversed(open_sms):
                if rec.path == m.group(1):
                    rec.var_index, rec.var_name = int(m.group(2)), m.group(3)
                    break
            continue
        m = STATE_RE.match(line)
        if m:
            path, state_id, gen = m.group(1), int(m.group(2)), m.group(3)
            clip = re.match(r"Clip\[(\S+)\]", gen)
            if clip:
                best = None
                for rec in reversed(open_sms):
                    if path.startswith(rec.path + "/") and (best is None or len(rec.path) > len(best.path)):
                        best = rec
                if best is not None:
                    best.candidates.setdefault(state_id, clip.group(1))
                continue
            if gen == "hkbManualSelectorGenerator":
                rec = MsgSelector(path)
                msg_selectors.append(rec)
                open_msgs = [r for r in open_msgs if r.path != rec.path] + [rec]
                continue
        m = BIND_GEN_RE.match(line)
        if m:
            for rec in reversed(open_msgs):
                if rec.path == m.group(1):
                    rec.var_index, rec.var_name = int(m.group(2)), m.group(3)
                    break
            continue
        m = MSG_RE.match(line)
        if m:
            for rec in reversed(open_msgs):
                if rec.path == m.group(1):
                    rec.selected, rec.count = int(m.group(2)), int(m.group(3))
                    break
            continue
        m = CLIP_RE.match(line)
        if m:
            clip_path, anim = m.group(1), m.group(2)
            best = None
            for rec in reversed(open_msgs):
                if clip_path.startswith(rec.path + "/") and (best is None or len(rec.path) > len(best.path)):
                    best = rec
            if best is not None:
                best.candidates.append((anim, clip_path))


def report(sm_selectors, msg_selectors):
    targets = ["Axe_Equip", "Axe_Unequip", "Dag_Equip", "Dag_Unequip", "Mac_Equip",
               "1HM_Equip", "2HC_Equip", "Bow_Equip", "Bow_Unequip"]

    print("== SM selectors with >=2 clip candidates ==")
    for rec in sm_selectors:
        if len(rec.candidates) < 2:
            continue
        var = f"var[{rec.var_index}]={rec.var_name}" if rec.var_index is not None else "(unbound)"
        mapping = " ".join(f"{sid}:{Path(name).stem}" for sid, name in sorted(rec.candidates.items()))
        print(f"  {rec.kind} {rec.path}\n    {var} default={rec.start_default}\n    {mapping}")

    print("\n== MSG selectors bound to a variable, with clip candidates ==")
    for rec in msg_selectors:
        if rec.var_index is None or not rec.candidates:
            continue
        var = f"var[{rec.var_index}]={rec.var_name}"
        summary = " ".join(f"{i}:{Path(n).stem}" for i, (n, _) in enumerate(rec.candidates))
        print(f"  {rec.kind} {rec.path}\n    {var} selected={rec.selected} n={rec.count}\n    {summary}")

    print("\n== type-code mapping check (generator order == selectedGeneratorIndex) ==")
    for rec in msg_selectors:
        if rec.var_name in ("iRightHandType", "iLeftHandType") and rec.candidates:
            order = [Path(n).stem for n, _ in rec.candidates]
            print(f"  {rec.var_name} @ {rec.path.rsplit('/', 1)[-1]}: {list(enumerate(order))}")

    print("\n== which selectors offer each target ==")
    for target in targets:
        hits = []
        for rec in sm_selectors:
            for sid, name in rec.candidates.items():
                if target in name:
                    hits.append(f"SM[{rec.var_name or '?'} id={sid}]")
        for rec in msg_selectors:
            for position, (name, _) in enumerate(rec.candidates):
                if target in name:
                    hits.append(f"MSG[{rec.var_name or '?'} idx={position}]")
        print(f"  {target}: {', '.join(hits) if hits else '-'}")

    print("\n== ground-truth checks ==")
    stems = {Path(n).stem for rec in msg_selectors for n, _ in rec.candidates}
    stems |= {Path(n).stem for rec in sm_selectors for n in rec.candidates.values()}
    checks = [
        ("F7 world axe equip played Axe_Equip.hkx", "Axe_Equip" in stems),
        ("F7 world axe unequip played Axe_Unequip.hkx", "Axe_Unequip" in stems),
        ("mace equip clip is Mac_Equip (not vanilla 1HM_EquipMace)", "Mac_Equip" in stems),
        ("iRightHandType=3 selects Axe_Equip in the force-equip MSG",
         any(rec.var_name == "iRightHandType" and len(rec.candidates) > 3
             and "Axe_Equip" in Path(rec.candidates[3][0]).stem
             for rec in msg_selectors)),
    ]
    for label, ok in checks:
        print(f"  [{'PASS' if ok else 'FAIL'}] {label}")


def main():
    dumps = sys.argv[1:] or ["build/hkx-audit/0_master_v3.txt"]
    sm_selectors, msg_selectors = [], []
    for dump in dumps:
        parse(dump, sm_selectors, msg_selectors)
    print(f"parsed {len(sm_selectors)} SM selectors, {len(msg_selectors)} MSG selectors from {dumps}")
    report(sm_selectors, msg_selectors)


if __name__ == "__main__":
    main()
