#!/usr/bin/env python3
"""
Universal Pre-Build Static Auditor for New Nintendo 3DS Ports (Bug Families F1-F8).

Run BEFORE compiling or launching Azahar so hardware-only defects (which Azahar
silently forgives) are caught across any game/engine/port on the first attempt.

Usage:
    python tools/audit_3ds.py <dir-or-file> [more dirs...]
    python tools/audit_3ds.py ports/mygame common/win32 --romfs build/romfs --bin build/code.bin
    python tools/audit_3ds.py ports/mygame --strict   # treat warnings as errors

Inline suppression for verified intentional exceptions:
    /* audit-3ds: ok F3-IPC-FLUSH-MT - single-threaded path */
"""

from __future__ import annotations

import argparse
import os
import re
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Iterable, List, Set

CODE_EXTS = {".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".inc"}
SHADER_EXTS = {".pica"}
RSF_EXTS = {".rsf"}

SKIP_DIR_NAMES = {
    ".git",
    ".svn",
    "build",
    "builds",
    "out",
    "dist",
    "__pycache__",
    ".venv",
    "venv",
    "_venv_mods",
    "_venv_voice",
    "third_party",
    "thirdparty",
    "vendor",
    "external",
    "deps",
    "azahar",
    "romfs",
    "sdcard",
    "tests",
    "tools",
}

# Skip huge auto-generated recompiler C files (> 768 KiB) to stay fast and focused
# on handwritten platform/GPU/audio/thread wrappers.
MAX_SOURCE_BYTES = 768 * 1024

FORBIDDEN_RELEASE_STRINGS = [
    b"tour.txt",
    b"seq.txt",
    b"DRAW_DIAG",
    b"WALK_TEST",
]

PICA_TWO_SRC_OPS = {
    "add",
    "mul",
    "max",
    "min",
    "dp3",
    "dp4",
    "dph",
    "mad",
}


@dataclass
class Finding:
    severity: str  # "ERROR" or "WARN"
    rule_id: str
    family: str
    path: str
    line: int
    message: str
    fix: str


def is_suppressed(line_text: str, rule_id: str) -> bool:
    if "audit-3ds:" not in line_text:
        return False
    m = re.search(r"audit-3ds:\s*(?:ok|ignore)(?:\s+([A-Z0-9_-]+))?", line_text)
    if not m:
        return False
    target = m.group(1)
    return target is None or target == rule_id or target == "ALL"


def strip_c_comments(text: str) -> str:
    """Replace C/C++ comments with spaces while preserving line counts."""
    out: List[str] = []
    i = 0
    n = len(text)
    in_str = False
    str_ch = ""
    while i < n:
        ch = text[i]
        nxt = text[i + 1] if i + 1 < n else ""
        if in_str:
            out.append(ch)
            if ch == "\\" and i + 1 < n:
                out.append(nxt)
                i += 2
                continue
            if ch == str_ch:
                in_str = False
            i += 1
            continue
        if ch in ('"', "'"):
            in_str = True
            str_ch = ch
            out.append(ch)
            i += 1
            continue
        if ch == "/" and nxt == "/":
            while i < n and text[i] != "\n":
                out.append(" ")
                i += 1
            continue
        if ch == "/" and nxt == "*":
            out.append("  ")
            i += 2
            while i < n:
                if text[i] == "*" and i + 1 < n and text[i + 1] == "/":
                    out.append("  ")
                    i += 2
                    break
                out.append("\n" if text[i] == "\n" else " ")
                i += 1
            continue
        out.append(ch)
        i += 1
    return "".join(out)


def collect_files(targets: Iterable[Path]) -> List[Path]:
    files: List[Path] = []
    seen: Set[Path] = set()
    for target in targets:
        if not target.exists():
            continue
        if target.is_file():
            rp = target.resolve()
            if rp not in seen:
                seen.add(rp)
                files.append(target)
            continue
        for root, dirs, filenames in os.walk(target):
            dirs[:] = [
                d
                for d in dirs
                if d not in SKIP_DIR_NAMES
                and not d.startswith("azahar")
                and not d.startswith("build_")
                and not d.startswith("chk_")
            ]
            for fn in filenames:
                p = Path(root) / fn
                ext = p.suffix.lower()
                if ext in CODE_EXTS or ext in SHADER_EXTS or ext in RSF_EXTS:
                    rp = p.resolve()
                    if rp not in seen:
                        seen.add(rp)
                        files.append(p)
    return sorted(files)


def scan_shader(path: Path, raw_lines: List[str], findings: List[Finding]) -> None:
    consts: Set[str] = set()
    # Collect .constf and .fvec names
    for ln in raw_lines:
        code = ln.split(";")[0].strip()
        m = re.match(r"^\.(?:constf|fvec)\s+([A-Za-z_][A-Za-z0-9_]*)", code)
        if m:
            consts.add(m.group(1))

    active_history: List[tuple[int, str, str]] = []  # (lineno, op, full_code)
    for idx, raw in enumerate(raw_lines, 1):
        code = raw.split(";")[0].strip()
        if not code or code.startswith(".") or code.endswith(":"):
            continue
        parts = re.split(r"[\s,]+", code)
        if not parts:
            continue
        op = parts[0].lower()

        # F2-PICA-SRC2-CONST: PICA200 ISA forbids const/uniform registers in src2
        if op in PICA_TWO_SRC_OPS and len(parts) >= 4:
            # For cmp: cmp src1, op1, op2, src2 -> skip cmp (different operand layout)
            if op != "cmp":
                src2_raw = parts[3].lstrip("-").split(".")[0].split("[")[0]
                if src2_raw in consts and not is_suppressed(raw, "F2-PICA-SRC2-CONST"):
                    findings.append(
                        Finding(
                            "ERROR",
                            "F2-PICA-SRC2-CONST",
                            "F2-Shader-Math",
                            str(path),
                            idx,
                            f"PICA200 `{op}` places const/uniform `{src2_raw}` in src2 (hardware ISA forbids constants in src2)",
                            f"Swap operands so `{src2_raw}` is in src1 (or move `{src2_raw}` into a temp `rN` register).",
                        )
                    )

        # F2-PICA-DIV0: unguarded rcp / rsq / lg2
        if op in ("rcp", "rsq", "lg2") and len(parts) >= 3:
            src_reg = parts[2].lstrip("-").split(".")[0]
            guarded = False
            # Look back up to 6 active instructions for max/sge/slt/cmp/add guard writing src_reg
            for _, prev_op, prev_code in active_history[-6:]:
                if prev_op in ("max", "sge", "slt", "cmp", "ifc", "add"):
                    prev_parts = re.split(r"[\s,]+", prev_code)
                    if len(prev_parts) >= 2:
                        prev_dst = prev_parts[1].split(".")[0]
                        if prev_dst == src_reg or prev_op in ("cmp", "ifc"):
                            guarded = True
                            break
            if not guarded and not is_suppressed(raw, "F2-PICA-DIV0"):
                findings.append(
                    Finding(
                        "ERROR",
                        "F2-PICA-DIV0",
                        "F2-Shader-Math",
                        str(path),
                        idx,
                        f"Unguarded `{code}` in PICA200 shader (zero/negative input -> +INF/NaN hangs real PICA200, ignored by Azahar)",
                        "Clamp input with `max rN.x, eps.xxxx, rN.x` (const `eps` in src1!) or handle `<= 0` before `rcp`/`rsq`/`lg2`.",
                    )
                )

        # F2-PICA-PARTIAL-SWIZZLE: writing .zw from 2-letter swizzle (picasso fills .zw with .x)
        if len(parts) >= 3 and ".zw" in parts[1]:
            for operand in parts[2:]:
                m_sw = re.search(r"\.([xyzw]{2})$", operand)
                if m_sw and not is_suppressed(raw, "F2-PICA-PARTIAL-SWIZZLE"):
                    findings.append(
                        Finding(
                            "WARN",
                            "F2-PICA-PARTIAL-SWIZZLE",
                            "F2-Shader-Math",
                            str(path),
                            idx,
                            f"Writing `.zw` from 2-letter swizzle `{operand}` in picasso (expands `.zw` to `.xx`)",
                            "Spell out all 4 swizzle letters explicitly (e.g. `.yyyx`).",
                        )
                    )

        active_history.append((idx, op, code))


def scan_rsf(path: Path, raw_lines: List[str], findings: List[Finding]) -> None:
    text = "\n".join(raw_lines)
    if "ServiceAccessControl" not in text:
        return
    required = [
        ("ir:rst", "New 3DS C-Stick and ZL/ZR input"),
        ("cfg:u", "System model check (CFG_MODEL_2DS guard for gfxSetWide) and language"),
        ("ndsp", "DSP hardware audio"),
    ]
    for svc, desc in required:
        if svc not in text and not is_suppressed(text, "F1-RSF-SERVICES"):
            findings.append(
                Finding(
                    "WARN",
                    "F1-RSF-SERVICES",
                    "F1-Explicit-Params",
                    str(path),
                    1,
                    f".rsf ServiceAccessControl does not list `{svc}` ({desc})",
                    f"Add `- {svc}` under `ServiceAccessControl:` if the port uses it (Azahar may forgive missing services, real 3DS rejects them).",
                )
            )


def scan_c_files(c_files: List[Path], findings: List[Finding]) -> None:
    # First pass: read files and detect project-wide traits
    loaded: List[tuple[Path, List[str], List[str], str]] = []
    uses_threads = False
    uses_citro3d = False
    has_2ds_guard = False
    has_soc_neg_err = False

    for p in c_files:
        try:
            if p.stat().st_size > MAX_SOURCE_BYTES:
                continue
            raw = p.read_text(encoding="utf-8", errors="ignore")
        except OSError:
            continue
        clean = strip_c_comments(raw)
        if re.search(r"\b(?:threadCreate|pthread_create)\s*\(", clean):
            uses_threads = True
        if re.search(r"\b(?:C3D_FrameBegin|C3D_Init)\s*\(", clean):
            uses_citro3d = True
        if re.search(r"\b(?:CFG_MODEL_2DS|CFGU_GetSystemModel)\b", clean):
            has_2ds_guard = True
        if re.search(r"-\s*26\b|SO_EINPROGRESS|EINPROGRESS", clean) and re.search(
            r"-\s*26\b|-\s*7\b|-\s*6\b", clean
        ):
            has_soc_neg_err = True
        loaded.append((p, raw.splitlines(), clean.splitlines(), clean))

    # Second pass: per-line and per-file bug-family checks
    for path, raw_lines, clean_lines, clean_all in loaded:
        file_has_dsb = "__dsb" in clean_all or "mcr p15" in clean_all
        file_has_vram_write = bool(
            re.search(r"\b(?:C3D_TexInitVRAM|vramAlloc)\s*\(", clean_all)
        )
        file_has_geostage2 = bool(
            re.search(r"\bGPUREG_GEOSTAGE_CONFIG2\b|0x0253\b", clean_all)
        )
        file_has_soc = bool(re.search(r"\bsocInit\s*\(", clean_all))

        for idx, (raw, cln) in enumerate(zip(raw_lines, clean_lines), 1):
            if not cln.strip():
                continue

            # F1-ETC1-PARAM: manual GPU_ETC1 assignment without GPU_TEXTURE_ETC1_PARAM
            if (
                re.search(r"(?:(?<![=!<>])=\s*[^;]*\bGPU_ETC1\b|\bGPU_TEXTURE_MODE\b[^;]*\bGPU_ETC1\b)", cln)
                and not re.search(r"\bC3D_TexInitWithParams\b", cln)
            ):
                window = "\n".join(clean_lines[max(0, idx - 12) : min(len(clean_lines), idx + 15)])
                if (
                    ("->fmt" in window or ".fmt" in window or "GPU_TEXTURE_MODE" in window)
                    and "GPU_TEXTURE_ETC1_PARAM" not in window
                    and "C3D_TexInitWithParams" not in window
                    and not is_suppressed(raw, "F1-ETC1-PARAM")
                ):
                    findings.append(
                        Finding(
                            "ERROR",
                            "F1-ETC1-PARAM",
                            "F1-Explicit-Params",
                            str(path),
                            idx,
                            "Manual `GPU_ETC1` texture setup without `GPU_TEXTURE_ETC1_PARAM` (BIT(5)) in `param`",
                            "Use `C3D_TexInitWithParams` or OR `GPU_TEXTURE_ETC1_PARAM` into `tex->param` (omitting it scrambles ETC1 into vertical stripes on real PICA200).",
                        )
                    )

            # F1-WIDE-2DS: gfxSetWide(true) without CFG_MODEL_2DS check anywhere in project
            if (
                re.search(r"\bgfxSetWide\s*\(", cln)
                and not has_2ds_guard
                and not is_suppressed(raw, "F1-WIDE-2DS")
            ):
                findings.append(
                    Finding(
                        "WARN",
                        "F1-WIDE-2DS",
                        "F1-Explicit-Params",
                        str(path),
                        idx,
                        "`gfxSetWide()` called without any `CFGU_GetSystemModel()` / `CFG_MODEL_2DS` guard in the port",
                        "Query `CFGU_GetSystemModel(&model)` and skip `gfxSetWide(true)` when `model == CFG_MODEL_2DS` (Old 2DS crashes/blacks out).",
                    )
                )

            # F1-GFX-FLUSH-C3D: gfxFlushBuffers in a citro3d port
            if (
                uses_citro3d
                and re.search(r"\bgfxFlushBuffers\s*\(", cln)
                and not is_suppressed(raw, "F1-GFX-FLUSH-C3D")
            ):
                findings.append(
                    Finding(
                        "ERROR",
                        "F1-GFX-FLUSH-C3D",
                        "F1-Explicit-Params",
                        str(path),
                        idx,
                        "`gfxFlushBuffers()` called in a `citro3d` port (conflicts with citro3d display transfer)",
                        "Remove `gfxFlushBuffers()` when using `citro3d` (only use `gfxFlushBuffers` in pure software framebuffer mode).",
                    )
                )

            # F1-RAW-DRAWARRAYS: raw GPUREG_DRAWARRAYS without GPUREG_GEOSTAGE_CONFIG2
            if (
                re.search(r"\bGPUREG_DRAWARRAYS\b", cln)
                and not file_has_geostage2
                and not is_suppressed(raw, "F1-RAW-DRAWARRAYS")
            ):
                findings.append(
                    Finding(
                        "ERROR",
                        "F1-RAW-DRAWARRAYS",
                        "F1-Explicit-Params",
                        str(path),
                        idx,
                        "Raw `GPUREG_DRAWARRAYS` emitted without `GPUREG_GEOSTAGE_CONFIG2` (0x0253) toggling",
                        "Prefer `C3D_DrawArrays`/`C3D_DrawElements`, or set `GPUREG_GEOSTAGE_CONFIG2 (mask=1)` = 1 before and 0 after draw (matches libcitro3d).",
                    )
                )

            # F3-IPC-FLUSH-MT: GSPGPU_FlushDataCache / C3D_TexFlush / DSP_FlushDataCache in multi-threaded port
            m_flush = re.search(
                r"\b(GSPGPU_FlushDataCache|C3D_TexFlush|DSP_FlushDataCache)\s*\(", cln
            )
            if (
                uses_threads
                and m_flush
                and not is_suppressed(raw, "F3-IPC-FLUSH-MT")
            ):
                findings.append(
                    Finding(
                        "ERROR",
                        "F3-IPC-FLUSH-MT",
                        "F3-Memory-IPC",
                        str(path),
                        idx,
                        f"`{m_flush.group(1)}()` used in a multi-threaded port (races on libctru's non-thread-safe `gspGpuHandle` IPC session)",
                        "Replace with direct kernel `svcFlushProcessDataCache(CUR_PROCESS_HANDLE, ptr, size)` (thread-safe across all cores, zero GSP IPC lock).",
                    )
                )

            # F3-FORBIDDEN-API: linearRealloc, vramRealloc, svcExitThread
            m_forb = re.search(r"\b(linearRealloc|vramRealloc|svcExitThread)\s*\(", cln)
            if m_forb and not is_suppressed(raw, "F3-FORBIDDEN-API"):
                fn = m_forb.group(1)
                reason = (
                    "unimplemented stub returning NULL in libctru"
                    if "Realloc" in fn
                    else "leaks libctru thread stack/TLS (use `return` or `threadExit()`)"
                )
                findings.append(
                    Finding(
                        "ERROR",
                        "F3-FORBIDDEN-API",
                        "F3-Memory-IPC",
                        str(path),
                        idx,
                        f"Forbidden 3DS API `{fn}()` ({reason})",
                        "Use pre-allocated fixed arenas/rings for linear/VRAM memory, or `return` / `threadExit()` to exit worker threads.",
                    )
                )

            # F3-SLEEP-ZERO: svcSleepThread(0) never yields to lower priorities
            if (
                re.search(r"\bsvcSleepThread\s*\(\s*0\s*\)", cln)
                and not is_suppressed(raw, "F3-SLEEP-ZERO")
            ):
                findings.append(
                    Finding(
                        "WARN",
                        "F3-SLEEP-ZERO",
                        "F3-Memory-IPC",
                        str(path),
                        idx,
                        "`svcSleepThread(0)` does not yield to lower-priority cooperative threads on Horizon OS",
                        "Use a real positive sleep duration (e.g. `svcSleepThread(500000LL)`) or a blocking synchronization primitive.",
                    )
                )

            # F3-UNALIGNED-VFP: casting byte pointers to float*/double*/uint64_t*
            if (
                re.search(
                    r"\(\s*(?:const\s+)?(?:float|double|uint64_t|int64_t|u64|s64)\s*\*\s*\)\s*(?:\(\s*)?(?:[A-Za-z_][A-Za-z0-9_]*\s*\+|(?:uint8_t|u8|char)\s*\*)",
                    cln,
                )
                and not is_suppressed(raw, "F3-UNALIGNED-VFP")
            ):
                findings.append(
                    Finding(
                        "WARN",
                        "F3-UNALIGNED-VFP",
                        "F3-Memory-IPC",
                        str(path),
                        idx,
                        "Potential unaligned pointer cast to float/double/64-bit integer (ARMv6K `VLDR`/`LDRD` triggers Data Abort on real 3DS, ignored by Azahar)",
                        "Use `memcpy(&val, ptr, sizeof(val))` (gcc optimizes aligned copies automatically).",
                    )
                )

            # F4-TEXBIND-NULL: C3D_TexBind(unit, NULL) -> unmapped read at +0x0C
            if (
                re.search(r"\bC3D_TexBind\s*\([^,]+,\s*(?:NULL|0)\s*\)", cln)
                and not is_suppressed(raw, "F4-TEXBIND-NULL")
            ):
                findings.append(
                    Finding(
                        "ERROR",
                        "F4-TEXBIND-NULL",
                        "F4-Textures",
                        str(path),
                        idx,
                        "`C3D_TexBind(unit, NULL)` reads `tex->param` at `0x0000000C` without NULL check in citro3d 1.7.1",
                        "Bind a shared 8x8 white VRAM placeholder texture instead of NULL.",
                    )
                )

            # F4-SYNTH-AUTOMIP: synthetic auto-mipmap generation over 1-level atlases
            if (
                re.search(r"\b(?:upload_automip|gen_automip|automip)\b", cln)
                and not is_suppressed(raw, "F4-SYNTH-AUTOMIP")
            ):
                findings.append(
                    Finding(
                        "WARN",
                        "F4-SYNTH-AUTOMIP",
                        "F4-Textures",
                        str(path),
                        idx,
                        "Synthetic auto-mipmap symbol detected (generating mipmaps on 1-level texture atlases causes tile bleed & flickering on camera movement)",
                        "Preserve native game mipmap levels and filtering (`D3DTEXF_NONE` -> `maxLevel = 0`).",
                    )
                )

            # F5-EARLYDEPTH-MISUSE: C3D_EarlyDepthTest(true, ...)
            if (
                re.search(r"\bC3D_EarlyDepthTest\s*\(\s*true\b", cln)
                and not is_suppressed(raw, "F5-EARLYDEPTH-MISUSE")
            ):
                findings.append(
                    Finding(
                        "ERROR",
                        "F5-EARLYDEPTH-MISUSE",
                        "F5-Performance",
                        str(path),
                        idx,
                        "`C3D_EarlyDepthTest(true, ...)` compares against a single constant `ref`, NOT the Z-buffer",
                        "Remove `C3D_EarlyDepthTest(true)`; keep `C3D_AlphaTest(false)` on opaque geometry to get hardware early-Z.",
                    )
                )

            # F5-SYNCDRAW: C3D_FRAME_SYNCDRAW stalls when frame is late
            if (
                re.search(r"\bC3D_FRAME_SYNCDRAW\b", cln)
                and not is_suppressed(raw, "F5-SYNCDRAW")
            ):
                findings.append(
                    Finding(
                        "WARN",
                        "F5-SYNCDRAW",
                        "F5-Performance",
                        str(path),
                        idx,
                        "`C3D_FRAME_SYNCDRAW` forces an extra VSync wait whenever a frame misses 60 Hz",
                        "Use `C3D_FrameBegin(0)` or `C3D_FRAME_NONBLOCK` unless lock-step vsync is explicitly required.",
                    )
                )

            # F5-BLEND-ONE-ZERO: hardware AlphaBlend(ONE, ZERO) halves fillrate via VRAM RMW
            if (
                re.search(
                    r"\bC3D_AlphaBlend\s*\([^)]*GPU_ONE\s*,\s*GPU_ZERO", cln
                )
                and not is_suppressed(raw, "F5-BLEND-ONE-ZERO")
            ):
                findings.append(
                    Finding(
                        "WARN",
                        "F5-BLEND-ONE-ZERO",
                        "F5-Performance",
                        str(path),
                        idx,
                        "`C3D_AlphaBlend(..., GPU_ONE, GPU_ZERO)` triggers PICA200 VRAM Read-Modify-Write and halves fillrate",
                        "Switch to `C3D_ColorLogicOp(GPU_LOGICOP_COPY)` for opaque / `ONE+ZERO` draws.",
                    )
                )

            # F7-IONBF: unbuffered SD reads destroy FAT32 speed
            if (
                re.search(r"\bsetvbuf\s*\([^)]*_IONBF", cln)
                and not is_suppressed(raw, "F7-IONBF")
            ):
                findings.append(
                    Finding(
                        "WARN",
                        "F7-IONBF",
                        "F7-Storage-Net",
                        str(path),
                        idx,
                        "`setvbuf(..., _IONBF, ...)` turns small reads into unbuffered SD card transactions",
                        "Use `_IOFBF` with a 32-64 KiB buffer matching FAT32 cluster size.",
                    )
                )

        # File-level F3-VRAM-DSB check
        if (
            file_has_vram_write
            and re.search(r"\b(?:memcpy|memset)\s*\(", clean_all)
            and not file_has_dsb
            and not is_suppressed("\n".join(raw_lines), "F3-VRAM-DSB")
        ):
            findings.append(
                Finding(
                    "WARN",
                    "F3-VRAM-DSB",
                    "F3-Memory-IPC",
                    str(path),
                    1,
                    "File allocates VRAM (`C3D_TexInitVRAM`/`vramAlloc`) and uses `memcpy`/`memset` without `__dsb()` barrier",
                    "Call `__dsb()` after direct CPU writes to uncached VRAM before PICA200 reads it.",
                )
            )

        # File-level F7-SOC-ERRNO check
        if (
            file_has_soc
            and re.search(r"\bEINPROGRESS\b", clean_all)
            and not has_soc_neg_err
            and not is_suppressed("\n".join(raw_lines), "F7-SOC-ERRNO")
        ):
            findings.append(
                Finding(
                    "WARN",
                    "F7-SOC-ERRNO",
                    "F7-Storage-Net",
                    str(path),
                    1,
                    "Non-blocking `soc:U` networking checks `EINPROGRESS` without handling raw negative `SO_ERROR` (`-26`)",
                    "Handle both POSIX `errno` and raw negative `soc:U` codes (`-26` = EINPROGRESS, `-7`, `-6`, `-38`).",
                )
            )


def scan_romfs(romfs_dir: Path, findings: List[Finding]) -> None:
    if not romfs_dir.exists():
        findings.append(
            Finding(
                "ERROR",
                "F7-ROMFS-MISSING",
                "F7-Storage-Net",
                str(romfs_dir),
                0,
                "RomFS directory does not exist",
                "Check path passed to `--romfs`.",
            )
        )
        return
    limit_2g = 2 * 1024 * 1024 * 1024
    seen_lower: dict[str, Path] = {}
    for root, _, filenames in os.walk(romfs_dir):
        for fn in filenames:
            p = Path(root) / fn
            rel = str(p.relative_to(romfs_dir)).replace("\\", "/")
            low = rel.lower()
            if low in seen_lower:
                findings.append(
                    Finding(
                        "ERROR",
                        "F7-ROMFS-CASE",
                        "F7-Storage-Net",
                        str(p),
                        0,
                        f"Case-colliding RomFS paths: `{rel}` vs `{seen_lower[low]}` (romfs:/ is strictly case-sensitive)",
                        "Normalize all RomFS asset paths to a single consistent case.",
                    )
                )
            else:
                seen_lower[low] = Path(rel)
            try:
                sz = p.stat().st_size
                if sz >= limit_2g:
                    findings.append(
                        Finding(
                            "ERROR",
                            "F7-ROMFS-2GB",
                            "F7-Storage-Net",
                            str(p),
                            0,
                            f"RomFS file `{rel}` is {sz} bytes (>= 2 GiB devkitARM 32-bit `off_t` limit)",
                            "Split archive into chunks strictly < 2 GiB or read via `FSFILE_Read` with `u64` offsets.",
                        )
                    )
            except OSError:
                pass


def scan_binary(bin_path: Path, findings: List[Finding]) -> None:
    if not bin_path.exists():
        findings.append(
            Finding(
                "ERROR",
                "F8-BIN-MISSING",
                "F8-Release-Hygiene",
                str(bin_path),
                0,
                "Release binary does not exist",
                "Build release binary first or check `--bin` path.",
            )
        )
        return
    data = bin_path.read_bytes()
    for needle in FORBIDDEN_RELEASE_STRINGS:
        if needle in data:
            findings.append(
                Finding(
                    "ERROR",
                    "F8-LEAKED-DEBUG",
                    "F8-Release-Hygiene",
                    str(bin_path),
                    0,
                    f"Forbidden debug/test marker `{needle.decode()}` leaked into release binary",
                    "Rebuild clean release binary without `CC_EXTRA` test/robot flags.",
                )
            )


def main() -> int:
    ap = argparse.ArgumentParser(
        description="Universal Pre-Build Static Auditor for New 3DS Ports (Bug Families F1-F8)."
    )
    ap.add_argument("paths", nargs="*", help="Source files or directories to scan")
    ap.add_argument("--romfs", type=Path, help="Optional RomFS directory to check (<2 GiB, case)")
    ap.add_argument("--bin", type=Path, help="Optional release code.bin/.elf to scan for debug leaks")
    ap.add_argument("--strict", action="store_true", help="Fail (exit 1) on warnings as well as errors")
    args = ap.parse_args()

    targets = [Path(p) for p in args.paths] if args.paths else [Path(".")]
    files = collect_files(targets)

    c_files = [p for p in files if p.suffix.lower() in CODE_EXTS]
    shader_files = [p for p in files if p.suffix.lower() in SHADER_EXTS]
    rsf_files = [p for p in files if p.suffix.lower() in RSF_EXTS]

    findings: List[Finding] = []
    scan_c_files(c_files, findings)
    for sp in shader_files:
        try:
            scan_shader(sp, sp.read_text(encoding="utf-8", errors="ignore").splitlines(), findings)
        except OSError:
            pass
    for rp in rsf_files:
        try:
            scan_rsf(rp, rp.read_text(encoding="utf-8", errors="ignore").splitlines(), findings)
        except OSError:
            pass

    if args.romfs:
        scan_romfs(args.romfs, findings)
    if args.bin:
        scan_binary(args.bin, findings)

    errors = [f for f in findings if f.severity == "ERROR"]
    warns = [f for f in findings if f.severity == "WARN"]

    print(
        f"[audit_3ds] scanned {len(c_files)} C/H, {len(shader_files)} PICA shaders, {len(rsf_files)} RSF -> "
        f"{len(errors)} error(s), {len(warns)} warning(s)"
    )
    for f in findings:
        loc = f"{f.path}:{f.line}" if f.line else f.path
        print(f"  [{f.severity}] [{f.family}/{f.rule_id}] {loc}")
        print(f"    Issue: {f.message}")
        print(f"    Fix:   {f.fix}")

    if errors or (args.strict and warns):
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
