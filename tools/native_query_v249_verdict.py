#!/usr/bin/env python3
"""Offline verdict tool for v249 (C-3B-SIGNOFF v1).

Implements docs/diagnostics/native-query-v249-contract-20261227/README.md
section 5 (5.1-5.4) and section 7.4. Pure Python standard library; read-only
against supplied logs, INI copies and SKSE crash directory.
"""

from __future__ import annotations

import argparse
import configparser
import hashlib
import json
import os
import re
import struct
import sys
import tempfile
from collections import defaultdict
from datetime import datetime, timedelta
from pathlib import Path
from typing import Any

IDLE_LEAF_EXACT = {
    "mt_idle.hkx", "1hm_idle.hkx", "mlh_idle.hkx", "2hm_idle.hkx", "idle.hkx",
}
PRED_PHASES_ALLOWED = {"gate", "scan", "call", "snapshot", "record", "refused"}
WREF_PHASES_ALLOWED = {
    "segment-start", "pre-clip", "clip-enter", "clip-exit",
    "idle-stable", "budget-stop", "budget-exhausted",
}
WREF_POST_START_PHASES = {"clip-enter", "clip-exit", "idle-stable", "budget-stop"}
BASE_STATUS_ALLOWED = {"unique", "ambiguous", "unresolved"}
DECLARED_BASE = "animations\\1hm_unequip.hkx"
DEFAULT_SKSE_DIR = r"C:\Users\AmazingBuff\Documents\My Games\Skyrim Special Edition\SKSE"

COMMON_INI = {
    "Experiment": {
        "NativeQueryWorldRefProbe": "true",
        "IndependentGraph": "off",
        "PanelClipProjection": "true",
        "PanelClipProjectionShell": "separate",
        "PanelClipProjectionModeGate": "looping",
        "NativeQueryProbe": "true",
        "NativeQueryPredictionGateProbe": "true",
        "SourceTimeline": "off",
        "ClipActivateWatch": "false",
        "WorldEquipProbe": "false",
    },
    "Diagnostics": {
        "DetailedAnimationTrace": "true",
    },
}

EXIT_BY_SESSION_VERDICT = {
    "N0-PASS": 0,
    "SESSION-PASS": 0,
    "FAIL": 1,
    "N0-NOT-OBSERVED": 2,
    "SESSION-NOT-OBSERVED": 2,
    "INVALID-CONFIG": 3,
}
EXIT_BY_ARCHIVE_VERDICT = {
    "PASS (DIR-UNEQUIP-M2, C-3B-SIGNOFF v1)": 0,
    "FAIL": 1,
    "NOT-OBSERVED (incomplete runs)": 2,
}


def norm_base(path: str) -> str:
    p = (path or "").strip().replace("/", "\\").lower()
    while p.startswith(".\\"):
        p = p[2:]
    if not p:
        return ""
    if not p.startswith("animations\\"):
        p = "animations\\" + p.lstrip("\\")
    return p


def leaf_name(path: str) -> str:
    b = norm_base(path)
    return b.rsplit("\\", 1)[-1] if b else ""


def is_transition_candidate(base: str) -> bool:
    nb = norm_base(base)
    if not nb:
        return False
    leaf = leaf_name(nb)
    if leaf in IDLE_LEAF_EXACT or leaf.startswith("mt_idle") or leaf.startswith("scar_"):
        return False
    return True


def bits_to_float(hexstr: str) -> float:
    return struct.unpack("<f", struct.pack("<I", int(hexstr, 16) & 0xFFFFFFFF))[0]


def _int_hex(hexstr: str | None) -> int:
    try:
        return int(hexstr, 16) & 0xFFFFFFFF
    except (TypeError, ValueError):
        return -1


def _field(pattern: str, line: str, cast=str, default: Any = None) -> Any:
    m = re.search(r"(?<![\w-])" + pattern, line)
    if not m:
        return default
    try:
        return cast(m.group(1))
    except (ValueError, TypeError):
        return default


def sha256_file(path: str) -> str | None:
    try:
        h = hashlib.sha256()
        with open(path, "rb") as f:
            for chunk in iter(lambda: f.read(65536), b""):
                h.update(chunk)
        return h.hexdigest()
    except OSError:
        return None


def parse_ts_seconds(line: str) -> float | None:
    m = re.match(r"^\[(\d{2}):(\d{2}):(\d{2})\.(\d{3})\]", line)
    if not m:
        return None
    hh, mm, ss, ms = (int(x) for x in m.groups())
    return hh * 3600.0 + mm * 60.0 + ss + ms / 1000.0


def read_lines(path: str) -> list[str]:
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        return f.read().splitlines()


def parse_ini(path: str):
    if not path or not os.path.isfile(path):
        return None
    cp = configparser.ConfigParser(interpolation=None, strict=False)
    cp.optionxform = str
    try:
        with open(path, "r", encoding="utf-8-sig", errors="replace") as f:
            cp.read_file(f)
        return cp
    except Exception:
        return None


def ini_get(cp, sec: str, key: str) -> str | None:
    if cp is None:
        return None
    for s in cp.sections():
        if s.lower() == sec.lower():
            for k, v in cp.items(s):
                if k.lower() == key.lower():
                    return v.strip()
    return None


def bool_norm(v: str | None) -> str | None:
    if v is None:
        return None
    s = v.strip().lower()
    if s in ("true", "1", "yes"):
        return "true"
    if s in ("false", "0", "no"):
        return "false"
    return s


def is_ctx_pre(reason: str) -> bool:
    return reason.startswith(("private-pre-", "private-default-", "private-intent-")) or reason == "sync-bindings-failed"


def is_ctx_abort(reason: str) -> bool:
    return reason.startswith(("private-pre-", "private-default-", "private-intent-", "private-shell-")) or reason == "sync-bindings-failed"


def parse_log(lines: list[str]) -> dict[str, Any]:
    pred: list[dict[str, Any]] = []
    signoff: list[dict[str, Any]] = []
    wref: list[dict[str, Any]] = []
    cond_sources: dict[int, list[tuple[int, list[str]]]] = defaultdict(list)
    after_cleanup: list[tuple[int, str | None]] = []
    settings: list[tuple[int, str, str]] = []
    identities: list[str] = []
    error_e: list[tuple[int, str]] = []
    exceptions: list[tuple[int, str]] = []
    circuit_open: list[tuple[int, str]] = []
    w0_lines: list[int] = []
    pred_line_nos: set[int] = set()

    for ln, raw in enumerate(lines, start=1):
        line = raw.rstrip("\r\n")
        if "[E]" in line:
            error_e.append((ln, line))
        if re.search(r"exception", line, re.IGNORECASE):
            exceptions.append((ln, line))
        if "circuit-open" in line:
            circuit_open.append((ln, line))
        if re.search(r"(?<![\w-])w0=", line):
            w0_lines.append(ln)
        for m in re.finditer(r"CharacterPanel-scenegraph-[^\s'\"]+", line):
            identities.append(m.group(0))

        if "EXPERIMENT setting " in line or "DIAGNOSTICS setting " in line:
            rest = line[line.find("setting ") + len("setting "):]
            for kv in re.finditer(r"(\w+)=([^\s]+)", rest):
                settings.append((ln, kv.group(1), kv.group(2)))

        if "ANIMATION NATIVE QUERY" in line and "phase=condition-sources" in line:
            req = _field(r"request=(\d+)", line, int)
            sh = re.search(r"source-hands=\(([0-9a-fA-F]+),([0-9a-fA-F]+)\)", line)
            if req is not None and sh:
                cond_sources[req].append((ln, [sh.group(1), sh.group(2)]))

        if "PANEL CLIP PROJECTION" in line and "phase=source-control" in line and "when=after-cleanup" in line:
            after_cleanup.append((ln, _field(r"outcome=([^\s]+)", line)))

        if "SIGNOFF WINDOW" in line:
            signoff.append({
                "line_no": ln,
                "raw": line,
                "request": _field(r"request=(\d+)", line, int),
                "trials": _field(r"trials=(\d+)", line, int),
                "phase": _field(r"phase=([^\s]+)", line),
                "query-event": _field(r"query-event='([^']*)'", line),
                "query-source": _field(r"query-source=([^\s]+)", line),
                "queue-head32-readable": _field(r"queue-head32-readable=(\w+)", line),
            })

        if "ANIMATION NATIVE PREDICTION" in line:
            pred_line_nos.add(ln)
            ph = _field(r"phase=([^\s]+)", line)
            row: dict[str, Any] = {
                "line_no": ln,
                "raw": line,
                "request": _field(r"request=(\d+)", line, int),
                "phase": ph,
            }
            if ph in ("gate", "scan", "call", "refused"):
                row["query-event"] = _field(r"query-event='([^']*)'", line)
                row["query-source"] = _field(r"query-source=([^\s]+)", line)
                row["prediction-called"] = _field(r"prediction-called=(\w+)", line)
            if ph in ("scan", "call", "refused"):
                row["query-source"] = _field(r"query-source=([^\s]+)", line)
            if ph == "call":
                row["returned"] = _field(r"returned=(\w+)", line)
                row["count"] = _field(r"count=(\d+)", line, int)
                row["snapshot-equal"] = _field(r"snapshot-equal=(\w+)", line)
                row["world-snapshot-equal"] = _field(r"world-snapshot-equal=(\w+)", line)
                row["source-control-ok"] = _field(r"source-control-ok=(\w+)", line)
                row["virtual-context"] = _field(r"virtual-context=(\w+)", line)
                row["hand-source"] = _field(r"hand-source=([^\s]+)", line)
                row["trial"] = _field(r"\btrial=(\d+)", line, int)
                row["trials"] = _field(r"\btrials=(\d+)", line, int)
                pg = re.search(r"pre-graph-types=\((-?\d+),(-?\d+)\)", line)
                row["pre-graph-types"] = (int(pg.group(1)), int(pg.group(2))) if pg else None
            elif ph == "snapshot":
                row["equal"] = _field(r"equal=(\w+)", line)
                row["changed"] = _field(r"changed=(\S+)", line)
                row["oar-active-paths-equal"] = _field(r"oar-active-paths-equal=(\w+)", line)
                row["active-node-ids-equal"] = _field(r"active-node-ids-equal=(\w+)", line)
            elif ph == "record":
                row["seq"] = _field(r"seq=(\d+)", line, int)
                row["name"] = _field(r"name='([^']*)'", line, default="")
                row["base"] = _field(r"base='([^']*)'", line, default="")
                row["base-index"] = _field(r"base-index=(-?\d+)", line, int)
                row["base-status"] = _field(r"base-status=([^\s]+)", line)
                row["weight"] = _field(r"weight=0x([0-9a-fA-F]+)", line)
                row["f1"] = _field(r"f1=0x([0-9a-fA-F]+)", line)
                row["f2"] = _field(r"f2=0x([0-9a-fA-F]+)", line)
                row["f3"] = _field(r"f3=0x([0-9a-fA-F]+)", line)
                row["b0"] = _field(r"b0=0x([0-9a-fA-F]+)", line)
            elif ph == "refused":
                row["reason"] = _field(r"reason=([^\s]+)", line, default="")
                row["trial"] = _field(r"\btrial=(\d+)", line, int)
                row["trials"] = _field(r"\btrials=(\d+)", line, int)
            pred.append(row)

        if "WORLD REF PROBE" in line:
            ph = _field(r"phase=([\w-]+)", line)
            row = {
                "line_no": ln,
                "raw": line,
                "segment": _field(r"segment=(\d+)", line, int),
                "seq": _field(r"seq=(\d+)", line, int),
                "phase": ph,
                "t-ms": _field(r"t-ms=(\d+)", line, int, 0),
                "trigger-source": _field(r"trigger-source=([^\s]+)", line),
                "r-type": _field(r"r-type=(-?\d+)", line, int),
                "l-type": _field(r"l-type=(-?\d+)", line, int),
                "r-eq": _field(r"r-eq=(-?\d+)", line, int),
                "paused": _field(r"paused=(\d+)", line, int),
            }
            if ph in ("pre-clip", "clip-enter", "clip-exit", "idle-stable"):
                row["name"] = _field(r"name='([^']*)'", line, default="")
                row["base"] = _field(r"base='([^']*)'", line, default="")
                row["speed"] = _field(r"speed=([-0-9.eE]+)", line, float, 0.0)
                row["local-time"] = _field(r"local-time=([-0-9.eE]+)", line, float, 0.0)
                row["oar-path"] = _field(r"oar-path='([^']*)'", line, default="")
                if ph == "clip-exit":
                    row["lived-ms"] = _field(r"lived-ms=(\d+)", line, int)
            wref.append(row)

    ts_values = [t for t in (parse_ts_seconds(l) for l in lines) if t is not None]
    start_s = ts_values[0] if ts_values else None
    end_s = ts_values[-1] if ts_values else None
    if start_s is not None and end_s is not None and end_s < start_s:
        end_s += 86400.0

    return {
        "pred": pred,
        "signoff": signoff,
        "wref": wref,
        "cond_sources": dict(cond_sources),
        "after_cleanup": after_cleanup,
        "settings": settings,
        "identities": identities,
        "error_e": error_e,
        "exceptions": exceptions,
        "circuit_open": circuit_open,
        "w0_lines": w0_lines,
        "pred_line_nos": pred_line_nos,
        "start_s": start_s,
        "end_s": end_s,
        "raw_first_last_ts": (ts_values[0], ts_values[-1]) if ts_values else (None, None),
    }


def check_wref_p2(wref: list[dict[str, Any]]) -> tuple[list[dict[str, Any]], dict[int, list[dict[str, Any]]]]:
    failures: list[dict[str, Any]] = []
    segment_groups: dict[int, list[dict[str, Any]]] = {}
    non_exhausted: list[dict[str, Any]] = []
    for i, r in enumerate(wref):
        ph = r["phase"]
        if ph not in WREF_PHASES_ALLOWED:
            failures.append({"check": "wref-phase-allowed", "line_no": r["line_no"], "phase": ph})
            continue
        if r["paused"] != 0:
            failures.append({"check": "wref-paused-zero", "line_no": r["line_no"]})
        if ph == "budget-exhausted":
            if i != len(wref) - 1:
                failures.append({"check": "wref-budget-exhausted-last", "line_no": r["line_no"]})
            continue
        non_exhausted.append(r)

    prev_seg = None
    seg_runs: list[tuple[int, list[dict[str, Any]]]] = []
    for r in non_exhausted:
        seg = r["segment"]
        if seg is None:
            failures.append({"check": "wref-segment-parsable", "line_no": r["line_no"]})
            continue
        if prev_seg is not None and seg < prev_seg:
            failures.append({"check": "wref-segment-monotonic", "line_no": r["line_no"]})
        prev_seg = seg
        if not seg_runs or seg_runs[-1][0] != seg:
            seg_runs.append((seg, [r]))
        else:
            seg_runs[-1][1].append(r)

    run_counts: dict[int, int] = defaultdict(int)
    for seg, rows in seg_runs:
        run_counts[seg] += 1
        if run_counts[seg] > 1:
            failures.append({"check": "wref-segment-contiguous-single-run", "segment": seg, "line_no": rows[0]["line_no"]})
            continue
        segment_groups[seg] = rows
        if not rows or rows[0]["phase"] != "segment-start":
            failures.append({"check": "wref-starts-with-segment-start", "segment": seg})
            continue
        if sum(1 for r in rows if r["phase"] == "segment-start") != 1:
            failures.append({"check": "wref-one-segment-start", "segment": seg})
        body = rows[1:]
        idx_b = 0
        seen: set[str] = set()
        while idx_b < len(body) and body[idx_b]["phase"] == "pre-clip":
            seen.add(norm_base(body[idx_b].get("base") or ""))
            idx_b += 1
        for r in body[idx_b:]:
            if r["phase"] not in WREF_POST_START_PHASES:
                failures.append({"check": "wref-tail-phases", "segment": seg, "line_no": r["line_no"]})
            if r["phase"] == "clip-enter":
                seen.add(norm_base(r.get("base") or ""))
            elif r["phase"] == "clip-exit":
                if norm_base(r.get("base") or "") not in seen:
                    failures.append({"check": "wref-clip-exit-causal", "segment": seg, "line_no": r["line_no"]})
    return failures, segment_groups


def extract_w1(segment_groups: dict[int, list[dict[str, Any]]]):
    w_list: list[dict[str, Any]] = []
    no_trans: list[dict[str, Any]] = []
    out_scope: list[dict[str, Any]] = []
    idle_bases: set[str] = set()
    for seg in sorted(segment_groups):
        rows = segment_groups[seg]
        if not rows or rows[0]["phase"] != "segment-start":
            continue
        ss = rows[0]
        if ss.get("trigger-source") != "is-unequipping-rise" or not (
            ss.get("r-type") == 1 and ss.get("l-type") == 9 and ss.get("r-eq") == 1
        ):
            out_scope.append({
                "segment": seg, "line_no": ss["line_no"],
                "trigger-source": ss.get("trigger-source"),
                "r-type": ss.get("r-type"), "l-type": ss.get("l-type"), "r-eq": ss.get("r-eq"),
            })
            continue
        for r in rows:
            if r["phase"] == "idle-stable":
                idle_bases.add(norm_base(r.get("base") or ""))
        cand_enters = [r for r in rows if r["phase"] == "clip-enter" and is_transition_candidate(r.get("base") or "")]
        max_t_ms = max((r["t-ms"] or 0) for r in rows)
        exits_by_base: dict[str, list[dict[str, Any]]] = defaultdict(list)
        for r in sorted([r for r in rows if r["phase"] == "clip-exit"], key=lambda r: (r["t-ms"], r["seq"] or 0)):
            exits_by_base[norm_base(r.get("base") or "")].append(r)
        used_idx: dict[str, int] = defaultdict(int)
        instances: list[dict[str, Any]] = []
        for e in sorted(cand_enters, key=lambda r: (r["seq"] or 0)):
            nb = norm_base(e.get("base") or "")
            enter_t = e["t-ms"]
            enter_seq = e["seq"] or 0
            local_enter = e.get("local-time") or 0.0
            ex_list = exits_by_base.get(nb, [])
            k = used_idx[nb]
            while k < len(ex_list) and (ex_list[k]["t-ms"] < enter_t or (ex_list[k]["seq"] or 0) <= enter_seq):
                k += 1
            matched_exit = ex_list[k] if k < len(ex_list) else None
            if matched_exit is not None:
                used_idx[nb] = k + 1
                dur = max(matched_exit.get("lived-ms") or 0, matched_exit["t-ms"] - enter_t)
                local_exit = matched_exit.get("local-time") or 0.0
            else:
                dur = max(0, max_t_ms - enter_t)
                later_non_exit = None
                for r2 in sorted(rows, key=lambda r: (r["seq"] or 0)):
                    if (r2["seq"] or 0) <= enter_seq or r2["phase"] not in ("clip-enter", "idle-stable"):
                        continue
                    if norm_base(r2.get("base") or "") != nb:
                        continue
                    later_non_exit = r2.get("local-time")
                    break
                if later_non_exit is not None:
                    local_exit = later_non_exit
                else:
                    idles_same = [
                        r2.get("local-time") or 0.0 for r2 in rows
                        if r2["phase"] == "idle-stable"
                        and (norm_base(r2.get("base") or "") == nb or r2.get("name") == e.get("name"))
                    ]
                    local_exit = max(idles_same) if idles_same else local_enter
            instances.append({
                "enter_line": e["line_no"], "seq": enter_seq, "t_ms": enter_t, "dur_ms": dur,
                "base": nb, "speed": e.get("speed") or 0.0,
                "local_enter": local_enter, "local_exit": local_exit,
                "oar_path": e.get("oar-path") or "",
            })
        passing = sorted([i for i in instances if i["dur_ms"] >= 250], key=lambda x: (x["t_ms"], x["seq"]))
        if not passing:
            no_trans.append({
                "segment": seg, "line_no": ss["line_no"],
                "instances": [(i["base"], i["dur_ms"]) for i in instances],
            })
            continue
        m = passing[0]
        w_list.append({
            "segment": seg, "line_no": m["enter_line"], "main_base": m["base"],
            "main_speed": m["speed"], "main_local_enter": m["local_enter"],
            "main_local_exit": m["local_exit"], "main_dur_ms": m["dur_ms"],
            "main_t_ms": m["t_ms"], "main_oar_path": m["oar_path"],
        })
    return w_list, no_trans, out_scope, idle_bases


def check_crash_window(log_path: str, start_s: float | None, end_s: float | None, skse_dir: str | None):
    crash_dir = skse_dir if skse_dir is not None else DEFAULT_SKSE_DIR
    crash_hits: list[str] = []
    crash_files_info: list[dict[str, str]] = []
    if crash_dir and os.path.isdir(crash_dir) and start_s is not None and end_s is not None:
        try:
            base_dt = datetime.fromtimestamp(os.stat(log_path).st_mtime).replace(hour=0, minute=0, second=0, microsecond=0)
            sdt = base_dt + timedelta(seconds=start_s)
            edt = base_dt + timedelta(seconds=end_s)
            if edt < sdt:
                edt += timedelta(days=1)
            for fn in sorted(os.listdir(crash_dir)):
                if fn.lower().endswith(".crash"):
                    fp = os.path.join(crash_dir, fn)
                    if os.path.isfile(fp):
                        cdt = datetime.fromtimestamp(os.path.getmtime(fp))
                        crash_files_info.append({"file": fp, "mtime": cdt.isoformat()})
                        for dshift in (-1, 0, 1):
                            if sdt + timedelta(days=dshift, seconds=-60) <= cdt <= edt + timedelta(days=dshift, seconds=300):
                                if fp not in crash_hits:
                                    crash_hits.append(fp)
        except OSError:
            pass
    return crash_hits, crash_files_info


def _check_pred_group(req: int, prows: list[dict[str, Any]], srows: list[dict[str, Any]]) -> dict[str, Any]:
    """Validate P-2 protocol sequence for one contiguous request group.

    Combines prows (ANIMATION NATIVE PREDICTION rows, in order) and srows
    (SIGNOFF WINDOW rows belonging to this request, in order).
    Returns {'failures': [...], 'complete': [...], 'tail_refused': row|None,
             'trials_expected': int|None, 'has_trials_field': bool}.
    """
    failures: list[dict[str, Any]] = []
    gates = [r for r in prows if r["phase"] == "gate"]
    scans = [r for r in prows if r["phase"] == "scan"]
    if len(gates) > 1 or len(scans) > 1:
        failures.append({"check": "P-2 too many gate/scan lines", "request": req, "lines": [r["line_no"] for r in gates + scans]})

    for sr in srows:
        if sr.get("phase") != "n0-baseline":
            failures.append({"check": "P-2 SIGNOFF WINDOW unexpected phase", "line_no": sr["line_no"], "phase": sr.get("phase")})

    # Strip 0..1 leading gate, 0..1 scan
    idx = 0
    if idx < len(prows) and prows[idx]["phase"] == "gate":
        idx += 1
    if idx < len(prows) and prows[idx]["phase"] == "scan":
        idx += 1
    rest = prows[idx:]

    # Position of SIGNOFF WINDOW: after last pre-group gate/scan, before first call (or before tail refused)
    if len(srows) > 1:
        failures.append({"check": "P-2 multiple SIGNOFF WINDOW rows in request", "request": req, "lines": [s["line_no"] for s in srows]})
    if srows:
        sr = srows[0]
        last_pre_line = prows[idx - 1]["line_no"] if idx > 0 else 0
        if sr["line_no"] <= last_pre_line or sr["request"] != req:
            failures.append({"check": "P-2 SIGNOFF WINDOW position before trials", "request": req, "line_no": sr["line_no"]})

    complete: list[dict[str, Any]] = []
    tail_refused: dict[str, Any] | None = None
    trials_expected: int | None = None
    has_trials_field = bool(rest and rest[0]["phase"] == "call" and rest[0].get("trials") is not None)
    if not has_trials_field and rest and rest[0]["phase"] == "refused" and rest[0].get("trial") is not None:
        has_trials_field = True

    pos = 0
    exp_t = 1
    ok_structure = True
    while pos < len(rest):
        r = rest[pos]
        if r["phase"] == "refused":
            if pos != len(rest) - 1:
                failures.append({"check": "P-2 refused not at end of group", "line_no": r["line_no"]})
                ok_structure = False
                break
            if r.get("prediction-called") != "false":
                failures.append({"check": "P-2 refused prediction-called!=false", "line_no": r["line_no"]})
            if has_trials_field and r.get("trial") is not None:
                if r.get("trial") != exp_t:
                    failures.append({"check": "P-2 abort refused trial index mismatch", "line_no": r["line_no"], "trial": r.get("trial"), "expected": exp_t})
                    ok_structure = False
                if trials_expected is not None and not (len(complete) < trials_expected):
                    failures.append({"check": "P-2 abort refused after full trials completed", "line_no": r["line_no"]})
                    ok_structure = False
            else:
                # Refused without trial=: allowed only if zero complete trial groups precede it
                if complete or has_trials_field and r.get("trial") is None and complete:
                    failures.append({"check": "P-2 refused without trial= after completed trials", "line_no": r["line_no"]})
                    ok_structure = False
                if has_trials_field and r.get("trial") is not None:
                    pass
            tail_refused = r
            pos += 1
            break

        if r["phase"] != "call":
            failures.append({"check": "P-2 expected call", "request": req, "line_no": r["line_no"], "phase": r["phase"]})
            ok_structure = False
            break
        if pos + 1 >= len(rest) or rest[pos + 1]["phase"] != "snapshot":
            failures.append({"check": "P-2 call not followed by snapshot", "line_no": r["line_no"]})
            ok_structure = False
            break
        snap = rest[pos + 1]
        cnt = r.get("count")
        if cnt is None or cnt < 0:
            failures.append({"check": "P-2 invalid call count", "line_no": r["line_no"], "count": cnt})
            ok_structure = False
            break
        n_rec = min(cnt, 16)
        tail = rest[pos + 2: pos + 2 + n_rec]
        if len(tail) != n_rec or any(t["phase"] != "record" for t in tail):
            failures.append({"check": "P-2 record count mismatch", "request": req, "line_no": r["line_no"], "expected": n_rec, "got": len(tail)})
            ok_structure = False
            break
        if has_trials_field:
            if r.get("trial") != exp_t or r.get("trials") not in (1, 3):
                failures.append({"check": "P-2 call trial/trials invalid", "line_no": r["line_no"], "trial": r.get("trial"), "trials": r.get("trials"), "expected_trial": exp_t})
                ok_structure = False
            if trials_expected is None:
                trials_expected = r.get("trials")
            elif r.get("trials") != trials_expected:
                failures.append({"check": "P-2 trials value changed within group", "line_no": r["line_no"]})
                ok_structure = False
        complete.append({"call": r, "snapshot": snap, "records": tail})
        exp_t += 1
        pos += 2 + n_rec

    if not has_trials_field:
        # Legacy single-call format (or gate-only): require 0 or 1 complete group, no trial-refused
        if len(complete) > 1 or (complete and tail_refused is not None):
            failures.append({"check": "P-2 non-trial format must have <=1 group", "request": req, "complete": len(complete)})

    # SIGNOFF WINDOW placement relative to first trial element (call or refused trial=1)
    if srows and pos >= 0:
        first_trial_line = complete[0]["call"]["line_no"] if complete else (tail_refused["line_no"] if tail_refused is not None else None)
        if first_trial_line is not None and srows[0]["line_no"] >= first_trial_line:
            failures.append({"check": "P-2 SIGNOFF WINDOW after first trial line", "request": req, "line_no": srows[0]["line_no"]})
        # Also ensure SIGNOFF WINDOW only appears with trials-format call/refused in v249 (gate-only handled above)
        if not has_trials_field and not complete and tail_refused is None:
            failures.append({"check": "P-2 SIGNOFF WINDOW without call/refused", "request": req, "line_no": srows[0]["line_no"]})
        if srows[0].get("trials") not in (1, 3):
            failures.append({"check": "P-2 SIGNOFF WINDOW trials field invalid", "line_no": srows[0]["line_no"], "trials": srows[0].get("trials")})

    # Also require SIGNOFF WINDOW trials consistency with call trials
    if srows and complete:
        if srows[0].get("trials") != complete[0]["call"].get("trials"):
            failures.append({"check": "P-2 SIGNOFF WINDOW trials != call trials", "line_no": srows[0]["line_no"]})

    # For pure gate-only group (no scan, no rest, no srows): require prediction-called=false
    if not rest and not srows:
        if scans:
            failures.append({"check": "P-2 scan-only group without call/refused", "request": req, "lines": [s["line_no"] for s in scans]})
        for g in gates:
            if g.get("prediction-called") != "false":
                failures.append({"check": "P-2 gate-only prediction-called!=false", "line_no": g["line_no"]})

    if tail_refused is not None and tail_refused.get("trial") is not None and trials_expected is None and complete:
        trials_expected = tail_refused.get("trials")

    return {
        "failures": failures,
        "complete": complete,
        "tail_refused": tail_refused,
        "trials_expected": trials_expected,
        "has_trials_field": has_trials_field,
        "scans": scans,
        "gates": gates,
    }


def evaluate_session(log_path: str, ini_path: str, expect_mode: str, skse_dir: str | None = None) -> dict[str, Any]:
    lines = read_lines(log_path)
    P = parse_log(lines)
    pred = P["pred"]

    # ---- 1. INI & identity/settings check (INVALID-CONFIG on mismatch) ----
    cm: list[dict[str, Any]] = []
    cp = parse_ini(ini_path)
    if cp is None:
        cm.append({"item": "ini-readable", "path": ini_path})
    else:
        for sec, kv in COMMON_INI.items():
            for k, exp in kv.items():
                a = ini_get(cp, sec, k)
                na = bool_norm(a) if exp in ("true", "false") else (a.lower() if a is not None else None)
                if na != exp:
                    cm.append({"item": f"{sec}.{k}", "expected": exp, "actual": a})
        ep = "false" if expect_mode == "n0" else "true"
        et = "1" if expect_mode == "n0" else "3"
        ap = bool_norm(ini_get(cp, "Experiment", "NativeQueryPredictionProbe"))
        at = ini_get(cp, "Experiment", "NativeQueryPredictionTrials")
        if ap != ep:
            cm.append({"item": "Experiment.NativeQueryPredictionProbe", "expected": ep, "actual": ap})
        if at != et:
            cm.append({"item": "Experiment.NativeQueryPredictionTrials", "expected": et, "actual": at})

    ids = P["identities"]
    identity_clean_ok = bool(any("v249" in s for s in ids)) and not any("+dirty" in s for s in ids)
    ep = "false" if expect_mode == "n0" else "true"
    et = "1" if expect_mode == "n0" else "3"
    lp = [v for _, k, v in P["settings"] if k == "NativeQueryPredictionProbe"]
    lw = [v for _, k, v in P["settings"] if k == "NativeQueryWorldRefProbe"]
    lt = [v for _, k, v in P["settings"] if k == "NativeQueryPredictionTrials"]
    if not lp or any(bool_norm(v) != ep for v in lp):
        cm.append({"item": "log NativeQueryPredictionProbe", "expected": ep, "actual": lp})
    if not lw or any(bool_norm(v) != "true" for v in lw):
        cm.append({"item": "log NativeQueryWorldRefProbe", "expected": "true", "actual": lw})
    if not lt or any(v != et for v in lt):
        cm.append({"item": "log NativeQueryPredictionTrials", "expected": et, "actual": lt})

    # ---- 2. L1 (P-2, P-3, P-5) ----
    p2: list[dict[str, Any]] = []
    p3: list[dict[str, Any]] = []
    p5: list[dict[str, Any]] = []
    if not identity_clean_ok:
        p2.append({"check": "P-1 identity line must contain v249 and not +dirty", "identities": ids[:5]})
    for r in pred:
        if r["phase"] not in PRED_PHASES_ALLOWED:
            p2.append({"check": "P-2 pred phase not allowed", "line_no": r["line_no"], "phase": r["phase"]})
        if r["phase"] == "record" and r["base-status"] not in BASE_STATUS_ALLOWED:
            p2.append({"check": "P-2 record base-status invalid", "line_no": r["line_no"], "base-status": r["base-status"]})
    if P["w0_lines"]:
        p2.append({"check": "P-2 w0!=0", "lines": P["w0_lines"][:20]})

    # Group contiguous prediction lines; non-pred lines are transparent EXCEPT another request's prediction lines.
    stream = sorted(
        [(r["line_no"], "pred", r) for r in pred] + [(s["line_no"], "signoff", s) for s in P["signoff"]],
        key=lambda x: x[0],
    )
    runs: list[tuple[Any, list[tuple[str, dict[str, Any]]]]] = []
    for ln, kind, r in stream:
        req = r["request"]
        if not runs or runs[-1][0] != req:
            runs.append((req, [(kind, r)]))
        else:
            runs[-1][1].append((kind, r))
    run_counts: dict[Any, int] = defaultdict(int)
    groups: dict[Any, dict[str, Any]] = {}
    for req, items in runs:
        run_counts[req] += 1
        if req is None or run_counts[req] > 1:
            p2.append({"check": "P-2 request non-contiguous groups", "request": req, "lines": [r["line_no"] for _, r in items]})
            continue
        prows = [r for k, r in items if k == "pred"]
        srows = [r for k, r in items if k == "signoff"]
        chk = _check_pred_group(req, prows, srows)
        p2.extend(chk["failures"])
        groups[req] = {
            "prows": prows, "srows": srows,
            "complete": chk["complete"],
            "tail_refused": chk["tail_refused"],
            "trials_expected": chk["trials_expected"],
            "has_trials_field": chk["has_trials_field"],
            "scans": chk["scans"], "gates": chk["gates"],
        }

    wf, seg_groups = check_wref_p2(P["wref"])
    p2.extend(wf)

    for s in pred:
        if s["phase"] == "snapshot":
            if not (s.get("equal") == "true" and s.get("changed") == "none"
                    and s.get("oar-active-paths-equal") == "true"
                    and s.get("active-node-ids-equal") == "true"):
                p3.append({
                    "check": "P-3 snapshot fields", "line_no": s["line_no"],
                    "equal": s.get("equal"), "changed": s.get("changed"),
                    "oar-active-paths-equal": s.get("oar-active-paths-equal"),
                    "active-node-ids-equal": s.get("active-node-ids-equal"),
                })
        elif s["phase"] == "call":
            if not (s.get("snapshot-equal") == "true" and s.get("world-snapshot-equal") == "true" and s.get("source-control-ok") == "true"):
                p3.append({
                    "check": "P-3 call snapshot fields", "line_no": s["line_no"],
                    "snapshot-equal": s.get("snapshot-equal"),
                    "world-snapshot-equal": s.get("world-snapshot-equal"),
                    "source-control-ok": s.get("source-control-ok"),
                })
    for ln, out in P["after_cleanup"]:
        if out != "stable":
            p3.append({"check": "P-3 after-cleanup outcome!=stable", "line_no": ln, "outcome": out})
    if P["circuit_open"]:
        p3.append({"check": "P-3 circuit-open present", "lines": [x[0] for x in P["circuit_open"][:20]]})

    if P["error_e"]:
        p5.append({"check": "P-5 [E] lines", "lines": P["error_e"][:10]})
    if P["exceptions"]:
        p5.append({"check": "P-5 exception text", "lines": P["exceptions"][:10]})
    crash_hits, crash_files_info = check_crash_window(log_path, P["start_s"], P["end_s"], skse_dir)
    if crash_hits:
        p5.append({"check": "P-5 .crash in session window", "files": crash_hits})

    if expect_mode == "n0" and (pred or P["signoff"]):
        p2.append({
            "check": "P-2 n0 mode requires 0 ANIMATION NATIVE PREDICTION and 0 SIGNOFF WINDOW lines",
            "pred_count": len(pred), "signoff_count": len(P["signoff"]),
        })

    w_list, no_trans, out_scope_seg, idle_bases = extract_w1(seg_groups)
    w1_fails: list[dict[str, Any]] = []
    for nt in no_trans:
        w1_fails.append({"code": "W1-NO-TRANSITION", "segment": nt["segment"], "line_no": nt["line_no"], "instances": nt["instances"]})
    if w_list:
        if any(w["main_speed"] == 0 for w in w_list):
            w1_fails.append({"code": "W1-ZERO-SPEED", "lines": [w["line_no"] for w in w_list if w["main_speed"] == 0]})
        bases = {w["main_base"] for w in w_list}
        signs = {1 if w["main_speed"] > 0 else (-1 if w["main_speed"] < 0 else 0) for w in w_list}
        if len(bases) > 1 or len(signs) > 1:
            w1_fails.append({"code": "W1-HETEROGENEOUS", "bases": sorted(bases)})
        for w in w_list:
            if (w["main_local_exit"] - w["main_local_enter"]) <= 0:
                w1_fails.append({"code": "W1-CLOCK-NOT-ADVANCING", "line_no": w["line_no"], "local_enter": w["main_local_enter"], "local_exit": w["main_local_exit"]})
            if w["main_base"] != DECLARED_BASE:
                w1_fails.append({"code": "W1-UNEXPECTED-BASE", "line_no": w["line_no"], "main_base": w["main_base"]})

    global_safety_ok = not (
        P["error_e"] or P["exceptions"] or P["circuit_open"] or crash_hits
        or any(out != "stable" for _, out in P["after_cleanup"])
    )
    l1_ok = not (p2 or p3 or p5 or w1_fails)

    res: dict[str, Any] = {
        "log": log_path, "ini": ini_path, "expect_mode": expect_mode,
        "identity": sorted(set(s for s in ids if "v249" in s)),
        "start_s": P["start_s"], "end_s": P["end_s"],
        "config_mismatches": cm,
        "L1": {
            "pass": l1_ok, "p2": p2, "p3": p3, "p5": p5, "w1_fails": w1_fails,
            "after_cleanup_count": len(P["after_cleanup"]),
            "crash_files_reference": crash_files_info[:20], "crash_hits": crash_hits,
        },
        # Top-level mirrors for convenience
        "l1_ok": l1_ok, "p2": p2, "p3": p3, "p5": p5, "w1_fails": w1_fails,
        "w_list": w_list, "w1_out_of_scope_segments": out_scope_seg,
        "counts": {
            "pred": len(pred), "signoff": len(P["signoff"]),
            "wref": len(P["wref"]), "W1": len(w_list),
            "w1_no_transition": len(no_trans),
            "valid_windows": 0, "aborted_pending": 0, "env_gate": 0,
            "out_of_scope_windows": 0, "context_refused": 0,
        },
        "global_safety_ok": global_safety_ok,
        "non_declared_observations": [],
        "B_sign": w_list[0]["main_base"] if w_list else None,
        "exit_code": 0,
    }

    if cm:
        res["verdict"] = "INVALID-CONFIG"
        res["failure_codes"] = []
        res["overall_or_session"] = res["verdict"]
        res["exit_code"] = EXIT_BY_SESSION_VERDICT[res["verdict"]]
        return res

    if expect_mode == "n0":
        if not l1_ok:
            res["verdict"] = "FAIL"
            res["failure_codes"] = sorted({f["code"] for f in w1_fails}) or ["L1-FAIL"]
        elif len(w_list) >= 2:
            res["verdict"] = "N0-PASS"
            res["B_N0"] = w_list[0]["main_base"]
            res["failure_codes"] = []
        else:
            res["verdict"] = "N0-NOT-OBSERVED"
            res["failure_codes"] = []
        res["overall_or_session"] = res["verdict"]
        res["exit_code"] = EXIT_BY_SESSION_VERDICT[res["verdict"]]
        return res

    # ---- SIGNOFF mode ----
    perm: list[dict[str, Any]] = list(w1_fails)
    if p2 or p3 or p5:
        perm.append({"code": "L1-FAIL"})
    valid_windows = 0
    ctx_ref: list[dict[str, Any]] = []
    aborted_pending: list[dict[str, Any]] = []
    env_gate: list[dict[str, Any]] = []
    oos_win: list[dict[str, Any]] = []
    non_declared_obs: list[dict[str, Any]] = []
    window_details: list[dict[str, Any]] = []

    for req in sorted(groups, key=lambda x: (x is None, x)):
        g = groups[req]
        prows = g["prows"]
        scans = g["scans"]
        complete = g["complete"]
        qev_scan = next((s.get("query-event") for s in scans if s.get("query-event")), None)
        qev_any = next((r.get("query-event") for r in prows if r.get("query-event")), None)

        # §5.4 / §1.2: non-declared events (scan query-event != 'Unequip' when scan exists)
        # If group has calls and its scan query-event is not Unequip -> observation only.
        if complete and qev_scan is not None and qev_scan != "Unequip":
            obs_recs = []
            for t in complete:
                c = t["call"]
                if c.get("virtual-context") == "off" or qev_scan != "Unequip":
                    obs_recs.append({
                        "request": req, "line_no": c["line_no"], "query-event": qev_scan,
                        "trial": c.get("trial"), "virtual-context": c.get("virtual-context"),
                        "records": [(rr.get("name"), rr.get("base")) for rr in t["records"]],
                    })
            non_declared_obs.extend(obs_recs[:3])  # representative first 3 trials
            continue

        # For non-call groups without scan query-event, check panel-event/event in raw refused text
        is_uneq_for_nocall = (
            qev_scan == "Unequip"
            or (qev_scan is None and qev_any == "Unequip")
            or (qev_scan is None and any("panel-event='Unequip'" in r["raw"] or " event='Unequip'" in r["raw"] for r in prows if r["phase"] == "refused"))
        )
        if not complete and not is_uneq_for_nocall:
            continue

        refs = [r for r in prows if r["phase"] == "refused"]
        if refs or g["tail_refused"] is not None:
            # Collect all refused rows (tail_refused is already in prows if present)
            ref_list = refs if refs else ([g["tail_refused"]] if g["tail_refused"] is not None else [])
            handled_any = False
            for rf in ref_list:
                rsn = rf.get("reason") or ""
                if rf.get("trial") is not None:
                    # Trial-scoped refusal
                    if is_ctx_abort(rsn):
                        perm.append({"code": "CONTEXT-REFUSED", "line_no": rf["line_no"], "request": req, "reason": rsn})
                        ctx_ref.append({"request": req, "line_no": rf["line_no"], "reason": rsn})
                    else:
                        aborted_pending.append({"request": req, "line_no": rf["line_no"], "reason": rsn})
                    handled_any = True
                else:
                    # Pre-loop / non-trial refusal
                    if is_ctx_pre(rsn):
                        perm.append({"code": "CONTEXT-REFUSED", "line_no": rf["line_no"], "request": req, "reason": rsn})
                        ctx_ref.append({"request": req, "line_no": rf["line_no"], "reason": rsn})
                    elif complete:
                        # Unexpected refused mixed in group (P-2 already flags if non-contiguous)
                        aborted_pending.append({"request": req, "line_no": rf["line_no"], "reason": rsn})
                    else:
                        env_gate.append({"request": req, "line_no": rf["line_no"], "reason": rsn})
            window_details.append({"request": req, "status": "REFUSED_GROUP", "complete_trials": len(complete), "context_refused_count": len(ctx_ref)})
            continue

        if not complete:
            continue

        # Complete call groups without refused:
        if qev_scan != "Unequip":
            for t in complete:
                c = t["call"]
                if c.get("virtual-context") == "off":
                    non_declared_obs.append({
                        "request": req, "line_no": c["line_no"], "query-event": qev_scan or c.get("query-event"),
                        "records": [(rr.get("name"), rr.get("base")) for rr in t["records"]],
                    })
            continue

        if g["trials_expected"] != 3 or len(complete) != 3 or not g["has_trials_field"]:
            # Incomplete trials without refused (should not normally happen in signoff; treat as missing/aborted window)
            aborted_pending.append({"request": req, "line_no": complete[0]["call"]["line_no"], "reason": f"complete_trials={len(complete)} trials_expected={g['trials_expected']}"})
            window_details.append({"request": req, "status": "INCOMPLETE_TRIALS"})
            continue

        srows = g["srows"]
        if len(srows) != 1 or srows[0].get("trials") != 3:
            perm.append({"code": "L1-FAIL", "reason": "missing/mismatched SIGNOFF WINDOW on complete 3-trial Unequip window", "request": req, "line_no": complete[0]["call"]["line_no"]})

        def tsig(t):
            return (
                t["call"].get("count"), t["call"].get("returned"),
                tuple((
                    rr.get("name"), norm_base(rr.get("base") or ""),
                    rr.get("base-index"), rr.get("base-status"),
                    _int_hex(rr.get("weight")), _int_hex(rr.get("f1")),
                    _int_hex(rr.get("f2")), _int_hex(rr.get("f3")),
                    _int_hex(rr.get("b0")),
                ) for rr in t["records"]),
            )
        sigs = [tsig(t) for t in complete]
        trial_div = not (sigs[0] == sigs[1] == sigs[2])
        if trial_div:
            perm.append({"code": "TRIAL-DIVERGENT", "request": req, "lines": [t["call"]["line_no"] for t in complete]})

        pre_types = [t["call"].get("pre-graph-types") for t in complete]
        vcs = [t["call"].get("virtual-context") for t in complete]
        hss = [t["call"].get("hand-source") for t in complete]
        qsrc = next((s.get("query-source") for s in scans if s.get("query-source")), None)

        if any(pt != (1, 9) for pt in pre_types):
            oos_win.append({"request": req, "pre_graph_types": pre_types, "virtual_context": vcs})
            window_details.append({"request": req, "status": "OUT-OF-SCOPE-WINDOW"})
            continue

        bad_input_src = any(hs != "previous" for hs in hss) or qsrc != "intent-fixed-unequip"
        if bad_input_src:
            perm.append({
                "code": "INPUT-SOURCE-VIOLATION", "request": req,
                "line_no": complete[0]["call"]["line_no"], "hand_source": hss, "query_source": qsrc,
            })
        if any(vc != "on" for vc in vcs):
            oos_win.append({"request": req, "pre_graph_types": pre_types, "virtual_context": vcs})
            window_details.append({"request": req, "status": "OUT-OF-SCOPE-WINDOW"})
            continue

        cs = P["cond_sources"].get(req, [])
        right_empty = bool(cs) and any(int(pair[0], 16) == 0 for _, pair in cs)
        if not right_empty:
            perm.append({
                "code": "REAL-RIGHT-HAND-NOT-EMPTY", "request": req,
                "line_no": cs[0][0] if cs else complete[0]["call"]["line_no"],
                "source_hands": [p for _, p in cs],
            })

        w_ok = True
        w_sub: list[str] = []
        p_only_flag = False
        if w_list:
            B = w_list[0]["main_base"]
            mspeed = w_list[0]["main_speed"]
            for t in complete:
                c = t["call"]
                cnt = c.get("count")
                if c.get("returned") != "true" or cnt == 0:
                    w_ok = False
                    if "L2-EMPTY" not in w_sub:
                        w_sub.append("L2-EMPTY")
                    continue
                if cnt is not None and cnt > 4:
                    w_ok = False
                    if "L2-OVERBROAD" not in w_sub:
                        w_sub.append("L2-OVERBROAD")
                    continue
                mb_recs = [rr for rr in t["records"] if norm_base(rr.get("base") or "") == B]
                hit = False
                fs_ok = True
                for rr in mb_recs:
                    try:
                        wf_val = bits_to_float(rr.get("weight") or "0")
                        f1f = bits_to_float(rr.get("f1") or "0")
                        f3f = bits_to_float(rr.get("f3") or "0")
                    except Exception:
                        fs_ok = False
                        continue
                    nb = norm_base(rr.get("base") or "")
                    leaf = leaf_name(nb)
                    is_idle = (leaf in IDLE_LEAF_EXACT) or (nb in idle_bases)
                    weight_ok = wf_val > 0 and (wf_val > 0) == (mspeed > 0)
                    if not (weight_ok and f1f > 0.0 and 0.0 <= f3f < 0.5):
                        fs_ok = False
                    if rr.get("base-status") == "unique" and weight_ok and f1f > 0.0 and 0.0 <= f3f < 0.5 and not is_idle:
                        hit = True
                        break
                if not hit:
                    w_ok = False
                    sub = "L2-FIELD-SEMANTICS" if (mb_recs and not fs_ok) else "L2-MISMATCH"
                    if sub not in w_sub:
                        w_sub.append(sub)
                    if not mb_recs and t["records"]:
                        p_only_flag = True
            if not w_ok:
                pd_item: dict[str, Any] = {"code": "WINDOW-MISMATCH", "request": req, "subreasons": w_sub, "line_no": complete[0]["call"]["line_no"]}
                if p_only_flag:
                    pd_item["tag"] = "P-ONLY"
                perm.append(pd_item)
        else:
            w_ok = False

        if (not trial_div and not bad_input_src and right_empty and w_ok and w_list
                and not any(p.get("code") == "L1-FAIL" and p.get("request") == req for p in perm)):
            valid_windows += 1
            window_details.append({"request": req, "status": "VALID", "line_no": complete[0]["call"]["line_no"]})
        else:
            window_details.append({"request": req, "status": "INVALID_WINDOW", "subreasons": w_sub})

    l1_final_ok = not (p2 or p3 or p5 or w1_fails) and not any(p.get("code") == "L1-FAIL" for p in perm if not p.get("line_no"))
    l1_final_ok = l1_final_ok and not any(p.get("code") == "L1-FAIL" for p in perm)
    res["L1"]["pass"] = l1_final_ok
    res["l1_ok"] = l1_final_ok
    res["counts"]["valid_windows"] = valid_windows
    res["counts"]["aborted_pending"] = len(aborted_pending)
    res["counts"]["env_gate"] = len(env_gate)
    res["counts"]["out_of_scope_windows"] = len(oos_win)
    res["counts"]["context_refused"] = len(ctx_ref)
    res["windows"] = {
        "valid_windows": valid_windows,
        "context_refused": ctx_ref,
        "window_aborted_pending": aborted_pending,
        "env_gate_refused": env_gate,
        "out_of_scope_windows": oos_win,
        "details": window_details,
    }
    res["non_declared_observations"] = non_declared_obs
    res["perm_details"] = perm
    codes = sorted({p["code"] for p in perm})

    if perm:
        res["verdict"] = "FAIL"
        res["failure_codes"] = codes or ["L1-FAIL"]
    elif valid_windows >= 2 and len(w_list) >= 2:
        res["verdict"] = "SESSION-PASS"
        res["failure_codes"] = []
    else:
        res["verdict"] = "SESSION-NOT-OBSERVED"
        res["failure_codes"] = []
    res["overall_or_session"] = res["verdict"]
    res["exit_code"] = EXIT_BY_SESSION_VERDICT[res["verdict"]]
    return res


def _log_ranges_overlap(a: tuple[float | None, float | None], b: tuple[float | None, float | None]) -> bool:
    if None in a or None in b:
        return False
    a0, a1 = a
    b0, b1 = b
    assert a0 is not None and a1 is not None and b0 is not None and b1 is not None
    ra = (a0, a1)
    for d in (-86400.0, 0.0, 86400.0):
        rb = (b0 + d, b1 + d)
        # Contract: touch/overlap (max(s1,s2) <= min(e1,e2)) counts as overlap for identical spans
        if max(ra[0], rb[0]) < min(ra[1], rb[1]):
            return True
    return False


def _check_log_safety_only(log_path: str, skse_dir: str | None) -> tuple[bool, list[dict[str, Any]]]:
    P = parse_log(read_lines(log_path))
    issues: list[dict[str, Any]] = []
    if P["error_e"]:
        issues.append({"check": "[E]", "lines": P["error_e"][:10]})
    if P["exceptions"]:
        issues.append({"check": "exception", "lines": P["exceptions"][:10]})
    if P["circuit_open"]:
        issues.append({"check": "circuit-open", "lines": [x[0] for x in P["circuit_open"][:10]]})
    crash_hits, _ = check_crash_window(log_path, P["start_s"], P["end_s"], skse_dir)
    if crash_hits:
        issues.append({"check": "crash", "files": crash_hits})
    if any(out != "stable" for _, out in P["after_cleanup"]):
        issues.append({"check": "after-cleanup non-stable"})
    return (not issues), issues


def evaluate_archive(archive_dir: str, skse_dir: str | None = None) -> dict[str, Any]:
    ad = Path(archive_dir)
    log_files = sorted(
        [p for p in ad.glob("run*.log") if p.is_file()],
        key=lambda p: (p.stat().st_mtime, p.name),
    )
    sessions: list[dict[str, Any]] = []
    invalid_configs: list[dict[str, Any]] = []
    permanent_failures: list[dict[str, Any]] = []
    n0_pass_list: list[dict[str, Any]] = []
    sign_pass_list: list[dict[str, Any]] = []

    for lf in log_files:
        ini_file = lf.with_suffix(".ini")
        mtime = lf.stat().st_mtime
        if not ini_file.is_file():
            safe, issues = _check_log_safety_only(str(lf), skse_dir)
            entry = {
                "log": lf.name, "verdict": "INVALID-CONFIG (missing paired ini)",
                "mtime": mtime, "failure_codes": [],
            }
            invalid_configs.append(entry)
            sessions.append(entry)
            if not safe:
                permanent_failures.append({
                    "file": lf.name, "verdict": entry["verdict"],
                    "codes": ["GLOBAL-SAFETY-IN-INVALID-CONFIG"], "safety_issues": issues,
                })
            continue

        cp = parse_ini(str(ini_file))
        mode: str | None = None
        if cp is not None:
            pv = bool_norm(ini_get(cp, "Experiment", "NativeQueryPredictionProbe"))
            if pv == "false":
                mode = "n0"
            elif pv == "true":
                mode = "signoff"

        if mode is None:
            safe, issues = _check_log_safety_only(str(lf), skse_dir)
            entry = {
                "log": lf.name, "ini": ini_file.name, "verdict": "INVALID-CONFIG",
                "mtime": mtime, "failure_codes": [],
                "config_mismatches": ["cannot determine NativeQueryPredictionProbe from paired ini"],
            }
            invalid_configs.append(entry)
            sessions.append(entry)
            if not safe:
                permanent_failures.append({
                    "file": lf.name, "verdict": entry["verdict"],
                    "codes": ["GLOBAL-SAFETY-IN-INVALID-CONFIG"], "safety_issues": issues,
                })
            continue

        r = evaluate_session(str(lf), str(ini_file), mode, skse_dir=skse_dir)
        entry = {
            "log": lf.name, "ini": ini_file.name, "expect_mode": mode,
            "verdict": r["verdict"], "mtime": mtime,
            "start_s": r["start_s"], "end_s": r["end_s"],
            "B_N0": r.get("B_N0"), "B_sign": r.get("B_sign"),
            "failure_codes": r.get("failure_codes", []),
            "counts": r.get("counts", {}),
            "config_mismatches": r.get("config_mismatches", []),
        }
        sessions.append(entry)

        if r["verdict"] == "INVALID-CONFIG":
            invalid_configs.append(entry)
            if not r.get("global_safety_ok"):
                s_issues = []
                if r["L1"]["p5"]:
                    s_issues.append({"p5": r["L1"]["p5"][:5]})
                if r["L1"]["p3"]:
                    s_issues.append({"p3": r["L1"]["p3"][:5]})
                permanent_failures.append({
                    "file": lf.name, "verdict": r["verdict"],
                    "codes": ["GLOBAL-SAFETY-IN-INVALID-CONFIG"], "safety_issues": s_issues,
                })
        elif r["verdict"] == "FAIL":
            permanent_failures.append({
                "file": lf.name, "verdict": r["verdict"],
                "codes": r["failure_codes"],
                "perm_details": r.get("perm_details", [])[:10],
                "p2": r["p2"][:5], "p3": r["p3"][:5], "p5": r["p5"][:5], "w1_fails": r["w1_fails"][:5],
            })
        elif r["verdict"] == "N0-PASS":
            n0_pass_list.append(entry)
        elif r["verdict"] == "SESSION-PASS":
            sign_pass_list.append(entry)

    # N0-PROCESS consistency
    b_n0_values = {x["B_N0"] for x in n0_pass_list}
    if len(n0_pass_list) >= 1 and (len(b_n0_values) != 1 or any(b != DECLARED_BASE for b in b_n0_values)):
        permanent_failures.append({
            "file": "cross-session", "verdict": "N0-PROCESS-HETEROGENEOUS",
            "codes": ["N0-PROCESS-HETEROGENEOUS"], "b_n0_values": sorted(str(b) for b in b_n0_values),
        })
    b_sign_values = {x["B_sign"] for x in sign_pass_list}
    if n0_pass_list and sign_pass_list and len(b_n0_values) == 1 and len(b_sign_values) == 1:
        if next(iter(b_n0_values)) != next(iter(b_sign_values)):
            permanent_failures.append({
                "file": "cross-session", "verdict": "N0-SIGNOFF-W1-MISMATCH",
                "codes": ["N0-SIGNOFF-W1-MISMATCH"],
                "b_n0": next(iter(b_n0_values)), "b_sign": next(iter(b_sign_values)),
            })

    # DUPLICATE-SESSION-LOG among SESSION-PASS
    for i in range(len(sign_pass_list)):
        for j in range(i + 1, len(sign_pass_list)):
            a, b = sign_pass_list[i], sign_pass_list[j]
            ov = _log_ranges_overlap(
                (a["start_s"], a["end_s"]), (b["start_s"], b["end_s"])
            )
            same_sha = (
                sha256_file(str(ad / a["log"])) is not None
                and sha256_file(str(ad / a["log"])) == sha256_file(str(ad / b["log"]))
            )
            if ov or same_sha:
                permanent_failures.append({
                    "file": b["log"], "verdict": "DUPLICATE-SESSION-LOG",
                    "codes": ["DUPLICATE-SESSION-LOG"],
                    "other_file": a["log"], "overlap": ov, "same_content_sha256": same_sha,
                    "a_range": [a["start_s"], a["end_s"]], "b_range": [b["start_s"], b["end_s"]],
                })

    n0_process_pass = (
        len(n0_pass_list) >= 1
        and len(b_n0_values) == 1
        and next(iter(b_n0_values)) == DECLARED_BASE
        and (len(sign_pass_list) == 0 or b_sign_values == {DECLARED_BASE})
        and not any("N0-PROCESS" in c or "N0-SIGNOFF" in c for pf in permanent_failures for c in pf.get("codes", []))
    )

    if permanent_failures:
        overall = "FAIL"
    elif n0_process_pass and len(sign_pass_list) >= 3:
        overall = "PASS (DIR-UNEQUIP-M2, C-3B-SIGNOFF v1)"
    else:
        overall = "NOT-OBSERVED (incomplete runs)"

    reasons_for_nonpass: list[dict[str, Any]] = []
    for s in sessions:
        if s["verdict"] not in ("SESSION-PASS", "N0-PASS"):
            item: dict[str, Any] = {"file": s["log"], "verdict": s["verdict"]}
            if s["verdict"] in ("SESSION-NOT-OBSERVED", "N0-NOT-OBSERVED"):
                c = s.get("counts") or {}
                item.update({
                    "valid_windows": c.get("valid_windows", 0),
                    "missing_windows": max(0, 2 - c.get("valid_windows", 0)) if s["verdict"] == "SESSION-NOT-OBSERVED" else None,
                    "w1_segments": c.get("W1", 0),
                    "missing_w1": max(0, 2 - c.get("W1", 0)),
                    "out_of_scope_windows": c.get("out_of_scope_windows", 0),
                    "env_gate": c.get("env_gate", 0),
                    "aborted_pending": c.get("aborted_pending", 0),
                })
            elif s["verdict"] == "FAIL":
                item["failure_codes"] = s.get("failure_codes")
            elif s["verdict"] == "INVALID-CONFIG" and s.get("config_mismatches"):
                item["config_mismatches"] = s["config_mismatches"][:4]
            reasons_for_nonpass.append(item)

    missing = {
        "valid N0-PASS sessions": f"{len(n0_pass_list)}/1",
        "SESSION-PASS sessions": f"{len(sign_pass_list)}/3",
        "non_pass_sessions": reasons_for_nonpass,
    }
    return {
        "verdict": overall,
        "n0_process_pass": n0_process_pass,
        "valid_n0_count": len(n0_pass_list),
        "valid_signoff_count": len(sign_pass_list),
        "b_n0_values": sorted(str(b) for b in b_n0_values),
        "b_sign_values": sorted(str(b) for b in b_sign_values),
        "permanent_failures": permanent_failures,
        "invalid_configs": invalid_configs,
        "sessions": sessions,
        "missing": missing,
        "exit_code": EXIT_BY_ARCHIVE_VERDICT[overall],
    }


# --------------------------------------------------------------------------------------
# Self-test (contract section 7.4 + extended edge cases)
# --------------------------------------------------------------------------------------

SELFTEST_IDENTITY = (
    "CharacterPanel-scenegraph-v249-signoff-20261227-7a3942a209-cl94faaed0c6-20261227T042036Z"
)


def _fmt_ts(total_ms: int) -> str:
    total_ms %= 86400000
    hh, rem = divmod(total_ms, 3600000)
    mm, rem = divmod(rem, 60000)
    ss, ms = divmod(rem, 1000)
    return f"[{hh:02d}:{mm:02d}:{ss:02d}.{ms:03d}] [1234 ] [I] "


def synth_session_lines(mode: str, base_ms: int, *, n_windows: int = 2, n_w1: int = 2,
                        include_identity: bool = True) -> list[str]:
    lines: list[str] = []
    t = base_ms

    def add(msg: str, dt: int = 10) -> None:
        nonlocal t
        lines.append(_fmt_ts(t) + msg)
        t += dt

    add("CharacterPanel v1-2-1-0")
    probe_str = "false" if mode == "n0" else "true"
    trials_val = 1 if mode == "n0" else 3
    add(f"EXPERIMENT setting IndependentGraph=off")
    add("DIAGNOSTICS setting DetailedAnimationTrace=true")
    add(f"EXPERIMENT setting NativeQueryProbe=true")
    add(f"EXPERIMENT setting NativeQueryPredictionGateProbe=true")
    add(f"EXPERIMENT setting NativeQueryPredictionProbe={probe_str}")
    add(f"EXPERIMENT setting NativeQueryPredictionTrials={trials_val}")
    add(f"EXPERIMENT setting NativeQueryWorldRefProbe=true")
    add(f"EXPERIMENT setting PanelClipProjection=true equipped-write=weapon-type")
    add("EXPERIMENT setting PanelClipProjectionShell=separate")
    add("EXPERIMENT setting PanelClipProjectionModeGate=looping")
    if include_identity:
        add(f"SCENEGRAPH BUILD {SELFTEST_IDENTITY} runtime=1-6-1170-0")

    # 2 valid W1 segments (is-unequipping-rise, r-type=1, l-type=9, r-eq=1, speed=1.0, 0.0->1.4667)
    for seg in range(1, n_w1 + 1):
        add(f"WORLD REF PROBE actor=00000014 segment={seg} seq=1 phase=segment-start t-ms=0 trigger-source=is-unequipping-rise r-type=1 l-type=9 r-eq=1 l-eq=9 cds=1 iuneq=0 drawn=1 wstate=3 paused=0")
        add(f"WORLD REF PROBE actor=00000014 segment={seg} seq=2 phase=pre-clip t-ms=0 trigger-source=is-unequipping-rise r-type=1 l-type=9 r-eq=1 l-eq=9 cds=1 iuneq=0 drawn=1 wstate=3 paused=0 name='SCAR_1HM_Ready_Dummy1' base='Animations\\SCAR_1hmReadyDummy.hkx' binding-index=15073 speed=1.0000 local-time=0.1000 mode=0 flags=0x10 bound='' oar-path='' oar-variant='' oar-mod='' truncated=false")
        add(f"WORLD REF PROBE actor=00000014 segment={seg} seq=3 phase=pre-clip t-ms=0 trigger-source=is-unequipping-rise r-type=1 l-type=9 r-eq=1 l-eq=9 cds=1 iuneq=0 drawn=1 wstate=3 paused=0 name='MT_Idle.HKX' base='Animations\\male\\MT_Idle.HKX' binding-index=12219 speed=1.0000 local-time=0.5000 mode=1 flags=0x00 bound='' oar-path='' oar-variant='' oar-mod='' truncated=false")
        add(f"WORLD REF PROBE actor=00000014 segment={seg} seq=4 phase=clip-enter t-ms=50 trigger-source=is-unequipping-rise r-type=1 l-type=9 r-eq=1 l-eq=9 cds=0 iuneq=1 drawn=1 wstate=3 paused=0 name='1HM_Unequip' base='Animations\\1HM_Unequip.hkx' binding-index=75 speed=1.0000 local-time=0.0000 mode=0 flags=0x00 bound='' oar-path='data\\meshes\\actors\\character\\animations\\OpenAnimationReplacer\\Smooth Moveset - 1hm\\1hm_unequip.hkx' oar-variant='' oar-mod='Smooth Moveset - 1hm' truncated=false", dt=2250)
        add(f"WORLD REF PROBE actor=00000014 segment={seg} seq=5 phase=clip-exit t-ms=2300 trigger-source=is-unequipping-rise r-type=1 l-type=9 r-eq=1 l-eq=9 cds=0 iuneq=0 drawn=0 wstate=0 paused=0 name='1HM_Unequip' base='Animations\\1HM_Unequip.hkx' binding-index=75 speed=1.0000 local-time=1.4667 mode=0 flags=0x00 bound='' oar-path='' oar-variant='' oar-mod='' truncated=false lived-ms=2250")
        add(f"WORLD REF PROBE actor=00000014 segment={seg} seq=6 phase=idle-stable t-ms=4000 trigger-source=is-unequipping-rise r-type=0 l-type=9 r-eq=0 l-eq=9 cds=0 iuneq=0 drawn=0 wstate=0 paused=0 name='MT_Idle.HKX' base='Animations\\male\\MT_Idle.HKX' binding-index=12219 speed=1.0000 local-time=5.0000 mode=1 flags=0x00 bound='' oar-path='' oar-variant='' oar-mod='' truncated=false", dt=1000)

    if mode == "signoff":
        for w in range(n_windows):
            req = 10 + w * 2
            add(f"ANIMATION NATIVE QUERY actor=00000014 request={req} phase=condition-sources scope=real-actor source-hands=(00000000,00043324) 597-source=form-classification 597-left=12 597-right=0")
            add(f"ANIMATION NATIVE PREDICTION actor=00000014 request={req} source-generation=1 phase=gate scope=real-actor active-index=0 graphs=2 project='DefaultFemale' event='Unequip' panel-event='Unequip' event-id=144 lookup=ok current-bindings=[9034] partial=false mapped=true reason=ok prediction-called=false")
            add(f"ANIMATION NATIVE PREDICTION actor=00000014 request={req} source-generation=1 phase=scan scope=real-actor scan-only=false mode=private-shell event='Unequip' panel-event='Unequip' event-id=144 query-event='Unequip' query-event-id=144 query-source=intent-fixed-unequip active-machines=12 virtual-context=enabled")
            add(f"SIGNOFF WINDOW N0 actor=00000014 request={req} source-generation=1 trials=3 query-event='Unequip' query-source=intent-fixed-unequip phase=n0-baseline words-count=652 queue-head32-readable=true queue-head32=0x0123456789abcdef active-nodes-count=114 active-bindings-count=3", dt=30)
            for trial in (1, 2, 3):
                add(f"ANIMATION NATIVE PREDICTION actor=00000014 request={req} source-generation=1 phase=call scope=real-actor mode=private-shell event='Unequip' panel-event='Unequip' event-id=144 query-event='Unequip' query-event-id=144 query-source=intent-fixed-unequip gate-reason=ok prediction-called=true returned=true count=1 truncated=false snapshot-equal=true world-snapshot-equal=true source-control-ok=true private-prng-readable=true private-prng-changed=false elapsed-us=38 virtual-context=on pre-graph-types=(1,9) pre-equip-types=(1,9) pre-hands=(560c2a4c,00043324) hand-source=previous load-us=9000 activate-us=100 context-us=300000 predict-us=38 index-us=6000 total-shell-us=315000 trial={trial} trials=3")
                add(f"PANEL CLIP PROJECTION actor=00000014 request={req} phase=source-control fields-moved='cloneState' accepted=true active=0x2 active-count=114->114")
                add(f"PANEL CLIP PROJECTION actor=00000014 request={req} phase=source-control when=after-cleanup outcome=stable graph=0x1 active=0x2 active-count=114 active-identities=abc words=0x3 word-count=652 word-hash=def queue=0x4 queue-header-21=123 field-hash=[1,2,3,4,5,6,7]")
                add(f"ANIMATION NATIVE PREDICTION actor=00000014 request={req} source-generation=1 phase=snapshot scope=real-actor mode=private-shell equal=true changed=none oar-active-paths-equal=true active-node-ids-equal=true")
                add(f"ANIMATION NATIVE PREDICTION actor=00000014 request={req} source-generation=1 phase=record scope=real-actor mode=private-shell seq=0 name='1HM_Unequip' base='Animations\\1HM_Unequip.hkx' base-index=75 base-status=unique weight=0x3f800000 f1=0x3f800000 f2=0x00000000 f3=0x00000000 b0=0x00", dt=50)
            # Non-contiguous non-pred query row after calls (real pattern from v248 log)
            add(f"ANIMATION NATIVE QUERY actor=00000014 request={req} phase=intent action=weapon-idle reason=boundary target=magic bases='Animations\\MLh_Idle.hkx' source-drawn=true virtual-drawn=true skipped=no-transition", dt=500)
        # Add one non-declared WeapEquip observation group to verify §5.4 non-blocking
        req = 99
        add(f"ANIMATION NATIVE QUERY actor=00000014 request={req} phase=condition-sources scope=real-actor source-hands=(560c2a4c,00043324) 597-source=form-classification")
        add(f"ANIMATION NATIVE PREDICTION actor=00000014 request={req} source-generation=1 phase=gate scope=real-actor active-index=0 graphs=2 project='DefaultFemale' event='WeapEquip' panel-event='WeapEquip' event-id=2 lookup=ok reason=ok prediction-called=false")
        add(f"ANIMATION NATIVE PREDICTION actor=00000014 request={req} source-generation=1 phase=scan scope=real-actor query-event='WeapEquip' query-event-id=2 query-source=panel-event virtual-context=off")
        add(f"ANIMATION NATIVE PREDICTION actor=00000014 request={req} source-generation=1 phase=call scope=real-actor event='WeapEquip' query-event='WeapEquip' query-source=panel-event prediction-called=true returned=true count=1 snapshot-equal=true world-snapshot-equal=true source-control-ok=true virtual-context=off pre-graph-types=(0,0) hand-source=none trial=1 trials=3")
        add(f"PANEL CLIP PROJECTION actor=00000014 request={req} phase=source-control when=after-cleanup outcome=stable graph=0x1")
        add(f"ANIMATION NATIVE PREDICTION actor=00000014 request={req} source-generation=1 phase=snapshot scope=real-actor equal=true changed=none oar-active-paths-equal=true active-node-ids-equal=true")
        add(f"ANIMATION NATIVE PREDICTION actor=00000014 request={req} source-generation=1 phase=record scope=real-actor seq=0 name='DG_1hmEquip' base='Animations\\1HM_Equip.hkx' base-index=22 base-status=unique weight=0x3f800000 f1=0x3f800000 f2=0x3f800000 f3=0x00000000 b0=0x00")
    add("Session normal exit marker", dt=1000)
    return lines


def run_self_tests(repo_root: str) -> tuple[bool, list[dict[str, Any]]]:
    import shutil
    results: list[dict[str, Any]] = []
    n0_tpl = Path(repo_root) / "dist/native-query-v249-20261227/CharacterPanel-n0.ini"
    sign_tpl = Path(repo_root) / "dist/native-query-v249-20261227/CharacterPanel-signoff.ini"
    n0_bytes = n0_tpl.read_bytes()
    sign_bytes = sign_tpl.read_bytes()

    def wtext(path: Path, lines: list[str]) -> None:
        with open(path, "w", encoding="utf-8", newline="\r\n") as f:
            f.write("\r\n".join(lines) + "\r\n")

    def record(name: str, ok: bool, detail: Any = "") -> None:
        results.append({"case": name, "ok": bool(ok), "detail": detail})

    with tempfile.TemporaryDirectory(prefix="v249_selftest_") as tmp:
        tmp_path = Path(tmp)
        empty_skse = tmp_path / "empty_skse"
        empty_skse.mkdir()

        # Case 1: 1 N0 + 3 SIGNOFF with distinct start/end times -> PASS, exit 0
        c1 = tmp_path / "case1"
        c1.mkdir()
        p = c1 / "run0-n0.log"
        wtext(p, synth_session_lines("n0", 10 * 3600000))
        (c1 / "run0-n0.ini").write_bytes(n0_bytes)
        os.utime(p, (1000000, 1000000))
        for idx in (1, 2, 3):
            lp = c1 / f"run{idx}.log"
            wtext(lp, synth_session_lines("signoff", (10 + idx) * 3600000))
            (c1 / f"run{idx}.ini").write_bytes(sign_bytes)
            os.utime(lp, (1000000 + idx, 1000000 + idx))
        v1 = evaluate_archive(str(c1), skse_dir=str(empty_skse))
        code1 = main(["--archive-dir", str(c1), "--skse-dir", str(empty_skse), "--quiet"]) if False else v1["exit_code"]
        record("selftest-1: 1 N0 + 3 SIGNOFF -> PASS (exit 0)",
               v1["verdict"] == "PASS (DIR-UNEQUIP-M2, C-3B-SIGNOFF v1)" and code1 == 0,
               {"verdict": v1["verdict"], "exit_code": code1})

        # Case 2: run2 trial 3 base differs -> TRIAL-DIVERGENT permanent FAIL (exit 1), even with run4 pass
        c2 = tmp_path / "case2"
        shutil.copytree(c1, c2)
        lp2 = c2 / "run2.log"
        txt2 = read_lines(str(lp2))
        seen_calls = 0
        out2 = []
        for l in txt2:
            if "phase=call " in l and "request=12 " in l:
                seen_calls += 1
            if seen_calls == 3 and "phase=record" in l and "request=12 " in l:
                l = l.replace("base='Animations\\1HM_Unequip.hkx'", "base='Animations\\2HM_Unequip.hkx'")
            out2.append(l)
        wtext(lp2, out2)
        lp4 = c2 / "run4.log"
        wtext(lp4, synth_session_lines("signoff", 20 * 3600000))
        (c2 / "run4.ini").write_bytes(sign_bytes)
        os.utime(lp4, (1000100, 1000100))
        v2 = evaluate_archive(str(c2), skse_dir=str(empty_skse))
        td_found = any("TRIAL-DIVERGENT" in pf.get("codes", []) for pf in v2["permanent_failures"])
        record("selftest-2: TRIAL-DIVERGENT permanent FAIL despite run4 pass",
               v2["verdict"] == "FAIL" and v2["exit_code"] == 1 and td_found,
               {"verdict": v2["verdict"], "exit_code": v2["exit_code"], "codes": [pf.get("codes") for pf in v2["permanent_failures"]]})

        # Case 3: source-hands=(560c2a4c,00043324) -> REAL-RIGHT-HAND-NOT-EMPTY permanent FAIL
        lp3 = tmp_path / "case3.log"
        txt3 = [
            l.replace("source-hands=(00000000,00043324)", "source-hands=(560c2a4c,00043324)")
            if "request=10 " in l and "condition-sources" in l else l
            for l in synth_session_lines("signoff", 30 * 3600000)
        ]
        wtext(lp3, txt3)
        ini3 = tmp_path / "case3.ini"
        ini3.write_bytes(sign_bytes)
        r3 = evaluate_session(str(lp3), str(ini3), "signoff", skse_dir=str(empty_skse))
        record("selftest-3: REAL-RIGHT-HAND-NOT-EMPTY permanent FAIL",
               r3["verdict"] == "FAIL" and "REAL-RIGHT-HAND-NOT-EMPTY" in r3["failure_codes"],
               r3["failure_codes"])

        # Case 4: 1 N0 + 2 SIGNOFF -> NOT-OBSERVED (incomplete runs), exit 2, says missing 1 SIGNOFF
        c4 = tmp_path / "case4"
        shutil.copytree(c1, c4)
        (c4 / "run3.log").unlink()
        (c4 / "run3.ini").unlink()
        v4 = evaluate_archive(str(c4), skse_dir=str(empty_skse))
        record("selftest-4: 1 N0 + 2 SIGNOFF -> NOT-OBSERVED (exit 2) missing 1 SIGNOFF",
               v4["verdict"] == "NOT-OBSERVED (incomplete runs)" and v4["exit_code"] == 2
               and v4["missing"]["SESSION-PASS sessions"] == "2/3",
               v4["missing"])

        # Case 5: same SESSION-PASS log copied to another name -> DUPLICATE-SESSION-LOG FAIL
        c5 = tmp_path / "case5"
        shutil.copytree(c1, c5)
        shutil.copyfile(c5 / "run1.log", c5 / "run5.log")
        shutil.copyfile(c5 / "run1.ini", c5 / "run5.ini")
        v5 = evaluate_archive(str(c5), skse_dir=str(empty_skse))
        dup_found = any("DUPLICATE-SESSION-LOG" in pf.get("codes", []) for pf in v5["permanent_failures"])
        record("selftest-5: duplicate SESSION-PASS log -> DUPLICATE-SESSION-LOG FAIL",
               v5["verdict"] == "FAIL" and v5["exit_code"] == 1 and dup_found,
               v5["verdict"])

        # Case 6: phase=snapshot oar-active-paths-equal=false -> P-3 FAIL
        lp6 = tmp_path / "case6.log"
        wtext(lp6, [
            l.replace("oar-active-paths-equal=true", "oar-active-paths-equal=false") if "phase=snapshot" in l else l
            for l in synth_session_lines("signoff", 31 * 3600000)
        ])
        ini6 = tmp_path / "case6.ini"
        ini6.write_bytes(sign_bytes)
        r6 = evaluate_session(str(lp6), str(ini6), "signoff", skse_dir=str(empty_skse))
        record("selftest-6: snapshot oar-active-paths-equal=false -> FAIL (P-3)",
               r6["verdict"] == "FAIL" and r6["exit_code"] == 1 and len(r6["p3"]) > 0,
               r6["p3"][:2])

        # Case 7: INVALID-CONFIG (exit 3) not counted, not permanent FAIL unless safety anomaly
        c7 = tmp_path / "case7"
        c7.mkdir()
        lp7 = c7 / "run1.log"
        wtext(lp7, synth_session_lines("n0", 32 * 3600000))  # log is n0 (Probe=false Trials=1)
        # Pair a signoff INI (Probe=true Trials=3) and also pass --expect-mode n0 for the single-session case
        (c7 / "run1.ini").write_bytes(sign_bytes)
        r7a = evaluate_session(str(lp7), str(ini3), "n0", skse_dir=str(empty_skse))  # signoff ini with expect n0
        v7a = evaluate_archive(str(c7), skse_dir=str(empty_skse))  # paired signoff ini auto-selects signoff -> INI matches signoff? log setting Probe=false mismatches signoff -> INVALID-CONFIG
        # Add circuit-open to the same log (safety anomaly inside INVALID-CONFIG log)
        lines7b = read_lines(str(lp7)) + [
            _fmt_ts(33 * 3600000) + "ANIMATION NATIVE PREDICTION actor=00000014 request=99 source-generation=1 phase=circuit-open scope=real-actor reason=world-snapshot-changed changed=variable-words"
        ]
        wtext(lp7, lines7b)
        v7b = evaluate_archive(str(c7), skse_dir=str(empty_skse))
        record("selftest-7: INVALID-CONFIG exit 3; only permanent FAIL on safety anomaly",
               r7a["verdict"] == "INVALID-CONFIG" and r7a["exit_code"] == 3
               and v7a["verdict"] == "NOT-OBSERVED (incomplete runs)" and v7a["exit_code"] == 2
               and v7b["verdict"] == "FAIL" and v7b["exit_code"] == 1,
               {"single": r7a["verdict"], "archive_clean_ic": v7a["verdict"], "archive_safety_ic": v7b["verdict"]})

        # Case 8: Trial 1 pre-refusal (0 call, scan + SIGNOFF WINDOW + refused trial=1 reason=private-pre-hand-source-missing)
        #        -> CONTEXT-REFUSED FAIL
        lp8 = tmp_path / "case8.log"
        base8 = synth_session_lines("signoff", 34 * 3600000)
        out8 = []
        skip = False
        for l in base8:
            if skip:
                # Stop skipping once we pass the end of request=10's prediction block (identified by request=12's intent/cond line or phase=intent of request=10 after calls)
                if ("request=10 " in l and "phase=intent" in l):
                    skip = False
                    # Skip this trailing intent too? It's harmless to include, but let's drop it for clean structure
                    continue
                elif "request=12 " in l or "request=99 " in l:
                    skip = False
                else:
                    continue
            if "phase=gate " in l and "request=10 " in l:
                # Emit gate + scan + SIGNOFF WINDOW + refused(trial=1) and skip rest of req=10 group
                out8.append(l)
                continue
            if "phase=scan " in l and "request=10 " in l:
                out8.append(l)
                out8.append(_fmt_ts(35 * 3600000) + "SIGNOFF WINDOW N0 actor=00000014 request=10 source-generation=1 trials=3 query-event='Unequip' query-source=intent-fixed-unequip phase=n0-baseline words-count=652 queue-head32-readable=true queue-head32=0x0123456789abcdef active-nodes-count=114 active-bindings-count=3")
                out8.append(_fmt_ts(35 * 3600000 + 50) + "ANIMATION NATIVE PREDICTION actor=00000014 request=10 source-generation=1 phase=refused scope=real-actor mode=private-shell event='Unequip' panel-event='Unequip' event-id=144 reason=private-pre-hand-source-missing prediction-called=false query-event='Unequip' query-event-id=144 query-source=intent-fixed-unequip trial=1 trials=3")
                skip = True
                continue
            out8.append(l)
        wtext(lp8, out8)
        ini8 = tmp_path / "case8.ini"
        ini8.write_bytes(sign_bytes)
        r8 = evaluate_session(str(lp8), str(ini8), "signoff", skse_dir=str(empty_skse))
        record("selftest-8: trial=1 pre-refusal private-pre-* -> CONTEXT-REFUSED (not masked)",
               r8["verdict"] == "FAIL" and "CONTEXT-REFUSED" in r8["failure_codes"],
               {"verdict": r8["verdict"], "codes": r8["failure_codes"], "p2": r8["p2"]})

    return all(r["ok"] for r in results), results


def print_session_summary(res: dict[str, Any]) -> None:
    print("=" * 78)
    print(f"Log: {res['log']}")
    print(f"INI: {res['ini']}  |  Expected mode: {res['expect_mode']}")
    print(f"Counts: pred={res['counts']['pred']} signoff={res['counts']['signoff']} W1={res['counts']['W1']} valid_windows={res['counts']['valid_windows']}")
    if res.get("B_N0"):
        print(f"B_N0: {res['B_N0']}")
    if res.get("B_sign"):
        print(f"B_sign: {res['B_sign']}")
    print(f"L1: {'PASS' if res['l1_ok'] else 'FAIL'} (P-2 fails={len(res['p2'])}, P-3 fails={len(res['p3'])}, P-5 fails={len(res['p5'])}, W1 fails={len(res['w1_fails'])})")
    if res["config_mismatches"]:
        print(f"Config mismatches ({len(res['config_mismatches'])}): {res['config_mismatches'][:6]}")
    if res.get("failure_codes"):
        print(f"Failure codes: {res['failure_codes']}")
    for d in res.get("perm_details", [])[:8]:
        print(f"  failure detail: {d}")
    for d in (res["p3"] + res["p5"])[:5]:
        print(f"  L1 detail: {d}")
    for d in res["p2"][:5]:
        print(f"  P-2 detail: {d}")
    for w in res["w_list"]:
        print(f"  W1 seg={w['segment']} L{w['line_no']} base={w['main_base']} speed={w['main_speed']} dur={w['main_dur_ms']}ms local={w['main_local_enter']}->{w['main_local_exit']} (diff={w['main_local_exit'] - w['main_local_enter']:.4f})")
    if "windows" in res:
        w = res["windows"]
        print(f"Windows: valid={w['valid_windows']} context_refused={len(w['context_refused'])} aborted_pending={len(w['window_aborted_pending'])} env_gate_refused={len(w['env_gate_refused'])} out_of_scope={len(w['out_of_scope_windows'])}")
    if res.get("non_declared_observations"):
        obs = res["non_declared_observations"]
        print(f"Non-declared observations ({len(obs)} rows): {obs[:3]}")
    print(f"SESSION VERDICT: {res['verdict']}")
    print("=" * 78)


def print_archive_summary(res: dict[str, Any]) -> None:
    print("=" * 78)
    print(f"N0-PROCESS-PASS: {res['n0_process_pass']}  |  valid N0-PASS sessions: {res['missing']['valid N0-PASS sessions']}  |  SESSION-PASS sessions: {res['missing']['SESSION-PASS sessions']}")
    print(f"B_N0 values: {res['b_n0_values']}  |  B_sign values: {res['b_sign_values']}")
    for s in res["sessions"]:
        mode = s.get("expect_mode", "-")
        c = s.get("counts") or {}
        extra = ""
        if c:
            extra = f" windows={c.get('valid_windows')} W1={c.get('W1')}"
        if s.get("failure_codes"):
            extra += f" codes={s['failure_codes']}"
        print(f"  {s['log']:<20} [{mode:<7}] {s['verdict']}{extra}")
    if res["permanent_failures"]:
        print("Permanent failures:")
        for pf in res["permanent_failures"]:
            short = {k: v for k, v in pf.items() if k not in ("perm_details", "p2", "p3", "p5", "w1_fails", "safety_issues")}
            print(" ", short)
    if res["invalid_configs"]:
        print(f"Invalid-config sessions ({len(res['invalid_configs'])}): {[x['log'] + ':' + x['verdict'] for x in res['invalid_configs']]}")
    if res["missing"]["non_pass_sessions"]:
        print("Non-pass session details:")
        for np in res["missing"]["non_pass_sessions"]:
            print(" ", np)
    print(f"VERDICT: {res['verdict']}")
    print("=" * 78)


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="v249 (C-3B-SIGNOFF v1) offline verdict tool")
    ap.add_argument("--session", help="Single session log path")
    ap.add_argument("--ini", help="Paired session INI copy path (required for --session)")
    ap.add_argument("--expect-mode", choices=["n0", "signoff"], default=None,
                    help="Expected mode for --session (default: inferred from --ini NativeQueryPredictionProbe)")
    ap.add_argument("--archive-dir", help="Archive directory containing run*.log and paired .ini files")
    ap.add_argument("--skse-dir", default=None, help="SKSE directory for .crash checks (default: standard SKSE path)")
    ap.add_argument("--json", nargs="?", const="-", default=None,
                    help="Write JSON details to file path; if given without a path (or '-'), print JSON to stdout")
    ap.add_argument("--self-test", action="store_true", help="Run built-in self-tests and exit")
    args = ap.parse_args(argv)

    script_dir = Path(__file__).resolve().parent
    repo_root = str(script_dir.parent if script_dir.name == "tools" else script_dir.parents[1])

    if args.self_test:
        ok_all, results = run_self_tests(repo_root)
        for r in results:
            print(f"[{'PASS' if r['ok'] else 'FAIL'}] {r['case']}: {r['detail']}")
        print(f"SELF-TEST SUMMARY: {sum(1 for r in results if r['ok'])}/{len(results)} passed")
        return 0 if ok_all else 1

    try:
        if args.session:
            if not args.ini:
                print("ERROR: --session requires --ini", file=sys.stderr)
                return 4
            mode = args.expect_mode
            if mode is None:
                cp = parse_ini(args.ini)
                mode = "n0" if (cp is not None and bool_norm(ini_get(cp, "Experiment", "NativeQueryPredictionProbe")) == "false") else "signoff"
            res = evaluate_session(args.session, args.ini, mode, skse_dir=args.skse_dir)
            if args.json and args.json != "-":
                with open(args.json, "w", encoding="utf-8") as f:
                    json.dump(res, f, ensure_ascii=False, indent=2, default=str)
            if args.json == "-":
                print(json.dumps(res, ensure_ascii=False, indent=2, default=str))
            else:
                print_session_summary(res)
            return res["exit_code"]

        if args.archive_dir:
            res = evaluate_archive(args.archive_dir, skse_dir=args.skse_dir)
            if args.json and args.json != "-":
                with open(args.json, "w", encoding="utf-8") as f:
                    json.dump(res, f, ensure_ascii=False, indent=2, default=str)
            if args.json == "-":
                print(json.dumps(res, ensure_ascii=False, indent=2, default=str))
            else:
                print_archive_summary(res)
            return res["exit_code"]
    except FileNotFoundError as e:
        print(f"ERROR: file not found: {e}", file=sys.stderr)
        return 4

    ap.print_help()
    return 4


if __name__ == "__main__":
    sys.exit(main())
