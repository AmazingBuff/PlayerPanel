#!/usr/bin/env python3
"""Offline verdict tool for v248 (C-3B-WREF v1).

Implements docs/diagnostics/native-query-v248-contract-20261227/README.md
sections 5 and 6 verbatim. Pure Python standard library; read-only against
the supplied log and installation directory.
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
from collections import defaultdict
from typing import Any

IDLE_LEAF_EXACT = {
    "mt_idle.hkx",
    "1hm_idle.hkx",
    "mlh_idle.hkx",
    "2hm_idle.hkx",
    "idle.hkx",
}

PRED_PHASES_ALLOWED = {"gate", "scan", "call", "snapshot", "record", "refused"}
WREF_PHASES_ALLOWED = {
    "segment-start",
    "pre-clip",
    "clip-enter",
    "clip-exit",
    "idle-stable",
    "budget-stop",
    "budget-exhausted",
}
WREF_POST_START_PHASES = {"clip-enter", "clip-exit", "idle-stable", "budget-stop"}
WREF_CLIP_PHASES = {"pre-clip", "clip-enter", "clip-exit", "idle-stable"}
BASE_STATUS_ALLOWED = {"unique", "ambiguous", "unresolved"}

EXPECTED_INI: dict[str, dict[str, str]] = {
    "Experiment": {
        "IndependentGraph": "off",
        "PanelClipProjection": "true",
        "PanelClipProjectionShell": "separate",
        "PanelClipProjectionModeGate": "looping",
        "NativeQueryProbe": "true",
        "NativeQueryPredictionGateProbe": "true",
        "NativeQueryPredictionProbe": "true",
        "NativeQueryWorldRefProbe": "true",
        "SourceTimeline": "off",
        "ClipActivateWatch": "false",
        "WorldEquipProbe": "false",
    },
    "Diagnostics": {
        "DetailedAnimationTrace": "true",
    },
}

CONTEXT_REFUSED_PREFIXES = ("private-pre-", "private-default-", "private-intent-")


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


def norm_path(path: str) -> str:
    return (path or "").strip().replace("/", "\\").lower()


def bits_to_float(hexstr: str) -> float:
    v = int(hexstr, 16) & 0xFFFFFFFF
    return struct.unpack("<f", struct.pack("<I", v))[0]


def is_transition_candidate(base: str, mode: int) -> bool:
    del mode  # §5.2: judged by leaf name only; mode is reported, not filtered on.
    nb = norm_base(base)
    if not nb:
        return False
    leaf = leaf_name(nb)
    if leaf in IDLE_LEAF_EXACT:
        return False
    if leaf.startswith("mt_idle") or leaf.startswith("scar_"):
        return False
    return True


def _field_str(pattern: str, line: str, cast=str, default: Any = None) -> Any:
    m = re.search(r"(?<![\w-])" + pattern, line)
    if not m:
        return default
    val = m.group(1)
    try:
        return cast(val)
    except (ValueError, TypeError):
        return default


def sha256_file(path: str) -> str | None:
    if not os.path.isfile(path):
        return None
    h = hashlib.sha256()
    with open(path, "rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest().upper()


def parse_log_lines(lines: list[str]) -> dict[str, Any]:
    pred_rows: list[dict[str, Any]] = []
    wref_rows: list[dict[str, Any]] = []
    all_lines_with_no: list[tuple[int, str]] = []

    identity_strings: list[str] = []
    log_setting_rows: list[tuple[int, str, str]] = []
    after_cleanup_rows: list[tuple[int, str, str]] = []
    p_dispatch: dict[int, list[dict[str, Any]]] = defaultdict(list)
    p_binding: dict[int, list[dict[str, Any]]] = defaultdict(list)

    error_e_rows: list[tuple[int, str]] = []
    exception_rows: list[tuple[int, str]] = []
    circuit_open_rows: list[tuple[int, str]] = []
    w0_lines: list[int] = []

    re_identity = re.compile(r"CharacterPanel-scenegraph-[^\s'\"]+")
    re_w0 = re.compile(r"(?<![\w-])w0=")
    re_exception = re.compile(r"exception", re.IGNORECASE)

    for idx, raw in enumerate(lines, start=1):
        line = raw.rstrip("\r\n")
        all_lines_with_no.append((idx, line))

        if "[E]" in line:
            error_e_rows.append((idx, line))
        if re_exception.search(line):
            exception_rows.append((idx, line))
        if "circuit-open" in line:
            circuit_open_rows.append((idx, line))
        if re_w0.search(line):
            w0_lines.append(idx)

        for m in re_identity.finditer(line):
            identity_strings.append(m.group(0))

        if "EXPERIMENT setting " in line or "DIAGNOSTICS setting " in line:
            pos = line.find("setting ")
            if pos >= 0:
                rest = line[pos + len("setting "):]
                for kv in re.finditer(r"(\w+)=([^\s]+)", rest):
                    log_setting_rows.append((idx, kv.group(1), kv.group(2)))

        if "PANEL CLIP PROJECTION" in line:
            req_no = _field_str(r"request=(\d+)", line, int)
            if re.search(r"(?<![\w-])phase=source-control", line) and re.search(
                r"(?<![\w-])when=after-cleanup", line
            ):
                outcome = _field_str(r"outcome=([^\s]+)", line)
                after_cleanup_rows.append((idx, outcome or "<missing>", line))
            if req_no is not None:
                phases = re.findall(r"(?<![\w-])phase=([^\s]+)", line)
                if "dispatch" in phases:
                    node = _field_str(r"node='([^']*)'", line)
                    cand = _field_str(r"candidate='([^']*)'", line, default=None)
                    base_v = cand if cand is not None else _field_str(r"base='([^']*)'", line)
                    if node is not None or base_v is not None:
                        p_dispatch[req_no].append(
                            {"line_no": idx, "node": node, "base": base_v, "raw": line}
                        )
                if "binding-comparison" in phases:
                    p_binding[req_no].append(
                        {
                            "line_no": idx,
                            "base": _field_str(r"base='([^']*)'", line),
                            "bound": _field_str(r"bound='([^']*)'", line, default=""),
                            "replacement": _field_str(r"replacement=(\w+)", line),
                            "raw": line,
                        }
                    )

        if "ANIMATION NATIVE PREDICTION" in line:
            row: dict[str, Any] = {
                "line_no": idx,
                "raw": line,
                "actor": _field_str(r"actor=([0-9a-fA-F]+)", line, str),
                "request": _field_str(r"request=(\d+)", line, int),
                "source_generation": _field_str(r"source-generation=(\d+)", line, int),
                "phase": _field_str(r"phase=([^\s]+)", line, str),
            }
            ph = row["phase"]
            if ph in ("gate", "scan", "call", "refused"):
                row["query-event"] = _field_str(r"query-event='([^']*)'", line)
                row["panel-event"] = _field_str(r"panel-event='([^']*)'", line)
                row["event-id"] = _field_str(r"event-id=(-?\d+)", line, int)
            if ph == "scan":
                row["query-event-id"] = _field_str(r"query-event-id=(-?\d+)", line, int)
                row["query-source"] = _field_str(r"query-source=([^\s]+)", line)
                row["virtual-context"] = _field_str(r"virtual-context=(\w+)", line)
            elif ph == "call":
                row["query-event-id"] = _field_str(r"query-event-id=(-?\d+)", line, int)
                row["query-source"] = _field_str(r"query-source=([^\s]+)", line)
                row["returned"] = _field_str(r"returned=(\w+)", line)
                row["count"] = _field_str(r"count=(\d+)", line, int)
                row["truncated"] = _field_str(r"truncated=(\w+)", line)
                row["virtual-context"] = _field_str(r"virtual-context=(\w+)", line)
                row["world-snapshot-equal"] = _field_str(r"world-snapshot-equal=(\w+)", line)
                row["source-control-ok"] = _field_str(r"source-control-ok=(\w+)", line)
                row["elapsed-us"] = _field_str(r"elapsed-us=(\d+)", line, int)
                pre_g = re.search(r"pre-graph-types=\((-?\d+),(-?\d+)\)", line)
                pre_e = re.search(r"pre-equip-types=\((-?\d+),(-?\d+)\)", line)
                pre_h = re.search(r"pre-hands=\(([0-9a-fA-F]+),([0-9a-fA-F]+)\)", line)
                row["pre-graph-types"] = (int(pre_g.group(1)), int(pre_g.group(2))) if pre_g else None
                row["pre-equip-types"] = (int(pre_e.group(1)), int(pre_e.group(2))) if pre_e else None
                row["pre-hands"] = (pre_h.group(1), pre_h.group(2)) if pre_h else None
                row["hand-source"] = _field_str(r"hand-source=([^\s]+)", line)
                for k in (
                    "load-us",
                    "activate-us",
                    "context-us",
                    "predict-us",
                    "index-us",
                    "total-shell-us",
                ):
                    row[k] = _field_str(k + r"=(\d+)", line, int)
            elif ph == "snapshot":
                row["equal"] = _field_str(r"equal=(\w+)", line)
                row["changed"] = _field_str(r"changed=(\S+)", line)
            elif ph == "record":
                row["seq"] = _field_str(r"seq=(\d+)", line, int)
                row["name"] = _field_str(r"name='([^']*)'", line, default="")
                row["base"] = _field_str(r"base='([^']*)'", line, default="")
                row["base-index"] = _field_str(r"base-index=(-?\d+)", line, int)
                row["base-status"] = _field_str(r"base-status=([^\s]+)", line)
                row["weight"] = _field_str(r"weight=0x([0-9a-fA-F]+)", line)
                row["f1"] = _field_str(r"f1=0x([0-9a-fA-F]+)", line)
                row["f2"] = _field_str(r"f2=0x([0-9a-fA-F]+)", line)
                row["f3"] = _field_str(r"f3=0x([0-9a-fA-F]+)", line)
                row["b0"] = _field_str(r"b0=0x([0-9a-fA-F]+)", line)
            elif ph == "refused":
                row["reason"] = _field_str(r"reason=([^\s]+)", line)
                row["prediction-called"] = _field_str(r"prediction-called=(\w+)", line)
                row["virtual-context"] = _field_str(r"virtual-context=(\w+)", line)
            pred_rows.append(row)

        if "WORLD REF PROBE" in line:
            row = {
                "line_no": idx,
                "raw": line,
                "actor": _field_str(r"actor=([0-9a-fA-F]+)", line, str),
                "segment": _field_str(r"segment=(\d+)", line, int),
                "seq": _field_str(r"seq=(\d+)", line, int),
                "phase": _field_str(r"phase=([\w-]+)", line, str),
                "t-ms": _field_str(r"t-ms=(\d+)", line, int),
                "trigger-source": _field_str(r"trigger-source=([^\s]+)", line),
                "r-type": _field_str(r"r-type=(-?\d+)", line, int),
                "l-type": _field_str(r"l-type=(-?\d+)", line, int),
                "r-eq": _field_str(r"r-eq=(-?\d+)", line, int),
                "l-eq": _field_str(r"l-eq=(-?\d+)", line, int),
                "cds": _field_str(r"cds=(-?\d+)", line, int),
                "iuneq": _field_str(r"iuneq=(-?\d+)", line, int),
                "drawn": _field_str(r"drawn=(-?\d+)", line, int),
                "wstate": _field_str(r"wstate=(-?\d+)", line, int),
                "paused": _field_str(r"paused=(\d+)", line, int),
            }
            if row["phase"] in WREF_CLIP_PHASES:
                row["name"] = _field_str(r"name='([^']*)'", line, default="")
                row["base"] = _field_str(r"base='([^']*)'", line, default="")
                row["binding-index"] = _field_str(r"binding-index=(\d+)", line, int)
                row["speed"] = _field_str(r"speed=([-0-9.]+)", line, float, 0.0)
                row["local-time"] = _field_str(r"local-time=([-0-9.]+)", line, float, 0.0)
                row["mode"] = _field_str(r"mode=(-?\d+)", line, int, 0)
                row["flags"] = _field_str(r"flags=0x([0-9a-fA-F]+)", line)
                row["bound"] = _field_str(r"bound='([^']*)'", line, default="")
                row["oar-path"] = _field_str(r"oar-path='([^']*)'", line, default="")
                row["oar-variant"] = _field_str(r"oar-variant='([^']*)'", line, default="")
                row["oar-mod"] = _field_str(r"oar-mod='([^']*)'", line, default="")
                row["truncated"] = _field_str(r"truncated=(\w+)", line)
                if row["phase"] == "clip-exit":
                    row["lived-ms"] = _field_str(r"lived-ms=(\d+)", line, int)
            wref_rows.append(row)

    return {
        "lines": all_lines_with_no,
        "pred": pred_rows,
        "wref": wref_rows,
        "identity_strings": identity_strings,
        "log_settings": log_setting_rows,
        "after_cleanup": after_cleanup_rows,
        "p_dispatch": dict(p_dispatch),
        "p_binding": dict(p_binding),
        "error_e": error_e_rows,
        "exception": exception_rows,
        "circuit_open": circuit_open_rows,
        "w0": w0_lines,
    }


def ini_val_matches(actual: str | None, expected: str) -> bool:
    if actual is None:
        return False
    a = actual.strip().lower()
    e = expected.strip().lower()
    if e == "true":
        return a in ("true", "1")
    if e == "false":
        return a in ("false", "0")
    return a == e


def check_ini(install_dir: str) -> dict[str, Any]:
    ini_path = os.path.join(install_dir, "CharacterPanel.ini")
    items: list[dict[str, Any]] = []
    data: dict[str, dict[str, str]] = {}
    if os.path.isfile(ini_path):
        cp = configparser.ConfigParser(strict=False, interpolation=None)
        cp.optionxform = str
        try:
            cp.read(ini_path, encoding="utf-8")
        except UnicodeDecodeError:
            cp.read(ini_path, encoding="cp1252")
        for sec in cp.sections():
            data[sec.lower()] = {}
            for k, v in cp.items(sec, raw=True):
                data[sec.lower()][k.lower()] = v
    for sec, kv in EXPECTED_INI.items():
        for key, exp in kv.items():
            act = data.get(sec.lower(), {}).get(key.lower())
            ok = ini_val_matches(act, exp)
            items.append(
                {
                    "section": sec,
                    "key": key,
                    "expected": exp,
                    "actual": act,
                    "ok": ok,
                }
            )
    return {
        "path": ini_path,
        "exists": os.path.isfile(ini_path),
        "ok": bool(items) and all(i["ok"] for i in items),
        "items": items,
    }


def _is_context_refused(reason: str | None) -> bool:
    if not reason:
        return False
    if reason == "sync-bindings-failed":
        return True
    return any(reason.startswith(p) for p in CONTEXT_REFUSED_PREFIXES)


def evaluate(
    parsed: dict[str, Any],
    log_path: str,
    install_dir: str,
    expected_shas: dict[str, str | None],
    skip_hash_check: bool,
) -> dict[str, Any]:
    pred = parsed["pred"]
    wref = parsed["wref"]

    failures_p1: list[dict[str, Any]] = []
    failures_p2: list[dict[str, Any]] = []
    failures_p3: list[dict[str, Any]] = []
    failures_p5: list[dict[str, Any]] = []

    # ---------------- P-1 ----------------
    v248_ids = [s for s in parsed["identity_strings"] if "v248" in s]
    dirty_ids = [s for s in parsed["identity_strings"] if "+dirty" in s]
    identity_ok = bool(v248_ids) and not dirty_ids
    if not identity_ok:
        failures_p1.append(
            {
                "check": "identity-v248-clean",
                "v248_identities": v248_ids[:3],
                "dirty_identities": dirty_ids[:3],
                "any_identities": parsed["identity_strings"][:3],
            }
        )

    ini_check = check_ini(install_dir)
    if not ini_check["ok"]:
        bad = [i for i in ini_check["items"] if not i["ok"]]
        failures_p1.append({"check": "ini-switches-6.1", "mismatches": bad})

    file_hashes = {
        "dll": sha256_file(os.path.join(install_dir, "CharacterPanel.dll")),
        "pdb": sha256_file(os.path.join(install_dir, "CharacterPanel.pdb")),
        "ini": sha256_file(os.path.join(install_dir, "CharacterPanel.ini")),
    }
    hash_check_details: dict[str, Any] = {}
    for kind, fname in (("dll", "CharacterPanel.dll"), ("pdb", "CharacterPanel.pdb"), ("ini", "CharacterPanel.ini")):
        actual = file_hashes[kind]
        exp = expected_shas.get(kind)
        if skip_hash_check:
            hash_check_details[kind] = {"skipped": True, "actual": actual}
            continue
        path = os.path.join(install_dir, fname)
        ok = actual is not None
        if exp is not None:
            ok = actual is not None and actual.upper() == exp.strip().upper()
        hash_check_details[kind] = {"actual": actual, "expected": exp, "ok": ok, "path": path}
        if not ok:
            failures_p1.append({"check": f"hash-{fname}", "actual": actual, "expected": exp})

    # Log EXPERIMENT/DIAGNOSTICS settings consistency
    log_setting_checks: list[dict[str, Any]] = []
    present_log_keys = {k for _, k, _ in parsed["log_settings"]}
    for sec, kv in EXPECTED_INI.items():
        for key, exp in kv.items():
            vals = [(ln, v) for (ln, k, v) in parsed["log_settings"] if k.lower() == key.lower()]
            if key in ("ClipActivateWatch", "WorldEquipProbe"):
                # Only logged when true in settings.cpp
                bad_vals = [(ln, v) for (ln, v) in vals if ini_val_matches(v, "true")]
                log_setting_checks.append({"key": key, "logged": vals, "ok": not bad_vals})
                if bad_vals:
                    failures_p1.append({"check": f"log-setting-{key}", "lines": bad_vals})
            elif vals:
                bad_vals = [(ln, v) for (ln, v) in vals if not ini_val_matches(v, exp)]
                log_setting_checks.append({"key": key, "logged": vals, "ok": not bad_vals})
                if bad_vals:
                    failures_p1.append({"check": f"log-setting-{key}", "lines": bad_vals})
            else:
                log_setting_checks.append({"key": key, "logged": [], "ok": None})

    # ---------------- P-2 (prediction) ----------------
    for r in pred:
        if r["phase"] not in PRED_PHASES_ALLOWED:
            failures_p2.append({"check": "pred-phase-allowed", "line_no": r["line_no"], "phase": r["phase"], "raw": r["raw"]})
        if r["phase"] == "record" and r["base-status"] not in BASE_STATUS_ALLOWED:
            failures_p2.append({"check": "record-base-status", "line_no": r["line_no"], "base-status": r["base-status"]})

    if parsed["w0"]:
        failures_p2.append({"check": "w0-count-zero", "lines": parsed["w0"][:20], "count": len(parsed["w0"])})

    pred_by_req: dict[Any, list[dict[str, Any]]] = defaultdict(list)
    for r in pred:
        pred_by_req[r["request"]].append(r)

    request_summary: list[dict[str, Any]] = []
    for req, rows in pred_by_req.items():
        calls = [r for r in rows if r["phase"] == "call"]
        snaps = [r for r in rows if r["phase"] == "snapshot"]
        recs = [r for r in rows if r["phase"] == "record"]
        refs = [r for r in rows if r["phase"] == "refused" and r["prediction-called"] == "false"]
        summary = {
            "request": req,
            "phases": [r["phase"] for r in rows],
            "call_count": len(calls),
            "snapshot_count": len(snaps),
            "record_count": len(recs),
            "refused_count": len(refs),
        }
        request_summary.append(summary)
        if calls:
            if len(calls) != 1 or refs:
                failures_p2.append(
                    {"check": "call-exclusive-of-refused-or-single", "request": req, "lines": [r["line_no"] for r in rows]}
                )
            ci = next(i for i, r in enumerate(rows) if r["phase"] == "call")
            cnt = calls[0]["count"] if calls[0]["count"] is not None else -1
            expect_records = min(cnt, 16) if cnt >= 0 else 0
            ok_tail = True
            if ci + 1 >= len(rows) or rows[ci + 1]["phase"] != "snapshot" or rows[ci + 1]["request"] != req:
                ok_tail = False
            else:
                tail = rows[ci + 2 : ci + 2 + expect_records]
                if len(tail) != expect_records or any(t["phase"] != "record" or t["request"] != req for t in tail):
                    ok_tail = False
            if not ok_tail or cnt < 0:
                failures_p2.append(
                    {
                        "check": "call-snapshot-records-sequence",
                        "request": req,
                        "count": cnt,
                        "expected_records": expect_records,
                        "lines": [(r["line_no"], r["phase"], r["request"]) for r in rows[max(0, ci - 2): ci + 4 + expect_records]],
                    }
                )
        for rf in [r for r in rows if r["phase"] == "refused"]:
            if calls or snaps or recs:
                failures_p2.append(
                    {
                        "check": "refused-has-no-call-snapshot-record",
                        "request": req,
                        "refused_line": rf["line_no"],
                        "call_lines": [c["line_no"] for c in calls],
                    }
                )

    # ---------------- P-2 (WORLD REF PROBE) ----------------
    wref_phase_counts: dict[str, int] = defaultdict(int)
    last_wref_line_no = wref[-1]["line_no"] if wref else None
    segment_groups: dict[int, list[dict[str, Any]]] = {}
    non_exhausted_wref: list[dict[str, Any]] = []
    for i, r in enumerate(wref):
        ph = r["phase"]
        wref_phase_counts[ph or "<missing>"] += 1
        if ph not in WREF_PHASES_ALLOWED:
            failures_p2.append({"check": "wref-phase-allowed", "line_no": r["line_no"], "phase": ph})
            continue
        if r["paused"] != 0:
            failures_p2.append({"check": "wref-paused-zero", "line_no": r["line_no"], "paused": r["paused"]})
        if ph == "budget-exhausted":
            if i != len(wref) - 1:
                failures_p2.append({"check": "wref-budget-exhausted-last", "line_no": r["line_no"]})
            continue
        non_exhausted_wref.append(r)

    prev_seg = None
    seen_segments_order: list[int] = []
    for r in non_exhausted_wref:
        seg = r["segment"]
        if seg is None:
            failures_p2.append({"check": "wref-segment-parsable", "line_no": r["line_no"]})
            continue
        if prev_seg is not None and seg < prev_seg:
            failures_p2.append({"check": "wref-segment-monotonic", "line_no": r["line_no"], "segment": seg, "prev": prev_seg})
        if not seen_segments_order or seen_segments_order[-1] != seg:
            seen_segments_order.append(seg)
        prev_seg = seg

    seg_runs: list[tuple[int, list[dict[str, Any]]]] = []
    for r in non_exhausted_wref:
        seg = r["segment"]
        if seg is None:
            continue
        if not seg_runs or seg_runs[-1][0] != seg:
            seg_runs.append((seg, [r]))
        else:
            seg_runs[-1][1].append(r)
    run_counts: dict[int, int] = defaultdict(int)
    for seg, rows in seg_runs:
        run_counts[seg] += 1
        if run_counts[seg] > 1:
            failures_p2.append({"check": "wref-segment-contiguous-single-run", "segment": seg, "line_no": rows[0]["line_no"]})
            continue
        segment_groups[seg] = rows
        if not rows or rows[0]["phase"] != "segment-start":
            failures_p2.append({"check": "wref-segment-starts-with-segment-start", "segment": seg, "line_no": rows[0]["line_no"] if rows else None})
            continue
        ss_count = sum(1 for r in rows if r["phase"] == "segment-start")
        if ss_count != 1:
            failures_p2.append({"check": "wref-exactly-one-segment-start", "segment": seg, "count": ss_count})
        after_preclip_phases_ok = True
        seen_keys_in_segment: set[str] = set()
        body = rows[1:]
        idx_b = 0
        while idx_b < len(body) and body[idx_b]["phase"] == "pre-clip":
            idx_b += 1
        for r in body[:idx_b]:
            seen_keys_in_segment.add(norm_base(r.get("base") or ""))
        for r in body[idx_b:]:
            if r["phase"] not in WREF_POST_START_PHASES:
                after_preclip_phases_ok = False
            if r["phase"] == "clip-enter":
                seen_keys_in_segment.add(norm_base(r.get("base") or ""))
            elif r["phase"] == "clip-exit":
                key_nb = norm_base(r.get("base") or "")
                if key_nb not in seen_keys_in_segment:
                    failures_p2.append(
                        {
                            "check": "wref-clip-exit-causal",
                            "segment": seg,
                            "line_no": r["line_no"],
                            "base": r.get("base"),
                            "key": key_nb,
                        }
                    )
        if not after_preclip_phases_ok:
            failures_p2.append(
                {"check": "wref-preclip-position-or-tail-phase", "segment": seg, "lines": [r["line_no"] for r in body[idx_b:]]}
            )

    # ---------------- P-3 ----------------
    snap_rows = [r for r in pred if r["phase"] == "snapshot"]
    for s in snap_rows:
        if not (s["equal"] == "true" and s["changed"] == "none"):
            failures_p3.append({"check": "snapshot-equal-changed", "line_no": s["line_no"], "equal": s["equal"], "changed": s["changed"]})
    call_rows = [r for r in pred if r["phase"] == "call"]
    for c in call_rows:
        if not (c.get("world-snapshot-equal") == "true" and c.get("source-control-ok") == "true"):
            failures_p3.append(
                {
                    "check": "call-world-snapshot-source-control",
                    "line_no": c["line_no"],
                    "world-snapshot-equal": c.get("world-snapshot-equal"),
                    "source-control-ok": c.get("source-control-ok"),
                }
            )
    if not parsed["after_cleanup"]:
        failures_p3.append({"check": "after-cleanup-present", "count": 0})
    for ln, outcome, raw in parsed["after_cleanup"]:
        if outcome != "stable":
            failures_p3.append({"check": "after-cleanup-outcome-stable", "line_no": ln, "outcome": outcome, "raw": raw})
    if parsed["circuit_open"]:
        failures_p3.append({"check": "no-circuit-open", "lines": parsed["circuit_open"][:20]})

    # ---------------- P-5 ----------------
    if parsed["error_e"]:
        failures_p5.append({"check": "zero-[E]-error-lines", "count": len(parsed["error_e"]), "sample": parsed["error_e"][:10]})
    if parsed["exception"]:
        failures_p5.append({"check": "zero-exception-text", "count": len(parsed["exception"]), "sample": parsed["exception"][:10]})

    crash_files: list[str] = []
    log_dir = os.path.dirname(os.path.abspath(log_path))
    try:
        st = os.stat(log_path)
        start_ref = getattr(st, "st_birthtime", None) or st.st_ctime
        for fn in os.listdir(log_dir):
            if fn.lower().endswith(".crash"):
                fp = os.path.join(log_dir, fn)
                try:
                    if os.path.isfile(fp) and os.stat(fp).st_mtime >= start_ref - 60:
                        crash_files.append(fp)
                except OSError:
                    pass
    except OSError:
        pass
    if crash_files:
        failures_p5.append({"check": "no-new-crash-dumps", "files": crash_files})

    tail_lines = [ln for _, ln in parsed["lines"][-5:]]

    # ---------------- E-1 ----------------
    e1_bad: list[dict[str, Any]] = []
    for c in call_rows:
        ius = c.get("index-us")
        tus = c.get("total-shell-us")
        if ius is None or tus is None or not (0 <= ius < 1000000 and tus < 5000000):
            e1_bad.append({"line_no": c["line_no"], "index-us": ius, "total-shell-us": tus, "request": c["request"]})
    e1_status = "PASS" if (call_rows and not e1_bad) else ("FAIL" if e1_bad else "NOT-OBSERVED")

    # ---------------- §5.3 W1 extraction ----------------
    S_W1: list[dict[str, Any]] = []
    W1_NO_TRANSITION: list[dict[str, Any]] = []
    out_of_scope_seg: list[dict[str, Any]] = []
    out_of_scope_not_rise: list[dict[str, Any]] = []

    for seg in sorted(segment_groups.keys()):
        rows = segment_groups[seg]
        if not rows or rows[0]["phase"] != "segment-start":
            continue
        ss = rows[0]
        start_fields = (ss.get("r-type"), ss.get("l-type"), ss.get("r-eq"))
        trigger = ss.get("trigger-source")
        if not (ss.get("r-type") == 1 and ss.get("l-type") == 9 and ss.get("r-eq") == 1):
            out_of_scope_seg.append({"segment": seg, "line_no": ss["line_no"], "start": list(start_fields), "trigger-source": trigger})
            continue
        if trigger != "is-unequipping-rise":
            out_of_scope_not_rise.append({"segment": seg, "line_no": ss["line_no"], "start": list(start_fields), "trigger-source": trigger})
            continue

        # Candidate clip-enter rows passing §5.2 transition filter
        cand_enters = [
            r for r in rows
            if r["phase"] == "clip-enter" and is_transition_candidate(r.get("base") or "", r.get("mode") or 0)
        ]
        max_t_ms = max((r["t-ms"] or 0) for r in rows if r.get("t-ms") is not None)

        # Pair exits per (norm_base) queue in seq order: j-th enter matches j-th exit of same base
        exits_by_base: dict[str, list[dict[str, Any]]] = defaultdict(list)
        for r in sorted([r for r in rows if r["phase"] == "clip-exit"], key=lambda r: (r.get("t-ms") or 0, r.get("seq") or 0)):
            exits_by_base[norm_base(r.get("base") or "")].append(r)

        instances: list[dict[str, Any]] = []
        used_exit_idx: dict[str, int] = defaultdict(int)
        for e in sorted(cand_enters, key=lambda r: (r.get("seq") or 0)):
            nb = norm_base(e.get("base") or "")
            enter_t = e.get("t-ms") or 0
            ex_list = exits_by_base.get(nb, [])
            idx_ex = used_exit_idx[nb]
            # Advance past exits with t-ms < enter.t-ms or seq <= enter.seq
            while idx_ex < len(ex_list) and (
                (ex_list[idx_ex].get("t-ms") or 0) < enter_t
                or (ex_list[idx_ex].get("seq") or 0) <= (e.get("seq") or 0)
            ):
                idx_ex += 1
            matched_exit = ex_list[idx_ex] if idx_ex < len(ex_list) else None
            if matched_exit is not None:
                used_exit_idx[nb] = idx_ex + 1
                dur = max(matched_exit.get("lived-ms") or 0, (matched_exit.get("t-ms") or 0) - enter_t)
            else:
                dur = max(0, max_t_ms - enter_t)
            instances.append(
                {
                    "enter_line": e["line_no"],
                    "enter_seq": e.get("seq") or 0,
                    "t_ms": enter_t,
                    "dur_ms": dur,
                    "base": nb,
                    "raw_base": e.get("base"),
                    "name": e.get("name"),
                    "speed": e.get("speed") if e.get("speed") is not None else 0.0,
                    "oar-path": e.get("oar-path") or "",
                    "bound": e.get("bound") or "",
                    "oar-variant": e.get("oar-variant") or "",
                    "oar-mod": e.get("oar-mod") or "",
                    "binding-index": e.get("binding-index"),
                }
            )

        passing = [inst for inst in instances if inst["dur_ms"] >= 250]
        if not passing:
            W1_NO_TRANSITION.append(
                {
                    "segment": seg,
                    "line_no": ss["line_no"],
                    "instance_summaries": [(i["base"], i["dur_ms"], i["t_ms"]) for i in instances],
                }
            )
            continue

        passing.sort(key=lambda x: (x["t_ms"], x["enter_seq"]))
        main = passing[0]
        earliest_t = main["t_ms"]
        tied = [inst for inst in passing if inst["t_ms"] == earliest_t]
        # W2: first contiguous idle-stable block
        w2_clips: list[dict[str, Any]] = []
        i_w = 0
        while i_w < len(rows):
            if rows[i_w]["phase"] == "idle-stable":
                while i_w < len(rows) and rows[i_w]["phase"] == "idle-stable":
                    rr = rows[i_w]
                    w2_clips.append({"base": rr.get("base"), "oar-path": rr.get("oar-path"), "speed": rr.get("speed"), "line_no": rr["line_no"]})
                    i_w += 1
                break
            i_w += 1

        S_W1.append(
            {
                "segment": seg,
                "line_no": main["enter_line"],
                "segment_start_line": ss["line_no"],
                "main_base": main["base"],
                "main_speed": main["speed"],
                "main_oar_path": main["oar-path"],
                "main_bound": main["bound"],
                "main_name": main["name"],
                "main_t_ms": main["t_ms"],
                "main_dur_ms": main["dur_ms"],
                "oar-variant": main["oar-variant"],
                "oar-mod": main["oar-mod"],
                "w1_candidates": [
                    {"base": t["base"], "name": t["name"], "t_ms": t["t_ms"], "dur_ms": t["dur_ms"], "seq": t["enter_seq"]}
                    for t in tied
                ],
                "w2_idle_stable": w2_clips,
            }
        )

    # ---------------- §5.4 S_PRED ----------------
    S_PRED: list[dict[str, Any]] = []
    pred_context_refused: list[dict[str, Any]] = []
    env_refused: list[dict[str, Any]] = []
    out_of_scope_pred: list[dict[str, Any]] = []
    regression = {
        "WeapOutLeftReplaceForceEquip": {"triggered_calls": 0, "matched": 0, "failures": []},
        "WeapEquip": {"triggered_calls": 0, "matched": 0, "failures": []},
    }

    # Group prediction rows by request in file order; associate each request's scan(s)
    requests_ordered: list[Any] = []
    for r in pred:
        if r["request"] not in requests_ordered:
            requests_ordered.append(r["request"])

    for req in requests_ordered:
        rows = pred_by_req[req]
        scans = [r for r in rows if r["phase"] == "scan"]
        calls = [r for r in rows if r["phase"] == "call"]
        refusals = [r for r in rows if r["phase"] == "refused"]

        if scans:
            sc = scans[-1]
            vctx = sc.get("virtual-context")
            qev = sc.get("query-event")
            if vctx == "off":
                if qev in regression:
                    # Actual calls with returned=true and count>=1
                    for c in calls:
                        if c.get("returned") == "true" and (c.get("count") or 0) >= 1:
                            reg = regression[qev]
                            reg["triggered_calls"] += 1
                            ci = rows.index(c)
                            tail_recs: list[dict[str, Any]] = []
                            for r2 in rows[ci + 2 :]:
                                if r2["phase"] == "record" and r2["request"] == req:
                                    tail_recs.append(r2)
                                else:
                                    break
                            if qev == "WeapOutLeftReplaceForceEquip":
                                ok = any(
                                    rr.get("name") == "Shd_Equip_1HMOut"
                                    and (rr.get("base-status") != "unique" or norm_base(rr.get("base") or "") == norm_base("Animations\\Shd_Equip_1HMOut.hkx"))
                                    for rr in tail_recs
                                )
                            else:
                                ok = any(
                                    rr.get("name") == "DG_1hmEquip"
                                    and norm_base(rr.get("base") or "") == norm_base("Animations\\1hm_equip.hkx")
                                    for rr in tail_recs
                                )
                            if ok:
                                reg["matched"] += 1
                            else:
                                reg["failures"].append({"line_no": c["line_no"], "names": [rr.get("name") for rr in tail_recs]})
                continue

            if vctx == "enabled" or qev == "Unequip":
                if refusals:
                    for rf in refusals:
                        reason = rf.get("reason") or ""
                        if _is_context_refused(reason):
                            pred_context_refused.append({"line_no": rf["line_no"], "request": req, "reason": reason, "raw": rf["raw"]})
                        elif reason == "circuit-open":
                            # already P-3; also flag for clarity
                            pass
                        else:
                            env_refused.append({"line_no": rf["line_no"], "request": req, "reason": reason})
                    # A refusal request shouldn't also have a call per P-2; handle independently below.
                for c in calls:
                    ci = rows.index(c)
                    recs: list[dict[str, Any]] = []
                    for r2 in rows[ci + 2 :]:
                        if r2["phase"] == "record" and r2["request"] == req:
                            recs.append(r2)
                        else:
                            break
                    pgt = c.get("pre-graph-types")
                    if c.get("virtual-context") != "on" or pgt != (1, 9):
                        out_of_scope_pred.append(
                            {
                                "line_no": c["line_no"],
                                "request": req,
                                "pre-graph-types": list(pgt) if pgt else None,
                                "virtual-context": c.get("virtual-context"),
                            }
                        )
                    else:
                        S_PRED.append(
                            {
                                "request": req,
                                "line_no": c["line_no"],
                                "returned": c.get("returned"),
                                "count": c.get("count") if c.get("count") is not None else 0,
                                "records": recs,
                                "p_selection": (
                                    parsed["p_dispatch"][req][0]
                                    if parsed["p_dispatch"].get(req)
                                    else {}
                                ),
                            }
                        )

    # ---------------- §5.5 & §6.4 L2 ----------------
    l2_fail_signals: list[dict[str, Any]] = []
    for item in W1_NO_TRANSITION:
        l2_fail_signals.append({"signal": "W1-NO-TRANSITION", "detail": item})
    for w in S_W1:
        if w["main_speed"] == 0:
            l2_fail_signals.append({"signal": "W1-ZERO-SPEED", "segment": w["segment"], "line_no": w["line_no"]})

    ref_B = None
    ref_sign_w = 0
    s_w1_bases = {w["main_base"] for w in S_W1}
    s_w1_signs = {(1 if w["main_speed"] > 0 else (-1 if w["main_speed"] < 0 else 0)) for w in S_W1}
    s_w1_consistent_ref = False
    if S_W1:
        if len(s_w1_bases) != 1:
            l2_fail_signals.append({"signal": "W1-HETEROGENEOUS", "bases": sorted(s_w1_bases)})
        if len(s_w1_signs) != 1:
            l2_fail_signals.append({"signal": "W1-DIRECTION-HETEROGENEOUS", "signs": sorted(s_w1_signs)})
        if len(s_w1_bases) == 1 and len(s_w1_signs) == 1 and 0 not in s_w1_signs:
            ref_B = S_W1[0]["main_base"]
            ref_sign_w = 1 if S_W1[0]["main_speed"] > 0 else -1
            s_w1_consistent_ref = True

    pred_match_details: list[dict[str, Any]] = []
    if ref_B is not None and S_PRED:
        for p in S_PRED:
            cnt = p["count"]
            ret = p["returned"] == "true"
            matched_record_line = None
            if ret and 1 <= cnt <= 4:
                for rr in p["records"]:
                    if rr.get("base-status") != "unique" or norm_base(rr.get("base") or "") != ref_B:
                        continue
                    try:
                        s_val = bits_to_float(rr.get("weight") or "0")
                        f1_val = bits_to_float(rr.get("f1") or "0")
                    except (ValueError, struct.error):
                        continue
                    s_sign = 1 if s_val > 0 else (-1 if s_val < 0 else 0)
                    if s_val != 0 and s_sign == ref_sign_w and f1_val > 0.0:
                        matched_record_line = rr["line_no"]
                        break
            if matched_record_line is not None:
                pred_match_details.append({"request": p["request"], "line_no": p["line_no"], "ok": True, "matched_record_line": matched_record_line})
            else:
                if cnt == 0 or not ret:
                    subcls = "L2-EMPTY"
                elif cnt > 4:
                    subcls = "L2-OVERBROAD"
                else:
                    psel = p.get("p_selection") or {}
                    p_node = psel.get("node")
                    p_base = norm_base(psel["base"]) if psel.get("base") else None
                    matches_p = False
                    for rr in p["records"]:
                        rr_nb = norm_base(rr.get("base") or "")
                        if (p_node and rr.get("name") == p_node) or (p_base and rr_nb == p_base):
                            matches_p = True
                            break
                    subcls = "L2-P-ONLY-NOT-W1" if matches_p else "L2-DIVERGENT-W1"
                pred_match_details.append({"request": p["request"], "line_no": p["line_no"], "ok": False, "subclass": subcls})
                l2_fail_signals.append(
                    {"signal": subcls, "request": p["request"], "line_no": p["line_no"], "expected_base": ref_B, "expected_sign": ref_sign_w}
                )

    for rf in pred_context_refused:
        l2_fail_signals.append({"signal": "PRED-CONTEXT-REFUSED", "line_no": rf["line_no"], "reason": rf["reason"]})

    reg_tot_trig = sum(regression[k]["triggered_calls"] for k in regression)
    reg_failures = [regression[k]["failures"] for k in regression if regression[k]["failures"]]
    if any(regression[k]["failures"] for k in regression):
        reg_verdict = "L2-REGRESSION-FAIL"
        l2_fail_signals.append({"signal": "L2-REGRESSION-FAIL", "detail": regression})
    elif reg_tot_trig > 0:
        reg_verdict = "L2-REGRESSION-PASS"
    else:
        reg_verdict = "L2-REGRESSION-NOT-OBSERVED"

    if l2_fail_signals:
        l2_verdict = "L2-W1-FAIL"
    elif len(S_W1) >= 2 and len(S_PRED) >= 2 and ref_B is not None:
        l2_verdict = "L2-W1-PASS"
    else:
        l2_verdict = "L2-NOT-OBSERVED"

    # ---------------- P three-way table & L3 ----------------
    p_three_way = []
    for p in S_PRED:
        psel = p.get("p_selection") or {}
        p_nb = norm_base(psel["base"]) if psel.get("base") else None
        pred_bases = {norm_base(rr.get("base") or "") for rr in p["records"]}
        pred_hit_w1 = (ref_B is not None and ref_B in pred_bases)
        pred_hit_p = (p_nb is not None and p_nb in pred_bases)
        p_hit_w1 = (ref_B is not None and p_nb is not None and p_nb == ref_B)
        p_three_way.append(
            {
                "request": p["request"],
                "line_no": p["line_no"],
                "p_node": psel.get("node"),
                "p_base": psel.get("base"),
                "pred_bases": sorted(pred_bases),
                "P_eq_W1": p_hit_w1 if (p_nb and ref_B) else None,
                "Pred_eq_W1": pred_hit_w1 if ref_B else None,
                "Pred_eq_P": pred_hit_p if p_nb else None,
            }
        )

    l3_rows = []
    all_binding_rows = [b for blist in parsed["p_binding"].values() for b in blist]
    for w in S_W1:
        main_oar = w["main_oar_path"]
        counterparts = [
            b for b in all_binding_rows
            if norm_base(b.get("base") or "") == w["main_base"] and b.get("bound")
        ]
        cp_path = counterparts[0]["bound"] if counterparts else None
        cp_line = counterparts[0]["line_no"] if counterparts else None
        if not main_oar:
            l3_cls = "L3-OAR-NATIVE"
        elif not cp_path:
            l3_cls = "L3-UNOBSERVED"
        elif norm_path(main_oar) == norm_path(cp_path):
            l3_cls = "L3-OAR-MATCH"
        else:
            dir_w = main_oar.replace("/", "\\").lower().rsplit("\\", 1)[0] if "\\" in main_oar else ""
            dir_p = cp_path.replace("/", "\\").lower().rsplit("\\", 1)[0] if "\\" in cp_path else ""
            if dir_w and dir_w == dir_p:
                l3_cls = "L3-OAR-VARIANT-DIFF"
            else:
                l3_cls = "L3-OAR-PATH-DIFF"
        l3_rows.append(
            {
                "segment": w["segment"],
                "main_base": w["main_base"],
                "main_oar_path": main_oar,
                "main_bound": w["main_bound"],
                "oar-variant": w["oar-variant"],
                "oar-mod": w["oar-mod"],
                "p_side_bound": cp_path,
                "p_side_line": cp_line,
                "class": l3_cls,
                "w2_idle_stable": w["w2_idle_stable"],
            }
        )

    # ---------------- Overall ----------------
    l1_items = {
        "P-1": {"status": "PASS" if not failures_p1 else "FAIL", "failures": failures_p1, "hash_details": hash_check_details},
        "P-2": {"status": "PASS" if not failures_p2 else "FAIL", "failures": failures_p2},
        "P-3": {"status": "PASS" if not failures_p3 else "FAIL", "failures": failures_p3},
        "P-5": {"status": "PASS" if not failures_p5 else "FAIL", "failures": failures_p5},
    }
    l1_status = "PASS" if all(v["status"] == "PASS" for v in l1_items.values()) else "FAIL"
    if l1_status == "FAIL":
        overall = "FAIL (L1)"
    elif e1_status == "FAIL":
        overall = "FAIL (E-1 performance)"
    elif e1_status == "NOT-OBSERVED":
        # §6.3 requires at least 1 phase=call for E-1 PASS; §6.5 only lists FAIL(E-1) or L2 verdicts when
        # E-1 passes. With zero calls, L2 is NOT-OBSERVED (unless L2 hard-failed via refusals).
        overall = "FAIL (L2)" if l2_verdict == "L2-W1-FAIL" else "NOT-OBSERVED (L2)"
    else:
        if l2_verdict == "L2-W1-PASS":
            overall = "PASS (C-3B-WREF v1)"
        elif l2_verdict == "L2-W1-FAIL":
            overall = "FAIL (L2)"
        else:
            overall = "NOT-OBSERVED (L2)"

    return {
        "log_path": log_path,
        "install_dir": install_dir,
        "overall": overall,
        "L1": l1_status,
        "L1_items": l1_items,
        "E-1": {"status": e1_status, "call_count": len(call_rows), "failures": e1_bad},
        "L2": {
            "verdict": l2_verdict,
            "S_W1_count": len(S_W1),
            "S_PRED_count": len(S_PRED),
            "ref_B": ref_B,
            "ref_sign_w": ref_sign_w,
            "fail_signals": l2_fail_signals,
            "W1_NO_TRANSITION": W1_NO_TRANSITION,
            "pred_match_details": pred_match_details,
            "regression": reg_verdict,
            "regression_detail": regression,
            "out_of_scope_seg": out_of_scope_seg,
            "out_of_scope_not_rise": out_of_scope_not_rise,
            "out_of_scope_pred": out_of_scope_pred,
            "PRED-CONTEXT-REFUSED": pred_context_refused,
            "ENV-REFUSED": env_refused,
        },
        "L3_and_W2": l3_rows,
        "P_three_way": p_three_way,
        "summary_counts": {
            "pred_lines": len(pred),
            "pred_phase_counts": {p: sum(1 for r in pred if r["phase"] == p) for p in sorted(PRED_PHASES_ALLOWED)},
            "wref_lines": len(wref),
            "wref_phase_counts": dict(wref_phase_counts),
            "after_cleanup_count": len(parsed["after_cleanup"]),
            "snapshot_count": len(snap_rows),
            "error_e_count": len(parsed["error_e"]),
            "exception_count": len(parsed["exception"]),
            "w0_count": len(parsed["w0"]),
            "circuit_open_count": len(parsed["circuit_open"]),
        },
        "request_summary": request_summary,
        "identity_strings": sorted(set(parsed["identity_strings"]))[:5],
        "ini_check": ini_check,
        "log_setting_checks": log_setting_checks,
        "crash_files_checked": crash_files,
        "tail_lines": tail_lines,
        "_S_W1": S_W1,
        "_S_PRED": [
            {
                "request": p["request"],
                "line_no": p["line_no"],
                "count": p["count"],
                "returned": p["returned"],
                "records": [
                    {
                        "line_no": rr["line_no"],
                        "name": rr.get("name"),
                        "base": rr.get("base"),
                        "base-index": rr.get("base-index"),
                        "base-status": rr.get("base-status"),
                        "weight": rr.get("weight"),
                        "f1": rr.get("f1"),
                    }
                    for rr in p["records"]
                ],
            }
            for p in S_PRED
        ],
    }


def print_human_summary(res: dict[str, Any]) -> None:
    print("=" * 78)
    print(f"v248 (C-3B-WREF v1) offline verdict: {res['overall']}")
    print(f"Log: {res['log_path']}")
    print(f"Identities: {res['identity_strings']}")
    print(f"Counts: {res['summary_counts']}")
    print("-" * 78)
    for key in ("P-1", "P-2", "P-3", "P-5"):
        item = res["L1_items"][key]
        print(f"{key}: {item['status']} (failures={len(item['failures'])})")
        for f in item["failures"][:8]:
            print(f"    - {f}")
    e1 = res["E-1"]
    print(f"E-1: {e1['status']} (calls={e1['call_count']}, bad={len(e1['failures'])})")
    for f in e1["failures"][:8]:
        print(f"    - {f}")
    print("-" * 78)
    l2 = res["L2"]
    print(
        f"L2: {l2['verdict']}  |S_W1|={l2['S_W1_count']} |S_PRED|={l2['S_PRED_count']} "
        f"ref_base={l2['ref_B']} ref_sign={l2['ref_sign_w']} regression={l2['regression']}"
    )
    print(f"  S_W1 segments: {[w['segment'] for w in res['_S_W1']]}")
    for w in res["_S_W1"]:
        print(
            f"    W1 seg={w['segment']} L{w['line_no']} base={w['main_base']} speed={w['main_speed']} "
            f"t={w['main_t_ms']}ms dur={w['main_dur_ms']}ms oar={w['main_oar_path']}"
        )
    for p in res["_S_PRED"]:
        print(f"  S_PRED request={p['request']} L{p['line_no']} returned={p['returned']} count={p['count']}")
        for rr in p["records"]:
            print(
                f"      rec L{rr['line_no']} name='{rr['name']}' base='{rr['base']}' "
                f"status={rr['base-status']} base-index={rr['base-index']} weight={rr['weight']} f1={rr['f1']}"
            )
    if l2["fail_signals"]:
        print("  L2 failure signals:")
        for s in l2["fail_signals"][:12]:
            print(f"    - {s}")
    if l2["ENV-REFUSED"]:
        print(f"  ENV-REFUSED (count={len(l2['ENV-REFUSED'])}): {l2['ENV-REFUSED'][:6]}")
    if l2["out_of_scope_seg"] or l2["out_of_scope_not_rise"] or l2["out_of_scope_pred"]:
        print(
            f"  Out-of-scope: seg={len(l2['out_of_scope_seg'])} "
            f"not_rise={len(l2['out_of_scope_not_rise'])} pred={len(l2['out_of_scope_pred'])}"
        )
    print("-" * 78)
    print("Three-way (P vs W1 vs Pred):")
    for row in res["P_three_way"]:
        print(f"  {row}")
    print("L3 / W2 summary:")
    for row in res["L3_and_W2"]:
        print(
            f"  seg={row['segment']} {row['class']} base={row['main_base']} "
            f"W1-oar={row['main_oar_path']} P-bound={row['p_side_bound']}"
        )
        print(f"      W2 idle-stable: {[(x['base'], x['speed']) for x in row['w2_idle_stable']]}")
    print("=" * 78)


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="v248 C-3B-WREF v1 offline verdict (contract §5/§6)")
    ap.add_argument("log", help="Path to CharacterPanel.log")
    ap.add_argument("--install-dir", default=r"E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins")
    ap.add_argument("--expected-dll-sha", default=None)
    ap.add_argument("--expected-pdb-sha", default=None)
    ap.add_argument("--expected-ini-sha", default=None)
    ap.add_argument("--skip-hash-check", action="store_true", help="Skip DLL/PDB/INI SHA-256 checks (INI switch check still runs)")
    ap.add_argument("--json", dest="json_path", default=None, help="Write full JSON result to this path")
    args = ap.parse_args(argv)

    with open(args.log, "r", encoding="utf-8", errors="replace") as fh:
        lines = fh.readlines()

    parsed = parse_log_lines(lines)
    res = evaluate(
        parsed,
        log_path=args.log,
        install_dir=args.install_dir,
        expected_shas={"dll": args.expected_dll_sha, "pdb": args.expected_pdb_sha, "ini": args.expected_ini_sha},
        skip_hash_check=args.skip_hash_check,
    )
    print_human_summary(res)
    if args.json_path:
        os.makedirs(os.path.dirname(os.path.abspath(args.json_path)), exist_ok=True)
        with open(args.json_path, "w", encoding="utf-8") as out:
            json.dump(res, out, ensure_ascii=False, indent=2, default=str)
        print(f"JSON written: {args.json_path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
