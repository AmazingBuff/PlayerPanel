#!/usr/bin/env python3
"""Archive one Skyrim session, run the v250 verdict, then optionally switch INI."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

DEFAULT_SKSE_DIR = (
    Path.home() / "Documents" / "My Games" / "Skyrim Special Edition" / "SKSE"
)
DEFAULT_TEMPLATE_DIR = Path(__file__).resolve().parent

TOP_RUN_BASE_RE = re.compile(r"^run(\d+)\.(?:log|ini|verdict\.json|verdict\.txt)$")
N0_BASE_RE = re.compile(r"^run0-n0\.(?:log|ini|verdict\.json|verdict\.txt)$")
HOLDOUT_BASE_RE = re.compile(
    r"^run-holdout(?:-(\d+))?\.(?:log|ini|verdict\.json|verdict\.txt)$"
)

EXPECTED_TEMPLATE_VALUES = {
    "NativeQueryPredictionProbe": {"n0": b"false", "genctx": b"true"},
    "NativeQueryPredictionTrials": {"n0": b"1", "genctx": b"3"},
    "NativeQueryGenericContextProbe": {"n0": b"false", "genctx": b"true"},
}


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest().upper()


def decode_output(data: bytes | str | None) -> str:
    if data is None:
        return ""
    if isinstance(data, str):
        return data
    return data.decode("utf-8", errors="replace")


def find_powershell() -> str | None:
    for name in ("powershell.exe", "powershell", "pwsh.exe", "pwsh"):
        resolved = shutil.which(name)
        if resolved:
            return resolved
    return None


def skyrim_running() -> bool:
    tasklist_error = None
    try:
        proc = subprocess.run(
            ["tasklist", "/FI", "IMAGENAME eq SkyrimSE.exe", "/NH"],
            capture_output=True,
            text=True,
            errors="replace",
            timeout=15,
        )
        if proc.returncode == 0:
            return "skyrimse.exe" in (proc.stdout or "").lower()
        tasklist_error = (proc.stderr or "").strip() or f"exit code {proc.returncode}"
    except (OSError, subprocess.SubprocessError) as exc:
        tasklist_error = str(exc)

    powershell = find_powershell()
    if powershell:
        ps_command = (
            "if (Get-Process -Name SkyrimSE -ErrorAction SilentlyContinue) "
            "{ Write-Output 'SKYRIMSE_RUNNING' }"
        )
        try:
            proc = subprocess.run(
                [powershell, "-NoProfile", "-Command", ps_command],
                capture_output=True,
                text=True,
                errors="replace",
                timeout=15,
            )
            if proc.returncode == 0:
                lines = (proc.stdout or "").splitlines()
                return "SKYRIMSE_RUNNING" in {line.strip() for line in lines}
        except (OSError, subprocess.SubprocessError) as exc:
            raise RuntimeError(
                f"Unable to verify SkyrimSE.exe state via tasklist ({tasklist_error}) "
                f"or PowerShell ({exc})."
            ) from exc

    raise RuntimeError(
        f"Unable to verify SkyrimSE.exe state via tasklist ({tasklist_error}) "
        "or PowerShell."
    )


def resolve_skse_dir(raw_dir: str) -> Path:
    if not raw_dir or not raw_dir.strip():
        raise ValueError("--skse-dir must not be empty")
    expanded = os.path.expandvars(os.path.expanduser(raw_dir))
    return Path(expanded).resolve()


def find_log_identity_issues(log_path: Path) -> list[str]:
    issues: list[str] = []
    build_count = 0
    with log_path.open("r", encoding="utf-8", errors="replace") as handle:
        for lineno, line in enumerate(handle, start=1):
            if "SCENEGRAPH BUILD" not in line:
                continue
            build_count += 1
            match = re.search(r"SCENEGRAPH BUILD\s+(\S+)", line)
            identity = match.group(1) if match else None
            if identity is None:
                issues.append(
                    f"line {lineno}: SCENEGRAPH BUILD has no build identity"
                )
            elif (
                "v250" not in identity
                or "+dirty" in identity
                or "+dirty" in line
            ):
                issues.append(
                    f"line {lineno}: build identity is not clean v250: {identity!r}"
                )
    if build_count == 0:
        issues.append("no SCENEGRAPH BUILD line found")
    return issues


def canonical_template_lines(path: Path, mode: str) -> list[bytes]:
    raw = path.read_bytes()
    canonical: list[bytes] = []
    section = b""
    seen: set[str] = set()

    for lineno, line in enumerate(raw.splitlines(keepends=True), start=1):
        if line.endswith(b"\r\n"):
            body, ending = line[:-2], b"\r\n"
        elif line.endswith(b"\n"):
            body, ending = line[:-1], b"\n"
        elif line.endswith(b"\r"):
            body, ending = line[:-1], b"\r"
        else:
            body, ending = line, b""

        if len(body) > 2 and body.startswith(b"[") and body.endswith(b"]"):
            section = body[1:-1]
            canonical.append(line)
            continue

        eq_index = body.find(b"=")
        if eq_index > 0:
            try:
                key = body[:eq_index].decode("ascii")
            except UnicodeDecodeError:
                key = ""
            if key in EXPECTED_TEMPLATE_VALUES:
                if key in seen:
                    raise ValueError(f"{path}:{lineno}: duplicate key {key}")
                seen.add(key)
                if section != b"Experiment":
                    raise ValueError(
                        f"{path}:{lineno}: key {key} must be under [Experiment]"
                    )
                expected_value = EXPECTED_TEMPLATE_VALUES[key][mode]
                expected_body = key.encode("ascii") + b"=" + expected_value
                if body != expected_body:
                    raise ValueError(
                        f"{path}:{lineno}: {key} must be {expected_value.decode('ascii')} "
                        f"for mode {mode}"
                    )
                canonical.append(key.encode("ascii") + b"=<MODE>" + ending)
                continue
        canonical.append(line)

    missing = [key for key in EXPECTED_TEMPLATE_VALUES if key not in seen]
    if missing:
        raise ValueError(f"{path}: missing required keys: {', '.join(missing)}")
    return canonical


def validate_template_pair(templates_dir: Path) -> tuple[Path, Path]:
    n0_path = templates_dir / "CharacterPanel-n0.ini"
    genctx_path = templates_dir / "CharacterPanel-genctx.ini"
    for path in (n0_path, genctx_path):
        if not path.is_file():
            raise ValueError(f"template INI not found: {path}")

    n0_lines = canonical_template_lines(n0_path, "n0")
    genctx_lines = canonical_template_lines(genctx_path, "genctx")
    if len(n0_lines) != len(genctx_lines):
        raise ValueError(
            "template pair differs outside the allowed 3 keys (line count mismatch)"
        )
    for index, (n0_line, genctx_line) in enumerate(
        zip(n0_lines, genctx_lines), start=1
    ):
        if n0_line != genctx_line:
            raise ValueError(
                "template pair differs outside the allowed 3 keys "
                f"(line {index})"
            )
    return n0_path, genctx_path


def normalize_requested_name(raw_name: str, kind: str) -> str:
    if not raw_name or raw_name != raw_name.strip():
        raise ValueError("--name must not be empty or have surrounding whitespace")
    if "/" in raw_name or "\\" in raw_name:
        raise ValueError("--name must be a basename, not a path")

    if raw_name.endswith(".log"):
        name = raw_name
    elif "." not in raw_name:
        name = raw_name + ".log"
    else:
        raise ValueError("--name must end in .log or be a basename without extension")

    if kind == "holdout":
        if not re.fullmatch(r"run-holdout(?:-\d+)?\.log", name):
            raise ValueError(
                "holdout --name must match run-holdout(-<digits>)?.log"
            )
    else:
        if "holdout" in name.lower():
            raise ValueError("top-level --name must not contain holdout")
        if name != "run0-n0.log" and not re.fullmatch(r"run\d+\.log", name):
            raise ValueError(
                "top-level --name must match run<digits>.log or run0-n0.log"
            )
    return name


def output_paths(target_dir: Path, log_name: str) -> tuple[Path, Path, Path, Path]:
    stem = log_name[:-4]
    return (
        target_dir / log_name,
        target_dir / f"{stem}.ini",
        target_dir / f"{stem}.verdict.json",
        target_dir / f"{stem}.verdict.txt",
    )


def path_occupied(path: Path) -> bool:
    return path.exists() or path.is_symlink()


def existing_outputs(target_dir: Path, log_name: str) -> list[Path]:
    return [path for path in output_paths(target_dir, log_name) if path_occupied(path)]


def suggest_next_name(archive_dir: Path, kind: str) -> str:
    target_dir = archive_dir / "holdout" if kind == "holdout" else archive_dir
    if target_dir.exists() and not target_dir.is_dir():
        raise ValueError(f"archive target directory is not a directory: {target_dir}")

    entries = [entry.name for entry in target_dir.iterdir()] if target_dir.is_dir() else []
    if kind == "holdout":
        max_number = 0
        for entry in entries:
            match = HOLDOUT_BASE_RE.fullmatch(entry)
            if match:
                number = int(match.group(1)) if match.group(1) else 1
                max_number = max(max_number, number)
        number = max_number + 1
        while True:
            candidate = "run-holdout.log" if number == 1 else f"run-holdout-{number}.log"
            if not existing_outputs(target_dir, candidate):
                return candidate
            number += 1

    max_number = -1
    has_n0 = False
    for entry in entries:
        match = TOP_RUN_BASE_RE.fullmatch(entry)
        if match:
            max_number = max(max_number, int(match.group(1)))
        if N0_BASE_RE.fullmatch(entry):
            has_n0 = True
            max_number = max(max_number, 0)

    if kind == "n0" and not has_n0 and max_number < 0:
        return "run0-n0.log"

    number = max(max_number + 1, 1)
    while True:
        candidate = f"run{number}.log"
        if not existing_outputs(target_dir, candidate):
            return candidate
        number += 1


def copy_new_pair(
    src_log: Path, src_ini: Path, dest_log: Path, dest_ini: Path
) -> None:
    created: list[Path] = []
    out_log = None
    out_ini = None
    try:
        out_log = dest_log.open("xb")
        created.append(dest_log)
        out_ini = dest_ini.open("xb")
        created.append(dest_ini)
        with src_log.open("rb") as in_log:
            shutil.copyfileobj(in_log, out_log, 1024 * 1024)
        with src_ini.open("rb") as in_ini:
            shutil.copyfileobj(in_ini, out_ini, 1024 * 1024)
    except Exception:
        for stream in (out_log, out_ini):
            if stream is not None:
                stream.close()
        for path in created:
            try:
                path.unlink()
            except OSError:
                pass
        raise
    finally:
        for stream in (out_log, out_ini):
            if stream is not None and not stream.closed:
                stream.close()


def write_verdict_output(path: Path, stdout_text: str, stderr_text: str) -> str:
    combined = stdout_text
    if stderr_text:
        if combined and not combined.endswith("\n"):
            combined += "\n"
        combined += stderr_text
    with path.open("w", encoding="utf-8", errors="replace", newline="") as handle:
        handle.write(combined)
    return combined


def print_captured(text: str) -> None:
    if text:
        print(text, end="" if text.endswith("\n") else "\n")


def load_verdict_json(path: Path) -> tuple[dict | None, str | None]:
    if not path.is_file():
        return None, f"verdict JSON not found: {path}"
    try:
        payload = json.loads(path.read_text(encoding="utf-8-sig"))
    except (OSError, UnicodeDecodeError, json.JSONDecodeError) as exc:
        return None, f"unable to parse verdict JSON {path}: {exc}"
    if not isinstance(payload, dict):
        return None, "verdict JSON root is not an object"
    if "global_safety_ok" not in payload:
        return None, "verdict JSON is missing global_safety_ok"
    if not isinstance(payload["global_safety_ok"], bool):
        return None, "verdict JSON global_safety_ok is not a boolean"
    return payload, None


def print_final_status(
    *,
    switched: bool,
    switched_detail: str,
    dest_log: Path,
    dest_ini: Path,
    verdict_json: Path,
    verdict_txt: Path,
) -> None:
    if switched:
        print(f"SWITCHED=true {switched_detail}")
    else:
        print(f"SWITCHED=false {switched_detail}".rstrip())
    print(f"ARCHIVE_INI={dest_ini}")
    print(f"VERDICT_JSON={verdict_json}")
    print(f"VERDICT_TXT={verdict_txt}")
    print(f"ARCHIVE_LOG={dest_log}")


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description=(
            "Archive CharacterPanel.log and the current installed CharacterPanel.ini, "
            "run the v250 single-session verdict, and optionally switch INI mode."
        )
    )
    parser.add_argument("--log", required=True, help="Current SKSE CharacterPanel.log")
    parser.add_argument(
        "--ini", required=True, help="Current installed CharacterPanel.ini"
    )
    parser.add_argument("--archive-dir", required=True, help="Archive root directory")
    parser.add_argument(
        "--kind", choices=["n0", "genctx", "holdout"], required=True
    )
    parser.add_argument(
        "--name",
        default=None,
        help=(
            "Archive basename ending in .log; defaults to the next unused name. "
            "Top-level: run<digits>.log or run0-n0.log. "
            "Holdout: run-holdout(-<digits>)?.log under <archive-dir>/holdout/."
        ),
    )
    parser.add_argument(
        "--verdict-script", required=True, help="Path to native_query_v250_verdict.py"
    )
    parser.add_argument(
        "--expect-mode",
        choices=["n0", "signoff"],
        default=None,
        help="Passed to the verdict script; defaults to n0 for --kind n0, else signoff",
    )
    parser.add_argument(
        "--skse-dir",
        default=str(DEFAULT_SKSE_DIR),
        help=f"SKSE directory passed to the verdict script (default: {DEFAULT_SKSE_DIR})",
    )
    parser.add_argument(
        "--next-mode",
        choices=["none", "n0", "genctx"],
        default="none",
        help="INI mode to switch to after PASS only, i.e. verdict exit code 0 (default: none)",
    )
    parser.add_argument(
        "--switch-script",
        default=None,
        help="Path to switch-ini.ps1; required only when a next mode is requested",
    )
    parser.add_argument(
        "--templates-dir",
        default=str(DEFAULT_TEMPLATE_DIR),
        help=f"Directory containing both INI templates (default: {DEFAULT_TEMPLATE_DIR})",
    )
    return parser


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)

    try:
        running = skyrim_running()
    except RuntimeError as exc:
        print(f"ERROR: {exc}")
        return 10
    if running:
        print(
            "ERROR: SkyrimSE.exe is still running; refusing to archive or switch INI. "
            "Exit the game completely first."
        )
        return 10

    try:
        skse_dir = resolve_skse_dir(args.skse_dir)
    except (OSError, RuntimeError, ValueError) as exc:
        print(f"ERROR: invalid --skse-dir value {args.skse_dir!r}: {exc}")
        return 19
    if not skse_dir.exists():
        print(
            f"ERROR: SKSE directory not found: {skse_dir}. "
            "Refusing to archive or run the verdict because .crash scanning "
            "would be skipped. Pass --skse-dir with the actual SKSE user directory."
        )
        return 19
    if not skse_dir.is_dir():
        print(
            f"ERROR: --skse-dir is not a directory: {skse_dir}. "
            "Pass --skse-dir with the actual SKSE user directory."
        )
        return 19

    src_log = Path(args.log).expanduser().resolve()
    src_ini = Path(args.ini).expanduser().resolve()
    archive_dir = Path(args.archive_dir).expanduser().resolve()
    verdict_script = Path(args.verdict_script).expanduser().resolve()
    switch_script = (
        Path(args.switch_script).expanduser().resolve()
        if args.switch_script
        else None
    )
    templates_dir = Path(args.templates_dir).expanduser().resolve()
    expect_mode = args.expect_mode or ("n0" if args.kind == "n0" else "signoff")

    try:
        explicit_name = (
            normalize_requested_name(args.name, args.kind)
            if args.name is not None
            else None
        )
    except ValueError as exc:
        print(f"ERROR: {exc}")
        return 12

    if not src_log.is_file():
        print(f"ERROR: game log not found: {src_log}")
        return 11
    if not src_ini.is_file():
        print(f"ERROR: installed INI not found: {src_ini}")
        return 11
    if not verdict_script.is_file():
        print(f"ERROR: verdict script not found: {verdict_script}")
        return 11

    if archive_dir.exists() and not archive_dir.is_dir():
        print(f"ERROR: archive directory path is not a directory: {archive_dir}")
        return 11

    target_dir = archive_dir / "holdout" if args.kind == "holdout" else archive_dir
    if target_dir.exists() and not target_dir.is_dir():
        print(f"ERROR: archive target path is not a directory: {target_dir}")
        return 11

    try:
        identity_issues = find_log_identity_issues(src_log)
    except OSError as exc:
        print(f"ERROR: failed to read game log for identity check: {exc}")
        return 13
    if identity_issues:
        print(
            "ERROR: pending game log is not from a clean v250 build "
            "(contract 5.2(a)); refusing to archive and creating no archive files."
        )
        for issue in identity_issues:
            print(f"  - {issue}")
        print(
            "Expected at least one SCENEGRAPH BUILD line, every build identity "
            "containing v250 and no +dirty. Start/play the deployed clean v250 "
            "build first, or verify --log points to the correct CharacterPanel.log."
        )
        return 3

    wants_switch = args.next_mode != "none"

    try:
        name = explicit_name or suggest_next_name(archive_dir, args.kind)
        collisions = existing_outputs(target_dir, name)
        if collisions:
            suggestion = suggest_next_name(archive_dir, args.kind)
            print(
                "ERROR: archive target already exists, refusing to overwrite: "
                + "; ".join(str(path) for path in collisions)
            )
            print(f"SUGGESTED_NAME={suggestion}")
            return 12

        target_dir.mkdir(parents=True, exist_ok=True)
        collisions = existing_outputs(target_dir, name)
        if collisions:
            suggestion = suggest_next_name(archive_dir, args.kind)
            print(
                "ERROR: archive target already exists, refusing to overwrite: "
                + "; ".join(str(path) for path in collisions)
            )
            print(f"SUGGESTED_NAME={suggestion}")
            return 12
    except (OSError, ValueError) as exc:
        print(f"ERROR: unable to prepare archive target: {exc}")
        return 11

    dest_log, dest_ini, verdict_json, verdict_txt = output_paths(target_dir, name)
    try:
        copy_new_pair(src_log, src_ini, dest_log, dest_ini)
    except FileExistsError:
        try:
            suggestion = suggest_next_name(archive_dir, args.kind)
        except (OSError, ValueError):
            suggestion = "<unavailable>"
        print(
            "ERROR: archive target appeared before copy, refusing to overwrite: "
            f"{dest_log} / {dest_ini}"
        )
        print(f"SUGGESTED_NAME={suggestion}")
        return 12
    except OSError as exc:
        print(f"ERROR: failed to archive session files: {exc}")
        return 13

    try:
        src_log_hash = sha256_file(src_log)
        dest_log_hash = sha256_file(dest_log)
        src_ini_hash = sha256_file(src_ini)
        dest_ini_hash = sha256_file(dest_ini)
    except OSError as exc:
        print(f"ERROR: failed to hash archived files: {exc}")
        return 13

    if src_log_hash != dest_log_hash or src_ini_hash != dest_ini_hash:
        print("ERROR: archived copy SHA256 verification failed.")
        print(f"SOURCE_LOG_SHA256={src_log_hash}")
        print(f"ARCHIVE_LOG_SHA256={dest_log_hash}")
        print(f"SOURCE_INI_SHA256={src_ini_hash}")
        print(f"ARCHIVE_INI_SHA256={dest_ini_hash}")
        return 13

    print(
        f"ARCHIVED: {dest_log} ({dest_log.stat().st_size} bytes, "
        f"sha256={dest_log_hash})"
    )
    print(
        f"ARCHIVED: {dest_ini} ({dest_ini.stat().st_size} bytes, "
        f"sha256={dest_ini_hash})"
    )

    verdict_command = [
        sys.executable,
        str(verdict_script),
        "--session",
        str(dest_log),
        "--ini",
        str(dest_ini),
        "--expect-mode",
        expect_mode,
        "--skse-dir",
        str(skse_dir),
        "--json",
        str(verdict_json),
    ]

    try:
        proc = subprocess.run(
            verdict_command,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
        )
        stdout_text = decode_output(proc.stdout)
        stderr_text = decode_output(proc.stderr)
        combined = write_verdict_output(verdict_txt, stdout_text, stderr_text)
        print_captured(combined)
        verdict_rc = proc.returncode
    except OSError as exc:
        error_text = f"ERROR: failed to run verdict script: {exc}\n"
        write_verdict_output(verdict_txt, "", error_text)
        print(error_text, end="")
        print_final_status(
            switched=False,
            switched_detail="Reason=verdict-launch-failed",
            dest_log=dest_log,
            dest_ini=dest_ini,
            verdict_json=verdict_json,
            verdict_txt=verdict_txt,
        )
        return 14

    print(f"VERDICT_EXIT_CODE={verdict_rc}")
    print(f"VERDICT_JSON={verdict_json}")
    print(f"VERDICT_TXT={verdict_txt}")

    verdict_payload, json_error = load_verdict_json(verdict_json)
    if json_error is not None:
        print("=" * 78)
        print(
            f"STOP: verdict JSON is missing or invalid ({json_error}); "
            "INI was NOT switched."
        )
        print("=" * 78)
        print_final_status(
            switched=False,
            switched_detail="Reason=verdict-json-invalid",
            dest_log=dest_log,
            dest_ini=dest_ini,
            verdict_json=verdict_json,
            verdict_txt=verdict_txt,
        )
        return 1

    safety_ok = verdict_payload["global_safety_ok"]
    if not safety_ok:
        print("=" * 78)
        print(
            "STOP: verdict JSON reports global_safety_ok=false; "
            "INI was NOT switched."
        )
        print("Preserve the archived log/INI/verdict files and stop testing.")
        print("=" * 78)
        print_final_status(
            switched=False,
            switched_detail="Reason=global-safety-not-ok",
            dest_log=dest_log,
            dest_ini=dest_ini,
            verdict_json=verdict_json,
            verdict_txt=verdict_txt,
        )
        return 1

    if verdict_rc not in {0, 1, 2, 3}:
        print(
            f"ERROR: unexpected verdict exit code {verdict_rc}; "
            "refusing to switch INI."
        )
        print_final_status(
            switched=False,
            switched_detail=f"Reason=unexpected-verdict-exit-{verdict_rc}",
            dest_log=dest_log,
            dest_ini=dest_ini,
            verdict_json=verdict_json,
            verdict_txt=verdict_txt,
        )
        return verdict_rc if 0 < verdict_rc < 256 else 14

    if verdict_rc == 1:
        print("=" * 78)
        print("STOP: verdict exit code 1 (FAIL); INI was NOT switched.")
        print("Preserve the archived log/INI/verdict files and stop testing.")
        print("=" * 78)
        print_final_status(
            switched=False,
            switched_detail="Reason=verdict-fail",
            dest_log=dest_log,
            dest_ini=dest_ini,
            verdict_json=verdict_json,
            verdict_txt=verdict_txt,
        )
        return 1

    if verdict_rc == 3:
        print("=" * 78)
        print(
            "STOP: verdict exit code 3 (INVALID-CONFIG); "
            "automatic INI switching is disabled for manual review even though "
            "global_safety_ok=true."
        )
        print("=" * 78)
        print_final_status(
            switched=False,
            switched_detail="Reason=verdict-invalid-config",
            dest_log=dest_log,
            dest_ini=dest_ini,
            verdict_json=verdict_json,
            verdict_txt=verdict_txt,
        )
        return 3

    if verdict_rc == 2:
        print("=" * 78)
        print(
            "STOP: verdict exit code 2 (NOT-OBSERVED); INI was NOT switched. "
            "Keep the current mode and decide whether to re-run with a new filename."
        )
        print("=" * 78)
        print_final_status(
            switched=False,
            switched_detail="Reason=verdict-not-observed",
            dest_log=dest_log,
            dest_ini=dest_ini,
            verdict_json=verdict_json,
            verdict_txt=verdict_txt,
        )
        return 2

    if not wants_switch:
        print("SWITCH_SKIPPED: --next-mode none.")
        print_final_status(
            switched=False,
            switched_detail="Reason=next-mode-none",
            dest_log=dest_log,
            dest_ini=dest_ini,
            verdict_json=verdict_json,
            verdict_txt=verdict_txt,
        )
        return verdict_rc

    if switch_script is None:
        print(
            "SWITCH_SKIPPED: --next-mode was provided without --switch-script."
        )
        print_final_status(
            switched=False,
            switched_detail="Reason=switch-script-not-provided",
            dest_log=dest_log,
            dest_ini=dest_ini,
            verdict_json=verdict_json,
            verdict_txt=verdict_txt,
        )
        return verdict_rc

    try:
        if skyrim_running():
            print(
                "ERROR: SkyrimSE.exe started running before INI switch; "
                "archive is complete but INI was NOT switched."
            )
            print_final_status(
                switched=False,
                switched_detail="Reason=skyrim-running-before-switch",
                dest_log=dest_log,
                dest_ini=dest_ini,
                verdict_json=verdict_json,
                verdict_txt=verdict_txt,
            )
            return 15
    except RuntimeError as exc:
        print(
            f"ERROR: {exc} INI was NOT switched; archive is complete."
        )
        print_final_status(
            switched=False,
            switched_detail="Reason=process-check-failed-before-switch",
            dest_log=dest_log,
            dest_ini=dest_ini,
            verdict_json=verdict_json,
            verdict_txt=verdict_txt,
        )
        return 15

    if not switch_script.is_file():
        print(f"ERROR: switch script not found: {switch_script}")
        print_final_status(
            switched=False,
            switched_detail="Reason=switch-script-not-found",
            dest_log=dest_log,
            dest_ini=dest_ini,
            verdict_json=verdict_json,
            verdict_txt=verdict_txt,
        )
        return 11

    try:
        validate_template_pair(templates_dir)
        selected_template = templates_dir / f"CharacterPanel-{args.next_mode}.ini"
        template_hash = sha256_file(selected_template)
    except (OSError, ValueError) as exc:
        print(f"ERROR: template changed or became invalid before switch: {exc}")
        print_final_status(
            switched=False,
            switched_detail="Reason=template-validation-failed",
            dest_log=dest_log,
            dest_ini=dest_ini,
            verdict_json=verdict_json,
            verdict_txt=verdict_txt,
        )
        return 17

    powershell = find_powershell()
    if powershell is None:
        print("ERROR: PowerShell executable not found; INI was NOT switched.")
        print_final_status(
            switched=False,
            switched_detail="Reason=powershell-not-found",
            dest_log=dest_log,
            dest_ini=dest_ini,
            verdict_json=verdict_json,
            verdict_txt=verdict_txt,
        )
        return 16

    install_dir = src_ini.parent
    switch_command = [
        powershell,
        "-NoProfile",
        "-ExecutionPolicy",
        "Bypass",
        "-File",
        str(switch_script),
        "-Mode",
        args.next_mode,
        "-InstallDir",
        str(install_dir),
        "-TemplateDir",
        str(templates_dir),
    ]
    try:
        switch_proc = subprocess.run(
            switch_command,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            timeout=120,
        )
    except (OSError, subprocess.SubprocessError) as exc:
        print(f"ERROR: failed to run switch script: {exc}")
        print_final_status(
            switched=False,
            switched_detail="Reason=switch-launch-failed",
            dest_log=dest_log,
            dest_ini=dest_ini,
            verdict_json=verdict_json,
            verdict_txt=verdict_txt,
        )
        return 16

    switch_stdout = decode_output(switch_proc.stdout)
    switch_stderr = decode_output(switch_proc.stderr)
    print_captured(switch_stdout)
    if switch_stderr:
        print_captured(switch_stderr)
    if switch_proc.returncode != 0:
        print(
            f"ERROR: switch-ini.ps1 exited with code {switch_proc.returncode}; "
            "INI switch failed."
        )
        print_final_status(
            switched=False,
            switched_detail=f"Reason=switch-script-exit-{switch_proc.returncode}",
            dest_log=dest_log,
            dest_ini=dest_ini,
            verdict_json=verdict_json,
            verdict_txt=verdict_txt,
        )
        return 16

    target_ini = install_dir / "CharacterPanel.ini"
    try:
        validate_template_pair(templates_dir)
        template_hash_after = sha256_file(selected_template)
        target_hash = sha256_file(target_ini)
    except (OSError, ValueError) as exc:
        print(f"ERROR: post-switch verification failed: {exc}")
        print_final_status(
            switched=False,
            switched_detail="Reason=post-switch-verification-failed",
            dest_log=dest_log,
            dest_ini=dest_ini,
            verdict_json=verdict_json,
            verdict_txt=verdict_txt,
        )
        return 17

    if template_hash != template_hash_after or target_hash != template_hash_after:
        print("ERROR: post-switch SHA256 verification failed.")
        print(f"TEMPLATE_SHA256_BEFORE={template_hash}")
        print(f"TEMPLATE_SHA256_AFTER={template_hash_after}")
        print(f"TARGET_SHA256_AFTER={target_hash}")
        print_final_status(
            switched=False,
            switched_detail="Reason=post-switch-sha256-mismatch",
            dest_log=dest_log,
            dest_ini=dest_ini,
            verdict_json=verdict_json,
            verdict_txt=verdict_txt,
        )
        return 17

    print_final_status(
        switched=True,
        switched_detail=(
            f"Mode={args.next_mode} TemplateSHA256={template_hash_after} "
            f"Target={target_ini} TargetSHA256={target_hash}"
        ),
        dest_log=dest_log,
        dest_ini=dest_ini,
        verdict_json=verdict_json,
        verdict_txt=verdict_txt,
    )
    return verdict_rc


if __name__ == "__main__":
    sys.exit(main())
