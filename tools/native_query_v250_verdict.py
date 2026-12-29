#!/usr/bin/env python3
"""Offline verdict tool for v250 (C-3B-GENCTX v1).

Implements docs/diagnostics/native-query-v250-contract-20261227/README.md
sections 3-7. Pure Python standard library; read-only against supplied logs,
INI copies, archive directories and the SKSE crash directory.
"""

from __future__ import annotations

import argparse
import configparser
import contextlib
import copy
import hashlib
import io
import itertools
import json
import math
import os
import re
import struct
import sys
import tempfile
import traceback
from collections import Counter, defaultdict
from datetime import datetime, timedelta
from pathlib import Path
from typing import Any, Iterable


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
DEFAULT_SKSE_DIR = r"C:\Users\AmazingBuff\Documents\My Games\Skyrim Special Edition\SKSE"
CACHE_AGE_MS_MAX = 10000

COMMON_INI_V250 = {
    "Experiment": {
        "NativeQueryWorldRefProbe": "true",
        "IndependentGraph": "off",
        "PanelClipProjection": "true",
        "PanelClipProjectionEquipped": "weapon-type",
        "PanelClipProjectionShell": "separate",
        "PanelClipProjectionModeGate": "looping",
        "DisplayPose": "false",
        "DisplayStep": "false",
        "DisplayShadow": "false",
        "NativeQueryProbe": "true",
        "NativeQueryResourceProbe": "false",
        "NativeQueryMatrixProbe": "false",
        "NativeQueryPredictionGateProbe": "true",
        "SourceTimeline": "off",
        "ClipActivateWatch": "false",
        "WorldEquipProbe": "false",
        "CandidateDomainSync": "false",
        "CandidateDomainDispatch": "false",
        "G6Ledger": "false",
        "SamplingLiveness": "off",
        "ObservationSnapshot": "false",
    },
    "Diagnostics": {
        "DetailedAnimationTrace": "true",
    },
}

MODE_EXPECT = {
    "n0": {
        "NativeQueryPredictionProbe": "false",
        "NativeQueryPredictionTrials": "1",
        "NativeQueryGenericContextProbe": "false",
    },
    "signoff": {
        "NativeQueryPredictionProbe": "true",
        "NativeQueryPredictionTrials": "3",
        "NativeQueryGenericContextProbe": "true",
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

GENERIC_CALL_REQUIRED_FIELDS = (
    "context-mode",
    "query-intent-dobj",
    "cache-epoch",
    "cache-age-ms",
    "ctx-words-written",
    "ctx-index-words-skipped",
    "ctx-sm-replayed",
    "ctx-sm-cs-bound",
    "ctx-sm-unmatched",
    "ctx-sm-ambiguous",
    "ctx-sm-badstate",
)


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


def is_transition_candidate(
    base: str,
    all_idle_bases: Iterable[str] | None = None,
) -> bool:
    nb = norm_base(base)
    if not nb:
        return False
    if all_idle_bases is not None and nb in all_idle_bases:
        return False
    leaf = leaf_name(nb)
    if leaf in IDLE_LEAF_EXACT or leaf.startswith("mt_idle") or leaf.startswith("scar_"):
        return False
    return True


def is_w1_segment_start_eligible(row: dict[str, Any]) -> bool:
    r_type = row.get("r-type")
    r_eq = row.get("r-eq")
    return (
        row.get("trigger-source") == "is-unequipping-rise"
        and row.get("paused") == 0
        and isinstance(r_type, int)
        and not isinstance(r_type, bool)
        and isinstance(r_eq, int)
        and not isinstance(r_eq, bool)
        and r_type != 0
        and r_eq == r_type
    )


def w1_speed_sign(speed: float) -> int:
    return 1 if speed > 0.0 else -1


def w1_clock_delta(
    local_enter: float,
    local_exit: float,
    speed: float,
) -> float:
    if not (
        math.isfinite(local_enter)
        and math.isfinite(local_exit)
        and math.isfinite(speed)
    ):
        return float("nan")
    if speed > 0.0:
        direction = 1
    elif speed < 0.0:
        direction = -1
    else:
        return 0.0
    return (local_exit - local_enter) * direction


def w1_clock_advances(
    local_enter: float,
    local_exit: float,
    speed: float,
) -> bool:
    return w1_clock_delta(local_enter, local_exit, speed) > 0.0


def bits_to_float(hexstr: str) -> float:
    return struct.unpack("<f", struct.pack("<I", int(hexstr, 16) & 0xFFFFFFFF))[0]


def _int_hex(hexstr: str | None) -> int:
    if hexstr is None:
        return -1
    try:
        return int(str(hexstr).strip(), 16) & 0xFFFFFFFF
    except (TypeError, ValueError):
        return -1


def _safe_bits_float(value: Any) -> float | None:
    try:
        if isinstance(value, int) and not isinstance(value, bool):
            bits = value & 0xFFFFFFFF
        else:
            text = str(value).strip()
            if text.lower().startswith("0x"):
                text = text[2:]
            bits = int(text, 16) & 0xFFFFFFFF
        return struct.unpack("<f", struct.pack("<I", bits))[0]
    except (TypeError, ValueError, struct.error):
        return None


def _parse_decimal(value: Any) -> int | None:
    if value is None:
        return None
    text = str(value).strip()
    if not re.fullmatch(r"[+-]?\d+", text):
        return None
    return int(text, 10)


def _field(pattern: str, line: str, cast=str, default: Any = None) -> Any:
    m = re.search(r"(?<![\w-])" + pattern, line)
    if not m:
        return default
    try:
        return cast(m.group(1))
    except (ValueError, TypeError):
        return default


def _float_field(key: str, line: str) -> float:
    m = re.search(r"(?<![\w-])" + re.escape(key) + r"=([^\s]+)", line)
    if not m:
        return float("nan")
    try:
        value = float(m.group(1))
    except (TypeError, ValueError):
        return float("nan")
    return value if math.isfinite(value) else float("nan")


def _quoted_field(key: str, line: str, default: str = "") -> str:
    m = re.search(r"(?<![\w-])" + re.escape(key) + r"='([^']*)'", line)
    if m:
        return m.group(1)
    m = re.search(r'(?<![\w-])' + re.escape(key) + r'="([^"]*)"', line)
    return m.group(1) if m else default


def _token_field(key: str, line: str) -> str | None:
    m = re.search(r"(?<![\w-])" + re.escape(key) + r"=([^\s]+)", line)
    return m.group(1) if m else None


def _pair_int_field(key: str, line: str) -> tuple[int, int] | None:
    m = re.search(r"(?<![\w-])" + re.escape(key) + r"=\((-?\d+),(-?\d+)\)", line)
    return (int(m.group(1)), int(m.group(2))) if m else None


def _pair_hex_field(key: str, line: str) -> tuple[int, int] | None:
    m = re.search(
        r"(?<![\w-])" + re.escape(key) + r"=\(([0-9a-fA-F]+),([0-9a-fA-F]+)\)",
        line,
    )
    return (int(m.group(1), 16), int(m.group(2), 16)) if m else None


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
    m = re.match(
        r"^\[(?:\d{4}-\d{2}-\d{2}[ T])?(\d{2}):(\d{2}):(\d{2})\.(\d{3})\]",
        line,
    )
    if not m:
        return None
    hh, mm, ss, ms = (int(x) for x in m.groups())
    if hh > 23 or mm > 59 or ss > 59:
        return None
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
            # Inspect only keys written in this section; ConfigParser's items()
            # would also surface inherited [DEFAULT] keys.
            section_values = getattr(cp, "_sections", {}).get(s, {})
            for k, v in section_values.items():
                if k == "__name__":
                    continue
                if k.lower() == key.lower():
                    return None if v is None else str(v).strip()
    return None


def bool_norm(v: str | None) -> str | None:
    if v is None:
        return None
    s = v.strip().lower()
    if s in ("true", "1"):
        return "true"
    if s in ("false", "0"):
        return "false"
    return s


def _parse_experiment_settings(lines: list[str]) -> list[tuple[int, str, str]]:
    rows: list[tuple[int, str, str]] = []
    for ln, raw in enumerate(lines, start=1):
        marker = "EXPERIMENT setting "
        pos = raw.find(marker)
        if pos < 0:
            continue
        rest = raw[pos + len(marker):]
        for m in re.finditer(
            r"(?<![\w-])([A-Za-z][A-Za-z0-9_.-]*)=('([^']*)'|\"([^\"]*)\"|[^\s]+)",
            rest,
        ):
            key = m.group(1)
            if m.group(3) is not None:
                val = m.group(3)
            elif m.group(4) is not None:
                val = m.group(4)
            else:
                val = m.group(2)
            rows.append((ln, key, val))
    return rows


def parse_log(lines: list[str]) -> dict[str, Any]:
    pred: list[dict[str, Any]] = []
    signoff: list[dict[str, Any]] = []
    wref: list[dict[str, Any]] = []
    ctx_apply: list[dict[str, Any]] = []
    ctx_notes: list[dict[str, Any]] = []
    after_cleanup: list[tuple[int, str | None, str]] = []
    identities: list[str] = []
    build_markers: list[tuple[int, str | None, str]] = []
    error_e: list[tuple[int, str]] = []
    exceptions: list[tuple[int, str]] = []
    circuit_open: list[tuple[int, str]] = []
    w0_lines: list[int] = []
    legacy_context_mode: list[tuple[int, str]] = []
    all_context_modes: list[tuple[int, str]] = []
    all_prediction_rows: list[tuple[int, str]] = []
    all_signoff_rows: list[tuple[int, str]] = []
    all_apply_rows: list[tuple[int, str]] = []
    all_note_rows: list[tuple[int, str]] = []
    w0_count = 0

    for ln, raw in enumerate(lines, start=1):
        line = raw.rstrip("\r\n")
        if "[E]" in line:
            error_e.append((ln, line))
        if re.search(r"exception", line, re.IGNORECASE):
            exceptions.append((ln, line))
        if "circuit-open" in line:
            circuit_open.append((ln, line))
        w0_matches = re.findall(r"(?<![\w-])w0=", line)
        w0_count += len(w0_matches)
        if w0_matches:
            w0_lines.append(ln)
        for cm in re.finditer(r"(?<![\w-])context-mode=([^\s]+)", line):
            val = cm.group(1)
            all_context_modes.append((ln, val))
            if val.lower() == "legacy":
                legacy_context_mode.append((ln, val))

        if "SCENEGRAPH BUILD" in line:
            m = re.search(r"SCENEGRAPH BUILD\s+(\S+)", line)
            ident = m.group(1) if m else None
            build_markers.append((ln, ident, line))
            if ident is not None:
                identities.append(ident)

        if "PANEL CLIP PROJECTION" in line:
            ph = _token_field("phase", line)
            when = _token_field("when", line)
            if ph == "source-control" and when == "after-cleanup":
                after_cleanup.append((ln, _token_field("outcome", line), line))

        if "SIGNOFF WINDOW" in line:
            row = {
                "line_no": ln,
                "raw": line,
                "request": _field(r"request=(\d+)", line, int),
                "trials": _field(r"(?<![\w-])trials=(\d+)", line, int),
                "phase": _token_field("phase", line),
                "query-event": _quoted_field("query-event", line),
                "query-source": _token_field("query-source", line),
                "context-mode": _token_field("context-mode", line),
                "cache-epoch": _token_field("cache-epoch", line),
                "cache-age-ms": _token_field("cache-age-ms", line),
                "raw_query_source": _token_field("query-source", line),
            }
            row["cache-epoch-int"] = _parse_decimal(row["cache-epoch"])
            row["cache-age-ms-int"] = _parse_decimal(row["cache-age-ms"])
            signoff.append(row)
            all_signoff_rows.append((ln, line))

        if "GENERIC CONTEXT APPLY" in line:
            all_apply_rows.append((ln, line))
            ctx_apply.append({
                "line_no": ln,
                "raw": line,
                "request": _field(r"request=(\d+)", line, int),
                "trial": _field(r"(?<![\w-])trial=(\d+)", line, int),
                "trials": _field(r"(?<![\w-])trials=(\d+)", line, int),
                "phase": _token_field("phase", line),
                "outcome": _token_field("outcome", line),
                "ctx-words-written": _token_field("ctx-words-written", line),
                "ctx-words-written-int": _parse_decimal(_token_field("ctx-words-written", line)),
                "pre-hands-form": _pair_hex_field("pre-hands-form", line),
                "pre-hands-form-raw": _token_field("pre-hands-form", line),
            })

        if "GENERIC CONTEXT NOTE" in line:
            all_note_rows.append((ln, line))
            ctx_notes.append({
                "line_no": ln,
                "raw": line,
                "request": _field(r"request=(\d+)", line, int),
                "phase": _token_field("phase", line),
                "reason": _token_field("reason", line),
            })

        if "ANIMATION NATIVE PREDICTION" in line:
            all_prediction_rows.append((ln, line))
            ph = _token_field("phase", line)
            row: dict[str, Any] = {
                "line_no": ln,
                "raw": line,
                "request": _field(r"request=(\d+)", line, int),
                "phase": ph,
                "query-event": _quoted_field("query-event", line),
                "query-event-present": bool(re.search(r"(?<![\w-])query-event=", line)),
                "query-source": _token_field("query-source", line),
                "prediction-called": _token_field("prediction-called", line),
                "trial": _field(r"(?<![\w-])trial=(\d+)", line, int),
                "trials": _field(r"(?<![\w-])trials=(\d+)", line, int),
                "has-trial-token": bool(re.search(r"(?<![\w-])trial=", line)),
                "has-trials-token": bool(re.search(r"(?<![\w-])trials=", line)),
                "context-mode": _token_field("context-mode", line),
                "query-intent-dobj": _token_field("query-intent-dobj", line),
                "cache-epoch": _token_field("cache-epoch", line),
                "cache-age-ms": _token_field("cache-age-ms", line),
                "hand-source": _token_field("hand-source", line),
                "virtual-context": _token_field("virtual-context", line),
                "pre-graph-types": _pair_int_field("pre-graph-types", line),
                "pre-equip-types": _pair_int_field("pre-equip-types", line),
                "pre-hands": _pair_hex_field("pre-hands", line),
                "pre-hands-raw": _token_field("pre-hands", line),
                "returned": _token_field("returned", line),
                "count": _field(r"(?<![\w-])count=(-?\d+)", line, int),
                "snapshot-equal": _token_field("snapshot-equal", line),
                "world-snapshot-equal": _token_field("world-snapshot-equal", line),
                "source-control-ok": _token_field("source-control-ok", line),
                "equal": _token_field("equal", line),
                "changed": _token_field("changed", line),
                "oar-active-paths-equal": _token_field("oar-active-paths-equal", line),
                "active-node-ids-equal": _token_field("active-node-ids-equal", line),
                "name": _quoted_field("name", line),
                "base": _quoted_field("base", line),
                "base-index": _field(r"(?<![\w-])base-index=(-?\d+)", line, int),
                "base-status": _token_field("base-status", line),
                "weight": _token_field("weight", line),
                "f1": _token_field("f1", line),
                "f2": _token_field("f2", line),
                "f3": _token_field("f3", line),
                "b0": _token_field("b0", line),
                "reason": _token_field("reason", line),
            }
            row["cache-epoch-int"] = _parse_decimal(row["cache-epoch"])
            row["cache-age-ms-int"] = _parse_decimal(row["cache-age-ms"])
            row["ctx-words-written-int"] = _parse_decimal(_token_field("ctx-words-written", line))
            row["ctx-fields"] = {
                m.group(1): m.group(2)
                for m in re.finditer(r"(?<![\w-])(ctx-[A-Za-z0-9-]+)=([^\s]+)", line)
            }
            pred.append(row)

        if "WORLD REF PROBE" in line:
            ph = _token_field("phase", line)
            row = {
                "line_no": ln,
                "raw": line,
                "segment": _field(r"(?<![\w-])segment=(-?\d+)", line, int),
                "seq": _field(r"(?<![\w-])seq=(-?\d+)", line, int),
                "phase": ph,
                "t-ms": _field(r"(?<![\w-])t-ms=(-?\d+)", line, int, 0),
                "trigger-source": _token_field("trigger-source", line),
                "r-type": _field(r"(?<![\w-])r-type=(-?\d+)", line, int),
                "l-type": _field(r"(?<![\w-])l-type=(-?\d+)", line, int),
                "r-eq": _field(r"(?<![\w-])r-eq=(-?\d+)", line, int),
                "l-eq": _field(r"(?<![\w-])l-eq=(-?\d+)", line, int),
                "cds": _field(r"(?<![\w-])cds=(-?\d+)", line, int),
                "iuneq": _field(r"(?<![\w-])iuneq=(-?\d+)", line, int),
                "paused": _field(r"(?<![\w-])paused=(\d+)", line, int),
            }
            if ph in ("pre-clip", "clip-enter", "clip-exit", "idle-stable"):
                row["name"] = _quoted_field("name", line)
                row["base"] = _quoted_field("base", line)
                row["speed"] = _float_field("speed", line)
                row["local-time"] = _float_field("local-time", line)
                row["oar-path"] = _quoted_field("oar-path", line)
                row["lived-ms"] = _field(r"(?<![\w-])lived-ms=(-?\d+)", line, int)
            wref.append(row)

    settings = _parse_experiment_settings(lines)
    start_s = parse_ts_seconds(lines[0]) if lines else None
    end_s = parse_ts_seconds(lines[-1]) if lines else None
    if start_s is not None and end_s is not None and end_s < start_s:
        end_s += 86400.0
    ts_values = [t for t in (start_s, end_s) if t is not None]

    return {
        "lines": lines,
        "pred": pred,
        "signoff": signoff,
        "wref": wref,
        "ctx_apply": ctx_apply,
        "ctx_notes": ctx_notes,
        "after_cleanup": after_cleanup,
        "settings": settings,
        "identities": identities,
        "build_markers": build_markers,
        "error_e": error_e,
        "exceptions": exceptions,
        "circuit_open": circuit_open,
        "w0_lines": w0_lines,
        "w0_count": w0_count,
        "legacy_context_mode": legacy_context_mode,
        "all_context_modes": all_context_modes,
        "all_prediction_rows": all_prediction_rows,
        "all_signoff_rows": all_signoff_rows,
        "all_apply_rows": all_apply_rows,
        "all_note_rows": all_note_rows,
        "start_s": start_s,
        "end_s": end_s,
        "ts_values": ts_values,
    }


def _log_day_start(log_path: str) -> datetime | None:
    try:
        return datetime.fromtimestamp(os.stat(log_path).st_mtime).replace(
            hour=0, minute=0, second=0, microsecond=0
        )
    except OSError:
        return None


def _absolute_interval(log_path: str, start_s: float | None, end_s: float | None):
    if start_s is None or end_s is None:
        return None, None
    base = _log_day_start(log_path)
    if base is None:
        return None, None
    sdt = base + timedelta(seconds=start_s)
    edt = base + timedelta(seconds=end_s)
    if edt < sdt:
        edt += timedelta(days=1)
    return sdt, edt


def check_crash_window(
    log_path: str,
    start_s: float | None,
    end_s: float | None,
    skse_dir: str | None,
) -> tuple[list[str], list[dict[str, str]]]:
    """Match v249's log-mtime-day zero point and +/-1 day dshift tolerance."""
    crash_dir = skse_dir if skse_dir is not None else DEFAULT_SKSE_DIR
    crash_hits: list[str] = []
    crash_files_info: list[dict[str, str]] = []
    if not crash_dir or not os.path.isdir(crash_dir) or start_s is None or end_s is None:
        return crash_hits, crash_files_info
    try:
        base_dt = datetime.fromtimestamp(os.stat(log_path).st_mtime).replace(
            hour=0, minute=0, second=0, microsecond=0
        )
        sdt = base_dt + timedelta(seconds=start_s)
        edt = base_dt + timedelta(seconds=end_s)
        if edt < sdt:
            edt += timedelta(days=1)
        for fn in sorted(os.listdir(crash_dir)):
            if not fn.lower().endswith(".crash"):
                continue
            fp = os.path.join(crash_dir, fn)
            if not os.path.isfile(fp):
                continue
            cdt = datetime.fromtimestamp(os.path.getmtime(fp))
            crash_files_info.append({"file": fp, "mtime": cdt.isoformat()})
            for dshift in (-1, 0, 1):
                lo = sdt + timedelta(days=dshift, seconds=-60)
                hi = edt + timedelta(days=dshift, seconds=300)
                if lo <= cdt <= hi:
                    if fp not in crash_hits:
                        crash_hits.append(fp)
                    break
    except OSError:
        pass
    return crash_hits, crash_files_info


def global_safety_from_parsed(
    log_path: str,
    parsed: dict[str, Any],
    skse_dir: str | None,
) -> tuple[bool, list[dict[str, Any]], list[str]]:
    issues: list[dict[str, Any]] = []
    if parsed["error_e"]:
        issues.append({
            "check": "P-5 [E] lines",
            "lines": [ln for ln, _ in parsed["error_e"][:20]],
        })
    if parsed["exceptions"]:
        issues.append({
            "check": "P-5 exception text",
            "lines": [ln for ln, _ in parsed["exceptions"][:20]],
        })
    if parsed["circuit_open"]:
        issues.append({
            "check": "P-3 circuit-open present",
            "lines": [ln for ln, _ in parsed["circuit_open"][:20]],
        })
    bad_cleanup = [
        {"line_no": ln, "outcome": outcome}
        for ln, outcome, _ in parsed["after_cleanup"]
        if outcome != "stable"
    ]
    if bad_cleanup:
        issues.append({
            "check": "P-3 after-cleanup outcome!=stable",
            "lines": bad_cleanup[:20],
        })
    crash_hits, _ = check_crash_window(
        log_path, parsed["start_s"], parsed["end_s"], skse_dir
    )
    if crash_hits:
        issues.append({
            "check": "P-5 .crash in session window",
            "files": crash_hits,
        })
    return (not issues), issues, crash_hits


def global_safety_ok(
    log_path: str,
    skse_dir: str | None = None,
) -> tuple[bool, list[dict[str, Any]]]:
    parsed = parse_log(read_lines(log_path))
    ok, issues, _crash_hits = global_safety_from_parsed(log_path, parsed, skse_dir)
    return ok, issues


def check_wref_p2(
    wref: list[dict[str, Any]],
) -> tuple[list[dict[str, Any]], dict[int, list[dict[str, Any]]]]:
    failures: list[dict[str, Any]] = []
    non_exhausted: list[dict[str, Any]] = []
    for i, row in enumerate(wref):
        ph = row["phase"]
        if ph not in WREF_PHASES_ALLOWED:
            failures.append({
                "check": "wref-phase-allowed",
                "line_no": row["line_no"],
                "phase": ph,
            })
            continue
        if ph == "budget-exhausted":
            if i != len(wref) - 1:
                failures.append({
                    "check": "wref-budget-exhausted-last",
                    "line_no": row["line_no"],
                })
            continue
        non_exhausted.append(row)

    prev_seg: int | None = None
    seg_runs: list[tuple[int, list[dict[str, Any]]]] = []
    for row in non_exhausted:
        seg = row.get("segment")
        if seg is None:
            failures.append({
                "check": "wref-segment-parsable",
                "line_no": row["line_no"],
            })
            continue
        if prev_seg is not None and seg < prev_seg:
            failures.append({
                "check": "wref-segment-monotonic",
                "line_no": row["line_no"],
                "segment": seg,
                "previous": prev_seg,
            })
        prev_seg = seg
        if not seg_runs or seg_runs[-1][0] != seg:
            seg_runs.append((seg, [row]))
        else:
            seg_runs[-1][1].append(row)

    segment_groups: dict[int, list[dict[str, Any]]] = {}
    run_counts: dict[int, int] = defaultdict(int)
    for seg, rows in seg_runs:
        run_counts[seg] += 1
        if run_counts[seg] > 1:
            failures.append({
                "check": "wref-segment-contiguous-single-run",
                "segment": seg,
                "line_no": rows[0]["line_no"],
            })
            continue
        segment_groups[seg] = rows
        if rows[0].get("phase") != "segment-start":
            failures.append({
                "check": "wref-starts-with-segment-start",
                "segment": seg,
                "line_no": rows[0]["line_no"],
            })
            continue
        starts = [r for r in rows if r.get("phase") == "segment-start"]
        if len(starts) != 1:
            failures.append({
                "check": "wref-one-segment-start",
                "segment": seg,
                "lines": [r["line_no"] for r in starts],
            })
        if rows[0].get("paused") != 0:
            failures.append({
                "check": "wref-segment-start-paused-zero",
                "segment": seg,
                "line_no": rows[0]["line_no"],
            })

        body = rows[1:]
        idx = 0
        seen_bases: set[str] = set()
        while idx < len(body) and body[idx].get("phase") == "pre-clip":
            nb = norm_base(body[idx].get("base") or "")
            if nb:
                seen_bases.add(nb)
            idx += 1
        for row in body[idx:]:
            ph = row.get("phase")
            if ph not in WREF_POST_START_PHASES:
                failures.append({
                    "check": "wref-tail-phases",
                    "segment": seg,
                    "line_no": row["line_no"],
                    "phase": ph,
                })
            if ph == "clip-enter":
                nb = norm_base(row.get("base") or "")
                if nb:
                    seen_bases.add(nb)
            elif ph == "clip-exit":
                nb = norm_base(row.get("base") or "")
                if not nb or nb not in seen_bases:
                    failures.append({
                        "check": "wref-clip-exit-causal",
                        "segment": seg,
                        "line_no": row["line_no"],
                        "base": nb,
                    })

    return failures, segment_groups


def is_idle_evidence(row: dict[str, Any]) -> bool:
    # WREF "stable" only means an unchanged active clip set. Long transitions
    # can meet it before exit, including a later positive replay of the same base.
    # These are currentDefaultState values, not weapon or hand types.
    return (
        row.get("phase") == "idle-stable"
        and row.get("cds") not in (10, 11, 12)
        and (row.get("iuneq") or 0) <= 0
    )


def extract_w1(
    segment_groups: dict[int, list[dict[str, Any]]],
    all_wref_rows: list[dict[str, Any]] | None = None,
) -> dict[str, Any]:
    w_segments: list[dict[str, Any]] = []
    no_transition: list[dict[str, Any]] = []
    out_of_scope: list[dict[str, Any]] = []
    all_idle_bases: set[str] = set()

    idle_source = all_wref_rows if all_wref_rows is not None else [
        row for rows in segment_groups.values() for row in rows
    ]
    for row in idle_source:
        if is_idle_evidence(row):
            nb = norm_base(row.get("base") or "")
            if nb:
                all_idle_bases.add(nb)

    for seg in sorted(segment_groups):
        rows = segment_groups[seg]
        if not rows or rows[0].get("phase") != "segment-start":
            continue
        start = rows[0]
        qualifying = is_w1_segment_start_eligible(start)
        seg_key = (
            start.get("r-type"),
            start.get("l-type"),
            start.get("r-eq"),
        )
        if not qualifying:
            out_of_scope.append({
                "segment": seg,
                "line_no": start["line_no"],
                "trigger-source": start.get("trigger-source"),
                "r-type": start.get("r-type"),
                "l-type": start.get("l-type"),
                "r-eq": start.get("r-eq"),
                "paused": start.get("paused"),
            })
            continue

        w2_idle_bases = {
            norm_base(r.get("base") or "")
            for r in rows
            if is_idle_evidence(r) and norm_base(r.get("base") or "")
        }
        enters = [
            r for r in rows
            if r.get("phase") == "clip-enter"
            and is_transition_candidate(
                r.get("base") or "",
                all_idle_bases,
            )
        ]
        exits_by_base: dict[str, list[dict[str, Any]]] = defaultdict(list)
        for row in sorted(
            [r for r in rows if r.get("phase") == "clip-exit"],
            key=lambda r: (
                r.get("t-ms") if r.get("t-ms") is not None else 0,
                r.get("seq") if r.get("seq") is not None else 0,
                r["line_no"],
            ),
        ):
            nb = norm_base(row.get("base") or "")
            exits_by_base[nb].append(row)

        used_exit_indices: dict[str, set[int]] = defaultdict(set)
        max_t_ms = max((r.get("t-ms") or 0) for r in rows)
        instances: list[dict[str, Any]] = []
        for enter in sorted(
            enters,
            key=lambda r: (
                r.get("seq") if r.get("seq") is not None else 0,
                r["line_no"],
            ),
        ):
            nb = norm_base(enter.get("base") or "")
            enter_t = enter.get("t-ms") or 0
            enter_seq = enter.get("seq") or 0
            matched_exit: dict[str, Any] | None = None
            for idx, exit_row in enumerate(exits_by_base.get(nb, [])):
                if idx in used_exit_indices[nb]:
                    continue
                exit_t = exit_row.get("t-ms") or 0
                exit_seq = exit_row.get("seq") or 0
                if exit_t >= enter_t and exit_seq > enter_seq:
                    matched_exit = exit_row
                    used_exit_indices[nb].add(idx)
                    break
            local_enter = enter.get("local-time", float("nan"))
            if matched_exit is not None:
                dur = max(
                    matched_exit.get("lived-ms") or 0,
                    (matched_exit.get("t-ms") or 0) - enter_t,
                )
                local_exit = matched_exit.get("local-time", float("nan"))
            else:
                dur = max(0, max_t_ms - enter_t)
                same_base_later = [
                    r for r in rows
                    if (r.get("seq") or 0) > enter_seq
                    and r.get("phase") in ("clip-enter", "idle-stable")
                    and norm_base(r.get("base") or "") == nb
                ]
                if same_base_later:
                    last_row = max(
                        same_base_later,
                        key=lambda r: ((r.get("seq") or 0), r["line_no"]),
                    )
                    local_exit = last_row.get("local-time", float("nan"))
                else:
                    idle_times = [
                        r.get("local-time", float("nan"))
                        for r in rows
                        if r.get("phase") == "idle-stable"
                        and norm_base(r.get("base") or "") == nb
                    ]
                    if idle_times:
                        local_exit = (
                            float("nan")
                            if any(not math.isfinite(value) for value in idle_times)
                            else max(idle_times)
                        )
                    else:
                        local_exit = local_enter
            instances.append({
                "enter_line": enter["line_no"],
                "seq": enter_seq,
                "t_ms": enter_t,
                "dur_ms": dur,
                "base": nb,
                "name": enter.get("name") or "",
                "speed": enter.get("speed", float("nan")),
                "local_enter": local_enter,
                "local_exit": local_exit,
                "oar_path": enter.get("oar-path") or "",
                "enter_r_eq": enter.get("r-eq"),
                "matched_exit": matched_exit is not None,
                "exit_r_eq": (
                    matched_exit.get("r-eq")
                    if matched_exit is not None
                    else None
                ),
            })

        base_candidates = [
            inst for inst in instances if inst["dur_ms"] >= 250
        ]
        structural_candidates = [
            inst for inst in base_candidates
            if inst["matched_exit"]
            and inst["enter_r_eq"] == start.get("r-eq")
            and inst["exit_r_eq"] == 0
        ]
        candidates = structural_candidates or base_candidates
        if not candidates:
            no_transition.append({
                "segment": seg,
                "line_no": start["line_no"],
                "instances": [
                    (inst["base"], inst["dur_ms"]) for inst in instances
                ],
            })
            continue
        main = min(candidates, key=lambda inst: (inst["t_ms"], inst["seq"]))
        w_segments.append({
            "segment": seg,
            "seg_key": seg_key,
            "start_line": start["line_no"],
            "end_line": max(r["line_no"] for r in rows),
            "main_base": main["base"],
            "main_name": main["name"],
            "main_speed": main["speed"],
            "main_local_enter": main["local_enter"],
            "main_local_exit": main["local_exit"],
            "main_oar_path": main["oar_path"],
            "main_line": main["enter_line"],
            "main_dur_ms": main["dur_ms"],
            "segments": [seg],
            "sign": w1_speed_sign(main["speed"]),
            "w2_idle_bases": sorted(w2_idle_bases),
        })

    return {
        "segments": w_segments,
        "no_transition": no_transition,
        "out_of_scope": out_of_scope,
        "all_idle_bases": all_idle_bases,
    }


def build_w1_batches(
    w_segments: list[dict[str, Any]],
) -> tuple[list[dict[str, Any]], list[dict[str, Any]]]:
    ordered = sorted(w_segments, key=lambda s: (s["start_line"], s["segment"]))
    raw_batches: list[list[dict[str, Any]]] = []
    for seg in ordered:
        if raw_batches and raw_batches[-1][-1]["seg_key"] == seg["seg_key"]:
            raw_batches[-1].append(seg)
        else:
            raw_batches.append([seg])

    batches: list[dict[str, Any]] = []
    failures: list[dict[str, Any]] = []
    for index, segs in enumerate(raw_batches, start=1):
        bases = [s["main_base"] for s in segs]
        signs = [w1_speed_sign(s["main_speed"]) for s in segs]
        common_base = bases[0] if len(set(bases)) == 1 else None
        union_idle = sorted({
            base for seg in segs for base in seg.get("w2_idle_bases", [])
        })
        batch = {
            "batch_id": index,
            "seg_key": segs[0]["seg_key"],
            "start_line": segs[0]["start_line"],
            "end_line": max(s["end_line"] for s in segs),
            "segments": segs,
            "segment_numbers": [s["segment"] for s in segs],
            "main_base": common_base,
            "main_speed": segs[0]["main_speed"],
            "main_name": segs[0]["main_name"],
            "sign": signs[0],
            "w2_idle_union": union_idle,
            "homogeneous": True,
        }
        if len(segs) >= 2 and (len(set(bases)) != 1 or len(set(signs)) != 1):
            batch["homogeneous"] = False
            failures.append({
                "code": "W1-HETEROGENEOUS",
                "batch_id": index,
                "seg_key": segs[0]["seg_key"],
                "start_line": segs[0]["start_line"],
                "end_line": batch["end_line"],
                "bases": bases,
                "signs": signs,
            })
        batches.append(batch)
    return batches, failures


def w1_segment_failures(
    extracted: dict[str, Any],
    batches: list[dict[str, Any]],
    batch_failures: list[dict[str, Any]],
) -> list[dict[str, Any]]:
    failures: list[dict[str, Any]] = []
    for item in extracted["no_transition"]:
        failures.append({
            "code": "W1-NO-TRANSITION",
            "segment": item["segment"],
            "line_no": item["line_no"],
            "instances": item["instances"],
        })
    for seg in extracted["segments"]:
        if seg["main_speed"] == 0.0:
            failures.append({
                "code": "W1-ZERO-SPEED",
                "segment": seg["segment"],
                "line_no": seg["main_line"],
                "main_base": seg["main_base"],
            })
        elif not w1_clock_advances(
            seg["main_local_enter"],
            seg["main_local_exit"],
            seg["main_speed"],
        ):
            failures.append({
                "code": "W1-CLOCK-NOT-ADVANCING",
                "segment": seg["segment"],
                "line_no": seg["main_line"],
                "local_enter": seg["main_local_enter"],
                "local_exit": seg["main_local_exit"],
                "main_speed": seg["main_speed"],
                "sign": seg["sign"],
            })
    failures.extend(batch_failures)
    return failures


def analyze_w1(parsed: dict[str, Any]) -> dict[str, Any]:
    wref_failures, segment_groups = check_wref_p2(parsed["wref"])
    extracted = extract_w1(segment_groups, parsed["wref"])
    batches, batch_failures = build_w1_batches(extracted["segments"])
    failures = w1_segment_failures(extracted, batches, batch_failures)
    return {
        "wref_failures": wref_failures,
        "segment_groups": segment_groups,
        "extracted": extracted,
        "batches": batches,
        "failures": failures,
    }


def check_config(
    parsed: dict[str, Any],
    cp,
    requested_mode: str | None,
) -> dict[str, Any]:
    mismatches: list[dict[str, Any]] = []
    derived_mode: str | None = None

    def mismatch(item: str, expected: Any = None, actual: Any = None) -> None:
        mismatches.append({
            "item": item,
            "expected": expected,
            "actual": actual,
        })

    if cp is None:
        mismatch("ini-readable")
        effective_mode = requested_mode
    else:
        for sec, values in COMMON_INI_V250.items():
            for key, expected in values.items():
                actual = ini_get(cp, sec, key)
                if expected in ("true", "false"):
                    normalized = bool_norm(actual)
                else:
                    normalized = actual.strip().lower() if actual is not None else None
                if normalized != expected:
                    mismatch(f"INI {sec}.{key}", expected, actual)

        generic_raw = ini_get(cp, "Experiment", "NativeQueryGenericContextProbe")
        if generic_raw is None:
            mismatch("INI Experiment.NativeQueryGenericContextProbe present", True, None)
        else:
            generic_norm = bool_norm(generic_raw)
            if generic_norm == "false":
                derived_mode = "n0"
            elif generic_norm == "true":
                derived_mode = "signoff"
            else:
                mismatch(
                    "INI Experiment.NativeQueryGenericContextProbe boolean",
                    "false|true",
                    generic_raw,
                )

        if requested_mode is None:
            effective_mode = derived_mode
        else:
            effective_mode = requested_mode
            if derived_mode is not None and requested_mode != derived_mode:
                mismatch(
                    "--expect-mode conflicts with INI NativeQueryGenericContextProbe",
                    derived_mode,
                    requested_mode,
                )

        if effective_mode in MODE_EXPECT:
            for key, expected in MODE_EXPECT[effective_mode].items():
                actual = ini_get(cp, "Experiment", key)
                if expected in ("true", "false"):
                    normalized = bool_norm(actual)
                else:
                    normalized = actual.strip() if actual is not None else None
                if normalized != expected:
                    mismatch(f"INI Experiment.{key}", expected, actual)
        else:
            mismatch("INI effective mode determinable", "n0|signoff", effective_mode)

    if effective_mode in MODE_EXPECT:
        expected = MODE_EXPECT[effective_mode]
    else:
        expected = None

    # Log build identity.
    build_markers = parsed["build_markers"]
    if not build_markers:
        mismatch("log SCENEGRAPH BUILD present", True, 0)
    for ln, ident, raw in build_markers:
        if ident is None or "v250" not in ident or "+dirty" in ident or "+dirty" in raw:
            mismatch(
                "log SCENEGRAPH BUILD clean v250 identity",
                "contains v250 and not +dirty",
                {"line_no": ln, "identity": ident},
            )

    settings_by_key: dict[str, list[tuple[int, str]]] = defaultdict(list)
    for ln, key, value in parsed["settings"]:
        settings_by_key[key].append((ln, value))

    def check_setting_bool(key: str, expected_value: str, required: bool = True) -> None:
        vals = settings_by_key.get(key, [])
        if required and not vals:
            mismatch(f"log EXPERIMENT setting {key} present", expected_value, None)
            return
        for ln, raw_val in vals:
            actual = bool_norm(raw_val)
            if actual != expected_value:
                mismatch(
                    f"log EXPERIMENT setting {key}",
                    expected_value,
                    {"line_no": ln, "value": raw_val},
                )

    def check_setting_literal(key: str, expected_value: str, required: bool = True) -> None:
        vals = settings_by_key.get(key, [])
        if required and not vals:
            mismatch(f"log EXPERIMENT setting {key} present", expected_value, None)
            return
        for ln, raw_val in vals:
            if raw_val.strip() != expected_value:
                mismatch(
                    f"log EXPERIMENT setting {key}",
                    expected_value,
                    {"line_no": ln, "value": raw_val},
                )

    check_setting_bool("NativeQueryWorldRefProbe", "true", required=True)
    if expected is not None:
        check_setting_bool(
            "NativeQueryPredictionProbe",
            expected["NativeQueryPredictionProbe"],
            required=True,
        )
        check_setting_literal(
            "NativeQueryPredictionTrials",
            expected["NativeQueryPredictionTrials"],
            required=True,
        )
        check_setting_bool(
            "NativeQueryGenericContextProbe",
            expected["NativeQueryGenericContextProbe"],
            required=True,
        )
    for ln, raw_val in settings_by_key.get("IndependentGraph", []):
        if raw_val.strip().lower() != "off":
            mismatch(
                "log EXPERIMENT setting IndependentGraph",
                "off",
                {"line_no": ln, "value": raw_val},
            )
    check_setting_bool("NativeQueryProbe", "true", required=False)

    if parsed["start_s"] is None or parsed["end_s"] is None:
        mismatch(
            "log first/last [HH:MM:SS.mmm] timestamps parseable",
            True,
            {"start_s": parsed["start_s"], "end_s": parsed["end_s"]},
        )

    return {
        "config_mismatches": mismatches,
        "derived_mode": derived_mode,
        "effective_mode": effective_mode,
        "log_identities": parsed["identities"],
    }


def _validate_context_ordering(
    group: dict[str, Any],
    complete: list[dict[str, Any]],
    add_failure,
) -> None:
    summaries = [
        r for r in group["context_summaries"]
        if r.get("phase") == "context-applied"
    ]
    sm_maps = [
        r for r in group["context_sm"]
        if r.get("phase") == "sm-map"
    ]
    if len(summaries) != len(complete):
        add_failure(
            "P-2 context-applied summary count != call count",
            summaries=[r["line_no"] for r in summaries],
            calls=[t["call"]["line_no"] for t in complete],
        )

    by_trial: dict[int | None, list[dict[str, Any]]] = defaultdict(list)
    for row in summaries:
        by_trial[row.get("trial")].append(row)
    sm_by_trial: dict[int | None, list[dict[str, Any]]] = defaultdict(list)
    for row in sm_maps:
        if row.get("trial") is None:
            add_failure("P-2 sm-map missing trial field", line_no=row["line_no"])
        sm_by_trial[row.get("trial")].append(row)

    expected_trials = set(range(1, len(complete) + 1))
    for t in sorted(k for k in by_trial if k is not None and k not in expected_trials):
        add_failure(
            "P-2 orphan context-applied trial",
            trial=t,
            lines=[r["line_no"] for r in by_trial[t]],
        )
    for t in sorted(k for k in sm_by_trial if k is not None and k not in expected_trials):
        add_failure(
            "P-2 orphan sm-map trial",
            trial=t,
            lines=[r["line_no"] for r in sm_by_trial[t]],
        )
    if None in by_trial:
        add_failure(
            "P-2 context-applied missing trial field",
            lines=[r["line_no"] for r in by_trial[None]],
        )

    srows = group["srows"]
    leading_lines = [
        r["line_no"] for r in group["gates"] + group["scans"]
    ]
    prev_end = (
        srows[0]["line_no"]
        if srows
        else (max(leading_lines) if leading_lines else 0)
    )
    for idx, trial_block in enumerate(complete, start=1):
        call = trial_block["call"]
        call_line = call["line_no"]
        trial_summaries = by_trial.get(idx, [])
        if len(trial_summaries) != 1:
            add_failure(
                "P-2 trial needs exactly one context-applied summary",
                trial=idx,
                lines=[r["line_no"] for r in trial_summaries],
                call_line=call_line,
            )
        summary_line: int | None = None
        if trial_summaries:
            summary_line = trial_summaries[0]["line_no"]
            for row in trial_summaries:
                if row["line_no"] <= prev_end or row["line_no"] >= call_line:
                    add_failure(
                        "P-2 context-applied summary position",
                        trial=idx,
                        line_no=row["line_no"],
                        previous_end=prev_end,
                        call_line=call_line,
                    )
        trial_sm = sm_by_trial.get(idx, [])
        if len(trial_sm) > 32:
            add_failure(
                "P-2 sm-map count exceeds 32",
                trial=idx,
                count=len(trial_sm),
            )
        for row in trial_sm:
            if summary_line is None:
                add_failure(
                    "P-2 sm-map without matching context-applied summary",
                    trial=idx,
                    line_no=row["line_no"],
                )
            elif not (summary_line < row["line_no"] < call_line):
                add_failure(
                    "P-2 sm-map position",
                    trial=idx,
                    line_no=row["line_no"],
                    summary_line=summary_line,
                    call_line=call_line,
                )
        records = trial_block["records"]
        prev_end = records[-1]["line_no"] if records else trial_block["snapshot"]["line_no"]


def _validate_pred_group(
    group: dict[str, Any],
    mode: str,
    context_rows: list[dict[str, Any]],
) -> dict[str, Any]:
    failures: list[dict[str, Any]] = []
    req = group["request"]

    def add(check: str, **extra: Any) -> None:
        item = {"check": check, "request": req}
        item.update(extra)
        failures.append(item)

    prows = group["prows"]
    srows = group["srows"]
    gates = [r for r in prows if r.get("phase") == "gate"]
    scans = [r for r in prows if r.get("phase") == "scan"]
    calls = [r for r in prows if r.get("phase") == "call"]
    refs = [r for r in prows if r.get("phase") == "refused"]

    if len(gates) > 1:
        add("P-2 too many gate lines", lines=[r["line_no"] for r in gates])
    if len(scans) > 1:
        add("P-2 too many scan lines", lines=[r["line_no"] for r in scans])
    if len(srows) > 1:
        add("P-2 multiple SIGNOFF WINDOW rows", lines=[r["line_no"] for r in srows])
    for sr in srows:
        if sr.get("phase") != "n0-baseline":
            add(
                "P-2 SIGNOFF WINDOW phase must be n0-baseline",
                line_no=sr["line_no"],
                phase=sr.get("phase"),
            )

    idx = 0
    leading_rows: list[dict[str, Any]] = []
    if idx < len(prows) and prows[idx].get("phase") == "gate":
        leading_rows.append(prows[idx])
        idx += 1
    if idx < len(prows) and prows[idx].get("phase") == "scan":
        leading_rows.append(prows[idx])
        idx += 1
    rest = prows[idx:]
    for row in rest:
        if row.get("phase") in ("gate", "scan"):
            add(
                "P-2 gate/scan after leading position",
                line_no=row["line_no"],
                phase=row.get("phase"),
            )

    complete: list[dict[str, Any]] = []
    tail_refused: dict[str, Any] | None = None
    pos = 0
    while pos < len(rest):
        row = rest[pos]
        if row.get("phase") == "refused":
            if pos != len(rest) - 1:
                add("P-2 refused not at end of group", line_no=row["line_no"])
            tail_refused = row
            pos += 1
            break
        if row.get("phase") != "call":
            add(
                "P-2 expected call or refused",
                line_no=row["line_no"],
                phase=row.get("phase"),
            )
            break
        expected_trial_no = len(complete) + 1
        if row.get("trial") is None:
            add("P-2 call missing trial field", line_no=row["line_no"])
        elif row.get("trial") != expected_trial_no:
            add(
                "P-2 call trial sequence",
                line_no=row["line_no"],
                trial=row.get("trial"),
                expected=expected_trial_no,
            )
        if pos + 1 >= len(rest) or rest[pos + 1].get("phase") != "snapshot":
            add("P-2 call not followed by snapshot", line_no=row["line_no"])
            break
        snapshot = rest[pos + 1]
        count = row.get("count")
        if count is None or count < 0:
            add(
                "P-2 call invalid count",
                line_no=row["line_no"],
                count=count,
            )
            break
        record_count = min(count, 16)
        records = rest[pos + 2: pos + 2 + record_count]
        if len(records) != record_count or any(
            r.get("phase") != "record" for r in records
        ):
            add(
                "P-2 record count mismatch",
                line_no=row["line_no"],
                expected=record_count,
                got=len(records),
            )
            break
        complete.append({
            "call": row,
            "snapshot": snapshot,
            "records": records,
        })
        pos = pos + 2 + record_count

    if tail_refused is not None:
        refs_for_tail = [r for r in refs if r is tail_refused]
        if not refs_for_tail:
            add("P-2 internal refused tail error")
    if len(refs) > 1:
        add("P-2 multiple refused rows", lines=[r["line_no"] for r in refs])
    if len(refs) == 1 and tail_refused is not refs[0]:
        add("P-2 refused must be the final group row", line_no=refs[0]["line_no"])

    # Trial/trials metadata consistency.
    trial_rows: list[tuple[str, dict[str, Any]]] = []
    for sr in srows:
        trial_rows.append(("srows", sr))
    for call in calls:
        trial_rows.append(("call", call))
    for row in context_rows:
        if row.get("phase") == "context-applied":
            trial_rows.append(("context-applied", row))
    for row in refs:
        if row.get("trial") is not None or row.get("has-trial-token"):
            trial_rows.append(("refused", row))

    trials_values: list[tuple[str, dict[str, Any], int]] = []
    for kind, row in trial_rows:
        val = row.get("trials")
        if val is None:
            add(
                f"P-2 {kind} missing trials field",
                line_no=row["line_no"],
            )
            continue
        if val <= 0:
            add(
                f"P-2 {kind} invalid trials value",
                line_no=row["line_no"],
                trials=val,
            )
            continue
        trials_values.append((kind, row, val))
        if mode == "signoff" and val != 3:
            add(
                f"P-2 {kind} trials must equal 3 in signoff",
                line_no=row["line_no"],
                trials=val,
            )

    distinct_trials = {val for _, _, val in trials_values}
    if len(distinct_trials) > 1:
        add(
            "P-2 trials value changed within group",
            values=sorted(distinct_trials),
        )
    group_trials = (
        3 if mode == "signoff"
        else (next(iter(distinct_trials)) if len(distinct_trials) == 1 else None)
    )

    # SIGNOFF WINDOW placement and placement relative to the first trial element.
    if srows:
        first_stream = min(r["line_no"] for r in prows) if prows else srows[0]["line_no"]
        if srows[0]["line_no"] < first_stream:
            add(
                "P-2 SIGNOFF WINDOW before request stream",
                line_no=srows[0]["line_no"],
            )
        if leading_rows:
            last_leading = max(r["line_no"] for r in leading_rows)
            if srows[0]["line_no"] <= last_leading:
                add(
                    "P-2 SIGNOFF WINDOW must follow leading gate/scan",
                    line_no=srows[0]["line_no"],
                    leading_line=last_leading,
                )
        first_trial_lines = [
            r["line_no"] for r in rest
            if r.get("phase") in ("call", "refused")
        ]
        first_trial_lines.extend(r["line_no"] for r in context_rows)
        if first_trial_lines and srows[0]["line_no"] >= min(first_trial_lines):
            add(
                "P-2 SIGNOFF WINDOW must precede first trial element",
                line_no=srows[0]["line_no"],
                first_trial_line=min(first_trial_lines),
            )

    has_calls = bool(calls)
    has_refs = bool(refs)
    if not has_calls:
        if has_refs:
            if len(refs) != 1:
                add("P-2 no-call refused group needs exactly one refused")
            row = refs[0]
            if len(rest) != 1 or rest[0] is not row:
                add(
                    "P-2 refused-only group has extra rows",
                    lines=[r["line_no"] for r in rest],
                )
            if row.get("prediction-called") != "false":
                add(
                    "P-2 refused prediction-called must be false",
                    line_no=row["line_no"],
                    value=row.get("prediction-called"),
                )
            if row.get("trial") is None:
                if row.get("has-trial-token"):
                    add("P-2 malformed trial field on refused", line_no=row["line_no"])
                if srows:
                    add(
                        "P-2 no-trial refused group must not have SIGNOFF WINDOW",
                        line_no=srows[0]["line_no"],
                    )
                if context_rows:
                    add(
                        "P-2 no-trial refused group must not have context rows",
                        lines=[r["line_no"] for r in context_rows],
                    )
            else:
                if row.get("trial") != 1:
                    add(
                        "P-2 trial-aborted refused with no calls must be trial=1",
                        line_no=row["line_no"],
                        trial=row.get("trial"),
                    )
                if not row.get("has-trials-token") or row.get("trials") is None:
                    add(
                        "P-2 aborted refused must carry trials",
                        line_no=row["line_no"],
                    )
                if len(scans) != 1:
                    add(
                        "P-2 aborted refused group needs exactly one scan",
                        scan_count=len(scans),
                    )
                if len(srows) != 1:
                    add(
                        "P-2 aborted refused group needs exactly one SIGNOFF WINDOW",
                        srows_count=len(srows),
                    )
                elif row.get("trials") is not None and srows[0].get("trials") != row.get("trials"):
                    add(
                        "P-2 refused.trials != srows.trials",
                        refused_line=row["line_no"],
                        srows_line=srows[0]["line_no"],
                    )
                if context_rows:
                    add(
                        "P-2 aborted refused trial must not have context rows",
                        lines=[r["line_no"] for r in context_rows],
                    )
        else:
            if srows:
                add(
                    "P-2 SIGNOFF WINDOW without call or refused",
                    line_no=srows[0]["line_no"],
                )
            if context_rows:
                add(
                    "P-2 context rows without call or refused",
                    lines=[r["line_no"] for r in context_rows],
                )
            if (
                len(gates) == 1
                and len(scans) == 0
                and not rest
                and not srows
                and not context_rows
            ):
                if gates[0].get("prediction-called") != "false":
                    add(
                        "P-2 gate-only prediction-called must be false",
                        line_no=gates[0]["line_no"],
                        value=gates[0].get("prediction-called"),
                    )
                group["group_kind"] = "gate-only"
            else:
                add(
                    "P-2 illegal group without call or refused",
                    gate_count=len(gates),
                    scan_count=len(scans),
                    rest_lines=[r["line_no"] for r in rest],
                )
    else:
        if len(srows) != 1:
            add(
                "P-2 call group needs exactly one SIGNOFF WINDOW",
                srows_count=len(srows),
            )
        if tail_refused is not None:
            if tail_refused.get("trial") is None:
                add(
                    "P-2 call-group refused tail must carry trial",
                    line_no=tail_refused["line_no"],
                )
            else:
                expected_abort_trial = len(complete) + 1
                if tail_refused.get("trial") != expected_abort_trial:
                    add(
                        "P-2 aborted refused trial index mismatch",
                        line_no=tail_refused["line_no"],
                        trial=tail_refused.get("trial"),
                        expected=expected_abort_trial,
                    )
                if tail_refused.get("prediction-called") != "false":
                    add(
                        "P-2 aborted refused prediction-called must be false",
                        line_no=tail_refused["line_no"],
                    )
                if not tail_refused.get("has-trials-token") or tail_refused.get("trials") is None:
                    add(
                        "P-2 aborted refused must carry trials",
                        line_no=tail_refused["line_no"],
                    )
                if group_trials is not None and tail_refused.get("trial", 0) > group_trials:
                    add(
                        "P-2 aborted refused trial exceeds trials",
                        line_no=tail_refused["line_no"],
                        trial=tail_refused.get("trial"),
                        trials=group_trials,
                    )
                if group_trials is not None and len(complete) >= group_trials:
                    add(
                        "P-2 extra refused after full trial count",
                        line_no=tail_refused["line_no"],
                        trials=group_trials,
                    )
                if len(scans) != 1:
                    add(
                        "P-2 aborted call group needs exactly one scan",
                        scan_count=len(scans),
                    )
                if srows and tail_refused.get("trials") is not None:
                    if srows[0].get("trials") != tail_refused.get("trials"):
                        add(
                            "P-2 refused.trials != srows.trials",
                            refused_line=tail_refused["line_no"],
                            srows_line=srows[0]["line_no"],
                        )
                later_context = [
                    r for r in context_rows if r["line_no"] > tail_refused["line_no"]
                ]
                if later_context:
                    add(
                        "P-2 context rows after aborted refused",
                        lines=[r["line_no"] for r in later_context],
                    )
        elif group_trials is not None:
            if len(complete) < group_trials:
                add(
                    "P-2 incomplete trial group without aborted refused",
                    complete=len(complete),
                    trials=group_trials,
                )
            elif len(complete) > group_trials:
                add(
                    "P-2 too many complete trials",
                    complete=len(complete),
                    trials=group_trials,
                )

        if mode == "signoff":
            _validate_context_ordering(group, complete, add)
        elif context_rows:
            add(
                "P-2 context rows present in non-signoff call group",
                lines=[r["line_no"] for r in context_rows],
            )

        if tail_refused is not None:
            group["group_kind"] = "call-aborted"
        else:
            group["group_kind"] = "call"

    group.update({
        "complete": complete,
        "tail_refused": tail_refused,
        "gates": gates,
        "scans": scans,
        "calls": calls,
        "refused_rows": refs,
    })
    return {
        "failures": failures,
        "group": group,
    }


def validate_p2(
    parsed: dict[str, Any],
    mode: str,
) -> dict[str, Any]:
    failures: list[dict[str, Any]] = []
    pred = parsed["pred"]
    signoff = parsed["signoff"]
    ctx_apply = parsed["ctx_apply"]

    for row in pred:
        if row.get("phase") not in PRED_PHASES_ALLOWED:
            failures.append({
                "check": "P-2 prediction phase not allowed",
                "line_no": row["line_no"],
                "phase": row.get("phase"),
            })
        if row.get("phase") == "record":
            bs = row.get("base-status")
            if bs not in BASE_STATUS_ALLOWED:
                failures.append({
                    "check": "P-2 record base-status invalid or missing",
                    "line_no": row["line_no"],
                    "base-status": bs,
                })
    if parsed.get("w0_count", len(parsed["w0_lines"])):
        failures.append({
            "check": "P-2 w0= occurrences must be zero",
            "lines": parsed["w0_lines"][:50],
            "count": parsed.get("w0_count", len(parsed["w0_lines"])),
        })
    if parsed["legacy_context_mode"]:
        failures.append({
            "check": "P-2 context-mode=legacy forbidden",
            "lines": [
                {"line_no": ln, "value": val}
                for ln, val in parsed["legacy_context_mode"][:50]
            ],
        })

    for row in ctx_apply:
        if row.get("phase") not in ("context-applied", "sm-map"):
            failures.append({
                "check": "P-2 GENERIC CONTEXT APPLY phase invalid",
                "line_no": row["line_no"],
                "phase": row.get("phase"),
            })

    if mode == "n0":
        n0_counts = {
            "ANIMATION NATIVE PREDICTION": len(parsed["all_prediction_rows"]),
            "SIGNOFF WINDOW": len(parsed["all_signoff_rows"]),
            "GENERIC CONTEXT APPLY": len(parsed["all_apply_rows"]),
            "GENERIC CONTEXT NOTE": len(parsed["all_note_rows"]),
        }
        if any(n0_counts.values()):
            failures.append({
                "check": "P-2 n0 mode forbids prediction/signoff/context lines",
                "counts": n0_counts,
            })

    stream = sorted(
        [(r["line_no"], "pred", r) for r in pred]
        + [(r["line_no"], "signoff", r) for r in signoff],
        key=lambda x: x[0],
    )
    runs: list[tuple[int | None, list[tuple[str, dict[str, Any]]]]] = []
    for line_no, kind, row in stream:
        req = row.get("request")
        if not runs or runs[-1][0] != req:
            runs.append((req, [(kind, row)]))
        else:
            runs[-1][1].append((kind, row))

    run_counts: dict[int | None, int] = defaultdict(int)
    groups: list[dict[str, Any]] = []
    for req, items in runs:
        run_counts[req] += 1
        if req is None:
            failures.append({
                "check": "P-2 request missing",
                "lines": [line_no for line_no, _, _ in stream],
                "run_lines": [r["line_no"] for _, r in items],
            })
        elif run_counts[req] > 1:
            failures.append({
                "check": "P-2 request non-contiguous groups",
                "request": req,
                "lines": [r["line_no"] for _, r in items],
            })
        prows = [r for kind, r in items if kind == "pred"]
        srows = [r for kind, r in items if kind == "signoff"]
        groups.append({
            "request": req,
            "prows": prows,
            "srows": srows,
            "first_stream_line": min(r["line_no"] for _, r in items),
            "last_stream_line": max(r["line_no"] for _, r in items),
            "context_summaries": [],
            "context_sm": [],
            "context_rows": [],
            "gates": [],
            "scans": [],
            "complete": [],
            "calls": [],
            "refused_rows": [],
            "tail_refused": None,
            "group_kind": "unknown",
        })

    # Assign generic context lines to request runs using raw log line intervals.
    for row in ctx_apply:
        if row.get("phase") not in ("context-applied", "sm-map"):
            continue
        req = row.get("request")
        candidates = [g for g in groups if g["request"] == req] if req is not None else []
        matching = [
            g for g in candidates
            if g["first_stream_line"] <= row["line_no"] <= g["last_stream_line"]
        ]
        if not matching:
            failures.append({
                "check": "P-2 context row orphan/outside request stream interval",
                "line_no": row["line_no"],
                "request": req,
                "phase": row.get("phase"),
            })
            continue
        for g in matching:
            g["context_rows"].append(row)
            if row.get("phase") == "context-applied":
                g["context_summaries"].append(row)
            elif row.get("phase") == "sm-map":
                g["context_sm"].append(row)

    for group in groups:
        result = _validate_pred_group(group, mode, group["context_rows"])
        group["p2_issues"] = result["failures"]
        failures.extend(result["failures"])

    wref_failures, _ = check_wref_p2(parsed["wref"])
    failures.extend(wref_failures)

    return {
        "failures": failures,
        "groups": groups,
        "wref_failures": wref_failures,
    }


def _record_signature(row: dict[str, Any]) -> tuple[Any, ...]:
    base_index = row.get("base-index")
    if base_index is None:
        base_index = -2147483648
    return (
        row.get("name") or "",
        norm_base(row.get("base") or ""),
        int(base_index),
        row.get("base-status") or "",
        _int_hex(row.get("weight")),
        _int_hex(row.get("f1")),
        _int_hex(row.get("f2")),
        _int_hex(row.get("f3")),
        _int_hex(row.get("b0")),
    )


def trial_signature(trial: dict[str, Any]) -> tuple[Any, ...]:
    call = trial["call"]
    records = sorted(_record_signature(r) for r in trial["records"])
    return (call.get("count"), call.get("returned"), tuple(records))


def trials_identical(complete: list[dict[str, Any]]) -> bool:
    if len(complete) != 3:
        return False
    signatures = [trial_signature(t) for t in complete]
    return signatures[0] == signatures[1] == signatures[2]


def _is_idle_record(nb: str, all_idle_bases: set[str]) -> bool:
    return leaf_name(nb) in IDLE_LEAF_EXACT or nb in all_idle_bases


def record_passes_pred_w1(
    row: dict[str, Any],
    main_base: str,
    wb_sign: int,
    all_idle_bases: set[str],
) -> bool:
    nb = norm_base(row.get("base") or "")
    if row.get("base-status") != "unique":
        return False
    if nb != norm_base(main_base):
        return False
    weight = _safe_bits_float(row.get("weight"))
    f1 = _safe_bits_float(row.get("f1"))
    f3 = _safe_bits_float(row.get("f3"))
    if weight is None or weight == 0.0:
        return False
    if wb_sign < 0:
        if not (weight < 0.0):
            return False
    else:
        if not (weight > 0.0):
            return False
    if f1 is None or not (f1 > 0.0):
        return False
    if f3 is None or not (0.0 <= f3 < 0.5):
        return False
    if _is_idle_record(nb, all_idle_bases):
        return False
    return True


def evaluate_pred_trial(
    trial: dict[str, Any],
    batch: dict[str, Any],
    all_idle_bases: set[str],
    other_nonidle_bases: set[str],
    trial_index: int,
) -> dict[str, Any]:
    call = trial["call"]
    records = trial["records"]
    main_base = norm_base(batch.get("main_base") or "")
    wb_sign = batch.get("sign", -1)
    count = call.get("count")
    returned = call.get("returned")

    target_records = [
        row for row in records
        if norm_base(row.get("base") or "") == main_base
    ]
    target_exists = bool(target_records)
    matched = any(
        record_passes_pred_w1(row, main_base, wb_sign, all_idle_bases)
        for row in target_records
    )
    contaminated_records = [
        row for row in records
        if norm_base(row.get("base") or "") in other_nonidle_bases
        and not _is_idle_record(norm_base(row.get("base") or ""), all_idle_bases)
    ]
    other_present = bool(contaminated_records)
    cross_domain = target_exists and other_present

    empty = returned != "true" or count is None or count <= 0
    overbroad = count is not None and count > 4
    subcodes: list[str] = []
    if empty:
        subcodes.append("L2-EMPTY")
    if overbroad:
        subcodes.append("L2-OVERBROAD")
    if not empty and not overbroad and not matched:
        subcodes.append("L2-FIELD-SEMANTICS" if target_exists else "L2-MISMATCH")
        if other_present:
            subcodes.append("CONTEXT-CROSSED")
    if cross_domain:
        subcodes.append("CROSS-DOMAIN-CONTAMINATION")

    node_name_count = (
        sum(1 for row in records if (row.get("name") or "") == (batch.get("main_name") or ""))
        if batch.get("main_name")
        else 0
    )
    passed = (
        not empty
        and not overbroad
        and matched
        and not cross_domain
    )
    return {
        "trial": trial_index,
        "pass": passed,
        "count": count,
        "returned": returned,
        "matched_target": matched,
        "target_base_present": target_exists,
        "other_context_present": other_present,
        "cross_domain_contamination": cross_domain,
        "subcodes": subcodes,
        "node_name_match": node_name_count > 0,
        "node_name_match_count": node_name_count,
    }


def _normalize_hands(raw: str | None, pair: tuple[int, int] | None) -> Any:
    if pair is not None:
        return ("pair", pair[0], pair[1])
    if raw is None:
        return None
    text = raw.strip()
    if text.startswith("(") and text.endswith(")"):
        text = text[1:-1].strip()
    if text.lower().startswith("0x"):
        text = text[2:]
    m = re.fullmatch(r"([0-9a-fA-F]+)", text)
    if m:
        return ("single", int(m.group(1), 16))
    return ("raw", text.lower())


def check_input_source(group: dict[str, Any]) -> list[dict[str, Any]]:
    if not group.get("calls"):
        return []
    issues: list[dict[str, Any]] = []
    req = group.get("request")

    def issue(message: str, **extra: Any) -> None:
        row = {"check": message, "request": req}
        row.update(extra)
        issues.append(row)

    scans = group.get("scans", [])
    if not scans:
        issue("missing scan row")
    else:
        for scan in scans:
            if scan.get("query-source") != "intent-default-object":
                issue(
                    "scan query-source != intent-default-object",
                    line_no=scan["line_no"],
                    value=scan.get("query-source"),
                )
            if scan.get("virtual-context") != "generic-snapshot":
                issue(
                    "scan virtual-context != generic-snapshot",
                    line_no=scan["line_no"],
                    value=scan.get("virtual-context"),
                )

    epoch_values: list[tuple[int, int]] = []
    age_values: list[tuple[int, Any, int | None]] = []
    for call in group.get("calls", []):
        for field in GENERIC_CALL_REQUIRED_FIELDS:
            if field in ("context-mode", "query-intent-dobj", "cache-epoch", "cache-age-ms"):
                value = call.get(field)
            else:
                value = call.get("ctx-fields", {}).get(field)
            if value is None or str(value).strip() == "":
                issue(
                    "call missing generic context field",
                    line_no=call["line_no"],
                    field=field,
                )
        if call.get("context-mode") not in (None, "generic-snapshot"):
            issue(
                "call context-mode != generic-snapshot",
                line_no=call["line_no"],
                value=call.get("context-mode"),
            )
        if call.get("query-source") != "intent-default-object":
            issue(
                "call query-source != intent-default-object",
                line_no=call["line_no"],
                value=call.get("query-source"),
            )
        raw_dobj = call.get("query-intent-dobj")
        if raw_dobj is not None:
            dobj = _parse_decimal(raw_dobj)
            if dobj not in (67, 68):
                issue(
                    "call query-intent-dobj must be 67 or 68",
                    line_no=call["line_no"],
                    value=raw_dobj,
                )
        if call.get("hand-source") != "latched-snapshot":
            issue(
                "call hand-source != latched-snapshot",
                line_no=call["line_no"],
                value=call.get("hand-source"),
            )
        if call.get("virtual-context") != "on":
            issue(
                "call virtual-context != on",
                line_no=call["line_no"],
                value=call.get("virtual-context"),
            )
        if call.get("pre-graph-types") != (-1, -1):
            issue(
                "call pre-graph-types != (-1,-1)",
                line_no=call["line_no"],
                value=call.get("pre-graph-types"),
            )
        if call.get("pre-equip-types") != (-1, -1):
            issue(
                "call pre-equip-types != (-1,-1)",
                line_no=call["line_no"],
                value=call.get("pre-equip-types"),
            )
        epoch = _parse_decimal(call.get("cache-epoch"))
        if epoch is None:
            issue(
                "call cache-epoch missing or unparseable",
                line_no=call["line_no"],
                value=call.get("cache-epoch"),
            )
        else:
            epoch_values.append((call["line_no"], epoch))
        age = _parse_decimal(call.get("cache-age-ms"))
        age_values.append((call["line_no"], call.get("cache-age-ms"), age))
        if age is None or not (0 <= age <= CACHE_AGE_MS_MAX):
            issue(
                f"call cache-age-ms outside 0..{CACHE_AGE_MS_MAX}",
                line_no=call["line_no"],
                value=call.get("cache-age-ms"),
            )

    for srow in group.get("srows", []):
        if srow.get("query-source") != "intent-default-object":
            issue(
                "SIGNOFF WINDOW query-source != intent-default-object",
                line_no=srow["line_no"],
                value=srow.get("query-source"),
            )
        if srow.get("context-mode") != "generic-snapshot":
            issue(
                "SIGNOFF WINDOW context-mode != generic-snapshot",
                line_no=srow["line_no"],
                value=srow.get("context-mode"),
            )
        epoch = _parse_decimal(srow.get("cache-epoch"))
        if epoch is None:
            issue(
                "SIGNOFF WINDOW cache-epoch missing or unparseable",
                line_no=srow["line_no"],
                value=srow.get("cache-epoch"),
            )
        else:
            epoch_values.append((srow["line_no"], epoch))
        age = _parse_decimal(srow.get("cache-age-ms"))
        age_values.append((srow["line_no"], srow.get("cache-age-ms"), age))
        if age is None or not (0 <= age <= CACHE_AGE_MS_MAX):
            issue(
                f"SIGNOFF WINDOW cache-age-ms outside 0..{CACHE_AGE_MS_MAX}",
                line_no=srow["line_no"],
                value=srow.get("cache-age-ms"),
            )

    if len({value for _, value in epoch_values}) > 1:
        issue(
            "cache-epoch differs within window",
            values=[value for _, value in epoch_values],
        )

    summaries = [
        row for row in group.get("context_summaries", [])
        if row.get("phase") == "context-applied"
    ]
    for trial_block in group.get("complete", []):
        call = trial_block["call"]
        trial_no = call.get("trial")
        matching = [row for row in summaries if row.get("trial") == trial_no]
        for summary in matching:
            if summary.get("outcome") != "ok":
                issue(
                    "context-applied outcome != ok",
                    line_no=summary["line_no"],
                    trial=trial_no,
                    value=summary.get("outcome"),
                )
            written = _parse_decimal(summary.get("ctx-words-written"))
            if written is None or written <= 0:
                issue(
                    "context-applied ctx-words-written must be > 0",
                    line_no=summary["line_no"],
                    trial=trial_no,
                    value=summary.get("ctx-words-written"),
                )
            call_hands = _normalize_hands(call.get("pre-hands-raw"), call.get("pre-hands"))
            summary_hands = _normalize_hands(
                summary.get("pre-hands-form-raw"),
                summary.get("pre-hands-form"),
            )
            if call_hands is None or summary_hands is None or call_hands != summary_hands:
                issue(
                    "context-applied pre-hands-form != call pre-hands",
                    line_no=summary["line_no"],
                    trial=trial_no,
                    call_value=call_hands,
                    summary_value=summary_hands,
                )
    return issues


CONTEXT_REFUSED_PREFIXES = (
    "private-pre-",
    "private-default-",
    "private-intent-",
    "private-shell-",
)


def _is_context_refused_reason(reason: str) -> bool:
    return (
        reason.startswith(CONTEXT_REFUSED_PREFIXES)
        or reason.startswith("sync-bindings-failed")
    )


def _effective_w1_batches(batches: list[dict[str, Any]]) -> list[dict[str, Any]]:
    return [
        b for b in batches
        if len(b.get("segments", [])) >= 2 and b.get("main_base")
    ]


def _build_n0_refs(
    batches: list[dict[str, Any]],
) -> tuple[dict[tuple[int, int, int], tuple[str, int, str]], list[dict[str, Any]]]:
    grouped: dict[tuple[int, int, int], list[dict[str, Any]]] = defaultdict(list)
    for batch in batches:
        if len(batch.get("segments", [])) < 2 or not batch.get("main_base"):
            continue
        grouped[batch["seg_key"]].append(batch)
    refs: dict[tuple[int, int, int], tuple[str, int, str]] = {}
    conflicts: list[dict[str, Any]] = []
    def key_sort(key: tuple[Any, Any, Any]) -> tuple[Any, ...]:
        return tuple((-1, 0) if v is None else (0, v) for v in key)

    for key in sorted(grouped, key=key_sort):
        entries = grouped[key]
        pairs = {(e["main_base"], e["sign"]) for e in entries}
        if len(pairs) > 1:
            conflicts.append({
                "seg_key": key,
                "values": [
                    {
                        "main_base": e["main_base"],
                        "sign": e["sign"],
                        "main_name": e["main_name"],
                        "batch_id": e["batch_id"],
                    }
                    for e in entries
                ],
            })
            continue
        first = entries[0]
        refs[key] = (first["main_base"], first["sign"], first["main_name"])
    return refs, conflicts


def _n0_segment_report(
    extracted: dict[str, Any],
    batches: list[dict[str, Any]],
) -> list[dict[str, Any]]:
    batch_by_segment: dict[int, dict[str, Any]] = {}
    for batch in batches:
        for seg in batch.get("segments", []):
            batch_by_segment[seg["segment"]] = batch
    rows: list[dict[str, Any]] = []
    for seg in extracted["segments"]:
        batch = batch_by_segment.get(seg["segment"])
        rows.append({
            "segment": seg["segment"],
            "seg_key": seg["seg_key"],
            "main_base": seg["main_base"],
            "sign": seg["sign"],
            "batch_id": batch["batch_id"] if batch else None,
            "effective_batch": bool(
                batch
                and len(batch.get("segments", [])) >= 2
                and batch.get("main_base")
            ),
        })
    return rows


def _label_seg_keys_in_observed_order(
    segments: list[dict[str, Any]],
) -> tuple[dict[tuple[Any, Any, Any], str], dict[str, tuple[Any, Any, Any]]]:
    ordered: list[tuple[Any, Any, Any]] = []
    for seg in sorted(
        segments,
        key=lambda s: (s.get("start_line", 0), s.get("segment", 0)),
    ):
        key = _seg_key_tuple(seg.get("seg_key"))
        if key not in ordered:
            ordered.append(key)
    forward: dict[tuple[Any, Any, Any], str] = {}
    reverse: dict[str, tuple[Any, Any, Any]] = {}
    for idx, key in enumerate(ordered, start=1):
        if idx <= 3:
            label = f"EQ-{chr(ord('A') + idx - 1)}"
        else:
            label = f"EQ-X{idx}"
        forward[key] = label
        reverse[label] = key
    return forward, reverse


def _empty_counts(parsed: dict[str, Any]) -> dict[str, int]:
    return {
        "pred": len(parsed["pred"]),
        "signoff": len(parsed["signoff"]),
        "wref": len(parsed["wref"]),
        "W1_segments": 0,
        "W1_batches": 0,
        "effective_W1_batches": 0,
        "prediction_windows": 0,
        "valid_windows": 0,
        "gate_only": 0,
        "env_gate_refused": 0,
        "context_refused": 0,
        "w1_missing_ref": 0,
        "w1_context_mixup": 0,
        "node_name_matches": 0,
    }


def evaluate_session(
    log_path: str,
    ini_path: str,
    expect_mode: str | None = None,
    skse_dir: str | None = None,
) -> dict[str, Any]:
    lines = read_lines(log_path)
    parsed = parse_log(lines)
    cp = parse_ini(ini_path)
    cfg = check_config(parsed, cp, expect_mode)
    effective_mode = cfg["effective_mode"]
    safety_ok, safety_issues, crash_hits = global_safety_from_parsed(
        log_path, parsed, skse_dir
    )
    abs_start, abs_end = _absolute_interval(
        log_path, parsed["start_s"], parsed["end_s"]
    )

    base: dict[str, Any] = {
        "tool": "native_query_v250_verdict.py",
        "schema": "v250-session-verdict-1",
        "contract": "C-3B-GENCTX v1",
        "log": log_path,
        "ini": ini_path,
        "skse_dir": skse_dir if skse_dir is not None else DEFAULT_SKSE_DIR,
        "expect_mode": expect_mode,
        "derived_mode": cfg["derived_mode"],
        "effective_mode": effective_mode,
        "start_s": parsed["start_s"],
        "end_s": parsed["end_s"],
        "absolute_start": abs_start.isoformat() if abs_start else None,
        "absolute_end": abs_end.isoformat() if abs_end else None,
        "identity": parsed["identities"],
        "config_mismatches": cfg["config_mismatches"],
        "global_safety_ok": safety_ok,
        "global_safety_issues": safety_issues,
        "crash_hits": crash_hits,
        "failure_codes": [],
        "failure_subcodes": [],
        "B_N0_refs": {},
        "B_N0_conflicts": [],
        "N0_segments": [],
        "Keys": [],
        "KeyBaseMap": {},
        "KeySignMap": {},
        "key_valid_window_counts": {},
        "node_name_match": False,
        "node_name_match_windows": 0,
        "node_name_match_records": 0,
        "seg_key_labels": {},
        "label_seg_key_map": {},
        "seg_key_label_basis": None,
        "windows": [],
        "W1_segments": [],
        "W1_batches": [],
        "W1_out_of_scope": [],
        "perm_details": [],
        "L1": {
            "pass": False,
            "p2": [],
            "p3": [],
            "p5": [],
            "w1_fails": [],
            "duplicate_epoch": [],
            "after_cleanup_count": len(parsed["after_cleanup"]),
        },
        "l1_ok": False,
        "w1_ok": False,
        "p2": [],
        "p3": [],
        "p5": [],
        "w1_fails": [],
        "counts": _empty_counts(parsed),
    }

    if cfg["config_mismatches"]:
        base["verdict"] = "INVALID-CONFIG"
        base["overall_or_session"] = "INVALID-CONFIG"
        base["exit_code"] = EXIT_BY_SESSION_VERDICT["INVALID-CONFIG"]
        return base

    mode = effective_mode
    assert mode in ("n0", "signoff")

    # ---- (b) L1 invariants -------------------------------------------------
    p2_result = validate_p2(parsed, mode)
    p2 = p2_result["failures"]
    groups = p2_result["groups"]
    pred = parsed["pred"]

    p3: list[dict[str, Any]] = []
    for row in pred:
        if row.get("phase") == "snapshot":
            if not (
                row.get("equal") == "true"
                and row.get("changed") == "none"
                and row.get("oar-active-paths-equal") == "true"
                and row.get("active-node-ids-equal") == "true"
            ):
                p3.append({
                    "check": "P-3 snapshot fields",
                    "line_no": row["line_no"],
                    "equal": row.get("equal"),
                    "changed": row.get("changed"),
                    "oar-active-paths-equal": row.get("oar-active-paths-equal"),
                    "active-node-ids-equal": row.get("active-node-ids-equal"),
                })
        elif row.get("phase") == "call":
            if not (
                row.get("snapshot-equal") == "true"
                and row.get("world-snapshot-equal") == "true"
                and row.get("source-control-ok") == "true"
            ):
                p3.append({
                    "check": "P-3 call snapshot fields",
                    "line_no": row["line_no"],
                    "snapshot-equal": row.get("snapshot-equal"),
                    "world-snapshot-equal": row.get("world-snapshot-equal"),
                    "source-control-ok": row.get("source-control-ok"),
                })
    for ln, outcome, _raw in parsed["after_cleanup"]:
        if outcome != "stable":
            p3.append({
                "check": "P-3 after-cleanup outcome != stable",
                "line_no": ln,
                "outcome": outcome,
            })
    if parsed["circuit_open"]:
        p3.append({
            "check": "P-3 circuit-open present",
            "lines": [ln for ln, _ in parsed["circuit_open"][:50]],
            "count": len(parsed["circuit_open"]),
        })

    p5: list[dict[str, Any]] = []
    if parsed["error_e"]:
        p5.append({
            "check": "P-5 [E] lines",
            "lines": [ln for ln, _ in parsed["error_e"][:20]],
            "count": len(parsed["error_e"]),
        })
    if parsed["exceptions"]:
        p5.append({
            "check": "P-5 exception text",
            "lines": [ln for ln, _ in parsed["exceptions"][:20]],
            "count": len(parsed["exceptions"]),
        })
    if crash_hits:
        p5.append({
            "check": "P-5 .crash in session window",
            "files": crash_hits,
        })

    duplicate_epoch_details: list[dict[str, Any]] = []
    epochs: dict[int, list[dict[str, Any]]] = defaultdict(list)
    duplicate_epoch_groups: set[int] = set()
    for group in groups:
        if not group.get("calls"):
            continue
        srows = group.get("srows", [])
        raw_epoch = (
            srows[0].get("cache-epoch") if srows
            else group["calls"][0].get("cache-epoch")
        )
        epoch = _parse_decimal(raw_epoch)
        if epoch is None:
            continue
        row = {
            "request": group.get("request"),
            "epoch": epoch,
            "line_no": (
                srows[0]["line_no"] if srows
                else group["calls"][0]["line_no"]
            ),
            "_group": group,
        }
        epochs[epoch].append(row)
    for epoch, rows in epochs.items():
        if len(rows) > 1:
            for row in rows:
                duplicate_epoch_groups.add(id(row["_group"]))
            duplicate_epoch_details.append({
                "code": "DUPLICATE-EPOCH-WINDOW",
                "epoch": epoch,
                "occurrences": [
                    {
                        "request": row["request"],
                        "line_no": row["line_no"],
                    }
                    for row in rows
                ],
            })

    # ---- (c) W1 extraction and batches ------------------------------------
    w1_analysis = analyze_w1(parsed)
    extracted = w1_analysis["extracted"]
    batches = w1_analysis["batches"]
    w1_fails = w1_analysis["failures"]
    all_idle_bases = extracted["all_idle_bases"]
    effective_batches = _effective_w1_batches(batches)

    base["W1_segments"] = extracted["segments"]
    base["W1_batches"] = batches
    base["W1_out_of_scope"] = extracted["out_of_scope"]
    base["all_idle_bases"] = sorted(all_idle_bases)
    base["verdict_revision"] = 5
    base["transition_stable_lines"] = [
        r["line_no"] for r in parsed["wref"]
        if r.get("phase") == "idle-stable" and not is_idle_evidence(r)
    ]
    base["w1_no_transition"] = extracted["no_transition"]
    observed_labels, observed_label_map = _label_seg_keys_in_observed_order(
        extracted["segments"]
    )
    base["seg_key_labels"] = observed_labels
    base["label_seg_key_map"] = observed_label_map
    base["seg_key_label_basis"] = "observed-W1-order"

    def base_failure_codes() -> set[str]:
        codes = {f["code"] for f in w1_fails}
        if p2 or p3 or p5:
            codes.add("L1-FAIL")
        if duplicate_epoch_details:
            codes.add("DUPLICATE-EPOCH-WINDOW")
        return codes

    l1_ok = not (p2 or p3 or p5 or duplicate_epoch_details)
    base["L1"] = {
        "pass": l1_ok,
        "p2": p2,
        "p3": p3,
        "p5": p5,
        "w1_fails": w1_fails,
        "duplicate_epoch": duplicate_epoch_details,
        "after_cleanup_count": len(parsed["after_cleanup"]),
    }
    base["l1_ok"] = l1_ok
    base["w1_ok"] = not w1_fails
    base["p2"] = p2
    base["p3"] = p3
    base["p5"] = p5
    base["w1_fails"] = w1_fails
    base["duplicate_epoch"] = duplicate_epoch_details
    base["counts"].update({
        "W1_segments": len(extracted["segments"]),
        "W1_batches": len(batches),
        "effective_W1_batches": len(effective_batches),
        "w1_no_transition": len(extracted["no_transition"]),
        "out_of_scope_segments": len(extracted["out_of_scope"]),
    })

    if mode == "n0":
        n0_refs, n0_conflicts = _build_n0_refs(batches)
        n0_segments = _n0_segment_report(extracted, batches)
        base["B_N0_refs"] = n0_refs
        base["B_N0_conflicts"] = n0_conflicts
        base["N0_segments"] = n0_segments
        failure_codes = base_failure_codes()
        base["failure_codes"] = sorted(failure_codes)
        perm_details = list(w1_fails)
        if p2 or p3 or p5:
            perm_details.append({
                "code": "L1-FAIL",
                "p2_count": len(p2),
                "p3_count": len(p3),
                "p5_count": len(p5),
            })
        perm_details.extend(duplicate_epoch_details)
        base["perm_details"] = perm_details

        distinct_bases = {
            b["main_base"] for b in effective_batches
        }
        requirements = {
            "effective_W1_batches": len(effective_batches),
            "distinct_main_bases": len(distinct_bases),
            "required_batches": 3,
            "required_distinct_bases": 3,
        }
        unmet_reasons: list[str] = []
        if len(effective_batches) < 3:
            unmet_reasons.append(
                f"effective_W1_batches={len(effective_batches)} < 3"
            )
        if len(distinct_bases) < 3:
            unmet_reasons.append(
                f"distinct_main_bases={len(distinct_bases)} < 3"
            )
        requirements["unmet_reasons"] = unmet_reasons
        base["N0_requirements"] = requirements

        if failure_codes:
            base["verdict"] = "FAIL"
        elif len(effective_batches) >= 3 and len(distinct_bases) >= 3:
            base["verdict"] = "N0-PASS"
        else:
            base["verdict"] = "N0-NOT-OBSERVED"
        base["overall_or_session"] = base["verdict"]
        base["exit_code"] = EXIT_BY_SESSION_VERDICT[base["verdict"]]
        return base

    # ---- (d) SIGNOFF group-level and window-level checks ------------------
    perm_details: list[dict[str, Any]] = list(w1_fails)
    if p2 or p3 or p5:
        perm_details.append({
            "code": "L1-FAIL",
            "p2_count": len(p2),
            "p3_count": len(p3),
            "p5_count": len(p5),
        })
    perm_details.extend(duplicate_epoch_details)

    gate_only_count = 0
    env_gate: list[dict[str, Any]] = []
    context_refused: list[dict[str, Any]] = []
    input_issues_by_group: dict[int, list[dict[str, Any]]] = {}
    trial_refusal_groups: set[int] = set()

    for group in groups:
        req = group.get("request")
        if not group.get("calls") and not group.get("refused_rows"):
            if group.get("group_kind") == "gate-only":
                gate_only_count += 1
            continue
        if group.get("calls"):
            issues = check_input_source(group)
            if issues:
                input_issues_by_group[id(group)] = issues
                perm_details.append({
                    "code": "INPUT-SOURCE-VIOLATION",
                    "request": req,
                    "line_no": group["calls"][0]["line_no"],
                    "issues": issues,
                })
        for refused in group.get("refused_rows", []):
            reason = refused.get("reason") or ""
            if refused.get("trial") is not None:
                trial_refusal_groups.add(id(group))
                if reason != "circuit-open":
                    item = {
                        "request": req,
                        "line_no": refused["line_no"],
                        "reason": reason,
                        "trial": refused.get("trial"),
                    }
                    context_refused.append(item)
                    perm_details.append({
                        "code": "CONTEXT-REFUSED",
                        **item,
                    })
            elif not group.get("calls"):
                if _is_context_refused_reason(reason):
                    item = {
                        "request": req,
                        "line_no": refused["line_no"],
                        "reason": reason,
                    }
                    context_refused.append(item)
                    perm_details.append({
                        "code": "CONTEXT-REFUSED",
                        **item,
                    })
                else:
                    env_gate.append({
                        "request": req,
                        "line_no": refused["line_no"],
                        "reason": reason,
                    })
        if group.get("group_kind") == "gate-only":
            gate_only_count += 1

    # Definition of prediction windows P_j.
    windows: list[dict[str, Any]] = []
    for group in groups:
        if not group.get("calls"):
            continue
        if group.get("scans"):
            query_source = group["scans"][0].get("query-source")
        else:
            query_source = None
            for row in group["calls"] + group["srows"]:
                if row.get("query-source") is not None:
                    query_source = row.get("query-source")
                    break
        is_prediction = query_source == "intent-default-object"
        line_p = min(r["line_no"] for r in group["calls"])
        wb_ref: dict[str, Any] | None = None
        if is_prediction:
            eligible = [
                b for b in batches
                if b["end_line"] < line_p
            ]
            if eligible:
                wb_ref = max(eligible, key=lambda b: (b["end_line"], b["start_line"], b["batch_id"]))
        windows.append({
            "group": group,
            "request": group.get("request"),
            "line_P": line_p,
            "query_source": query_source,
            "is_prediction_window": is_prediction,
            "wb_ref": wb_ref,
            "w1_missing_ref": is_prediction and wb_ref is None,
            "context_mixup": False,
            "valid": False,
            "details": {},
        })
    windows.sort(key=lambda w: w["line_P"])
    prediction_windows = [w for w in windows if w["is_prediction_window"]]
    for window in windows:
        window["P_index"] = None
    for idx, window in enumerate(prediction_windows, start=1):
        window["P_index"] = idx

    # W1-CONTEXT-MIXUP by reference batch and observed pre-hands values.
    by_ref_batch: dict[int, list[dict[str, Any]]] = defaultdict(list)
    for window in prediction_windows:
        wb = window.get("wb_ref")
        if wb is None:
            continue
        by_ref_batch[wb["batch_id"]].append(window)
    for batch_id, batch_windows in by_ref_batch.items():
        hands_values: set[Any] = set()
        for window in batch_windows:
            for call in window["group"].get("calls", []):
                value = _normalize_hands(call.get("pre-hands-raw"), call.get("pre-hands"))
                if value is not None:
                    hands_values.add(value)
        if len(hands_values) > 1:
            for window in batch_windows:
                window["context_mixup"] = True

    # Per-window trial-identity and PRED-W1 checks.
    trial_divergent_count = 0
    window_mismatch_count = 0
    valid_windows_total = 0
    valid_by_batch: dict[int, list[dict[str, Any]]] = defaultdict(list)
    valid_by_seg_key: dict[tuple[int, int, int], list[dict[str, Any]]] = defaultdict(list)
    node_match_records_total = 0
    node_match_windows_total = 0
    failure_subcodes: set[str] = set()

    for window in windows:
        group = window["group"]
        wb = window.get("wb_ref")
        input_issues = input_issues_by_group.get(id(group), [])
        has_input_violation = bool(input_issues)
        has_trial_refusal = id(group) in trial_refusal_groups
        has_duplicate_epoch = id(group) in duplicate_epoch_groups
        complete = group.get("complete", [])
        complete_three = (
            len(complete) == 3
            and group.get("tail_refused") is None
            and all(c["call"].get("trials") == 3 for c in complete)
        )
        group_p2_ok = not group.get("p2_issues")

        node_counts: list[int] = []
        if wb is not None and wb.get("main_name"):
            node_counts = [
                sum(
                    1 for rr in trial["records"]
                    if (rr.get("name") or "") == wb.get("main_name")
                )
                for trial in complete
            ]
        node_match = any(c > 0 for c in node_counts)

        trial_same: bool | None = None
        trial_results: list[dict[str, Any]] = []
        pred_ok: bool | None = None
        subcodes: list[str] = []
        ref_preconditions_ok = False

        if complete_three and not has_input_violation and not has_trial_refusal:
            trial_same = trials_identical(complete)
            if not trial_same:
                trial_divergent_count += 1
                perm_details.append({
                    "code": "TRIAL-DIVERGENT",
                    "request": window["request"],
                    "line_no": complete[0]["call"]["line_no"],
                    "trial_signatures": [
                        {
                            "trial": c["call"].get("trial"),
                            "count": c["call"].get("count"),
                            "returned": c["call"].get("returned"),
                            "records": len(c["records"]),
                        }
                        for c in complete
                    ],
                })
            else:
                ref_preconditions_ok = bool(
                    not window["w1_missing_ref"]
                    and wb is not None
                    and len(wb.get("segments", [])) >= 2
                    and wb.get("main_base")
                    and not window["context_mixup"]
                )
                if ref_preconditions_ok and wb is not None:
                    other_context_bases: set[str] = set()
                    for batch in batches:
                        if (
                            batch.get("seg_key") == wb.get("seg_key")
                            or not batch.get("main_base")
                        ):
                            continue
                        nb = norm_base(batch["main_base"])
                        if nb == norm_base(wb["main_base"]):
                            continue
                        if not _is_idle_record(nb, all_idle_bases):
                            other_context_bases.add(nb)
                    for idx, trial in enumerate(complete, start=1):
                        trial_results.append(
                            evaluate_pred_trial(
                                trial,
                                wb,
                                all_idle_bases,
                                other_context_bases,
                                idx,
                            )
                        )
                    subcodes = sorted({
                        code
                        for result in trial_results
                        for code in result.get("subcodes", [])
                    })
                    pred_ok = all(result["pass"] for result in trial_results)
                    if not pred_ok:
                        window_mismatch_count += 1
                        for code in subcodes:
                            failure_subcodes.add(code)
                        perm_details.append({
                            "code": "WINDOW-MISMATCH",
                            "request": window["request"],
                            "line_no": complete[0]["call"]["line_no"],
                            "subcodes": subcodes,
                            "wb_seg_key": wb.get("seg_key"),
                            "wb_main_base": wb.get("main_base"),
                            "wb_sign": wb.get("sign"),
                            "trials": trial_results,
                        })

        window_valid = bool(
            complete_three
            and not has_input_violation
            and not has_trial_refusal
            and not has_duplicate_epoch
            and group_p2_ok
            and trial_same is True
            and ref_preconditions_ok
            and pred_ok is True
        )
        window["valid"] = window_valid
        if window_valid and wb is not None:
            valid_windows_total += 1
            valid_by_batch[wb["batch_id"]].append(window)
            valid_by_seg_key[wb["seg_key"]].append(window)
        if node_match:
            node_match_windows_total += 1
            node_match_records_total += sum(node_counts)

        window["details"] = {
            "P_index": window.get("P_index"),
            "request": window["request"],
            "line_P": window["line_P"],
            "query_source": window["query_source"],
            "is_prediction_window": window["is_prediction_window"],
            "wb_batch_id": wb.get("batch_id") if wb else None,
            "wb_seg_key": wb.get("seg_key") if wb else None,
            "wb_main_base": wb.get("main_base") if wb else None,
            "wb_sign": wb.get("sign") if wb else None,
            "wb_segment_count": len(wb.get("segments", [])) if wb else 0,
            "w1_missing_ref": window["w1_missing_ref"],
            "w1_context_mixup": window["context_mixup"],
            "input_source_violation": has_input_violation,
            "context_refused": has_trial_refusal,
            "duplicate_epoch": has_duplicate_epoch,
            "complete_trials": len(complete),
            "trial_identical": trial_same,
            "pred_w1_ok": pred_ok,
            "subcodes": subcodes,
            "node_name_match": node_match,
            "node_name_match_counts": node_counts,
            "valid_window": window_valid,
            "trial_results": trial_results,
        }

    # Keys(session): a seg_key qualifies only when one WB_ref batch itself has
    # at least two valid windows (§5.2(d) 第 5 条).
    keys: list[tuple[int, int, int]] = []
    key_base_map: dict[tuple[int, int, int], str] = {}
    key_sign_map: dict[tuple[int, int, int], int] = {}
    key_conflicts: list[dict[str, Any]] = []
    def key_sort(key: tuple[Any, Any, Any]) -> tuple[Any, ...]:
        return tuple((-1, 0) if v is None else (0, v) for v in key)

    qualifying_batches_by_key: dict[tuple[Any, Any, Any], list[dict[str, Any]]] = defaultdict(list)
    for batch in sorted(batches, key=lambda b: (b["start_line"], b["batch_id"])):
        if len(valid_by_batch.get(batch["batch_id"], [])) >= 2:
            qualifying_batches_by_key[_seg_key_tuple(batch["seg_key"])].append(batch)

    for key in sorted(qualifying_batches_by_key, key=key_sort):
        valid_list = valid_by_seg_key.get(key, [])
        keys.append(key)
        pairs = []
        for window in valid_list:
            wb = window["wb_ref"]
            pairs.append((wb["main_base"], wb["sign"]))
        distinct_pairs = sorted(set(pairs))
        if len(distinct_pairs) > 1:
            key_conflicts.append({
                "seg_key": key,
                "values": [
                    {"main_base": pair[0], "sign": pair[1]}
                    for pair in distinct_pairs
                ],
            })
        first_batch = qualifying_batches_by_key[key][0]
        key_base_map[key] = first_batch["main_base"]
        key_sign_map[key] = first_batch["sign"]

    failure_codes = base_failure_codes() | {
        item["code"] for item in perm_details
    }
    base["windows"] = [w["details"] for w in windows]
    base["prediction_windows"] = [w["details"] for w in prediction_windows]
    base["Keys"] = keys
    base["KeyBaseMap"] = key_base_map
    base["KeySignMap"] = key_sign_map
    base["key_conflicts"] = key_conflicts
    base["keys_basis"] = "per-WB_valid_windows>=2"
    base["key_valid_window_counts"] = {
        key: len(values) for key, values in sorted(valid_by_seg_key.items())
    }
    base["batch_valid_window_counts"] = {
        batch_id: len(values) for batch_id, values in sorted(valid_by_batch.items())
    }
    base["node_name_match"] = node_match_windows_total > 0
    base["node_name_match_windows"] = node_match_windows_total
    base["node_name_match_records"] = node_match_records_total
    base["perm_details"] = perm_details
    base["failure_codes"] = sorted(failure_codes)
    base["failure_subcodes"] = sorted(failure_subcodes)
    base["counts"].update({
        "prediction_windows": len(prediction_windows),
        "valid_windows": valid_windows_total,
        "gate_only": gate_only_count,
        "env_gate_refused": len(env_gate),
        "context_refused": len(context_refused),
        "w1_missing_ref": sum(
            1 for w in prediction_windows if w["w1_missing_ref"]
        ),
        "w1_context_mixup": sum(
            1 for w in prediction_windows if w["context_mixup"]
        ),
        "node_name_matches": node_match_windows_total,
        "window_mismatches": window_mismatch_count,
        "trial_divergent": trial_divergent_count,
        "keys": len(keys),
    })
    base["windows_summary"] = {
        "valid": valid_windows_total,
        "prediction": len(prediction_windows),
        "context_refused": context_refused,
        "env_gate_refused": env_gate,
        "gate_only": gate_only_count,
        "w1_missing_ref": sum(
            1 for w in prediction_windows if w["w1_missing_ref"]
        ),
        "w1_context_mixup": sum(
            1 for w in prediction_windows if w["context_mixup"]
        ),
    }

    if failure_codes:
        base["verdict"] = "FAIL"
    elif len(keys) >= 3:
        base["verdict"] = "SESSION-PASS"
    else:
        base["verdict"] = "SESSION-NOT-OBSERVED"
    base["overall_or_session"] = base["verdict"]
    base["exit_code"] = EXIT_BY_SESSION_VERDICT[base["verdict"]]
    return base


def _seg_key_tuple(value: Any) -> tuple[Any, Any, Any]:
    if isinstance(value, (tuple, list)) and len(value) == 3:
        return (value[0], value[1], value[2])
    return (value, None, None)


def _seg_key_sortable(key: tuple[Any, Any, Any]) -> tuple[Any, ...]:
    return tuple((-1, 0) if v is None else (0, v) for v in key)


def _mtime_sort_key(path: Path) -> tuple[float, str]:
    try:
        mt = path.stat().st_mtime
    except OSError:
        mt = 0.0
    return (mt, path.name)


def _entry_interval(entry: dict[str, Any]):
    return _absolute_interval(
        entry["log_path"], entry.get("start_s"), entry.get("end_s")
    )


def _intervals_overlap(a, b) -> bool:
    if a[0] is None or a[1] is None or b[0] is None or b[1] is None:
        return False
    return max(a[0], b[0]) < min(a[1], b[1])


def evaluate_archive(
    archive_dir: str,
    skse_dir: str | None = None,
    allow_missing_holdout: bool = False,
) -> dict[str, Any]:
    ad = Path(archive_dir)
    top_logs = sorted(
        [
            p for p in ad.glob("run*.log")
            if p.is_file() and "holdout" not in p.name.lower()
        ],
        key=_mtime_sort_key,
    )
    holdout_dir = ad / "holdout"
    holdout_logs = (
        sorted(
            [p for p in holdout_dir.glob("run*.log") if p.is_file()],
            key=_mtime_sort_key,
        )
        if holdout_dir.is_dir()
        else []
    )

    permanent_failures: list[dict[str, Any]] = []
    invalid_configs: list[dict[str, Any]] = []
    entries: list[dict[str, Any]] = []
    evaluated_results: dict[str, dict[str, Any]] = {}
    pass_entries: list[dict[str, Any]] = []
    duplicate_dirty_paths: set[str] = set()

    def add_invalid_entry(
        log_path: Path,
        role: str,
        ini_path: Path,
        mtime: float,
        reason: str,
    ) -> dict[str, Any]:
        parsed = parse_log(read_lines(str(log_path)))
        safe, issues, _crash_hits = global_safety_from_parsed(
            str(log_path), parsed, skse_dir
        )
        entry = {
            "role": role,
            "log": log_path.name,
            "log_path": str(log_path),
            "ini": ini_path.name if ini_path.is_file() else None,
            "mtime": mtime,
            "skse_dir": skse_dir if skse_dir is not None else DEFAULT_SKSE_DIR,
            "expect_mode": "signoff" if role == "holdout" else None,
            "verdict": "INVALID-CONFIG",
            "invalid_reason": reason,
            "failure_codes": [],
            "start_s": parsed["start_s"],
            "end_s": parsed["end_s"],
            "global_safety_ok": safe,
            "global_safety_issues": issues,
            "Keys": [],
            "KeyBaseMap": {},
            "KeySignMap": {},
            "B_N0_refs": {},
            "counts": _empty_counts(parsed),
        }
        invalid_configs.append(entry)
        entries.append(entry)
        if not safe:
            permanent_failures.append({
                "code": "INVALID-CONFIG-SAFETY",
                "file": str(log_path),
                "file_name": log_path.name,
                "role": role,
                "reason": reason,
                "global_safety_issues": issues,
            })
        return entry

    def evaluate_one(log_path: Path, role: str) -> None:
        ini_path = log_path.with_suffix(".ini")
        try:
            mtime = log_path.stat().st_mtime
        except OSError:
            mtime = 0.0
        if not ini_path.is_file():
            add_invalid_entry(
                log_path, role, ini_path, mtime, "missing paired ini"
            )
            return
        forced_mode = "signoff" if role == "holdout" else None
        res = evaluate_session(
            str(log_path),
            str(ini_path),
            expect_mode=forced_mode,
            skse_dir=skse_dir,
        )
        evaluated_results[str(log_path)] = res
        entry = {
            "role": role,
            "log": log_path.name,
            "log_path": str(log_path),
            "ini": ini_path.name,
            "mtime": mtime,
            "skse_dir": skse_dir if skse_dir is not None else DEFAULT_SKSE_DIR,
            "expect_mode": res.get("effective_mode") or res.get("expect_mode"),
            "verdict": res["verdict"],
            "failure_codes": res.get("failure_codes", []),
            "failure_subcodes": res.get("failure_subcodes", []),
            "start_s": res.get("start_s"),
            "end_s": res.get("end_s"),
            "absolute_start": res.get("absolute_start"),
            "absolute_end": res.get("absolute_end"),
            "global_safety_ok": res.get("global_safety_ok"),
            "global_safety_issues": res.get("global_safety_issues", []),
            "Keys": res.get("Keys", []),
            "KeyBaseMap": res.get("KeyBaseMap", {}),
            "KeySignMap": res.get("KeySignMap", {}),
            "B_N0_refs": res.get("B_N0_refs", {}),
            "B_N0_conflicts": res.get("B_N0_conflicts", []),
            "counts": res.get("counts", {}),
            "config_mismatches": res.get("config_mismatches", []),
        }
        entries.append(entry)
        if res["verdict"] == "INVALID-CONFIG":
            invalid_configs.append(entry)
            if not res.get("global_safety_ok"):
                permanent_failures.append({
                    "code": "INVALID-CONFIG-SAFETY",
                    "file": str(log_path),
                    "file_name": log_path.name,
                    "role": role,
                    "global_safety_issues": res.get("global_safety_issues", []),
                })
        elif res["verdict"] == "FAIL":
            if role == "holdout":
                permanent_failures.append({
                    "code": "HELD-OUT-FAIL",
                    "file": str(log_path),
                    "file_name": log_path.name,
                    "session_failure_codes": res.get("failure_codes", []),
                    "session_failure_subcodes": res.get("failure_subcodes", []),
                    "perm_details": res.get("perm_details", []),
                    "p2": res.get("p2", []),
                    "p3": res.get("p3", []),
                    "p5": res.get("p5", []),
                    "w1_fails": res.get("w1_fails", []),
                })
            else:
                permanent_failures.append({
                    "code": "SESSION-FAIL",
                    "file": str(log_path),
                    "file_name": log_path.name,
                    "session_failure_codes": res.get("failure_codes", []),
                    "session_failure_subcodes": res.get("failure_subcodes", []),
                    "perm_details": res.get("perm_details", []),
                    "p2": res.get("p2", []),
                    "p3": res.get("p3", []),
                    "p5": res.get("p5", []),
                    "w1_fails": res.get("w1_fails", []),
                })
        else:
            if res["verdict"] in ("N0-PASS", "SESSION-PASS"):
                pass_entries.append(entry)

    for log_path in top_logs:
        evaluate_one(log_path, "formal")
    for log_path in holdout_logs:
        evaluate_one(log_path, "holdout")

    # ---- Step 2: duplicate logs and overlapping PASS intervals ------------
    all_log_paths = top_logs + holdout_logs
    sha_groups: dict[str, list[Path]] = defaultdict(list)
    for path in all_log_paths:
        digest = sha256_file(str(path))
        if digest is not None:
            sha_groups[digest].append(path)
    for digest, paths in sorted(sha_groups.items()):
        if len(paths) > 1:
            for path in paths:
                duplicate_dirty_paths.add(str(path))
            permanent_failures.append({
                "code": "DUPLICATE-SESSION-LOG",
                "kind": "sha256-identical",
                "sha256": digest,
                "files": [str(p) for p in paths],
                "file_names": [p.name for p in paths],
            })

    for a_idx in range(len(pass_entries)):
        for b_idx in range(a_idx + 1, len(pass_entries)):
            a = pass_entries[a_idx]
            b = pass_entries[b_idx]
            ia = _entry_interval(a)
            ib = _entry_interval(b)
            if _intervals_overlap(ia, ib):
                duplicate_dirty_paths.add(a["log_path"])
                duplicate_dirty_paths.add(b["log_path"])
                permanent_failures.append({
                    "code": "DUPLICATE-SESSION-LOG",
                    "kind": "pass-interval-overlap",
                    "files": [a["log_path"], b["log_path"]],
                    "file_names": [a["log"], b["log"]],
                    "a_interval": [ia[0].isoformat(), ia[1].isoformat()],
                    "b_interval": [ib[0].isoformat(), ib[1].isoformat()],
                })

    # ---- Step 3: cross-process N0 / SIGNOFF consistency -------------------
    top_n0_passes = [
        e for e in entries
        if e.get("role") == "formal" and e.get("verdict") == "N0-PASS"
    ]
    formal_sign_passes = [
        e for e in entries
        if e.get("role") == "formal" and e.get("verdict") == "SESSION-PASS"
    ]
    holdout_sign_passes = [
        e for e in entries
        if e.get("role") == "holdout" and e.get("verdict") == "SESSION-PASS"
    ]

    n0_observations: dict[tuple[Any, Any, Any], list[dict[str, Any]]] = defaultdict(list)
    for entry in top_n0_passes:
        for key, value in entry.get("B_N0_refs", {}).items():
            base, sign, main_name = value
            n0_observations[_seg_key_tuple(key)].append({
                "file": entry["log_path"],
                "file_name": entry["log"],
                "main_base": base,
                "sign": sign,
                "main_name": main_name,
            })

    n0_merged: dict[tuple[Any, Any, Any], tuple[str, int, str]] = {}
    n0_conflict_keys: set[tuple[Any, Any, Any]] = set()
    for key, observations in n0_observations.items():
        pairs = {(o["main_base"], o["sign"]) for o in observations}
        if len(pairs) > 1:
            n0_conflict_keys.add(key)
            permanent_failures.append({
                "code": "N0-PROCESS-HETEROGENEOUS",
                "seg_key": key,
                "observations": observations,
            })
            continue
        first = observations[0]
        n0_merged[key] = (
            first["main_base"],
            first["sign"],
            first["main_name"],
        )
    n0_seg_keys = set(n0_merged)
    n0_process_pass = bool(
        top_n0_passes
        and len(n0_seg_keys) >= 3
        and not n0_conflict_keys
    )

    formal_sign_observations: dict[tuple[Any, Any, Any], list[dict[str, Any]]] = defaultdict(list)
    for entry in formal_sign_passes:
        res = evaluated_results[entry["log_path"]]
        for key in res.get("Keys", []):
            kt = _seg_key_tuple(key)
            formal_sign_observations[kt].append({
                "file": entry["log_path"],
                "file_name": entry["log"],
                "main_base": res["KeyBaseMap"].get(key),
                "sign": res["KeySignMap"].get(key),
            })
    for key, observations in formal_sign_observations.items():
        pairs = {(o["main_base"], o["sign"]) for o in observations}
        if len(pairs) > 1:
            permanent_failures.append({
                "code": "SIGNOFF-W1-PROCESS-HETEROGENEOUS",
                "seg_key": key,
                "observations": observations,
            })

    formal_key_map: dict[tuple[Any, Any, Any], tuple[Any, Any]] = {}
    for key, observations in formal_sign_observations.items():
        pairs = {(o["main_base"], o["sign"]) for o in observations}
        if len(pairs) == 1:
            formal_key_map[key] = next(iter(pairs))

    n0_signoff_mismatches: list[dict[str, Any]] = []
    all_sign_passes = formal_sign_passes + holdout_sign_passes
    for entry in all_sign_passes:
        res = evaluated_results[entry["log_path"]]
        for key in res.get("Keys", []):
            kt = _seg_key_tuple(key)
            observed = (
                res["KeyBaseMap"].get(key),
                res["KeySignMap"].get(key),
            )
            if kt in n0_merged and observed != (n0_merged[kt][0], n0_merged[kt][1]):
                mismatch = {
                    "file": entry["log_path"],
                    "file_name": entry["log"],
                    "seg_key": kt,
                    "n0_value": {
                        "main_base": n0_merged[kt][0],
                        "sign": n0_merged[kt][1],
                    },
                    "session_value": {
                        "main_base": observed[0],
                        "sign": observed[1],
                    },
                }
                n0_signoff_mismatches.append(mismatch)
            if (
                entry.get("role") == "holdout"
                and kt in formal_key_map
                and observed != formal_key_map[kt]
            ):
                mismatch = {
                    "file": entry["log_path"],
                    "file_name": entry["log"],
                    "seg_key": kt,
                    "formal_value": {
                        "main_base": formal_key_map[kt][0],
                        "sign": formal_key_map[kt][1],
                    },
                    "holdout_value": {
                        "main_base": observed[0],
                        "sign": observed[1],
                    },
                }
                n0_signoff_mismatches.append(mismatch)
    for mismatch in n0_signoff_mismatches:
        permanent_failures.append({
            "code": "N0-SIGNOFF-W1-MISMATCH",
            **mismatch,
        })

    # ---- Step 4: K3 candidates --------------------------------------------
    formal_file_counts: Counter[tuple[Any, Any, Any]] = Counter()
    for entry in formal_sign_passes:
        res = evaluated_results[entry["log_path"]]
        for key in sorted(
            {_seg_key_tuple(k) for k in res.get("Keys", [])},
            key=_seg_key_sortable,
        ):
            formal_file_counts[key] += 1

    k3_candidates: list[tuple[tuple[Any, Any, Any], ...]] = []
    if top_n0_passes and n0_process_pass:
        n0_keys_sorted = sorted(n0_seg_keys, key=_seg_key_sortable)
        for combo in itertools.combinations(n0_keys_sorted, 3):
            if any(formal_file_counts.get(key, 0) < 3 for key in combo):
                continue
            bases = {norm_base(n0_merged[key][0]) for key in combo}
            if len(bases) < 2:
                continue
            k3_candidates.append(combo)
    k3_candidates.sort(key=lambda combo: tuple(_seg_key_sortable(k) for k in combo))

    # ---- Step 5: holdout matching and selection ---------------------------
    eligible_holdout_passes = [
        entry for entry in holdout_sign_passes
        if entry["log_path"] not in duplicate_dirty_paths
    ]
    selected_k3: tuple[tuple[Any, Any, Any], ...] | None = None
    selected_holdout: dict[str, Any] | None = None
    matched_holdout_keys: list[tuple[Any, Any, Any]] = []

    achieving: list[tuple[tuple[tuple[Any, Any, Any], ...], dict[str, Any], list[tuple[Any, Any, Any]]]] = []
    for combo in k3_candidates:
        combo_set = set(combo)
        for entry in eligible_holdout_passes:
            res = evaluated_results[entry["log_path"]]
            extra = sorted(
                {_seg_key_tuple(k) for k in res.get("Keys", [])} - combo_set,
                key=_seg_key_sortable,
            )
            if extra:
                achieving.append((combo, entry, extra))
                break
    if achieving:
        achieving.sort(
            key=lambda item: (
                tuple(_seg_key_sortable(k) for k in item[0]),
                item[1]["mtime"],
                item[1]["log"],
            )
        )
        selected_k3, selected_holdout, matched_holdout_keys = achieving[0]
    elif k3_candidates:
        selected_k3 = k3_candidates[0]

    raw_holdout_hit = selected_holdout is not None
    generic_core_pass = bool(k3_candidates) and not permanent_failures
    holdout_pass = bool(
        raw_holdout_hit
        and generic_core_pass
        and not any(
            pf.get("code") in ("HELD-OUT-FAIL", "INVALID-CONFIG-SAFETY")
            for pf in permanent_failures
        )
    )

    # ---- Step 6: overall verdict ------------------------------------------
    if permanent_failures:
        overall = "FAIL"
    elif generic_core_pass and holdout_pass:
        overall = "PASS (GENERIC-CONTEXT v1, C-3B-GENCTX v1)"
    elif generic_core_pass and not holdout_pass:
        if allow_missing_holdout:
            overall = "PASS (GENERIC-CONTEXT CORE, C-3B-GENCTX v1)"
        else:
            overall = "NOT-OBSERVED (holdout not run)"
    else:
        overall = "NOT-OBSERVED (incomplete runs)"

    if overall == "FAIL":
        exit_code = 1
    elif overall.startswith("PASS"):
        exit_code = 0
    else:
        exit_code = 2

    # Mechanically derived seg_key <-> human label table (no graph-code constants).
    formal_segment_sets: list[list[dict[str, Any]]] = []
    for entry in entries:
        if entry.get("role") != "formal":
            continue
        res = evaluated_results.get(entry["log_path"])
        if res:
            formal_segment_sets.append(res.get("W1_segments", []))
    formal_segments: list[dict[str, Any]] = []
    for segment_set in formal_segment_sets:
        keys_in_set = {
            _seg_key_tuple(seg.get("seg_key"))
            for seg in segment_set
        }
        if len(keys_in_set) >= 3:
            formal_segments = list(segment_set)
            for other_set in formal_segment_sets:
                formal_segments.extend(other_set)
            break
    if not formal_segments:
        for segment_set in formal_segment_sets:
            formal_segments.extend(segment_set)
    label_forward, label_reverse = _label_seg_keys_in_observed_order(formal_segments)
    selected_set = (
        set(selected_k3)
        if selected_k3 is not None
        else set(label_forward.keys())
    )
    holdout_extra_order: list[tuple[Any, Any, Any]] = []
    for entry in entries:
        if entry.get("role") != "holdout" or entry.get("verdict") != "SESSION-PASS":
            continue
        res = evaluated_results.get(entry["log_path"])
        if not res:
            continue
        ordered_segments = sorted(
            res.get("W1_segments", []),
            key=lambda s: (s.get("start_line", 0), s.get("segment", 0)),
        )
        for seg in ordered_segments:
            key = _seg_key_tuple(seg.get("seg_key"))
            if key not in selected_set and key not in holdout_extra_order:
                holdout_extra_order.append(key)
    for idx, key in enumerate(holdout_extra_order, start=1):
        label = "EQ-HOLD" if idx == 1 else f"EQ-HOLD-{idx}"
        old_label = label_forward.get(key)
        if old_label is not None:
            label_reverse.pop(old_label, None)
        label_forward[key] = label
        label_reverse[label] = key

    # Missing / diagnostic projection.
    reported_key_counts = set(n0_seg_keys) | set(formal_file_counts)
    formal_key_counts_list = [
        {
            "seg_key": key,
            "formal_SESSION_PASS_files": formal_file_counts.get(key, 0),
        }
        for key in sorted(reported_key_counts, key=_seg_key_sortable)
    ]
    all_formal_keys = set(formal_file_counts)
    overlap_keys = sorted(n0_seg_keys & all_formal_keys, key=_seg_key_sortable)
    n0_base_values = sorted({norm_base(v[0]) for v in n0_merged.values()})
    missing = {
        "N0_PASS_sessions": len(top_n0_passes),
        "N0_PASS_missing": not bool(top_n0_passes),
        "N0_SegKeys_count": len(n0_seg_keys),
        "N0_SegKeys_lt3": len(n0_seg_keys) < 3,
        "N0_SegKeys": sorted(n0_seg_keys, key=_seg_key_sortable),
        "N0_main_base_distinct_count": len(n0_base_values),
        "N0_main_base_distinct_lt2": len(n0_base_values) < 2,
        "formal_SESSION_PASS_sessions": len(formal_sign_passes),
        "formal_key_SESSION_PASS_file_counts": formal_key_counts_list,
        "N0_keys_with_lt3_formal_pass_files": [
            key for key in sorted(n0_seg_keys, key=_seg_key_sortable)
            if formal_file_counts.get(key, 0) < 3
        ],
        "N0_formal_key_overlap": overlap_keys,
        "K3_candidates_count": len(k3_candidates),
        "holdout_SESSION_PASS_sessions": len(holdout_sign_passes),
        "holdout_eligible_PASS_sessions": len(eligible_holdout_passes),
        "holdout_extra_keys": matched_holdout_keys,
        "non_pass_sessions": [
            {
                "file": e["log_path"],
                "role": e.get("role"),
                "verdict": e.get("verdict"),
                "failure_codes": e.get("failure_codes", []),
                "invalid_reason": e.get("invalid_reason"),
            }
            for e in entries
            if e.get("verdict") not in ("N0-PASS", "SESSION-PASS")
        ],
    }

    return {
        "tool": "native_query_v250_verdict.py",
        "schema": "v250-archive-verdict-1",
        "contract": "C-3B-GENCTX v1",
        "archive_dir": str(ad),
        "skse_dir": skse_dir if skse_dir is not None else DEFAULT_SKSE_DIR,
        "allow_missing_holdout": allow_missing_holdout,
        "verdict": overall,
        "overall": overall,
        "exit_code": exit_code,
        "generic_core_pass": generic_core_pass,
        "holdout_pass": holdout_pass,
        "n0_process_pass": n0_process_pass,
        "N0_SegKeys": sorted(n0_seg_keys, key=_seg_key_sortable),
        "N0_merged_refs": n0_merged,
        "N0_conflict_keys": sorted(n0_conflict_keys, key=_seg_key_sortable),
        "K3_candidates": k3_candidates,
        "selected_K3": selected_k3,
        "selected_holdout": (
            {
                "file": selected_holdout["log_path"],
                "file_name": selected_holdout["log"],
                "extra_keys": matched_holdout_keys,
            }
            if selected_holdout
            else None
        ),
        "matched_holdout_keys": matched_holdout_keys,
        "seg_key_labels": label_forward,
        "label_seg_key_map": label_reverse,
        "seg_key_label_basis": "formal-W1-order-plus-holdout-extra",
        "permanent_failures": permanent_failures,
        "invalid_configs": invalid_configs,
        "sessions": entries,
        "holdout_sessions": [
            e for e in entries if e.get("role") == "holdout"
        ],
        "duplicate_dirty_logs": sorted(duplicate_dirty_paths),
        "missing": missing,
        "formal_key_file_counts": formal_file_counts,
    }


# ---------------------------------------------------------------------------
# Self-test fixtures and cases
# ---------------------------------------------------------------------------


def _fmt_ts(total_ms: int) -> str:
    total_ms %= 86400000
    hh, rem = divmod(total_ms, 3600000)
    mm, rem = divmod(rem, 60000)
    ss, ms = divmod(rem, 1000)
    return f"[{hh:02d}:{mm:02d}:{ss:02d}.{ms:03d}] [1234] [I] "


def _kind_map() -> dict[str, str]:
    return {
        "a": "1hm",
        "b": "s" + "taff",
        "c": "c" + "ross" + "bow",
        "d": "b" + "ow",
        "m": "m" + "ystery",
        "n": "u" + "nknown",
    }


def _action_base(kind: str) -> str:
    return "animations\\" + kind + "_" + "unequip" + ".hkx"


def _aux_base(role: str) -> str:
    return "animations\\" + role + ".hkx"


def _class_specs(names: Iterable[str] = ("a", "b", "c")) -> list[dict[str, Any]]:
    kinds = _kind_map()
    table = {
        "a": {
            "key": (101, 201, 101),
            "l_eq": 9,
            "kind": kinds["a"],
            "speed": 1.0,
            "weight": "3f800000",
            "base_index": 75,
            "pre_r": 0x560C2A4C,
            "pre_l": 0x00043324,
        },
        "b": {
            "key": (102, 202, 102),
            "l_eq": 9,
            "kind": kinds["b"],
            "speed": 1.0,
            "weight": "3f800000",
            "base_index": 76,
            "pre_r": 0x10000001,
            "pre_l": 0x00043324,
        },
        "c": {
            "key": (103, 103, 103),
            "l_eq": 103,
            "kind": kinds["c"],
            "speed": -1.0,
            "weight": "bf800000",
            "base_index": 77,
            "pre_r": 0x10000002,
            "pre_l": 0x10000002,
        },
        "d": {
            "key": (104, 104, 104),
            "l_eq": 104,
            "kind": kinds["d"],
            "speed": 1.0,
            "weight": "3f800000",
            "base_index": 78,
            "pre_r": 0x10000003,
            "pre_l": 0x10000003,
        },
    }
    specs: list[dict[str, Any]] = []
    for name in names:
        base = table[name]
        specs.append({
            **base,
            "name": "Motion" + name.upper(),
            "base": _action_base(base["kind"]),
        })
    return specs


def _synth_session(
    mode: str,
    base_ms: int,
    specs: list[dict[str, Any]],
    *,
    tag: str = "selftest",
) -> list[str]:
    lines: list[str] = []
    clock = base_ms

    def add(message: str, dt: int = 2) -> None:
        nonlocal clock
        lines.append(_fmt_ts(clock) + message)
        clock += dt

    probe = "true" if mode == "signoff" else "false"
    trials = 3 if mode == "signoff" else 1
    add("CharacterPanel v1-2-1-0")
    add("CharacterPanel loaded")
    add("DIAGNOSTICS setting DetailedAnimationTrace=true")
    add("EXPERIMENT setting IndependentGraph=off")
    add("EXPERIMENT setting NativeQueryProbe=true")
    add("EXPERIMENT setting NativeQueryPredictionGateProbe=true")
    add(f"EXPERIMENT setting NativeQueryPredictionProbe={probe}")
    add(f"EXPERIMENT setting NativeQueryPredictionTrials={trials}")
    add(f"EXPERIMENT setting NativeQueryGenericContextProbe={probe}")
    add("EXPERIMENT setting NativeQueryWorldRefProbe=true")
    identity = (
        "CharacterPanel-scenegraph-v250-genctx-20261227-selftest"
        f"-{tag}-cl1-20261227T000000Z"
    )
    add(f"SCENEGRAPH BUILD {identity} runtime=1-6-1170-0")

    segment_no = 0
    seq_no = 0
    request_no = 100
    epoch_no = 7000

    def emit_w1_segment(spec: dict[str, Any]) -> None:
        nonlocal segment_no, seq_no
        segment_no += 1
        seg = segment_no
        r_type, l_type, r_eq = spec["key"]
        l_eq = spec["l_eq"]
        idle_base = "animations\\male\\" + "mt_idle.hkx"
        scar_base = _aux_base("scar_fixture")
        common_prefix = (
            f"trigger-source=is-unequipping-rise r-type={r_type} "
            f"l-type={l_type}"
        )

        def wref(
            phase: str,
            t_ms: int,
            extra: str = "",
            *,
            row_r_eq: int | None = None,
            row_l_eq: int | None = None,
        ) -> None:
            nonlocal seq_no
            seq_no += 1
            eq_r = r_eq if row_r_eq is None else row_r_eq
            eq_l = l_eq if row_l_eq is None else row_l_eq
            suffix = (" " + extra) if extra else ""
            add(
                f"WORLD REF PROBE actor=00000014 segment={seg} seq={seq_no} "
                f"phase={phase} t-ms={t_ms} {common_prefix} "
                f"r-eq={eq_r} l-eq={eq_l} cds=1 iuneq=0 "
                f"drawn=1 wstate=3 paused=0{suffix}",
                dt=4,
            )

        wref("segment-start", 0)
        wref(
            "pre-clip",
            0,
            f"name='SCAR_Fixture' base='{scar_base}' speed=1.0000 "
            "local-time=0.1000 mode=0 flags=0x10 oar-path=''",
        )
        wref(
            "pre-clip",
            0,
            f"name='MT_Idle' base='{idle_base}' speed=1.0000 "
            "local-time=0.5000 mode=1 flags=0x00 oar-path=''",
        )
        negative = spec["speed"] < 0.0
        local_enter = 1.4667 if negative else 0.0000
        local_exit = 0.0000 if negative else 1.4667
        wref(
            "clip-enter",
            50,
            f"name='{spec['name']}' base='{spec['base']}' "
            f"speed={spec['speed']:.4f} local-time={local_enter:.4f} mode=0 "
            "flags=0x00 oar-path=''",
        )
        wref(
            "clip-exit",
            2300,
            f"name='{spec['name']}' base='{spec['base']}' "
            f"speed={spec['speed']:.4f} local-time={local_exit:.4f} mode=0 "
            "flags=0x00 oar-path='' lived-ms=2250",
            row_r_eq=0,
            row_l_eq=0,
        )
        wref(
            "idle-stable",
            4000,
            f"name='MT_Idle' base='{idle_base}' speed=1.0000 "
            "local-time=5.0000 mode=1 flags=0x00 oar-path=''",
            row_r_eq=0,
            row_l_eq=0,
        )

    def emit_window(spec: dict[str, Any]) -> None:
        nonlocal request_no, epoch_no
        request_no += 1
        epoch_no += 1
        req = request_no
        epoch = epoch_no
        rr = f"{spec['pre_r']:08x}"
        ll = f"{spec['pre_l']:08x}"
        event_name = "ActionSheath"

        add(
            f"ANIMATION NATIVE QUERY actor=00000014 request={req} "
            f"phase=condition-sources scope=real-actor "
            f"source-hands=({rr},{ll})"
        )
        add(
            f"ANIMATION NATIVE PREDICTION actor=00000014 request={req} "
            "source-generation=1 phase=gate scope=real-actor active-index=0 "
            f"graphs=2 project='DefaultFemale' event='{event_name}' "
            f"panel-event='{event_name}' event-id=68 lookup=ok "
            "partial=false mapped=true reason=ok prediction-called=false"
        )
        add(
            f"ANIMATION NATIVE PREDICTION actor=00000014 request={req} "
            "source-generation=1 phase=scan scope=real-actor scan-only=false "
            f"mode=private-shell event='{event_name}' "
            f"query-event='{event_name}' query-event-id=68 "
            "query-source=intent-default-object active-machines=12 "
            "virtual-context=generic-snapshot"
        )
        add(
            f"SIGNOFF WINDOW N0 actor=00000014 request={req} "
            f"source-generation=1 trials=3 query-event='{event_name}' "
            "query-source=intent-default-object phase=n0-baseline "
            "words-count=652 queue-head32-readable=true "
            "queue-head32=0x0123456789abcdef active-nodes-count=114 "
            f"active-bindings-count=3 context-mode=generic-snapshot "
            f"cache-epoch={epoch} cache-age-ms=12"
        )
        for trial in (1, 2, 3):
            add(
                f"GENERIC CONTEXT APPLY actor=00000014 request={req} "
                f"trial={trial} trials=3 phase=context-applied outcome=ok "
                f"query-event='{event_name}' words-count=652 "
                "ctx-words-written=10 ctx-index-words-skipped=0 "
                "ctx-sm-src=5 ctx-sm-replayed=4 ctx-sm-cs-bound=1 "
                "ctx-sm-unmatched=0 ctx-sm-ambiguous=0 ctx-sm-badstate=0 "
                f"ctx-sm-transition-skip=0 pre-hands-form=({rr},{ll})"
            )
            add(
                f"GENERIC CONTEXT APPLY actor=00000014 request={req} "
                f"trial={trial} phase=sm-map name='Root' src-state=0 "
                "dst-found=1 dst-state=0 cs-bound=0 start-mode=0 "
                "action=replayed"
            )
            add(
                f"ANIMATION NATIVE PREDICTION actor=00000014 request={req} "
                "source-generation=1 phase=call scope=real-actor "
                f"mode=private-shell event='{event_name}' "
                f"query-event='{event_name}' query-event-id=68 "
                "query-source=intent-default-object gate-reason=ok "
                "prediction-called=true returned=true count=1 "
                "truncated=false snapshot-equal=true "
                "world-snapshot-equal=true source-control-ok=true "
                "virtual-context=on pre-graph-types=(-1,-1) "
                f"pre-equip-types=(-1,-1) pre-hands=({rr},{ll}) "
                "hand-source=latched-snapshot "
                f"trial={trial} trials=3 context-mode=generic-snapshot "
                "query-intent-dobj=68 "
                f"cache-epoch={epoch} cache-age-ms=12 "
                "ctx-words-written=10 ctx-index-words-skipped=0 "
                "ctx-sm-replayed=4 ctx-sm-cs-bound=1 "
                "ctx-sm-unmatched=0 ctx-sm-ambiguous=0 ctx-sm-badstate=0"
            )
            add(
                f"PANEL CLIP PROJECTION actor=00000014 request={req} "
                "phase=source-control fields-moved='cloneState' "
                "accepted=true active=0x2 active-count=114->114"
            )
            add(
                f"ANIMATION NATIVE PREDICTION actor=00000014 request={req} "
                "source-generation=1 phase=snapshot scope=real-actor "
                "mode=private-shell equal=true changed=none "
                "oar-active-paths-equal=true active-node-ids-equal=true"
            )
            add(
                f"PANEL CLIP PROJECTION actor=00000014 request={req} "
                "phase=source-control when=after-cleanup outcome=stable "
                "graph=0x1 active=0x2 active-count=114"
            )
            add(
                f"ANIMATION NATIVE PREDICTION actor=00000014 request={req} "
                "source-generation=1 phase=record scope=real-actor "
                f"mode=private-shell seq=0 name='{spec['name']}' "
                f"base='{spec['base']}' base-index={spec['base_index']} "
                "base-status=unique "
                f"weight=0x{spec['weight']} f1=0x3f800000 "
                "f2=0x00000000 f3=0x00000000 b0=0x00"
            )

    for spec in specs:
        emit_w1_segment(spec)
        emit_w1_segment(spec)
        if mode == "signoff":
            emit_window(spec)
            emit_window(spec)

    add("Session normal exit marker", dt=10)
    return lines


def _ini_text(
    mode: str,
    *,
    omit: Iterable[str] = (),
    overrides: dict[str, str] | None = None,
) -> str:
    omit_set = set(omit)
    overrides = overrides or {}
    experiment: dict[str, str] = {}
    for key, value in COMMON_INI_V250["Experiment"].items():
        experiment[key] = value
    experiment.update({
        "NativeQueryPredictionProbe": "true" if mode == "signoff" else "false",
        "NativeQueryPredictionTrials": "3" if mode == "signoff" else "1",
        "NativeQueryGenericContextProbe": "true" if mode == "signoff" else "false",
    })
    experiment.update(overrides)
    lines = ["[Diagnostics]"]
    for key, value in COMMON_INI_V250["Diagnostics"].items():
        lines.append(f"{key}={value}")
    lines.append("")
    lines.append("[Experiment]")
    for key, value in experiment.items():
        if key in omit_set:
            continue
        lines.append(f"{key}={value}")
    return "\r\n".join(lines) + "\r\n"


def _write_text(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(text)


def _write_lines(path: Path, lines: list[str]) -> None:
    _write_text(path, "\r\n".join(lines) + "\r\n")


def _write_ini(
    path: Path,
    mode: str,
    *,
    omit: Iterable[str] = (),
    overrides: dict[str, str] | None = None,
) -> None:
    _write_text(path, _ini_text(mode, omit=omit, overrides=overrides))


def _request_of_line(line: str) -> int | None:
    return _field(r"request=(\d+)", line, int)


def _line_has_request(line: str, req: int) -> bool:
    return bool(re.search(rf"(?<![\w-])request={req}(?:\s|$)", line))


def _pred_phase(line: str) -> str | None:
    if "ANIMATION NATIVE PREDICTION" not in line:
        return None
    return _token_field("phase", line)


def _window_requests(lines: list[str]) -> list[int]:
    requests: list[int] = []
    for line in lines:
        if _pred_phase(line) == "call":
            req = _request_of_line(line)
            if req is not None and req not in requests:
                requests.append(req)
    return requests


def _trial_indices(
    lines: list[str],
    req: int,
    trial_no: int,
) -> tuple[int, int, list[int]]:
    for idx, line in enumerate(lines):
        if (
            _pred_phase(line) == "call"
            and _line_has_request(line, req)
            and _field(r"(?<![\w-])trial=(\d+)", line, int) == trial_no
        ):
            snap_idx = -1
            for j in range(idx + 1, len(lines)):
                if _pred_phase(lines[j]) == "snapshot" and _line_has_request(lines[j], req):
                    snap_idx = j
                    break
            record_indices: list[int] = []
            if snap_idx >= 0:
                for j in range(snap_idx + 1, len(lines)):
                    if "ANIMATION NATIVE PREDICTION" not in lines[j]:
                        continue
                    if not _line_has_request(lines[j], req):
                        break
                    phase = _pred_phase(lines[j])
                    if phase == "record":
                        record_indices.append(j)
                        continue
                    if phase in ("call", "snapshot", "gate", "scan", "refused"):
                        break
            return idx, snap_idx, record_indices
    raise AssertionError(f"trial not found request={req} trial={trial_no}")


def _mutate_records_in_request(
    lines: list[str],
    req: int,
    *,
    base: str | None = None,
    weight_hex: str | None = None,
    name: str | None = None,
) -> None:
    for trial_no in (1, 2, 3):
        _, _, rec_indices = _trial_indices(lines, req, trial_no)
        for idx in rec_indices:
            line = lines[idx]
            if base is not None:
                line = re.sub(
                    r"base='[^']*'",
                    lambda _m: f"base='{base}'",
                    line,
                    count=1,
                )
            if weight_hex is not None:
                line = re.sub(
                    r"weight=0x[0-9a-fA-F]+",
                    lambda _m: f"weight=0x{weight_hex}",
                    line,
                    count=1,
                )
            if name is not None:
                line = re.sub(
                    r"name='[^']*'",
                    lambda _m: f"name='{name}'",
                    line,
                    count=1,
                )
            lines[idx] = line


def _first_request_with_base(lines: list[str], base: str) -> int:
    for req in _window_requests(lines):
        _, _, recs = _trial_indices(lines, req, 1)
        if recs and f"base='{base}'" in lines[recs[0]]:
            return req
    raise AssertionError(f"no window request for base {base}")


def _insert_before_exit(lines: list[str], new_lines: list[str]) -> None:
    if not new_lines:
        return
    lines[-1:-1] = new_lines


def _ts_prefix_from_line(line: str) -> str:
    m = re.match(r"^(\[\d{2}:\d{2}:\d{2}\.\d{3}\] \[[^\]]+\] \[[A-Z]\] )", line)
    if not m:
        raise AssertionError(f"timestamp prefix not parseable: {line[:60]}")
    return m.group(1)


def _build_archive(
    root: Path,
    *,
    include_holdout: bool = True,
    n0_specs: Iterable[str] = ("a", "b", "c"),
    formal_specs: Iterable[str] = ("a", "b", "c"),
    holdout_specs: Iterable[str] = ("a", "b", "c", "d"),
) -> dict[str, Path]:
    root.mkdir(parents=True, exist_ok=True)
    paths: dict[str, Path] = {}
    n0_lines = _synth_session("n0", 5 * 60 * 1000, _class_specs(n0_specs))
    p0 = root / "run0-n0.log"
    _write_lines(p0, n0_lines)
    _write_ini(root / "run0-n0.ini", "n0")
    paths["n0"] = p0
    for idx, hour in enumerate((4, 8, 12), start=1):
        lines = _synth_session(
            "signoff", hour * 3600 * 1000, _class_specs(formal_specs)
        )
        p = root / f"run{idx}.log"
        _write_lines(p, lines)
        _write_ini(root / f"run{idx}.ini", "signoff")
        paths[f"run{idx}"] = p
    if include_holdout:
        hp = root / "holdout" / "run-holdout.log"
        _write_lines(
            hp,
            _synth_session("signoff", 16 * 3600 * 1000, _class_specs(holdout_specs)),
        )
        _write_ini(root / "holdout" / "run-holdout.ini", "signoff")
        paths["holdout"] = hp
    return paths


def run_self_tests(repo_root: str) -> tuple[bool, list[dict[str, Any]]]:
    import shutil

    results: list[dict[str, Any]] = []

    def invoke_cli(argv: list[str]) -> tuple[int, str, str]:
        out = io.StringIO()
        err = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = main(argv)
        return code, out.getvalue(), err.getvalue()

    def record(label: str, ok: bool, detail: Any) -> None:
        results.append({
            "case": label,
            "ok": bool(ok),
            "skipped": False,
            "detail": detail,
        })
        print(f"[{'PASS' if ok else 'FAIL'}] {label}: {detail}")

    def run_case(label: str, func) -> None:
        with tempfile.TemporaryDirectory(prefix="v250_selftest_") as tmp:
            root = Path(tmp)
            skse = root / "skse"
            skse.mkdir()
            try:
                ok, detail = func(root, skse)
                if ok is None:
                    results.append({
                        "case": label,
                        "ok": False,
                        "skipped": True,
                        "detail": detail,
                    })
                    if label.startswith("case 12") and isinstance(detail, dict):
                        print(
                            f"SKIP case 12 ({detail.get('which')}): "
                            f"{detail.get('reason')}"
                        )
                    else:
                        print(f"SKIP {label}: {detail}")
                    return
                record(label, bool(ok), detail)
            except Exception:
                record(label, False, traceback.format_exc(limit=6))

    def write_eval(
        root: Path,
        skse: Path,
        name: str,
        lines: list[str],
        *,
        mode: str = "signoff",
        omit: Iterable[str] = (),
        overrides: dict[str, str] | None = None,
        expect_mode: str | None = None,
    ) -> dict[str, Any]:
        log_path = root / f"{name}.log"
        ini_path = root / f"{name}.ini"
        json_path = root / f"{name}.json"
        _write_lines(log_path, lines)
        _write_ini(ini_path, mode, omit=omit, overrides=overrides)
        res = evaluate_session(
            str(log_path),
            str(ini_path),
            expect_mode=expect_mode,
            skse_dir=str(skse),
        )
        argv = [
            "--session", str(log_path), "--ini", str(ini_path),
            "--skse-dir", str(skse), "--json", str(json_path),
        ]
        if expect_mode is not None:
            argv.extend(["--expect-mode", expect_mode])
        code, out, _err = invoke_cli(argv)
        assert_true(
            code == res["exit_code"],
            f"{name}: CLI exit {code} != {res['exit_code']}",
        )
        assert_true(
            last_line(out) == f"SESSION VERDICT: {res['verdict']}",
            f"{name}: CLI last line mismatch",
        )
        loaded = json.loads(json_path.read_text(encoding="utf-8"))
        assert_true(
            loaded.get("verdict") == res["verdict"]
            and loaded.get("exit_code") == res["exit_code"],
            f"{name}: CLI JSON mismatch",
        )
        return res

    def last_line(text: str) -> str:
        parts = [x for x in text.splitlines() if x.strip()]
        return parts[-1] if parts else ""

    def assert_true(condition: bool, message: str) -> None:
        if not condition:
            raise AssertionError(message)

    def assert_single_cli(
        log_path: Path,
        ini_path: Path,
        skse: Path,
        res: dict[str, Any],
        expect_mode: str | None = None,
    ) -> None:
        json_path = Path(str(log_path) + ".cli.json")
        argv = [
            "--session", str(log_path), "--ini", str(ini_path),
            "--skse-dir", str(skse), "--json", str(json_path),
        ]
        if expect_mode is not None:
            argv.extend(["--expect-mode", expect_mode])
        code, out, _err = invoke_cli(argv)
        assert_true(code == res["exit_code"], f"{log_path.name}: CLI exit mismatch")
        assert_true(
            last_line(out) == f"SESSION VERDICT: {res['verdict']}",
            f"{log_path.name}: CLI last line mismatch",
        )
        loaded = json.loads(json_path.read_text(encoding="utf-8"))
        assert_true(
            loaded.get("verdict") == res["verdict"]
            and loaded.get("exit_code") == res["exit_code"],
            f"{log_path.name}: CLI JSON mismatch",
        )

    def case_01(root: Path, skse: Path):
        archive = root / "archive"
        paths = _build_archive(archive)
        key_a = _class_specs(("a",))[0]["key"]
        key_b = _class_specs(("b",))[0]["key"]
        key_c = _class_specs(("c",))[0]["key"]
        key_d = _class_specs(("d",))[0]["key"]
        sub: list[tuple[str, str, int]] = []
        n0_res = evaluate_session(
            str(paths["n0"]), str(archive / "run0-n0.ini"), None, str(skse)
        )
        assert_true(n0_res["verdict"] == "N0-PASS", "N0 single session failed")
        assert_true(n0_res["exit_code"] == 0, "N0 single exit != 0")
        assert_single_cli(
            paths["n0"], archive / "run0-n0.ini", skse, n0_res
        )
        sub.append((paths["n0"].name, n0_res["verdict"], n0_res["exit_code"]))
        n0_raw_lines = read_lines(str(paths["n0"]))
        assert_true(
            not any(
                "ANIMATION NATIVE PREDICTION" in line
                for line in n0_raw_lines
            ),
            "N0 fixture unexpectedly contains prediction rows",
        )
        injected_gate_line = _ts_prefix_from_line(n0_raw_lines[-1]) + (
            "ANIMATION NATIVE PREDICTION actor=00000014 request=999 "
            "source-generation=1 phase=gate scope=real-actor active-index=0 "
            "graphs=2 project='DefaultFemale' event='ActionSheath' "
            "panel-event='ActionSheath' event-id=68 lookup=ok "
            "current-bindings=[12219] partial=false mapped=true reason=ok "
            "prediction-called=false"
        )
        injected_n0_lines = list(n0_raw_lines)
        _insert_before_exit(injected_n0_lines, [injected_gate_line])
        injected_gate_res = write_eval(
            root,
            skse,
            "case01_n0_gate_injected",
            injected_n0_lines,
            mode="n0",
            expect_mode="n0",
        )
        injected_p2 = [
            issue for issue in injected_gate_res.get("p2", [])
            if str(issue.get("check", "")).startswith("P-2 ")
        ]
        assert_true(
            injected_gate_res["verdict"] == "FAIL"
            and injected_gate_res["exit_code"] == 1
            and "L1-FAIL" in injected_gate_res["failure_codes"]
            and len(injected_p2) == 1
            and injected_p2[0].get("counts", {}).get(
                "ANIMATION NATIVE PREDICTION"
            ) == 1,
            "N0 gate injection classification mismatch: "
            f"codes={injected_gate_res['failure_codes']} p2={injected_p2}",
        )
        n0_original_recheck = evaluate_session(
            str(paths["n0"]), str(archive / "run0-n0.ini"), None, str(skse)
        )
        assert_true(
            n0_original_recheck["verdict"] == "N0-PASS"
            and n0_original_recheck["exit_code"] == 0,
            "original N0 fixture was affected by injected-gate probe",
        )
        for name in ("run1", "run2", "run3"):
            res = evaluate_session(
                str(paths[name]), str(archive / f"{name}.ini"), None, str(skse)
            )
            assert_true(res["verdict"] == "SESSION-PASS", f"{name} not SESSION-PASS")
            assert_true(res["exit_code"] == 0, f"{name} exit != 0")
            assert_single_cli(paths[name], archive / f"{name}.ini", skse, res)
            sub.append((paths[name].name, res["verdict"], res["exit_code"]))
        hold_res = evaluate_session(
            str(paths["holdout"]),
            str(archive / "holdout" / "run-holdout.ini"),
            "signoff",
            str(skse),
        )
        assert_true(hold_res["verdict"] == "SESSION-PASS", "holdout not SESSION-PASS")
        assert_true(hold_res["exit_code"] == 0, "holdout single exit != 0")
        assert_true(
            set(hold_res["Keys"]) == {key_a, key_b, key_c, key_d},
            f"holdout Keys={hold_res['Keys']}",
        )
        assert_true(
            hold_res["counts"]["prediction_windows"] == 8
            and hold_res["counts"]["valid_windows"] == 8,
            f"holdout windows={hold_res['counts']}",
        )
        assert_single_cli(
            paths["holdout"],
            archive / "holdout" / "run-holdout.ini",
            skse,
            hold_res,
            "signoff",
        )
        sub.append((paths["holdout"].name, hold_res["verdict"], hold_res["exit_code"]))

        json_path = root / "archive.json"
        code, out, _err = invoke_cli([
            "--archive-dir", str(archive), "--skse-dir", str(skse),
            "--json", str(json_path),
        ])
        expected = "VERDICT: PASS (GENERIC-CONTEXT v1, C-3B-GENCTX v1)"
        assert_true(code == 0, f"archive exit={code}")
        assert_true(last_line(out) == expected, f"last line={last_line(out)!r}")
        loaded = json.loads(json_path.read_text(encoding="utf-8"))
        assert_true(
            loaded["overall"] == "PASS (GENERIC-CONTEXT v1, C-3B-GENCTX v1)",
            "JSON overall mismatch",
        )
        assert_true(
            "EQ-A" in loaded.get("label_seg_key_map", {})
            and "EQ-HOLD" in loaded.get("label_seg_key_map", {})
            and "EQ-HOLD" in out,
            "seg_key label table missing from JSON/stdout",
        )
        archive_res = evaluate_archive(str(archive), str(skse))
        assert_true(
            archive_res["selected_K3"] is not None
            and tuple(archive_res["selected_K3"]) == (key_a, key_b, key_c),
            f"selected K3={archive_res['selected_K3']}",
        )
        assert_true(
            key_d not in archive_res["selected_K3"],
            "holdout key leaked into selected K3",
        )
        assert_true(
            archive_res["matched_holdout_keys"] == [key_d]
            and archive_res["selected_holdout"] is not None
            and archive_res["selected_holdout"]["extra_keys"] == [key_d],
            f"matched holdout={archive_res['matched_holdout_keys']}",
        )
        labels = archive_res["seg_key_labels"]
        assert_true(
            labels.get(key_a) == "EQ-A"
            and labels.get(key_b) == "EQ-B"
            and labels.get(key_c) == "EQ-C"
            and labels.get(key_d) == "EQ-HOLD",
            f"seg_key labels wrong: {labels}",
        )

        attempt1 = archive / "attempt1"
        attempt1.mkdir()
        shutil.copyfile(paths["run1"], attempt1 / "run9.log")
        shutil.copyfile(archive / "run1.ini", attempt1 / "run9.ini")
        _write_lines(attempt1 / "run8.log", injected_n0_lines)
        _write_ini(attempt1 / "run8.ini", "n0")
        attempt_json = root / "archive_attempt1.json"
        code_attempt, out_attempt, _err_attempt = invoke_cli([
            "--archive-dir", str(archive), "--skse-dir", str(skse),
            "--json", str(attempt_json),
        ])
        assert_true(code_attempt == 0, f"attempt1 archive exit={code_attempt}")
        assert_true(
            last_line(out_attempt) == expected,
            f"attempt1 last line={last_line(out_attempt)!r}",
        )
        attempt_loaded = json.loads(attempt_json.read_text(encoding="utf-8"))
        archive_with_attempt1 = evaluate_archive(str(archive), str(skse))
        assert_true(
            attempt_loaded["overall"] == "PASS (GENERIC-CONTEXT v1, C-3B-GENCTX v1)"
            and attempt_loaded["exit_code"] == 0
            and archive_with_attempt1["overall"]
            == "PASS (GENERIC-CONTEXT v1, C-3B-GENCTX v1)"
            and archive_with_attempt1["exit_code"] == 0
            and not archive_with_attempt1["permanent_failures"],
            "attempt1 contents leaked into top-level archive verdict",
        )
        assert_true(
            len(archive_with_attempt1["sessions"]) == 5
            and all(
                "attempt1" not in str(entry.get("log_path", "")).lower()
                for entry in archive_with_attempt1["sessions"]
            ),
            "attempt1 session leaked into archive scan",
        )
        return True, {
            "single_sessions": sub,
            "gate_injected": injected_gate_res["failure_codes"],
            "overall": loaded["overall"],
            "attempt1_overall": attempt_loaded["overall"],
            "attempt1_files": sorted(path.name for path in attempt1.iterdir()),
            "holdout_keys": len(hold_res["Keys"]),
            "holdout_windows": hold_res["counts"]["valid_windows"],
            "selected_K3": list(archive_res["selected_K3"]),
            "labels": {value: key for key, value in labels.items()},
        }

    def case_02(root: Path, skse: Path):
        core = root / "core"
        _build_archive(core, include_holdout=False)
        code1, out1, _ = invoke_cli([
            "--archive-dir", str(core), "--skse-dir", str(skse),
        ])
        assert_true(code1 == 2, f"no-holdout exit={code1}")
        assert_true(
            last_line(out1) == "VERDICT: NOT-OBSERVED (holdout not run)",
            f"no-holdout last={last_line(out1)!r}",
        )
        core_json = root / "core.json"
        code2, out2, _ = invoke_cli([
            "--archive-dir", str(core), "--allow-missing-holdout",
            "--skse-dir", str(skse), "--json", str(core_json),
        ])
        assert_true(code2 == 0, f"allow-missing holdout exit={code2}")
        assert_true(
            last_line(out2) == "VERDICT: PASS (GENERIC-CONTEXT CORE, C-3B-GENCTX v1)",
            f"core last={last_line(out2)!r}",
        )
        core_loaded = json.loads(core_json.read_text(encoding="utf-8"))
        assert_true(
            core_loaded.get("overall") == "PASS (GENERIC-CONTEXT CORE, C-3B-GENCTX v1)"
            and core_loaded.get("exit_code") == 0,
            "core JSON mismatch",
        )
        (core / "holdout").mkdir()
        code3, out3, _ = invoke_cli([
            "--archive-dir", str(core), "--skse-dir", str(skse),
        ])
        assert_true(code3 == 2, f"empty-holdout exit={code3}")
        assert_true(
            last_line(out3) == "VERDICT: NOT-OBSERVED (holdout not run)",
            f"empty-holdout last={last_line(out3)!r}",
        )

        insufficient = root / "insufficient"
        _build_archive(
            insufficient,
            include_holdout=False,
            n0_specs=("a", "b"),
            formal_specs=("a", "b"),
        )
        code4, out4, _ = invoke_cli([
            "--archive-dir", str(insufficient), "--allow-missing-holdout",
            "--skse-dir", str(skse),
        ])
        assert_true(code4 == 2, f"insufficient exit={code4}")
        assert_true(
            last_line(out4) == "VERDICT: NOT-OBSERVED (incomplete runs)",
            f"insufficient last={last_line(out4)!r}",
        )
        return True, {"no_holdout": code1, "core_only": code2, "empty": code3, "insufficient": code4}

    def case_03(root: Path, skse: Path):
        archive = root / "archive"
        paths = _build_archive(archive)
        lines = read_lines(str(paths["run2"]))
        req = _window_requests(lines)[0]
        wrong = _action_base(_kind_map()["n"])
        _mutate_records_in_request(lines, req, base=wrong)
        _write_lines(paths["run2"], lines)
        bad = evaluate_session(
            str(paths["run2"]), str(archive / "run2.ini"), None, str(skse)
        )
        assert_true(bad["verdict"] == "FAIL", "bad formal not FAIL")
        assert_true(bad["exit_code"] == 1, "bad formal exit != 1")
        assert_single_cli(paths["run2"], archive / "run2.ini", skse, bad)
        assert_true(
            "WINDOW-MISMATCH" in bad["failure_codes"],
            f"codes={bad['failure_codes']}",
        )
        assert_true("L2-MISMATCH" in bad["failure_subcodes"], bad["failure_subcodes"])

        before = evaluate_archive(str(archive), str(skse))
        assert_true(before["overall"] == "FAIL", "archive did not fail before rerun")
        assert_true(before["exit_code"] == 1, "archive exit != 1 before rerun")
        run5 = archive / "run5.log"
        _write_lines(
            run5,
            _synth_session("signoff", 20 * 3600 * 1000, _class_specs(("a", "b", "c"))),
        )
        _write_ini(archive / "run5.ini", "signoff")
        for extra in ([], ["--allow-missing-holdout"]):
            code, out, _ = invoke_cli([
                "--archive-dir", str(archive), "--skse-dir", str(skse), *extra,
            ])
            assert_true(code == 1, f"rerun exit={code}")
            assert_true(last_line(out) == "VERDICT: FAIL", last_line(out))
        after = evaluate_archive(str(archive), str(skse), allow_missing_holdout=True)
        assert_true(after["overall"] == "FAIL", "rerun reversed permanent failure")
        assert_true(after["exit_code"] == 1, "rerun exit != 1")
        return True, {"session_codes": bad["failure_codes"], "after": after["overall"]}

    def case_04(root: Path, skse: Path):
        archive = root / "archive"
        _build_archive(archive, include_holdout=False)
        (archive / "holdout").mkdir(exist_ok=True)
        good = _synth_session(
            "signoff", 16 * 3600 * 1000, _class_specs(("a", "b", "c", "d"))
        )
        bad = list(good)
        req = _window_requests(bad)[0]
        _mutate_records_in_request(bad, req, base=_action_base(_kind_map()["n"]))
        bad_log = archive / "holdout" / "run-holdout.log"
        _write_lines(bad_log, bad)
        _write_ini(archive / "holdout" / "run-holdout.ini", "signoff")

        first = evaluate_archive(str(archive), str(skse))
        assert_true(first["overall"] == "FAIL", "bad holdout did not FAIL")
        assert_true(first["exit_code"] == 1, "bad holdout exit != 1")
        assert_true(
            any(p.get("code") == "HELD-OUT-FAIL" for p in first["permanent_failures"]),
            "HELD-OUT-FAIL missing",
        )
        good_log = archive / "holdout" / "run-holdout-2.log"
        _write_lines(good_log, good)
        _write_ini(archive / "holdout" / "run-holdout-2.ini", "signoff")
        second = evaluate_archive(str(archive), str(skse))
        assert_true(second["overall"] == "FAIL", "later holdout PASS reversed FAIL")
        assert_true(second["exit_code"] == 1, "later holdout exit != 1")
        held = [p for p in second["permanent_failures"] if p.get("code") == "HELD-OUT-FAIL"]
        assert_true(
            held and held[0].get("file_name") == "run-holdout.log",
            f"held-out marker/file wrong: {held}",
        )
        code, out, _ = invoke_cli([
            "--archive-dir", str(archive), "--skse-dir", str(skse),
        ])
        assert_true(code == 1, f"holdout rerun exit={code}")
        assert_true("HELD-OUT-FAIL" in out and "run-holdout.log" in out, "stdout marker missing")
        return True, {"first": first["overall"], "second": second["overall"], "marker": "HELD-OUT-FAIL"}

    def case_05(root: Path, skse: Path):
        archive = root / "archive"
        paths = _build_archive(archive)
        negative_res = evaluate_session(
            str(paths["run3"]), str(archive / "run3.ini"), None, str(skse)
        )
        assert_true(negative_res["verdict"] == "SESSION-PASS", "negative W1 session not PASS")
        assert_true(negative_res["exit_code"] == 0, "negative W1 exit != 0")
        assert_single_cli(paths["run3"], archive / "run3.ini", skse, negative_res)

        spec_c = _class_specs(("c",))[0]
        lines_mut = read_lines(str(paths["run3"]))
        req_c = _first_request_with_base(lines_mut, spec_c["base"])
        _mutate_records_in_request(lines_mut, req_c, weight_hex="3f800000")
        pos_res = write_eval(root, skse, "negative_to_positive", lines_mut)
        assert_true(pos_res["verdict"] == "FAIL", "wrong weight sign not FAIL")
        assert_true(pos_res["exit_code"] == 1, "wrong weight sign exit != 1")
        assert_true("WINDOW-MISMATCH" in pos_res["failure_codes"], pos_res["failure_codes"])
        assert_true(
            "L2-FIELD-SEMANTICS" in pos_res["failure_subcodes"],
            pos_res["failure_subcodes"],
        )

        # Pure PRED-W1 helper assertions.
        spec_a = _class_specs(("a",))[0]
        idle_base = norm_base("animations\\male\\" + "mt_idle.hkx")
        all_idle = {idle_base}
        base_a = spec_a["base"]

        def rec(
            base: str = base_a,
            status: str = "unique",
            weight: str = "0x3f800000",
            f1: str = "0x3f800000",
            f3: str = "0x00000000",
        ) -> dict[str, Any]:
            return {
                "name": "Pure",
                "base": base,
                "base-index": 1,
                "base-status": status,
                "weight": weight,
                "f1": f1,
                "f2": "0x00000000",
                "f3": f3,
                "b0": "0x00",
            }

        assert_true(record_passes_pred_w1(rec(), base_a, 1, all_idle), "positive pass")
        assert_true(
            record_passes_pred_w1(rec(weight="0xbf800000"), base_a, -1, all_idle),
            "negative sign pass",
        )
        assert_true(
            not record_passes_pred_w1(rec(weight="0xbf800000"), base_a, 1, all_idle),
            "negative weight accepted for +1",
        )
        assert_true(
            not record_passes_pred_w1(rec(weight="0x3f800000"), base_a, -1, all_idle),
            "positive weight accepted for -1",
        )
        assert_true(not record_passes_pred_w1(rec(f1="0x00000000"), base_a, 1, all_idle), "f1 zero")
        assert_true(
            record_passes_pred_w1(rec(f1="0x00000001"), base_a, 1, all_idle),
            "minimum positive f1",
        )
        assert_true(record_passes_pred_w1(rec(f3="0x00000000"), base_a, 1, all_idle), "f3 zero")
        assert_true(not record_passes_pred_w1(rec(f3="0x3f000000"), base_a, 1, all_idle), "f3 0.5")
        assert_true(
            record_passes_pred_w1(rec(f3="0x3e800000"), base_a, 1, all_idle),
            "f3 0.25",
        )
        for status in ("ambiguous", "unresolved"):
            assert_true(
                not record_passes_pred_w1(rec(status=status), base_a, 1, all_idle),
                f"status {status}",
            )
        assert_true(
            not record_passes_pred_w1(
                rec(base="animations\\male\\" + "mt_idle.hkx"), base_a, 1, all_idle
            ),
            "idle leaf accepted",
        )
        assert_true(
            not record_passes_pred_w1(rec(), base_a, 1, {norm_base(base_a)}),
            "ALL_IDLE_BASES accepted",
        )

        batch = {"main_base": base_a, "sign": 1, "main_name": "Pure"}
        empty_trial = {
            "call": {"count": 0, "returned": "true"},
            "records": [],
        }
        assert_true(
            "L2-EMPTY" in evaluate_pred_trial(empty_trial, batch, all_idle, set(), 1)["subcodes"],
            "count 0 not empty",
        )
        over_trial = {
            "call": {"count": 5, "returned": "true"},
            "records": [rec() for _ in range(5)],
        }
        assert_true(
            "L2-OVERBROAD" in evaluate_pred_trial(over_trial, batch, all_idle, set(), 1)["subcodes"],
            "count 5 not overbroad",
        )

        # Source meta-test: only the five idle literals are exempt.
        source_path = Path(repo_root) / "tools" / "native_query_v250_verdict.py"
        source_lower = source_path.read_text(encoding="utf-8").lower()
        cleaned = source_lower
        for literal in IDLE_LEAF_EXACT:
            cleaned = cleaned.replace(literal.lower(), "")
        assert_true(
            len(IDLE_LEAF_EXACT) == 5,
            f"IDLE_LEAF_EXACT count={len(IDLE_LEAF_EXACT)}",
        )
        banned_names = [
            "1hm_" + "unequip",
            "1hm_" + "unequip" + ".hkx",
            "s" + "taff_" + "unequip" + ".hkx",
            "c" + "ross" + "bow_" + "unequip" + ".hkx",
            "b" + "ow_" + "unequip" + ".hkx",
            "staff" + "right_idle",
            "cross" + "bow_" + "idleheld",
        ]
        hits = [name for name in banned_names if name in cleaned]
        assert_true(not hits, f"source banned literal hits={hits}")

        speed_line = _fmt_ts(0) + (
            "WORLD REF PROBE actor=00000014 segment=1 seq=1 phase=clip-enter "
            "t-ms=0 trigger-source=selftest r-type=1 l-type=1 r-eq=1 l-eq=1 "
            "paused=0 name='Probe' base='animations\\probe' "
            "playbackSpeed=-7.0000 playbackspeed=-9.0000 "
            "control-speed=-8.0000 speed=1.2500 local-time=0.0000 oar-path=''"
        )
        speed_parsed = parse_log([speed_line])["wref"][0]["speed"]
        assert_true(speed_parsed == 1.25, f"speed decoy parsed={speed_parsed}")
        decoy_only_line = _fmt_ts(0) + (
            "WORLD REF PROBE actor=00000014 segment=1 seq=1 phase=clip-enter "
            "t-ms=0 playbackSpeed=-7.0000 playbackspeed=-9.0000 "
            "control-speed=-8.0000 name='Probe' base='animations\\probe'"
        )
        decoy_only = parse_log([decoy_only_line])["wref"][0]["speed"]
        assert_true(math.isnan(decoy_only), f"decoy-only speed parsed={decoy_only}")
        return True, {
            "negative": negative_res["verdict"],
            "positive_weight": pos_res["failure_subcodes"],
            "meta_hits": hits,
            "exemptions": len(IDLE_LEAF_EXACT),
            "speed": speed_parsed,
        }

    def case_06(root: Path, skse: Path):
        specs = _class_specs(("a", "b", "c"))
        base_lines = _synth_session("signoff", 4 * 3600 * 1000, specs)
        baseline = write_eval(root, skse, "baseline", base_lines)
        assert_true(baseline["verdict"] == "SESSION-PASS", "baseline not pass")

        lines_a = list(base_lines)
        req = _window_requests(lines_a)[0]
        call1, _snap, recs1 = _trial_indices(lines_a, req, 1)
        lines_a[recs1[0]] = re.sub(
            r"weight=0x[0-9a-fA-F]+", "weight=0x40000000", lines_a[recs1[0]], count=1
        )
        res_a = write_eval(root, skse, "diverge_weight", lines_a)
        assert_true(res_a["verdict"] == "FAIL", "weight divergence not FAIL")
        assert_true(res_a["exit_code"] == 1, "weight divergence exit != 1")
        assert_true("TRIAL-DIVERGENT" in res_a["failure_codes"], res_a["failure_codes"])
        assert_true(not res_a["p2"], f"P2 should pass: {res_a['p2'][:2]}")

        lines_b = list(base_lines)
        call2, _snap, recs2 = _trial_indices(lines_b, req, 2)
        lines_b[call2] = re.sub(r"(?<![\w-])count=1(?:\s|$)", "count=2 ", lines_b[call2], count=1)
        lines_b.insert(recs2[0] + 1, lines_b[recs2[0]])
        res_b = write_eval(root, skse, "diverge_count", lines_b)
        assert_true(res_b["verdict"] == "FAIL", "count divergence not FAIL")
        assert_true(res_b["exit_code"] == 1, "count divergence exit != 1")
        assert_true("TRIAL-DIVERGENT" in res_b["failure_codes"], res_b["failure_codes"])
        assert_true(not res_b["p2"], f"P2 should pass count: {res_b['p2'][:2]}")

        lines_c = list(base_lines)
        call2c, _snap, _recs = _trial_indices(lines_c, req, 2)
        lines_c[call2c] = lines_c[call2c].replace("returned=true", "returned=false", 1)
        res_c = write_eval(root, skse, "diverge_returned", lines_c)
        assert_true(res_c["verdict"] == "FAIL", "returned divergence not FAIL")
        assert_true(res_c["exit_code"] == 1, "returned divergence exit != 1")
        assert_true("TRIAL-DIVERGENT" in res_c["failure_codes"], res_c["failure_codes"])
        assert_true(not res_c["p2"], f"P2 should pass returned: {res_c['p2'][:2]}")

        rec_a = {
            "name": "A", "base": specs[0]["base"], "base-index": 1,
            "base-status": "unique", "weight": "0x3f800000",
            "f1": "0x3f800000", "f2": "0x00000000",
            "f3": "0x00000000", "b0": "0x00",
        }
        rec_b = copy.deepcopy(rec_a)
        rec_b["weight"] = "0x40000000"

        def mk_trial(records):
            return {
                "call": {"count": 2, "returned": "true"},
                "records": [copy.deepcopy(r) for r in records],
            }

        same_multiset = [
            mk_trial([rec_b, rec_a]),
            mk_trial([rec_a, rec_b]),
            mk_trial([rec_b, rec_a]),
        ]
        assert_true(trials_identical(same_multiset), "multiset order changed identity")
        altered = copy.deepcopy(same_multiset)
        altered[2]["records"][0]["weight"] = "0x40400000"
        assert_true(not trials_identical(altered), "altered multiset still identical")
        return True, {
            "weight": res_a["failure_codes"],
            "count": res_b["failure_codes"],
            "returned": res_c["failure_codes"],
        }

    def case_07(root: Path, skse: Path):
        specs = _class_specs(("a", "b", "c"))
        base_lines = _synth_session("signoff", 4 * 3600 * 1000, specs)
        req = _window_requests(base_lines)[0]

        lines_hand = list(base_lines)
        call_idx, _snap, _rec = _trial_indices(lines_hand, req, 1)
        lines_hand[call_idx] = re.sub(
            r"hand-source=\S+", "hand-source=previous", lines_hand[call_idx], count=1
        )
        res_hand = write_eval(root, skse, "bad_hand_source", lines_hand)
        assert_true(res_hand["verdict"] == "FAIL" and res_hand["exit_code"] == 1, "hand-source not FAIL/1")
        assert_true("INPUT-SOURCE-VIOLATION" in res_hand["failure_codes"], res_hand["failure_codes"])
        assert_true(not any(c.startswith("L2-") for c in res_hand["failure_subcodes"]), "L2 replaced input")

        lines_scan = list(base_lines)
        for i, line in enumerate(lines_scan):
            if _line_has_request(line, req) and _pred_phase(line) == "scan":
                lines_scan[i] = re.sub(
                    r"query-source=\S+", "query-source=panel-event", line, count=1
                )
                break
        else:
            raise AssertionError("scan line not found")
        res_scan = write_eval(root, skse, "bad_scan_source", lines_scan)
        assert_true(res_scan["verdict"] == "FAIL" and res_scan["exit_code"] == 1, "scan-source not FAIL/1")
        assert_true("INPUT-SOURCE-VIOLATION" in res_scan["failure_codes"], res_scan["failure_codes"])
        assert_true(not any(c.startswith("L2-") for c in res_scan["failure_subcodes"]), "scan L2")

        lines_scan_vc = list(base_lines)
        for i, line in enumerate(lines_scan_vc):
            if _line_has_request(line, req) and _pred_phase(line) == "scan":
                lines_scan_vc[i] = line.replace(
                    "virtual-context=generic-snapshot", "virtual-context=on", 1
                )
                break
        else:
            raise AssertionError("scan line not found")
        res_scan_vc = write_eval(root, skse, "bad_scan_virtual_context", lines_scan_vc)
        assert_true(
            res_scan_vc["verdict"] == "FAIL" and res_scan_vc["exit_code"] == 1,
            "scan virtual-context not FAIL/1",
        )
        assert_true(
            "INPUT-SOURCE-VIOLATION" in res_scan_vc["failure_codes"],
            res_scan_vc["failure_codes"],
        )

        lines_call_source = list(base_lines)
        call_source, _snap, _rec = _trial_indices(lines_call_source, req, 1)
        lines_call_source[call_source] = re.sub(
            r"query-source=\S+", "query-source=panel-event",
            lines_call_source[call_source], count=1,
        )
        res_call_source = write_eval(root, skse, "bad_call_source", lines_call_source)
        assert_true(
            res_call_source["verdict"] == "FAIL" and res_call_source["exit_code"] == 1,
            "call query-source not FAIL/1",
        )
        assert_true(
            "INPUT-SOURCE-VIOLATION" in res_call_source["failure_codes"],
            res_call_source["failure_codes"],
        )

        dobj_results: dict[str, list[str]] = {}
        for suffix, bad_value in (("range", "69"), ("nonint", "abc")):
            lines_dobj = list(base_lines)
            call_dobj, _snap, _rec = _trial_indices(lines_dobj, req, 1)
            lines_dobj[call_dobj] = re.sub(
                r"query-intent-dobj=\S+",
                f"query-intent-dobj={bad_value}",
                lines_dobj[call_dobj],
                count=1,
            )
            res_dobj = write_eval(root, skse, f"bad_dobj_{suffix}", lines_dobj)
            assert_true(
                res_dobj["verdict"] == "FAIL" and res_dobj["exit_code"] == 1,
                f"query-intent-dobj {bad_value} not FAIL/1",
            )
            assert_true(
                "INPUT-SOURCE-VIOLATION" in res_dobj["failure_codes"],
                res_dobj["failure_codes"],
            )
            dobj_results[bad_value] = res_dobj["failure_codes"]

        lines_vc = list(base_lines)
        call_vc, _snap, _rec = _trial_indices(lines_vc, req, 1)
        lines_vc[call_vc] = lines_vc[call_vc].replace(
            "virtual-context=on", "virtual-context=off", 1
        )
        res_vc = write_eval(root, skse, "bad_virtual_context", lines_vc)
        assert_true(res_vc["verdict"] == "FAIL" and res_vc["exit_code"] == 1, "virtual-context not FAIL/1")
        assert_true("INPUT-SOURCE-VIOLATION" in res_vc["failure_codes"], res_vc["failure_codes"])
        assert_true(not any(c.startswith("L2-") for c in res_vc["failure_subcodes"]), "vc L2")
        return True, {
            "hand": res_hand["failure_codes"],
            "scan": res_scan["failure_codes"],
            "scan_virtual_context": res_scan_vc["failure_codes"],
            "call_source": res_call_source["failure_codes"],
            "call_dobj": dobj_results,
            "virtual_context": res_vc["failure_codes"],
        }

    def case_08(root: Path, skse: Path):
        specs = _class_specs(("a", "b", "c"))
        lines = _synth_session("signoff", 4 * 3600 * 1000, specs)
        reqs = _window_requests(lines)
        first_epoch = None
        for line in lines:
            if "SIGNOFF WINDOW" in line and _line_has_request(line, reqs[0]):
                first_epoch = _token_field("cache-epoch", line)
                break
        assert_true(first_epoch is not None, "first epoch missing")
        dup_lines = list(lines)
        for i, line in enumerate(dup_lines):
            if _line_has_request(line, reqs[1]) and "cache-epoch=" in line:
                dup_lines[i] = re.sub(
                    r"cache-epoch=\d+", f"cache-epoch={first_epoch}", line, count=1
                )
        res_dup = write_eval(root, skse, "duplicate_epoch", dup_lines)
        assert_true(res_dup["verdict"] == "FAIL" and res_dup["exit_code"] == 1, "dup epoch not FAIL/1")
        assert_true("DUPLICATE-EPOCH-WINDOW" in res_dup["failure_codes"], res_dup["failure_codes"])
        assert_true(not res_dup["p2"], f"P2 should pass dup epoch: {res_dup['p2'][:2]}")

        dup1 = root / "dup_hash"
        dup1.mkdir()
        src_log = root / "baseline08.log"
        src_ini = root / "baseline08.ini"
        _write_lines(src_log, lines)
        _write_ini(src_ini, "signoff")
        shutil.copyfile(src_log, dup1 / "run1.log")
        shutil.copyfile(src_ini, dup1 / "run1.ini")
        shutil.copyfile(src_log, dup1 / "run2.log")
        shutil.copyfile(src_ini, dup1 / "run2.ini")
        arch_hash = evaluate_archive(str(dup1), str(skse))
        assert_true(arch_hash["overall"] == "FAIL", "same SHA not FAIL")
        assert_true(arch_hash["exit_code"] == 1, "same SHA exit != 1")
        assert_true(
            any(
                p.get("code") == "DUPLICATE-SESSION-LOG"
                and p.get("kind") == "sha256-identical"
                for p in arch_hash["permanent_failures"]
            ),
            "sha duplicate missing",
        )

        dup2 = root / "dup_overlap"
        dup2.mkdir()
        _write_lines(dup2 / "run1.log", lines)
        _write_ini(dup2 / "run1.ini", "signoff")
        modified = list(lines)
        prefix = _ts_prefix_from_line(modified[-1])
        _insert_before_exit(
            modified,
            [prefix + "GENERIC CONTEXT NOTE actor=00000014 request=9999 phase=selftest-note"],
        )
        _write_lines(dup2 / "run2.log", modified)
        _write_ini(dup2 / "run2.ini", "signoff")
        arch_overlap = evaluate_archive(str(dup2), str(skse))
        assert_true(arch_overlap["overall"] == "FAIL", "overlap not FAIL")
        assert_true(arch_overlap["exit_code"] == 1, "overlap exit != 1")
        code_ov, out_ov, _ = invoke_cli([
            "--archive-dir", str(dup2), "--skse-dir", str(skse),
        ])
        assert_true(code_ov == 1 and last_line(out_ov) == "VERDICT: FAIL", "overlap CLI mismatch")
        overlap_items = [
            p for p in arch_overlap["permanent_failures"]
            if p.get("code") == "DUPLICATE-SESSION-LOG"
        ]
        assert_true(
            any(p.get("kind") == "pass-interval-overlap" for p in overlap_items),
            "overlap duplicate missing",
        )
        assert_true(
            not any(p.get("kind") == "sha256-identical" for p in overlap_items),
            "different files had same SHA",
        )
        return True, {"epoch": res_dup["failure_codes"], "hash": True, "overlap": True}

    def case_09(root: Path, skse: Path):
        specs = _class_specs(("a", "b", "c"))
        base_lines = _synth_session("signoff", 4 * 3600 * 1000, specs)
        baseline = write_eval(root, skse, "baseline", base_lines)
        assert_true(baseline["verdict"] == "SESSION-PASS", "baseline not pass")

        def first_mut(name: str, mutator) -> dict[str, Any]:
            lines = list(base_lines)
            mutator(lines)
            return write_eval(root, skse, name, lines)

        def add_line(lines: list[str], message: str) -> None:
            prefix = _ts_prefix_from_line(lines[-1])
            _insert_before_exit(lines, [prefix + message])

        def mut_oar(lines):
            for i, line in enumerate(lines):
                if _pred_phase(line) == "snapshot":
                    lines[i] = line.replace(
                        "oar-active-paths-equal=true", "oar-active-paths-equal=false", 1
                    )
                    return
            raise AssertionError("snapshot missing")

        def mut_equal(lines):
            for i, line in enumerate(lines):
                if _pred_phase(line) == "snapshot":
                    lines[i] = line.replace("equal=true", "equal=false", 1)
                    return
            raise AssertionError("snapshot missing")

        def mut_call(lines):
            req = _window_requests(lines)[0]
            call_idx, _snap, _rec = _trial_indices(lines, req, 1)
            lines[call_idx] = lines[call_idx].replace(
                "source-control-ok=true", "source-control-ok=false", 1
            )

        res_oar = first_mut("p3_oar", mut_oar)
        res_equal = first_mut("p3_equal", mut_equal)
        res_call = first_mut("p3_call", mut_call)
        req0 = _window_requests(base_lines)[0]
        res_drift = first_mut(
            "p3_drift",
            lambda ls: add_line(
                ls,
                f"PANEL CLIP PROJECTION actor=00000014 request={req0} "
                "phase=source-control when=after-cleanup outcome=drift",
            ),
        )
        res_nowhen = first_mut(
            "p3_nowhen_ok",
            lambda ls: add_line(
                ls,
                f"PANEL CLIP PROJECTION actor=00000014 request={req0} "
                "phase=source-control fields-moved='cloneState' outcome=changed",
            ),
        )
        res_circuit = first_mut(
            "p3_circuit",
            lambda ls: add_line(
                ls,
                f"GENERIC CONTEXT NOTE actor=00000014 request={req0} "
                "phase=selftest circuit-open",
            ),
        )
        assert_true(res_oar["verdict"] == "FAIL" and res_oar["exit_code"] == 1 and res_oar["p3"], "oar false not P3")
        assert_true(res_equal["verdict"] == "FAIL" and res_equal["exit_code"] == 1 and res_equal["p3"], "equal false not P3")
        assert_true(res_call["verdict"] == "FAIL" and res_call["exit_code"] == 1 and res_call["p3"], "call field not P3")
        assert_true(res_drift["verdict"] == "FAIL" and res_drift["exit_code"] == 1 and res_drift["p3"], "drift not P3")
        assert_true(
            res_nowhen["verdict"] == "SESSION-PASS"
            and res_nowhen["exit_code"] == 0
            and not res_nowhen["p3"],
            "no-when cloneState false positive",
        )
        assert_true(res_circuit["verdict"] == "FAIL" and res_circuit["exit_code"] == 1 and res_circuit["p3"], "circuit not P3")
        return True, {
            "a": res_oar["verdict"], "b": res_equal["verdict"],
            "c": res_call["verdict"], "d": res_drift["verdict"],
            "e": res_nowhen["verdict"], "f": res_circuit["verdict"],
        }

    def case_10(root: Path, skse: Path):
        specs = _class_specs(("a", "b", "c"))
        good = _synth_session("signoff", 6 * 3600 * 1000, specs)

        def write_pair(name: str, lines: list[str], ini_kwargs: dict[str, Any]):
            lp = root / f"{name}.log"
            ip = root / f"{name}.ini"
            _write_lines(lp, lines)
            _write_ini(ip, "signoff", **ini_kwargs)
            return lp, ip

        def assert_ic(lp: Path, ip: Path, extra: list[str] = ()):
            json_path = lp.with_suffix(".json")
            code, out, _ = invoke_cli([
                "--session", str(lp), "--ini", str(ip),
                "--skse-dir", str(skse), "--json", str(json_path), *extra,
            ])
            assert_true(code == 3, f"{lp.name} exit={code}")
            assert_true(last_line(out) == "SESSION VERDICT: INVALID-CONFIG", last_line(out))
            loaded = json.loads(json_path.read_text(encoding="utf-8"))
            assert_true(
                loaded.get("verdict") == "INVALID-CONFIG"
                and loaded.get("exit_code") == 3,
                f"{lp.name}: INVALID-CONFIG JSON mismatch",
            )

        lp, ip = write_pair("missing_generic", good, {"omit": ["NativeQueryGenericContextProbe"]})
        assert_ic(lp, ip)
        lp, ip = write_pair("bad_trials", good, {"overrides": {"NativeQueryPredictionTrials": "1"}})
        assert_ic(lp, ip)
        lp, ip = write_pair("conflict_mode", good, {})
        assert_ic(lp, ip, ["--expect-mode", "n0"])
        dirty = [line.replace("v250", "v250+dirty", 1) for line in good]
        lp, ip = write_pair("dirty_build", dirty, {})
        assert_ic(lp, ip)
        wrong_ver = [line.replace("v250", "v251", 1) for line in good]
        lp, ip = write_pair("wrong_version", wrong_ver, {})
        assert_ic(lp, ip)
        bad_first = list(good)
        bad_first[0] = "CharacterPanel v1-2-1-0"
        lp, ip = write_pair("bad_first_timestamp", bad_first, {})
        assert_ic(lp, ip)
        bad_last = list(good)
        bad_last[-1] = "Session normal exit marker"
        lp, ip = write_pair("bad_last_timestamp", bad_last, {})
        assert_ic(lp, ip)

        full_date = [
            re.sub(
                r"^\[(\d{2}:\d{2}:\d{2}\.\d{3})\]",
                r"[2026-12-27 \1]",
                line,
                count=1,
            )
            for line in good
        ]
        lp, ip = write_pair("full_date_prefix", full_date, {})
        fd_res = evaluate_session(str(lp), str(ip), skse_dir=str(skse))
        assert_true(
            fd_res["verdict"] == "SESSION-PASS" and fd_res["exit_code"] == 0,
            f"full-date prefix verdict={fd_res['verdict']}",
        )
        fd_parsed = parse_log(read_lines(str(lp)))
        assert_true(
            fd_parsed["start_s"] == 6 * 3600.0
            and fd_parsed["end_s"] is not None
            and fd_parsed["end_s"] > fd_parsed["start_s"],
            f"full-date timestamps={fd_parsed['start_s']}..{fd_parsed['end_s']}",
        )

        def make_invalid_archive(name: str, lines: list[str]) -> Path:
            arch = root / name
            arch.mkdir()
            _write_lines(arch / "run1.log", lines)
            _write_ini(arch / "run1.ini", "signoff")
            return arch

        # Safety abnormalities inside an otherwise INVALID-CONFIG log.
        dirty6 = [line.replace("v250", "v250+dirty", 1) for line in good]
        err_lines = list(dirty6)
        prefix6 = _ts_prefix_from_line(err_lines[-1])
        _insert_before_exit(err_lines, [prefix6 + "[E] selftest error marker"])
        arch_e = make_invalid_archive("invalid_e", err_lines)
        res_e = evaluate_archive(str(arch_e), str(skse))
        assert_true(res_e["overall"] == "FAIL", "invalid [E] not global FAIL")
        assert_true(res_e["exit_code"] == 1, "invalid [E] exit != 1")
        assert_true(
            any(p.get("code") == "INVALID-CONFIG-SAFETY" for p in res_e["permanent_failures"]),
            "invalid [E] safety code missing",
        )

        exc_lines = list(dirty6)
        _insert_before_exit(exc_lines, [prefix6 + "runtime Exception marker"])
        arch_exc = make_invalid_archive("invalid_exception", exc_lines)
        res_exc = evaluate_archive(str(arch_exc), str(skse))
        assert_true(res_exc["overall"] == "FAIL", "invalid exception not global FAIL")
        assert_true(res_exc["exit_code"] == 1, "invalid exception exit != 1")

        # In-window crash.
        crash_in = root / "crash_in"
        crash_in.mkdir()
        arch_crash = make_invalid_archive("invalid_crash", dirty6)
        crash_log = arch_crash / "run1.log"
        parsed_crash = parse_log(read_lines(str(crash_log)))
        base_dt = datetime.fromtimestamp(crash_log.stat().st_mtime).replace(
            hour=0, minute=0, second=0, microsecond=0
        )
        crash_ts = (base_dt + timedelta(seconds=(parsed_crash["start_s"] or 0.0) + 30)).timestamp()
        crash_file = crash_in / "fake.crash"
        crash_file.write_text("fake", encoding="utf-8")
        os.utime(crash_file, (crash_ts, crash_ts))
        res_crash = evaluate_archive(str(arch_crash), str(crash_in))
        assert_true(res_crash["overall"] == "FAIL", "in-window crash not FAIL")
        assert_true(res_crash["exit_code"] == 1, "in-window crash exit != 1")
        assert_true(
            any(p.get("code") == "INVALID-CONFIG-SAFETY" for p in res_crash["permanent_failures"]),
            "crash safety code missing",
        )

        # Crash two hours outside window must not count.
        crash_out = root / "crash_out"
        crash_out.mkdir()
        base1 = _synth_session("signoff", 1 * 3600 * 1000, specs)
        dirty1 = [line.replace("v250", "v250+dirty", 1) for line in base1]
        arch_crash_out = make_invalid_archive("invalid_crash_outside", dirty1)
        log_out = arch_crash_out / "run1.log"
        parsed_out = parse_log(read_lines(str(log_out)))
        base_dt_out = datetime.fromtimestamp(log_out.stat().st_mtime).replace(
            hour=0, minute=0, second=0, microsecond=0
        )
        out_ts = (
            base_dt_out + timedelta(seconds=(parsed_out["start_s"] or 0.0) + 7200)
        ).timestamp()
        outside_crash = crash_out / "outside.crash"
        outside_crash.write_text("outside", encoding="utf-8")
        os.utime(outside_crash, (out_ts, out_ts))
        res_outside = evaluate_archive(str(arch_crash_out), str(crash_out))
        assert_true(res_outside["overall"] == "NOT-OBSERVED (incomplete runs)", res_outside["overall"])
        assert_true(res_outside["exit_code"] == 2, "outside crash exit != 2")
        assert_true(not res_outside["permanent_failures"], res_outside["permanent_failures"])

        # Safe INVALID-CONFIG does not poison a complete passing archive.
        full = root / "full_safe_invalid"
        _build_archive(full)
        invalid20 = _synth_session("signoff", 20 * 3600 * 1000, specs)
        invalid20 = [line.replace("v250", "v250+dirty", 1) for line in invalid20]
        _write_lines(full / "run99.log", invalid20)
        _write_ini(full / "run99.ini", "signoff")
        res_full = evaluate_archive(str(full), str(skse))
        assert_true(
            res_full["overall"] == "PASS (GENERIC-CONTEXT v1, C-3B-GENCTX v1)",
            res_full["overall"],
        )
        assert_true(res_full["exit_code"] == 0, "safe invalid full exit != 0")
        assert_true(
            any(e["log"] == "run99.log" for e in res_full["invalid_configs"]),
            "safe invalid not disclosed",
        )
        archive_checks = [
            (arch_e, skse, 1, "FAIL"),
            (arch_exc, skse, 1, "FAIL"),
            (arch_crash, crash_in, 1, "FAIL"),
            (arch_crash_out, crash_out, 2, "NOT-OBSERVED (incomplete runs)"),
            (full, skse, 0, "PASS (GENERIC-CONTEXT v1, C-3B-GENCTX v1)"),
        ]
        for idx, (arch_path, skse_path, exp_code, exp_overall) in enumerate(archive_checks):
            json_path = root / f"archive_check_{idx}.json"
            code_a, out_a, _ = invoke_cli([
                "--archive-dir", str(arch_path), "--skse-dir", str(skse_path),
                "--json", str(json_path),
            ])
            assert_true(
                code_a == exp_code
                and last_line(out_a) == f"VERDICT: {exp_overall}",
                f"archive CLI mismatch idx={idx}",
            )
            loaded_a = json.loads(json_path.read_text(encoding="utf-8"))
            assert_true(
                loaded_a.get("overall") == exp_overall
                and loaded_a.get("exit_code") == exp_code,
                f"archive JSON mismatch idx={idx}",
            )
        return True, {
            "single_invalid": 7,
            "full_date_prefix": fd_res["verdict"],
            "e": res_e["overall"], "exception": res_exc["overall"],
            "crash": res_crash["overall"], "outside": res_outside["overall"],
            "safe_invalid_full": res_full["overall"],
        }

    def case_11(root: Path, skse: Path):
        specs = _class_specs(("a", "b", "c"))
        base_lines = _synth_session("signoff", 4 * 3600 * 1000, specs)
        baseline = write_eval(root, skse, "baseline", base_lines)
        assert_true(baseline["verdict"] == "SESSION-PASS", "baseline not pass")
        reqs = _window_requests(base_lines)
        next_req = max(reqs) + 500

        # (a) Trial 1 aborted refusal: P2 clean, exact code CONTEXT-REFUSED.
        req_abort = reqs[0]
        abort_lines: list[str] = []
        for line in base_lines:
            if not _line_has_request(line, req_abort):
                abort_lines.append(line)
                continue
            phase = _pred_phase(line)
            if "ANIMATION NATIVE PREDICTION" in line:
                if phase in ("gate", "scan"):
                    abort_lines.append(line)
                continue
            if "SIGNOFF WINDOW" in line or "ANIMATION NATIVE QUERY" in line:
                abort_lines.append(line)
                continue
            # Drop context/projection trial rows for this request.
        srows_idx = next(
            i for i, line in enumerate(abort_lines)
            if "SIGNOFF WINDOW" in line and _line_has_request(line, req_abort)
        )
        prefix = _ts_prefix_from_line(abort_lines[srows_idx])
        refused_abort = (
            prefix
            + f"ANIMATION NATIVE PREDICTION actor=00000014 request={req_abort} "
            "source-generation=1 phase=refused scope=real-actor mode=private-shell "
            "event='ActionSheath' reason=private-pre-selftest "
            "prediction-called=false trial=1 trials=3"
        )
        abort_lines.insert(srows_idx + 1, refused_abort)
        res_abort = write_eval(root, skse, "abort_trial1", abort_lines)
        assert_true(res_abort["verdict"] == "FAIL" and res_abort["exit_code"] == 1, "abort not FAIL/1")
        assert_true(not res_abort["p2"], f"abort P2 not empty: {res_abort['p2'][:3]}")
        assert_true(
            res_abort["failure_codes"] == ["CONTEXT-REFUSED"],
            f"abort codes={res_abort['failure_codes']}",
        )

        def abort_after_completed_trials(abort_trial: int) -> list[str]:
            req_for_abort = reqs[abort_trial - 1]
            req_indices = [
                idx for idx, line in enumerate(base_lines)
                if _line_has_request(line, req_for_abort)
            ]
            assert_true(bool(req_indices), f"abort req {req_for_abort} missing")
            start, end = req_indices[0], req_indices[-1]
            assert_true(
                req_indices == list(range(start, end + 1)),
                f"abort req {req_for_abort} not contiguous",
            )
            cut = next(
                idx for idx in range(start, end + 1)
                if "GENERIC CONTEXT APPLY" in base_lines[idx]
                and _field(
                    r"(?<![\w-])trial=(\d+)", base_lines[idx], int
                ) == abort_trial
            )
            kept = base_lines[start:cut]
            assert_true(
                not any(
                    "GENERIC CONTEXT APPLY" in line
                    and _field(r"(?<![\w-])trial=(\d+)", line, int) == abort_trial
                    for line in kept
                ),
                f"aborted trial {abort_trial} has context-applied",
            )
            refused = (
                _ts_prefix_from_line(kept[-1])
                + f"ANIMATION NATIVE PREDICTION actor=00000014 "
                f"request={req_for_abort} source-generation=1 phase=refused "
                "scope=real-actor mode=private-shell event='ActionSheath' "
                "reason=private-pre-selftest prediction-called=false "
                f"trial={abort_trial} trials=3"
            )
            return base_lines[:start] + kept + [refused] + base_lines[end + 1:]

        later_aborts: dict[str, list[str]] = {}
        for abort_trial in (2, 3):
            lines_abort = abort_after_completed_trials(abort_trial)
            res_late_abort = write_eval(
                root, skse, f"abort_trial{abort_trial}", lines_abort
            )
            assert_true(
                res_late_abort["verdict"] == "FAIL"
                and res_late_abort["exit_code"] == 1,
                f"trial {abort_trial} abort not FAIL/1",
            )
            assert_true(
                not res_late_abort["p2"],
                f"trial {abort_trial} abort P2: {res_late_abort['p2'][:3]}",
            )
            assert_true(
                res_late_abort["failure_codes"] == ["CONTEXT-REFUSED"],
                f"trial {abort_trial} abort codes={res_late_abort['failure_codes']}",
            )
            assert_true(
                res_late_abort["counts"]["context_refused"] == 1
                and res_late_abort["counts"]["env_gate_refused"] == 0,
                f"trial {abort_trial} abort counts={res_late_abort['counts']}",
            )
            later_aborts[str(abort_trial)] = res_late_abort["failure_codes"]

        # (b) Environment pre-refusal is disclosed, not fatal.
        env_lines = list(base_lines)
        prefix = _ts_prefix_from_line(env_lines[-1])
        _insert_before_exit(env_lines, [
            prefix + f"ANIMATION NATIVE PREDICTION actor=00000014 request={next_req} "
            "source-generation=1 phase=gate scope=real-actor reason=ok prediction-called=false",
            prefix + f"ANIMATION NATIVE PREDICTION actor=00000014 request={next_req} "
            "source-generation=1 phase=scan scope=real-actor query-event='ActionSheath' "
            "query-source=intent-default-object virtual-context=generic-snapshot",
            prefix + f"ANIMATION NATIVE PREDICTION actor=00000014 request={next_req} "
            "source-generation=1 phase=refused scope=real-actor reason=context-cache-age "
            "prediction-called=false",
        ])
        res_env = write_eval(root, skse, "env_refused", env_lines)
        assert_true(res_env["verdict"] == "SESSION-PASS", res_env["verdict"])
        assert_true(res_env["exit_code"] == 0, "env PASS exit != 0")
        assert_true(not res_env["p2"], f"env P2: {res_env['p2'][:2]}")
        assert_true(res_env["counts"]["env_gate_refused"] == 1, res_env["counts"])
        assert_true(not res_env["failure_codes"], res_env["failure_codes"])

        # Real cache-age refusal shape: NOTE followed directly by no-trial refused.
        cache_lines = list(base_lines)
        req_cache = next_req + 40
        pre = _ts_prefix_from_line(cache_lines[-1])
        _insert_before_exit(cache_lines, [
            pre + f"GENERIC CONTEXT NOTE actor=00000014 request={req_cache} "
            "phase=context-refused reason=context-cache-age "
            "age-ms=10001 epoch=41",
            pre + f"ANIMATION NATIVE PREDICTION actor=00000014 "
            f"request={req_cache} source-generation=1 phase=refused "
            "scope=real-actor mode=private-shell event='' panel-event='' "
            "event-id=-1 reason=context-cache-age prediction-called=false "
            "query-event='' query-event-id=-1 query-source=none",
        ])
        res_cache = write_eval(root, skse, "cache_refused_note", cache_lines)
        assert_true(
            res_cache["verdict"] == "SESSION-PASS"
            and res_cache["exit_code"] == 0,
            f"cache refusal verdict={res_cache['verdict']}",
        )
        assert_true(not res_cache["p2"], f"cache refusal P2: {res_cache['p2'][:3]}")
        assert_true(
            res_cache["counts"]["env_gate_refused"] == 1
            and res_cache["counts"]["context_refused"] == 0,
            f"cache refusal counts={res_cache['counts']}",
        )
        assert_true(not res_cache["failure_codes"], res_cache["failure_codes"])

        # (c) Private/sync failures are permanently CONTEXT-REFUSED.
        priv_details = []
        for idx, reason in enumerate((
            "private-shell-activate-failed",
            "sync-bindings-failed",
            "sync-bindings-failed-timeout",
        )):
            lines = list(base_lines)
            req = next_req + 10 + idx
            pre = _ts_prefix_from_line(lines[-1])
            _insert_before_exit(lines, [
                pre + f"ANIMATION NATIVE PREDICTION actor=00000014 request={req} "
                f"source-generation=1 phase=refused scope=real-actor reason={reason} "
                "prediction-called=false",
            ])
            res = write_eval(root, skse, f"private_{idx}", lines)
            assert_true(res["verdict"] == "FAIL" and res["exit_code"] == 1, f"{reason} not FAIL/1")
            assert_true(not res["p2"], f"{reason} P2: {res['p2'][:2]}")
            assert_true(
                res["failure_codes"] == ["CONTEXT-REFUSED"],
                f"{reason} codes={res['failure_codes']}",
            )
            assert_true(res["counts"]["env_gate_refused"] == 0, f"{reason} counted env")
            priv_details.append(res["failure_codes"])

        # (d) gate-only second request in the same pause is legal.
        gate_lines = list(base_lines)
        req_gate = next_req + 100
        pre = _ts_prefix_from_line(gate_lines[-1])
        _insert_before_exit(gate_lines, [
            pre + f"GENERIC CONTEXT NOTE actor=00000014 request={req_gate} "
            "source-generation=1 phase=subsequent-in-pause epoch=99",
            pre + f"ANIMATION NATIVE PREDICTION actor=00000014 request={req_gate} "
            "source-generation=1 phase=gate scope=real-actor reason=ok prediction-called=false",
        ])
        res_gate = write_eval(root, skse, "gate_only", gate_lines)
        assert_true(res_gate["verdict"] == "SESSION-PASS", res_gate["verdict"])
        assert_true(res_gate["exit_code"] == 0, "gate-only PASS exit != 0")
        assert_true(not res_gate["p2"], f"gate-only P2: {res_gate['p2'][:2]}")
        assert_true(res_gate["counts"]["gate_only"] == 1, res_gate["counts"])
        assert_true(not res_gate["failure_codes"], res_gate["failure_codes"])
        return True, {
            "abort": res_abort["failure_codes"],
            "abort_later": later_aborts,
            "env": res_env["counts"]["env_gate_refused"],
            "cache_refused": res_cache["counts"]["env_gate_refused"],
            "private": priv_details,
            "gate_only": res_gate["counts"]["gate_only"],
        }

    def case_12(root: Path, skse: Path):
        repo = Path(repo_root)
        v249 = repo / "docs/diagnostics/native-query-v249-20261227/run1.log"
        v248 = (
            repo / "docs/diagnostics/native-query-v248-20261227"
            / "CharacterPanel-v248-B-20261227.log"
        )
        if not v248.is_file():
            candidates = []
            for cand in sorted((repo / "docs/diagnostics").glob("native-query-v248-*/*.log")):
                if cand.is_file() and "WORLD REF PROBE" in cand.read_text(
                    encoding="utf-8", errors="replace"
                ):
                    candidates.append(cand)
            if candidates:
                v248 = candidates[0]
        missing = [
            label for label, path in (("v249", v249), ("v248", v248))
            if not path.is_file()
        ]
        if missing:
            return None, {
                "which": ",".join(missing),
                "reason": "archived log not found",
            }

        expected_base = norm_base(
            "animations\\" + "1hm_" + "unequip" + ".hkx"
        )
        details = {}
        for label, path in (("v249", v249), ("v248", v248)):
            parsed = parse_log(read_lines(str(path)))
            wf, groups = check_wref_p2(parsed["wref"])
            assert_true(not wf, f"{label} WREF P2 failures={wf[:2]}")
            extracted = extract_w1(groups, parsed["wref"])
            batches, hetero = build_w1_batches(extracted["segments"])
            assert_true(len(extracted["segments"]) == 2, f"{label} W1 seg count")
            assert_true(
                all(s["main_base"] == expected_base for s in extracted["segments"]),
                f"{label} W1 base mismatch",
            )
            assert_true(
                sorted(s["segment"] for s in extracted["segments"]) == [2, 3],
                f"{label} W1 segments",
            )
            assert_true(
                len({s["seg_key"] for s in extracted["segments"]}) == 1
                and extracted["segments"][0]["seg_key"][2] == 1,
                f"{label} seg_key clustering",
            )
            assert_true(
                len(batches) == 1 and len(batches[0]["segments"]) == 2 and not hetero,
                f"{label} batches",
            )
            assert_true(
                batches[0]["main_base"] == expected_base,
                f"{label} batch base",
            )
            details[label] = {
                "segments": [s["segment"] for s in extracted["segments"]],
                "batches": len(batches),
                "base_match": True,
            }
        return True, details

    def case_13(root: Path, skse: Path):
        specs = _class_specs(("a", "b", "c"))
        base_lines = _synth_session("signoff", 4 * 3600 * 1000, specs)
        req = _window_requests(base_lines)[0]

        def replace_all_ages(lines: list[str], value: int) -> list[str]:
            return [
                re.sub(
                    r"(?<![\w-])cache-age-ms=\S+",
                    f"cache-age-ms={value}",
                    line,
                )
                for line in lines
            ]

        def replace_call_age(lines: list[str], value: int) -> None:
            call_idx, _snap, _rec = _trial_indices(lines, req, 1)
            lines[call_idx] = re.sub(
                r"(?<![\w-])cache-age-ms=\S+",
                f"cache-age-ms={value}",
                lines[call_idx],
                count=1,
            )

        def replace_signoff_age(lines: list[str], value: int) -> None:
            for idx, line in enumerate(lines):
                if "SIGNOFF WINDOW" in line and _line_has_request(line, req):
                    lines[idx] = re.sub(
                        r"(?<![\w-])cache-age-ms=\S+",
                        f"cache-age-ms={value}",
                        line,
                        count=1,
                    )
                    return
            raise AssertionError("SIGNOFF WINDOW line not found")

        def input_source_issues(res: dict[str, Any]) -> list[dict[str, Any]]:
            return [
                issue_item
                for detail in res["perm_details"]
                if detail.get("code") == "INPUT-SOURCE-VIOLATION"
                for issue_item in detail.get("issues", [])
            ]

        res_min = write_eval(
            root, skse, "age_min", replace_all_ages(base_lines, 0)
        )
        assert_true(
            res_min["verdict"] == "SESSION-PASS"
            and res_min["exit_code"] == 0
            and not res_min["failure_codes"],
            f"cache-age-ms=0 not accepted: {res_min['failure_codes']}",
        )

        res_max = write_eval(
            root, skse, "age_max", replace_all_ages(base_lines, CACHE_AGE_MS_MAX)
        )
        assert_true(
            res_max["verdict"] == "SESSION-PASS"
            and res_max["exit_code"] == 0
            and not res_max["failure_codes"],
            f"cache-age-ms={CACHE_AGE_MS_MAX} not accepted: "
            f"{res_max['failure_codes']}",
        )

        lines_call = list(base_lines)
        replace_call_age(lines_call, CACHE_AGE_MS_MAX + 1)
        res_call = write_eval(root, skse, "age_call_above", lines_call)
        assert_true(
            res_call["verdict"] == "FAIL"
            and res_call["exit_code"] == 1
            and not res_call["p2"],
            f"call age above max not FAIL/1: {res_call['failure_codes']}",
        )
        assert_true(
            any(
                item.get("check")
                == f"call cache-age-ms outside 0..{CACHE_AGE_MS_MAX}"
                and item.get("value") == str(CACHE_AGE_MS_MAX + 1)
                for item in input_source_issues(res_call)
            ),
            f"call age above max issue missing: {res_call['perm_details']}",
        )

        lines_signoff = list(base_lines)
        replace_signoff_age(lines_signoff, CACHE_AGE_MS_MAX + 1)
        res_signoff = write_eval(
            root, skse, "age_signoff_above", lines_signoff
        )
        assert_true(
            res_signoff["verdict"] == "FAIL"
            and res_signoff["exit_code"] == 1
            and not res_signoff["p2"],
            f"SIGNOFF age above max not FAIL/1: {res_signoff['failure_codes']}",
        )
        assert_true(
            any(
                item.get("check")
                == f"SIGNOFF WINDOW cache-age-ms outside 0..{CACHE_AGE_MS_MAX}"
                and item.get("value") == str(CACHE_AGE_MS_MAX + 1)
                for item in input_source_issues(res_signoff)
            ),
            f"SIGNOFF age above max issue missing: {res_signoff['perm_details']}",
        )

        res_below = write_eval(
            root, skse, "age_below_min", replace_all_ages(base_lines, -1)
        )
        below_checks = {
            item.get("check") for item in input_source_issues(res_below)
        }
        assert_true(
            res_below["verdict"] == "FAIL"
            and res_below["exit_code"] == 1
            and res_below["failure_codes"] == ["INPUT-SOURCE-VIOLATION"]
            and below_checks
            == {
                f"call cache-age-ms outside 0..{CACHE_AGE_MS_MAX}",
                f"SIGNOFF WINDOW cache-age-ms outside 0..{CACHE_AGE_MS_MAX}",
            },
            f"cache-age-ms=-1 boundary mismatch: {res_below['perm_details']}",
        )

        return True, {
            "min": res_min["verdict"],
            "max": res_max["verdict"],
            "call_above": res_call["failure_codes"],
            "signoff_above": res_signoff["failure_codes"],
            "below_min": res_below["failure_codes"],
        }

    def case_14(root: Path, skse: Path):
        spec_a, spec_b, spec_c, spec_d = _class_specs(("a", "b", "c", "d"))
        assert_true(
            spec_a["key"] == (101, 201, 101)
            and spec_b["key"] == (102, 202, 102)
            and spec_c["key"] == (103, 103, 103)
            and spec_d["key"] == (104, 104, 104),
            "class seg_key fixtures mismatch",
        )
        assert_true(
            spec_a["pre_l"] == spec_b["pre_l"] == 0x00043324
            and spec_a["pre_l"] != spec_a["pre_r"]
            and spec_b["pre_l"] != spec_b["pre_r"],
            "single-hand left-spell fixtures mismatch",
        )
        assert_true(
            spec_c["pre_l"] == spec_c["pre_r"]
            and spec_d["pre_l"] == spec_d["pre_r"],
            "two-hand symmetric hand tuples mismatch",
        )
        eligible = {"trigger-source": "is-unequipping-rise", "paused": 0}
        for r_type, l_type in ((8, 9), (12, 12), (102, 202), (103, 103)):
            row = {**eligible, "r-type": r_type, "l-type": l_type, "r-eq": r_type}
            assert_true(
                is_w1_segment_start_eligible(row),
                f"eligible start rejected r-type={r_type}",
            )
        invalid_starts = [
            {**eligible, "r-type": 8, "r-eq": 0},
            {**eligible, "r-type": 0, "r-eq": 0},
            {**eligible, "r-type": 12, "r-eq": 1},
            {**eligible, "r-type": 102, "r-eq": 101},
            {**eligible, "paused": 1, "r-type": 102, "r-eq": 102},
            {
                "trigger-source": "pause-resume",
                "paused": 0,
                "r-type": 102,
                "r-eq": 102,
            },
        ]
        assert_true(
            all(not is_w1_segment_start_eligible(row) for row in invalid_starts),
            "invalid W1 start accepted",
        )

        assert_true(w1_clock_advances(0.0, 0.0389, 1.0), "staff clock")
        assert_true(w1_clock_advances(1.4667, 0.0, -1.0), "negative clock")
        assert_true(not w1_clock_advances(0.0, 0.0, 1.0), "positive static")
        assert_true(not w1_clock_advances(1.4667, 0.0, 1.0), "positive reverse")
        assert_true(not w1_clock_advances(0.0, 0.0389, -1.0), "negative reverse")
        assert_true(not w1_clock_advances(1.4667, 1.4667, -1.0), "negative static")
        assert_true(not w1_clock_advances(0.0, 1.0, 0.0), "zero-speed clock")
        assert_true(
            not w1_clock_advances(0.0, float("nan"), -1.0),
            "NaN clock",
        )

        n0_specs = _class_specs(("a", "b", "c"))
        n0_lines = _synth_session("n0", 5 * 60 * 1000, n0_specs)
        n0_res = write_eval(
            root,
            skse,
            "rev3_negative_pass",
            n0_lines,
            mode="n0",
            expect_mode="n0",
        )
        assert_true(
            n0_res["verdict"] == "N0-PASS"
            and n0_res["exit_code"] == 0
            and not n0_res["w1_fails"],
            f"negative-direction N0 failed: {n0_res['failure_codes']}",
        )
        assert_true(
            len(n0_res["W1_batches"]) == 3
            and len({b["main_base"] for b in n0_res["W1_batches"]}) == 3,
            "N0 W1 batch heterogeneity",
        )
        c_segments = [
            seg for seg in n0_res["W1_segments"]
            if seg["main_base"] == spec_c["base"]
        ]
        assert_true(
            len(c_segments) == 2
            and all(
                seg["sign"] == -1
                and seg["main_local_enter"] == 1.4667
                and seg["main_local_exit"] == 0.0
                for seg in c_segments
            ),
            f"negative W1 segments mismatch: {c_segments}",
        )

        wrong_lines = list(n0_lines)
        changed = 0
        for idx, line in enumerate(wrong_lines):
            if (
                "WORLD REF PROBE" not in line
                or f"base='{spec_c['base']}'" not in line
                or "speed=-1.0000" not in line
            ):
                continue
            if "phase=clip-enter" in line and "local-time=1.4667" in line:
                wrong_lines[idx] = line.replace(
                    "local-time=1.4667", "local-time=0.0000", 1
                )
                changed += 1
            elif "phase=clip-exit" in line and "local-time=0.0000" in line:
                wrong_lines[idx] = line.replace(
                    "local-time=0.0000", "local-time=1.4667", 1
                )
                changed += 1
        assert_true(changed == 4, f"negative direction mutation count={changed}")
        wrong_res = write_eval(
            root,
            skse,
            "rev3_negative_wrong_direction",
            wrong_lines,
            mode="n0",
            expect_mode="n0",
        )
        clock_fails = [
            item for item in wrong_res["w1_fails"]
            if item.get("code") == "W1-CLOCK-NOT-ADVANCING"
        ]
        assert_true(
            wrong_res["verdict"] == "FAIL"
            and wrong_res["exit_code"] == 1
            and wrong_res["failure_codes"] == ["W1-CLOCK-NOT-ADVANCING"]
            and len(clock_fails) == 2
            and all(
                item.get("sign") == -1
                and item.get("local_enter") == 0.0
                and item.get("local_exit") == 1.4667
                for item in clock_fails
            ),
            f"wrong negative direction not clock failure: {wrong_res['w1_fails']}",
        )

        zero_lines = list(n0_lines)
        zero_changed = 0
        for idx, line in enumerate(zero_lines):
            if (
                "WORLD REF PROBE" in line
                and f"base='{spec_c['base']}'" in line
                and "phase=clip-enter" in line
                and "speed=-1.0000" in line
            ):
                zero_lines[idx] = line.replace(
                    "speed=-1.0000", "speed=0.0000", 1
                )
                zero_changed += 1
        assert_true(zero_changed == 2, f"zero-speed mutation count={zero_changed}")
        zero_res = write_eval(
            root,
            skse,
            "rev3_zero_speed",
            zero_lines,
            mode="n0",
            expect_mode="n0",
        )
        assert_true(
            zero_res["verdict"] == "FAIL"
            and zero_res["exit_code"] == 1
            and zero_res["failure_codes"] == ["W1-ZERO-SPEED"],
            f"zero speed classification mismatch: {zero_res['failure_codes']}",
        )

        float_probe_base = _aux_base("float" + "_probe")

        def float_probe_lines(
            speed_token: str,
            enter_local: str | None,
            exit_local: str | None,
        ) -> list[str]:
            def local_suffix(value: str | None) -> str:
                return "" if value is None else f" local-time={value}"

            return [
                _fmt_ts(1000) + (
                    "WORLD REF PROBE actor=00000014 segment=1 seq=1 "
                    "phase=segment-start t-ms=0 "
                    "trigger-source=is-unequipping-rise r-type=8 l-type=9 "
                    "r-eq=8 l-eq=9 paused=0"
                ),
                _fmt_ts(1010) + (
                    "WORLD REF PROBE actor=00000014 segment=1 seq=2 "
                    "phase=clip-enter t-ms=0 "
                    "trigger-source=is-unequipping-rise r-type=8 l-type=9 "
                    f"r-eq=8 l-eq=9 paused=0 name='FloatProbe' "
                    f"base='{float_probe_base}' speed={speed_token}"
                    f"{local_suffix(enter_local)} mode=0 flags=0x00 oar-path=''"
                ),
                _fmt_ts(1020) + (
                    "WORLD REF PROBE actor=00000014 segment=1 seq=3 "
                    "phase=clip-exit t-ms=500 "
                    "trigger-source=is-unequipping-rise r-type=8 l-type=9 "
                    f"r-eq=0 l-eq=0 paused=0 name='FloatProbe' "
                    f"base='{float_probe_base}' speed={speed_token}"
                    f"{local_suffix(exit_local)} mode=0 flags=0x00 "
                    "oar-path='' lived-ms=500"
                ),
            ]

        def run_float_probe(
            speed_token: str,
            enter_local: str | None,
            exit_local: str | None,
        ) -> tuple[dict[str, Any], dict[str, Any], list[str]]:
            parsed_probe = parse_log(
                float_probe_lines(speed_token, enter_local, exit_local)
            )
            analysis = analyze_w1(parsed_probe)
            clip_rows = [
                row for row in parsed_probe["wref"]
                if row.get("phase") in ("clip-enter", "clip-exit")
            ]
            assert_true(len(clip_rows) == 2, "float probe clip rows mismatch")
            assert_true(
                not analysis["wref_failures"],
                f"float probe WREF P2={analysis['wref_failures']}",
            )
            codes = [item["code"] for item in analysis["failures"]]
            return parsed_probe, {
                "enter": clip_rows[0],
                "exit": clip_rows[1],
            }, codes

        _nan_parsed, nan_rows, nan_codes = run_float_probe(
            "NaN", "0.0000", "1.4667"
        )
        assert_true(
            math.isnan(nan_rows["enter"]["speed"])
            and math.isnan(nan_rows["exit"]["speed"]),
            f"speed=NaN was not preserved: "
            f"{nan_rows['enter']['speed']!r}/{nan_rows['exit']['speed']!r}",
        )
        assert_true(
            nan_codes == ["W1-CLOCK-NOT-ADVANCING"],
            f"speed=NaN classified as {nan_codes}",
        )

        float_probe_count = 1
        float_probe_cases = (
            ("invalid-speed", "not-a-number", "0.0000", "1.4667", "speed"),
            ("inf-speed", "inf", "0.0000", "1.4667", "speed"),
            ("nan-local-enter", "1.0000", "NaN", "1.4667", "enter"),
            ("inf-local-enter", "1.0000", "inf", "1.4667", "enter"),
            ("invalid-local-exit", "1.0000", "0.0000", "bad", "exit"),
            ("missing-local-times", "1.0000", None, None, "both"),
        )
        for label, speed_token, enter_local, exit_local, field_kind in float_probe_cases:
            _parsed_probe, probe_rows, probe_codes = run_float_probe(
                speed_token, enter_local, exit_local
            )
            float_probe_count += 1
            assert_true(
                probe_codes == ["W1-CLOCK-NOT-ADVANCING"],
                f"{label} classified as {probe_codes}",
            )
            if field_kind == "speed":
                assert_true(
                    math.isnan(probe_rows["enter"]["speed"])
                    and math.isnan(probe_rows["exit"]["speed"]),
                    f"{label} speed was not normalized to NaN",
                )
            elif field_kind == "enter":
                assert_true(
                    math.isnan(probe_rows["enter"]["local-time"]),
                    f"{label} enter local-time was not NaN",
                )
            elif field_kind == "exit":
                assert_true(
                    math.isnan(probe_rows["exit"]["local-time"]),
                    f"{label} exit local-time was not NaN",
                )
            else:
                assert_true(
                    math.isnan(probe_rows["enter"]["local-time"])
                    and math.isnan(probe_rows["exit"]["local-time"]),
                    f"{label} missing local-time was not NaN",
                )

        _zero_probe_parsed, zero_probe_rows, zero_probe_codes = run_float_probe(
            "0.0000", "0.0000", "1.4667"
        )
        assert_true(
            zero_probe_rows["enter"]["speed"] == 0.0
            and zero_probe_rows["exit"]["speed"] == 0.0
            and zero_probe_codes == ["W1-ZERO-SPEED"],
            f"literal speed=0 probe mismatch: {zero_probe_codes}",
        )

        hands_lines = _synth_session(
            "signoff",
            6 * 3600 * 1000,
            _class_specs(("a", "c")),
        )
        for spec in (spec_a, spec_c):
            req = _first_request_with_base(hands_lines, spec["base"])
            call_idx, _snap, _recs = _trial_indices(hands_lines, req, 1)
            hands = f"({spec['pre_r']:08x},{spec['pre_l']:08x})"
            query_lines = [
                line for line in hands_lines
                if _line_has_request(line, req)
                and "ANIMATION NATIVE QUERY" in line
            ]
            assert_true(
                f"source-hands={hands}" in query_lines[0]
                and f"pre-hands={hands}" in hands_lines[call_idx],
                f"hands tuple fixture mismatch for {spec['name']}: {hands}",
            )

        out_msgs = []
        for seq, (r_type, r_eq) in enumerate(((8, 0), (0, 0), (12, 1)), start=1):
            out_msgs.append(
                f"segment={seq} seq={seq} phase=segment-start t-ms=0 "
                "trigger-source=is-unequipping-rise "
                f"r-type={r_type} l-type={r_type} r-eq={r_eq} "
                f"l-eq={r_eq} paused=0"
            )
        out_lines = [
            _fmt_ts(100 + idx * 10) + "WORLD REF PROBE actor=00000014 " + msg
            for idx, msg in enumerate(out_msgs)
        ]
        out_parsed = parse_log(out_lines)
        out_wf, out_groups = check_wref_p2(out_parsed["wref"])
        out_ext = extract_w1(out_groups, out_parsed["wref"])
        assert_true(not out_wf, f"out-of-scope WREF P2: {out_wf}")
        assert_true(
            not out_ext["segments"]
            and not out_ext["no_transition"]
            and [item["segment"] for item in out_ext["out_of_scope"]] == [1, 2, 3],
            f"out-of-scope classification mismatch: {out_ext['out_of_scope']}",
        )

        staff_idle = norm_base(
            "Animations\\" + "Staff" + "Right_Idle.hkx"
        )
        cross_idle = norm_base(
            "Animations\\DLC01\\" + "Cross" + "Bow_" + "IdleHeld.hkx"
        )
        staff_action = _action_base(_kind_map()["b"])
        cross_action = _action_base(_kind_map()["c"])
        reequip_action = _aux_base("r" + "e" + "equip")
        fallback_action = _aux_base("fall" + "back")

        raw_msgs: list[str] = []
        raw_seq = 0

        def add_raw(
            seg: int,
            phase: str,
            t_ms: int,
            common: tuple[int, int, int, int],
            *,
            r_eq: int | None = None,
            l_eq: int | None = None,
            base: str | None = None,
            name: str = "",
            speed: float = 0.0,
            local_time: float = 0.0,
            lived_ms: int | None = None,
        ) -> None:
            nonlocal raw_seq
            raw_seq += 1
            r_type, l_type, default_r_eq, default_l_eq = common
            row_r_eq = default_r_eq if r_eq is None else r_eq
            row_l_eq = default_l_eq if l_eq is None else l_eq
            msg = (
                f"segment={seg} seq={raw_seq} phase={phase} t-ms={t_ms} "
                "trigger-source=is-unequipping-rise "
                f"r-type={r_type} l-type={l_type} "
                f"r-eq={row_r_eq} l-eq={row_l_eq} paused=0"
            )
            if base is not None:
                msg += (
                    f" name='{name}' base='{base}' speed={speed:.4f} "
                    f"local-time={local_time:.4f} oar-path=''"
                )
            if lived_ms is not None:
                msg += f" lived-ms={lived_ms}"
            raw_msgs.append(msg)

        staff_ctx = (8, 9, 8, 9)
        cross_ctx = (12, 12, 12, 12)
        idle_only_ctx = (103, 103, 103, 103)
        fallback_ctx = (105, 205, 105, 9)

        add_raw(1, "segment-start", 0, staff_ctx)
        add_raw(
            1, "clip-enter", 0, staff_ctx, base=staff_idle,
            name="IdlePtr", speed=1.0, local_time=0.0,
        )
        add_raw(
            1, "clip-exit", 400, staff_ctx, r_eq=0, l_eq=0,
            base=staff_idle, name="IdlePtr", speed=1.0,
            local_time=2.0, lived_ms=400,
        )
        add_raw(
            1, "clip-enter", 500, staff_ctx, base=staff_action,
            name="StaffMotion", speed=1.0, local_time=0.0,
        )
        add_raw(
            1, "clip-exit", 1000, staff_ctx, r_eq=0, l_eq=0,
            base=staff_action, name="StaffMotion", speed=1.0,
            local_time=0.0389, lived_ms=500,
        )
        add_raw(
            1, "clip-enter", 1300, staff_ctx, r_eq=0, l_eq=0,
            base=reequip_action, name="ReequipMotion", speed=1.0,
            local_time=0.0,
        )
        add_raw(
            1, "clip-exit", 1800, staff_ctx, r_eq=8, l_eq=9,
            base=reequip_action, name="ReequipMotion", speed=1.0,
            local_time=1.0, lived_ms=500,
        )
        add_raw(
            1, "idle-stable", 2000, staff_ctx, r_eq=0, l_eq=0,
            base=staff_idle, name="IdlePtr", speed=1.0, local_time=3.0,
        )

        add_raw(2, "segment-start", 0, cross_ctx)
        add_raw(
            2, "clip-enter", 0, cross_ctx, base=cross_idle,
            name="IdlePtr", speed=1.0, local_time=0.0,
        )
        add_raw(
            2, "clip-exit", 400, cross_ctx, r_eq=0, l_eq=0,
            base=cross_idle, name="IdlePtr", speed=1.0,
            local_time=2.0, lived_ms=400,
        )
        add_raw(
            2, "clip-enter", 500, cross_ctx, base=cross_action,
            name="CrossMotion", speed=-1.0, local_time=1.4667,
        )
        add_raw(
            2, "clip-exit", 1000, cross_ctx, r_eq=0, l_eq=0,
            base=cross_action, name="CrossMotion", speed=-1.0,
            local_time=0.0, lived_ms=500,
        )
        add_raw(
            2, "clip-enter", 1300, cross_ctx, r_eq=0, l_eq=0,
            base=cross_action, name="CrossMotion", speed=1.0,
            local_time=0.0,
        )
        add_raw(
            2, "clip-exit", 1800, cross_ctx, r_eq=12, l_eq=12,
            base=cross_action, name="CrossMotion", speed=1.0,
            local_time=1.4667, lived_ms=500,
        )
        add_raw(
            2, "idle-stable", 2000, cross_ctx, r_eq=0, l_eq=0,
            base=cross_idle, name="IdlePtr", speed=1.0, local_time=4.0,
        )

        add_raw(3, "segment-start", 0, idle_only_ctx)
        add_raw(
            3, "clip-enter", 0, idle_only_ctx, base=cross_idle,
            name="IdlePtr", speed=1.0, local_time=0.0,
        )
        add_raw(
            3, "clip-exit", 400, idle_only_ctx, r_eq=0, l_eq=0,
            base=cross_idle, name="IdlePtr", speed=1.0,
            local_time=2.0, lived_ms=400,
        )
        add_raw(
            3, "idle-stable", 500, idle_only_ctx, r_eq=0, l_eq=0,
            base=cross_idle, name="IdlePtr", speed=1.0, local_time=3.0,
        )

        add_raw(4, "segment-start", 0, fallback_ctx)
        add_raw(
            4, "clip-enter", 0, fallback_ctx, r_eq=0, l_eq=0,
            base=fallback_action, name="FallbackMotion", speed=1.0,
            local_time=0.0,
        )
        add_raw(
            4, "clip-exit", 500, fallback_ctx, r_eq=105, l_eq=9,
            base=fallback_action, name="FallbackMotion", speed=1.0,
            local_time=1.0, lived_ms=500,
        )
        add_raw(
            4, "idle-stable", 700, fallback_ctx, r_eq=0, l_eq=0,
            base=staff_idle, name="IdlePtr", speed=1.0, local_time=4.0,
        )

        raw_lines = [
            _fmt_ts(1000 + idx * 10) + "WORLD REF PROBE actor=00000014 " + msg
            for idx, msg in enumerate(raw_msgs)
        ]
        raw_parsed = parse_log(raw_lines)
        raw_wf, raw_groups = check_wref_p2(raw_parsed["wref"])
        raw_ext = extract_w1(raw_groups, raw_parsed["wref"])
        assert_true(not raw_wf, f"REV-3 W1 fixture P2 failures: {raw_wf}")
        assert_true(
            staff_idle in raw_ext["all_idle_bases"]
            and cross_idle in raw_ext["all_idle_bases"],
            f"dynamic idle bases missing: {raw_ext['all_idle_bases']}",
        )
        assert_true(
            is_transition_candidate(staff_idle)
            and not is_transition_candidate(staff_idle, raw_ext["all_idle_bases"])
            and is_transition_candidate(cross_idle)
            and not is_transition_candidate(cross_idle, raw_ext["all_idle_bases"]),
            "dynamic idle candidate exclusion mismatch",
        )
        for leaf in IDLE_LEAF_EXACT:
            assert_true(
                not is_transition_candidate("animations\\" + leaf, set()),
                f"fixed idle accepted: {leaf}",
            )
        for legacy_idle in (
            "animations\\" + "mt_" + "idle_custom.hkx",
            "animations\\" + "scar_" + "custom.hkx",
        ):
            assert_true(
                not is_transition_candidate(legacy_idle, set()),
                f"legacy idle prefix accepted: {legacy_idle}",
            )
        raw_by_seg = {seg["segment"]: seg for seg in raw_ext["segments"]}
        assert_true(
            set(raw_by_seg) == {1, 2, 4},
            f"raw W1 segments={sorted(raw_by_seg)}",
        )
        assert_true(
            raw_by_seg[1]["main_base"] == staff_action
            and raw_by_seg[1]["seg_key"] == (8, 9, 8)
            and raw_by_seg[1]["sign"] == 1
            and raw_by_seg[1]["main_local_enter"] == 0.0
            and raw_by_seg[1]["main_local_exit"] == 0.0389,
            f"staff structural selection mismatch: {raw_by_seg[1]}",
        )
        assert_true(
            raw_by_seg[2]["main_base"] == cross_action
            and raw_by_seg[2]["seg_key"] == (12, 12, 12)
            and raw_by_seg[2]["sign"] == -1
            and raw_by_seg[2]["main_local_enter"] == 1.4667
            and raw_by_seg[2]["main_local_exit"] == 0.0,
            f"crossbow structural selection mismatch: {raw_by_seg[2]}",
        )
        assert_true(
            raw_by_seg[4]["main_base"] == fallback_action,
            f"base-candidate fallback mismatch: {raw_by_seg[4]}",
        )
        raw_fails = w1_segment_failures(raw_ext, [], [])
        assert_true(
            len(raw_fails) == 1
            and raw_fails[0]["code"] == "W1-NO-TRANSITION"
            and raw_fails[0]["segment"] == 3,
            f"dynamic-idle-only segment failures={raw_fails}",
        )

        base_seg = copy.deepcopy(raw_by_seg[1])
        other_base = copy.deepcopy(base_seg)
        other_base["segment"] = 90
        other_base["segments"] = [90]
        other_base["start_line"] = base_seg["end_line"] + 10
        other_base["end_line"] = other_base["start_line"] + 5
        other_base["main_base"] = cross_action
        hetero_batches, hetero_fails = build_w1_batches([base_seg, other_base])
        assert_true(
            len(hetero_batches) == 1
            and any(item.get("code") == "W1-HETEROGENEOUS" for item in hetero_fails),
            f"base heterogeneity missed: {hetero_fails}",
        )
        other_sign = copy.deepcopy(other_base)
        other_sign["main_base"] = base_seg["main_base"]
        other_sign["main_speed"] = -1.0
        other_sign["sign"] = -1
        _batches, sign_fails = build_w1_batches([base_seg, other_sign])
        assert_true(
            any(item.get("code") == "W1-HETEROGENEOUS" for item in sign_fails),
            f"sign heterogeneity missed: {sign_fails}",
        )

        return True, {
            "eligibility": "structural",
            "clock": "direction-aware",
            "negative_n0": n0_res["verdict"],
            "wrong_direction": wrong_res["failure_codes"],
            "zero_speed": zero_res["failure_codes"],
            "nan_probe": nan_codes,
            "float_probe_cases": float_probe_count + 1,
            "zero_raw_probe": zero_probe_codes,
            "dynamic_idle": True,
            "structural_main": [staff_action, cross_action],
            "fallback_main": fallback_action,
            "heterogeneous": True,
        }

    def case_15(root: Path, skse: Path):
        # Exercise the parser, both idle sets and the session verdict. Real
        # idle evidence must still win if the same resource is observed twice.
        base = _aux_base("motion")
        stable = {"phase": "idle-stable", "base": base}
        for cds, iuneq in ((10, 0), (11, 0), (12, 0), (2, 1), (None, 1)):
            row = dict(stable, cds=cds, iuneq=iuneq)
            assert_true(not is_idle_evidence(row), f"transition classified as idle: {row}")
            actual = dict(stable, cds=2, iuneq=0)
            both = extract_w1({}, [row, actual])
            assert_true(norm_base(base) in both["all_idle_bases"], "genuine idle lost")
        assert_true(is_idle_evidence(stable), "legacy stable evidence dropped")

        folder = Path(repo_root) / "docs/diagnostics/native-query-v250-20261227"
        def replay(name: str, mode: str):
            return evaluate_session(str(folder / (name + ".log")), str(folder / (name + ".ini")),
                                    mode, str(skse))

        baseline = replay("run0-n0", "n0")
        run = replay("run1", "signoff")
        assert_true(baseline["verdict"] == "N0-PASS", "N0 changed")
        assert_true(run["verdict"] == "SESSION-NOT-OBSERVED" and run["exit_code"] == 2,
                    f"unexpected REV4 replay: {run['verdict']} {run['failure_codes']}")
        assert_true(len(run["transition_stable_lines"]) == 18
                    and run["counts"]["W1_segments"] == 9
                    and run["counts"]["effective_W1_batches"] == 3
                    and run["counts"]["valid_windows"] == 4
                    and run["counts"]["env_gate_refused"] == 2
                    and run["counts"]["w1_missing_ref"] == 0, str(run["counts"]))
        for batch in run["W1_batches"]:
            reference = baseline["B_N0_refs"][tuple(batch["seg_key"])]
            assert_true((batch["main_base"], batch["sign"]) == tuple(reference[:2]),
                        "resource or direction differs from N0")
            assert_true(batch["main_base"] not in batch["w2_idle_union"],
                        "transition leaked into segment idles")
        return True, {"archived": "REV4", "replay": run["verdict"], "valid_windows": 4}

    run_case("case 01 full N0 + 3 SIGNOFF + 4-Block holdout PASS", case_01)
    run_case("case 02 missing/empty holdout, core-only and insufficient core", case_02)
    run_case("case 03 WINDOW-MISMATCH and rerun non-reversal", case_03)
    run_case("case 04 HELD-OUT-FAIL non-reversal", case_04)
    run_case("case 05 negative sign + meta-test + pure PRED-W1", case_05)
    run_case("case 06 TRIAL-DIVERGENT (weight/count/returned) + multiset", case_06)
    run_case("case 07 INPUT-SOURCE-VIOLATION", case_07)
    run_case("case 08 duplicate epoch + duplicate session logs", case_08)
    run_case("case 09 P-3 variants + no-when control + circuit-open", case_09)
    run_case("case 10 INVALID-CONFIG and safety gates", case_10)
    run_case("case 11 refusal classification exactness", case_11)
    run_case("case 12 real v249/v248 smoke", case_12)
    run_case("case 13 cache-age-ms boundary 0..10000", case_13)
    run_case("case 14 REV-3 W1 eligibility, clocks, structure and idle", case_14)
    run_case("case 15 REV-5 stable transitions and archived N0/run1", case_15)

    failed = [r for r in results if not r["ok"] and not r["skipped"]]
    return not failed, results


def _json_key(value: Any) -> str:
    if isinstance(value, tuple):
        return ",".join("null" if x is None else str(x) for x in value)
    return str(value)


def _json_safe(value: Any) -> Any:
    if isinstance(value, dict):
        return {
            _json_key(key): _json_safe(val)
            for key, val in value.items()
        }
    if isinstance(value, (set, frozenset)):
        return [
            _json_safe(item)
            for item in sorted(value, key=lambda x: repr(x))
        ]
    if isinstance(value, (list, tuple)):
        return [_json_safe(item) for item in value]
    if isinstance(value, datetime):
        return value.isoformat()
    return value


def _write_json(path: str, payload: dict[str, Any]) -> None:
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(
            _json_safe(payload),
            f,
            ensure_ascii=False,
            indent=2,
            default=str,
        )
        f.write("\n")


def _format_seg_key(key: Any) -> str:
    if isinstance(key, (tuple, list)) and len(key) == 3:
        return f"({key[0]},{key[1]},{key[2]})"
    return str(key)


def _compact_failure_detail(detail: Any) -> Any:
    if not isinstance(detail, dict):
        return detail
    keep_keys = (
        "code", "check", "request", "line_no", "line_P", "segment", "seg_key",
        "batch_id", "trial", "trials", "expected", "reason", "subcodes",
        "subreasons", "refused_line", "srows_line", "call_line",
        "expected_line", "files", "source_hand", "source_hands",
        "trial_signatures", "count", "counts", "values", "wb_seg_key",
        "wb_main_base", "wb_sign", "failure_codes", "epoch", "occurrences",
        "start_line", "end_line", "bases", "signs", "instances",
        "main_base", "main_speed", "sign", "local_enter", "local_exit", "issues",
    )
    out: dict[str, Any] = {}
    for key in keep_keys:
        if key in detail:
            if key == "trials" and not isinstance(detail[key], int):
                continue
            out[key] = detail[key]
    collected_lines: set[int] = set()
    for key in (
        "line_no", "line_P", "refused_line", "srows_line", "call_line",
        "start_line", "end_line",
    ):
        val = detail.get(key)
        if isinstance(val, int):
            collected_lines.add(val)
    for key in ("lines", "line_numbers"):
        vals = detail.get(key)
        if isinstance(vals, list):
            for item in vals:
                if isinstance(item, int):
                    collected_lines.add(item)
                elif isinstance(item, dict) and isinstance(item.get("line_no"), int):
                    collected_lines.add(item["line_no"])
    occurrences = detail.get("occurrences")
    if isinstance(occurrences, list):
        for item in occurrences:
            if isinstance(item, dict) and isinstance(item.get("line_no"), int):
                collected_lines.add(item["line_no"])
    if collected_lines:
        out["line_numbers"] = sorted(collected_lines)
    return out


def print_session_summary(res: dict[str, Any]) -> None:
    print("=" * 78)
    print(f"Log: {res.get('log')}")
    print(f"INI: {res.get('ini')}")
    print(
        f"Mode: derived={res.get('derived_mode')} effective={res.get('effective_mode')} "
        f"requested={res.get('expect_mode')}"
    )
    if res.get("config_mismatches"):
        print(f"Config mismatches ({len(res['config_mismatches'])}):")
        for item in res["config_mismatches"][:12]:
            print(f"  {item}")
        print(
            f"Global safety: {'PASS' if res.get('global_safety_ok') else 'FAIL'} "
            f"(issues={len(res.get('global_safety_issues', []))})"
        )
    else:
        c = res.get("counts", {})
        print(
            "Counts: "
            f"pred={c.get('pred')} signoff={c.get('signoff')} "
            f"W1_segments={c.get('W1_segments')} W1_batches={c.get('W1_batches')} "
            f"effective_W1_batches={c.get('effective_W1_batches')}"
        )
        print(
            "Windows: "
            f"prediction={c.get('prediction_windows')} valid={c.get('valid_windows')} "
            f"gate_only={c.get('gate_only')} "
            f"ENV-GATE-REFUSED={c.get('env_gate_refused')} "
            f"CONTEXT-REFUSED={c.get('context_refused')} "
            f"w1_missing_ref={c.get('w1_missing_ref')} "
            f"W1-CONTEXT-MIXUP={c.get('w1_context_mixup')}"
        )
        print(
            "L1: "
            f"{'PASS' if res.get('l1_ok') else 'FAIL'} "
            f"(P-2={len(res.get('p2', []))}, P-3={len(res.get('p3', []))}, "
            f"P-5={len(res.get('p5', []))}, "
            f"duplicate_epoch={len(res.get('duplicate_epoch', []))})"
        )
        print(
            f"W1: {'PASS' if not res.get('w1_fails') else 'FAIL'} "
            f"(failures={len(res.get('w1_fails', []))})"
        )
        print("REV5: stable rows excluded from idle evidence="
              f"{len(res.get('transition_stable_lines', []))}")
        if res.get("B_N0_refs") or res.get("verdict") == "N0-PASS":
            print("B_N0_refs:")
            for key, value in res["B_N0_refs"].items():
                print(f"  {_format_seg_key(key)} -> {value}")
        if res.get("B_N0_conflicts"):
            print(f"B_N0_conflicts: {res['B_N0_conflicts']}")
        if res.get("N0_requirements"):
            req = res["N0_requirements"]
            print(
                "N0_requirements: "
                f"effective_W1_batches={req.get('effective_W1_batches')}/"
                f"{req.get('required_batches')} "
                f"distinct_main_bases={req.get('distinct_main_bases')}/"
                f"{req.get('required_distinct_bases')}"
            )
            if res.get("verdict") == "N0-NOT-OBSERVED":
                reasons = req.get("unmet_reasons") or ["requirements unmet"]
                print(f"N0-NOT-OBSERVED reason: {'; '.join(reasons)}")
        if res.get("N0_segments"):
            print("N0_segments:")
            for item in res["N0_segments"]:
                print(
                    f"  segment={item.get('segment')} "
                    f"seg_key={_format_seg_key(item.get('seg_key'))} "
                    f"main_base={item.get('main_base')} "
                    f"sign={item.get('sign')} "
                    f"effective_batch={item.get('effective_batch')}"
                )
        if res.get("Keys"):
            print(f"Keys({len(res['Keys'])}): {[_format_seg_key(k) for k in res['Keys']]}")
            for key in res["Keys"]:
                print(
                    f"  {_format_seg_key(key)}: base={res['KeyBaseMap'].get(key)} "
                    f"sign={res['KeySignMap'].get(key)} "
                    f"valid_windows={res['key_valid_window_counts'].get(key)}"
                )
        elif res.get("key_valid_window_counts"):
            print(
                "Observed seg_key valid-window counts: "
                f"{ {_format_seg_key(k): v for k, v in res['key_valid_window_counts'].items()} }"
            )
        if res.get("seg_key_labels"):
            print(f"seg_key_labels ({res.get('seg_key_label_basis')}):")
            for key, label in res["seg_key_labels"].items():
                print(f"  {label} -> {_format_seg_key(key)}")
        print(
            f"node_name_match={res.get('node_name_match')} "
            f"windows={res.get('node_name_match_windows')} "
            f"records={res.get('node_name_match_records')}"
        )
        if res.get("failure_codes"):
            print(f"Failure codes: {res['failure_codes']}")
        if res.get("failure_subcodes"):
            print(f"Failure subcodes: {res['failure_subcodes']}")
        for detail in res.get("perm_details", []):
            print(f"  failure detail: {_compact_failure_detail(detail)}")
        for detail in res.get("p2", []):
            print(f"  P-2 detail: {_compact_failure_detail(detail)}")
        for detail in res.get("p3", []) + res.get("p5", []):
            print(f"  safety detail: {_compact_failure_detail(detail)}")
    print(f"SESSION VERDICT: {res['verdict']}")


def print_archive_summary(res: dict[str, Any]) -> None:
    print("=" * 78)
    print(f"Archive: {res.get('archive_dir')}")
    print(f"SKSE dir: {res.get('skse_dir')}")
    print(
        f"generic_core_pass={res.get('generic_core_pass')} "
        f"holdout_pass={res.get('holdout_pass')} "
        f"n0_process_pass={res.get('n0_process_pass')} "
        f"allow_missing_holdout={res.get('allow_missing_holdout')}"
    )
    print("Sessions:")
    for entry in res.get("sessions", []):
        extra = ""
        if entry.get("invalid_reason"):
            extra = f" ({entry['invalid_reason']})"
        codes = entry.get("failure_codes") or []
        code_text = f" codes={codes}" if codes else ""
        print(
            f"  [{entry.get('role')}] {entry.get('log')}: "
            f"{entry.get('verdict')}{extra}{code_text}"
        )
    if res.get("invalid_configs"):
        print(f"Invalid-config disclosures ({len(res['invalid_configs'])}):")
        for entry in res["invalid_configs"]:
            reason = (
                f" ({entry['invalid_reason']})"
                if entry.get("invalid_reason")
                else ""
            )
            print(
                f"  {entry.get('log')}: INVALID-CONFIG{reason} "
                f"global_safety_ok={entry.get('global_safety_ok')}"
            )
    if res.get("permanent_failures"):
        print("Permanent failures:")
        for failure in res["permanent_failures"]:
            code = failure.get("code")
            names = (
                failure.get("file_names")
                or ([failure.get("file_name")] if failure.get("file_name") else None)
                or failure.get("files")
            )
            if code in ("HELD-OUT-FAIL", "SESSION-FAIL"):
                print(
                    f"  {code} file={failure.get('file_name')} "
                    f"codes={failure.get('session_failure_codes')} "
                    f"subcodes={failure.get('session_failure_subcodes')}"
                )
                for detail in failure.get("perm_details", []):
                    print(
                        "    failure detail: "
                        f"{_compact_failure_detail(detail)}"
                    )
                for detail in failure.get("p2", []):
                    print(
                        "    P-2 detail: "
                        f"{_compact_failure_detail(detail)}"
                    )
                for detail in failure.get("p3", []) + failure.get("p5", []):
                    print(
                        "    safety detail: "
                        f"{_compact_failure_detail(detail)}"
                    )
                for detail in failure.get("w1_fails", []):
                    print(
                        "    W1 detail: "
                        f"{_compact_failure_detail(detail)}"
                    )
            elif code == "DUPLICATE-SESSION-LOG":
                print(
                    f"  DUPLICATE-SESSION-LOG kind={failure.get('kind')} "
                    f"files={names}"
                )
            else:
                compact = {
                    key: value
                    for key, value in failure.items()
                    if key not in (
                        "code", "perm_details", "p2", "p3", "p5",
                        "w1_fails",
                    )
                }
                print(f"  {code}: {compact}")
    print("N0_SegKeys:")
    for key in res.get("N0_SegKeys", []):
        value = res.get("N0_merged_refs", {}).get(key)
        print(f"  {_format_seg_key(key)} -> {value}")
    print(f"K3 candidates ({len(res.get('K3_candidates', []))}):")
    for combo in res.get("K3_candidates", []):
        print(f"  {[_format_seg_key(k) for k in combo]}")
    print(f"Selected K3: {[_format_seg_key(k) for k in (res.get('selected_K3') or [])]}")
    if res.get("selected_holdout"):
        print(f"Selected holdout: {res['selected_holdout']}")
    if res.get("matched_holdout_keys"):
        print(
            f"Matched holdout extra keys: "
            f"{[_format_seg_key(k) for k in res['matched_holdout_keys']]}"
        )
    if res.get("seg_key_labels"):
        print(f"seg_key_labels ({res.get('seg_key_label_basis')}):")
        for key, label in res["seg_key_labels"].items():
            print(f"  {label} -> {_format_seg_key(key)}")
    missing = res.get("missing", {})
    print(
        "Coverage: "
        f"N0-PASS={missing.get('N0_PASS_sessions')} "
        f"N0_SegKeys={missing.get('N0_SegKeys_count')} "
        f"formal_SESSION-PASS={missing.get('formal_SESSION_PASS_sessions')} "
        f"holdout_SESSION-PASS={missing.get('holdout_SESSION_PASS_sessions')}"
    )
    if missing.get("formal_key_SESSION_PASS_file_counts"):
        print("Formal key file counts:")
        for item in missing["formal_key_SESSION_PASS_file_counts"]:
            print(
                f"  {_format_seg_key(item['seg_key'])}: "
                f"{item['formal_SESSION_PASS_files']}"
            )
    print(f"VERDICT: {res['overall']}")


class _CliUsageError(Exception):
    pass


class _ArgumentParser(argparse.ArgumentParser):
    def error(self, message: str) -> None:
        raise _CliUsageError(message)


def main(argv: list[str] | None = None) -> int:
    ap = _ArgumentParser(
        description="v250 (C-3B-GENCTX v1) offline verdict tool"
    )
    ap.add_argument("--session", help="Single session log path")
    ap.add_argument("--ini", help="Paired session INI copy path")
    ap.add_argument(
        "--expect-mode",
        choices=["n0", "signoff"],
        default=None,
        help="Expected mode for --session (default: infer from INI)",
    )
    ap.add_argument(
        "--archive-dir",
        help="Archive directory containing run*.log and paired .ini files",
    )
    ap.add_argument(
        "--allow-missing-holdout",
        action="store_true",
        help="Allow core-only PASS when holdout has not passed",
    )
    ap.add_argument(
        "--skse-dir",
        default=None,
        help="SKSE directory for .crash checks",
    )
    ap.add_argument(
        "--json",
        default=None,
        metavar="OUT",
        help="Write JSON details to OUT",
    )
    ap.add_argument(
        "--self-test",
        action="store_true",
        help="Run built-in self-tests and exit",
    )

    try:
        args = ap.parse_args(argv)
    except _CliUsageError as exc:
        ap.print_usage(sys.stderr)
        print(f"ERROR: {exc}", file=sys.stderr)
        return 4

    def usage_error(message: str) -> int:
        ap.print_usage(sys.stderr)
        print(f"ERROR: {message}", file=sys.stderr)
        return 4

    script_path = Path(__file__).resolve()
    repo_root = str(script_path.parent.parent)

    if args.self_test:
        if any((
            args.session,
            args.ini,
            args.expect_mode,
            args.archive_dir,
            args.allow_missing_holdout,
            args.json,
        )):
            return usage_error("--self-test cannot be combined with other modes")
        ok, results = run_self_tests(repo_root)
        passed = [
            r for r in results
            if r.get("ok") and not r.get("skipped")
        ]
        if ok:
            print(f"SELF-TEST PASS ({len(passed)} cases)")
            return 0
        print(
            f"SELF-TEST FAIL ({len(passed)}/{len(results)} passed)"
        )
        return 1

    has_session = bool(args.session)
    has_archive = bool(args.archive_dir)
    if has_session and has_archive:
        return usage_error("--session and --archive-dir are mutually exclusive")
    if not has_session and not has_archive:
        return usage_error("one of --session or --archive-dir is required")

    if has_session:
        if not args.ini:
            return usage_error("--session requires --ini")
        if args.allow_missing_holdout:
            return usage_error("--allow-missing-holdout only applies to --archive-dir")
        if not os.path.isfile(args.session):
            print(f"ERROR: session log not found: {args.session}", file=sys.stderr)
            return 4
        if not os.path.isfile(args.ini):
            print(f"ERROR: INI file not found: {args.ini}", file=sys.stderr)
            return 4
        try:
            res = evaluate_session(
                args.session,
                args.ini,
                expect_mode=args.expect_mode,
                skse_dir=args.skse_dir,
            )
            if args.json:
                try:
                    _write_json(args.json, res)
                except OSError as exc:
                    print(f"ERROR: cannot write JSON: {exc}", file=sys.stderr)
                    return 4
            print_session_summary(res)
            return res["exit_code"]
        except OSError as exc:
            print(f"ERROR: file access failed: {exc}", file=sys.stderr)
            return 4

    if args.ini or args.expect_mode:
        return usage_error("--ini/--expect-mode only apply to --session")
    if not os.path.isdir(args.archive_dir):
        print(f"ERROR: archive directory not found: {args.archive_dir}", file=sys.stderr)
        return 4
    try:
        res = evaluate_archive(
            args.archive_dir,
            skse_dir=args.skse_dir,
            allow_missing_holdout=args.allow_missing_holdout,
        )
        if args.json:
            try:
                _write_json(args.json, res)
            except OSError as exc:
                print(f"ERROR: cannot write JSON: {exc}", file=sys.stderr)
                return 4
        print_archive_summary(res)
        return res["exit_code"]
    except OSError as exc:
        print(f"ERROR: file access failed: {exc}", file=sys.stderr)
        return 4


if __name__ == "__main__":
    sys.exit(main())
