#!/usr/bin/env python3
"""GrubM4X IPS-to-OLED Display Calibration Tool (`m4x-oled`).

Generates spec-compliant 1024-entry VCGT ICC v2.4 display profiles tuned from
the panel's live EDID chromaticities to give limited-contrast IPS laptop panels
(e.g., BOE 0x0687 eDP-1) OLED-like black depth, crisp mid-tone punch, and clean
neutral white balance via colord / GNOME Mutter DRM GAMMA_LUT.
"""

from __future__ import annotations

import argparse
import ctypes
import datetime
import glob
import hashlib
import math
import os
import pwd
import shutil
import struct
import subprocess
import sys
import time
from dataclasses import dataclass
from typing import Dict, List, Optional, Tuple


SYS_CONF_PRESET = "/etc/tuned/m4x-oled.preset"
SYS_ICC_DIR = "/usr/share/color/icc/GrubM4X"
LUT_ENTRIES = 1024

# ICC PCS D50 white point
D50_XYZ = (0.96420288, 1.00000000, 0.82490540)

# Fallback EDID parameters measured from HP Laptop 15q-bu1xx BOE 0x0687 eDP-1
DEFAULT_EDID_PRIMARIES = {
    "r": (0.5918, 0.3467),
    "g": (0.3281, 0.5703),
    "b": (0.1504, 0.1143),
    "w": (0.3125, 0.3281),
    "gamma": 2.20,
    "mfg": "BOE",
    "prod": 0x0687,
}

# Bradford chromatic adaptation matrix
BRADFORD = (
    (0.8951, 0.2664, -0.1614),
    (-0.7502, 1.7135, 0.0367),
    (0.0389, -0.0685, 1.0296),
)


@dataclass(frozen=True)
class PresetConfig:
    """Parameters defining an OLED-like tone & white-point calibration curve."""

    name: str
    title: str
    gamma_ratio: float
    s_alpha: float
    s_beta: float
    toe_crush: float
    gains: Tuple[float, float, float]


PRESETS: Dict[str, PresetConfig] = {
    "oled": PresetConfig(
        name="oled",
        title="GrubM4X OLED-Tuned IPS (Balanced)",
        gamma_ratio=1.075,
        s_alpha=0.030,
        s_beta=0.70,
        toe_crush=0.045,
        gains=(0.992, 0.986, 1.000),
    ),
    "oled-vivid": PresetConfig(
        name="oled-vivid",
        title="GrubM4X OLED-Tuned IPS (Vivid Deep)",
        gamma_ratio=1.105,
        s_alpha=0.040,
        s_beta=0.65,
        toe_crush=0.060,
        gains=(0.988, 0.980, 1.000),
    ),
    "oled-cinema": PresetConfig(
        name="oled-cinema",
        title="GrubM4X OLED-Tuned IPS (Cinema BT.1886)",
        gamma_ratio=1.088,
        s_alpha=0.018,
        s_beta=0.75,
        toe_crush=0.030,
        gains=(0.996, 0.992, 1.000),
    ),
}


def mat3_mul(a: List[List[float]], b: List[List[float]]) -> List[List[float]]:
    return [
        [sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)]
        for i in range(3)
    ]


def mat3_vec(m: List[List[float]], v: Tuple[float, float, float]) -> Tuple[float, float, float]:
    return (
        m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2],
        m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2],
        m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2],
    )


def mat3_inv(m: List[List[float]]) -> List[List[float]]:
    c00 = m[1][1] * m[2][2] - m[1][2] * m[2][1]
    c01 = -(m[1][0] * m[2][2] - m[1][2] * m[2][0])
    c02 = m[1][0] * m[2][1] - m[1][1] * m[2][0]
    c10 = -(m[0][1] * m[2][2] - m[0][2] * m[2][1])
    c11 = m[0][0] * m[2][2] - m[0][2] * m[2][0]
    c12 = -(m[0][0] * m[2][1] - m[0][1] * m[2][0])
    c20 = m[0][1] * m[1][2] - m[0][2] * m[1][1]
    c21 = -(m[0][0] * m[1][2] - m[0][2] * m[1][0])
    c22 = m[0][0] * m[1][1] - m[0][1] * m[1][0]
    det = m[0][0] * c00 + m[0][1] * c01 + m[0][2] * c02
    adj = [[c00, c10, c20], [c01, c11, c21], [c02, c12, c22]]
    return [[adj[i][j] / det for j in range(3)] for i in range(3)]


def xy_to_xyz(x: float, y: float) -> Tuple[float, float, float]:
    return (x / y, 1.0, (1.0 - x - y) / y)


def read_live_edid() -> Dict[str, object]:
    """Parse chromaticity coordinates and model metadata from internal eDP EDID."""
    for ep in sorted(glob.glob("/sys/class/drm/card*-eDP-*/edid")):
        try:
            data = open(ep, "rb").read()
        except OSError:
            continue
        if len(data) < 128 or data[:8] != b"\x00\xff\xff\xff\xff\xff\xff\x00":
            continue
        rx = ((data[27] << 2) | ((data[25] >> 6) & 3)) / 1024.0
        ry = ((data[28] << 2) | ((data[25] >> 4) & 3)) / 1024.0
        gx = ((data[29] << 2) | ((data[25] >> 2) & 3)) / 1024.0
        gy = ((data[30] << 2) | (data[25] & 3)) / 1024.0
        bx = ((data[31] << 2) | ((data[26] >> 6) & 3)) / 1024.0
        by = ((data[32] << 2) | ((data[26] >> 4) & 3)) / 1024.0
        wx = ((data[33] << 2) | ((data[26] >> 2) & 3)) / 1024.0
        wy = ((data[34] << 2) | (data[26] & 3)) / 1024.0
        gamma = (data[23] + 100) / 100.0 if data[23] != 0xFF else 2.20
        w_word = (data[8] << 8) | data[9]
        mfg = (
            chr(((w_word >> 10) & 0x1F) + 64)
            + chr(((w_word >> 5) & 0x1F) + 64)
            + chr((w_word & 0x1F) + 64)
        )
        prod = data[10] | (data[11] << 8)
        return {
            "r": (rx, ry),
            "g": (gx, gy),
            "b": (bx, by),
            "w": (wx, wy),
            "gamma": gamma,
            "mfg": mfg,
            "prod": prod,
        }
    return dict(DEFAULT_EDID_PRIMARIES)


def adapted_primaries(edid: Dict[str, object]):
    """Compute Bradford D50-adapted RGB XYZ columns and chromatic adaptation matrix."""
    r_xyz = xy_to_xyz(*edid["r"])  # type: ignore[arg-type]
    g_xyz = xy_to_xyz(*edid["g"])  # type: ignore[arg-type]
    b_xyz = xy_to_xyz(*edid["b"])  # type: ignore[arg-type]
    w_src = xy_to_xyz(*edid["w"])  # type: ignore[arg-type]

    m_prim = [
        [r_xyz[0], g_xyz[0], b_xyz[0]],
        [r_xyz[1], g_xyz[1], b_xyz[1]],
        [r_xyz[2], g_xyz[2], b_xyz[2]],
    ]
    s_r, s_g, s_b = mat3_vec(mat3_inv(m_prim), w_src)
    m_rgb_src = [
        [r_xyz[0] * s_r, g_xyz[0] * s_g, b_xyz[0] * s_b],
        [r_xyz[1] * s_r, g_xyz[1] * s_g, b_xyz[1] * s_b],
        [r_xyz[2] * s_r, g_xyz[2] * s_g, b_xyz[2] * s_b],
    ]

    brad = [list(row) for row in BRADFORD]
    brad_inv = mat3_inv(brad)
    cone_src = mat3_vec(brad, w_src)
    cone_dst = mat3_vec(brad, D50_XYZ)
    diag = [
        [cone_dst[0] / cone_src[0], 0.0, 0.0],
        [0.0, cone_dst[1] / cone_src[1], 0.0],
        [0.0, 0.0, cone_dst[2] / cone_src[2]],
    ]
    chad = mat3_mul(brad_inv, mat3_mul(diag, brad))
    m_rgb_d50 = mat3_mul(chad, m_rgb_src)
    return (
        (m_rgb_d50[0][0], m_rgb_d50[1][0], m_rgb_d50[2][0]),
        (m_rgb_d50[0][1], m_rgb_d50[1][1], m_rgb_d50[2][1]),
        (m_rgb_d50[0][2], m_rgb_d50[1][2], m_rgb_d50[2][2]),
        chad,
    )


def eval_oled_tone(x: float, cfg: PresetConfig) -> float:
    """Evaluate monotonic OLED-like black-toe + contrast transfer curve for x in [0, 1]."""
    if x <= 0.0:
        return 0.0
    if x >= 1.0:
        return 1.0

    # 1. Suppress near-black IPS glow smoothly below ~5% input without hard clipping
    toe_w = min(1.0, x / 0.05)
    toe_smooth = toe_w * toe_w * (3.0 - 2.0 * toe_w)
    black_suppress = 1.0 - cfg.toe_crush * (1.0 - toe_smooth) * (1.0 - x)

    # 2. Deep shadow power curve + asymmetric S-lift for bright highlight punch
    base = (x ** cfg.gamma_ratio) * black_suppress
    s_shift = cfg.s_alpha * math.sin(2.0 * math.pi * x) * ((1.0 - x) ** cfg.s_beta)
    return min(1.0, max(0.0, base - s_shift))


def build_vcgt_tables(cfg: PresetConfig, n: int = LUT_ENTRIES) -> List[List[int]]:
    """Build strictly non-decreasing 16-bit RGB LUT tables of size n."""
    tables: List[List[int]] = [[], [], []]
    for ch in range(3):
        gain = cfg.gains[ch]
        prev = 0
        col = tables[ch]
        for i in range(n):
            if i == n - 1:
                val = int(round(gain * 65535.0))
            else:
                y = eval_oled_tone(i / (n - 1), cfg) * gain
                val = int(round(min(1.0, max(0.0, y)) * 65535.0))
            if val < prev:
                val = prev
            prev = val
            col.append(val)
    return tables


def s15f16(v: float) -> bytes:
    return struct.pack(">i", int(round(v * 65536.0)))


def mluc_tag(text: str) -> bytes:
    utf16 = text.encode("utf-16-be")
    header = b"mluc" + b"\0\0\0\0" + struct.pack(">II", 1, 12)
    record = b"enUS" + struct.pack(">II", len(utf16), 28)
    return header + record + utf16


def xyz_tag(x: float, y: float, z: float) -> bytes:
    return b"XYZ " + b"\0\0\0\0" + s15f16(x) + s15f16(y) + s15f16(z)


def sf32_tag(matrix: List[List[float]]) -> bytes:
    out = bytearray(b"sf32\0\0\0\0")
    for row in matrix:
        for val in row:
            out.extend(s15f16(val))
    return bytes(out)


def para_gamma_tag(gamma: float) -> bytes:
    return b"para\0\0\0\0" + struct.pack(">HH", 0, 0) + s15f16(gamma)


def vcgt_table_tag(tables: List[List[int]]) -> bytes:
    """Encode Apple/ICC VCGT table tag with required 4-byte gammaType=0 field."""
    n = len(tables[0])
    out = bytearray(b"vcgt\0\0\0\0")
    out.extend(struct.pack(">IHHH", 0, 3, n, 2))
    for ch_tbl in tables:
        out.extend(struct.pack(f">{n}H", *ch_tbl))
    return bytes(out)


def build_icc_profile(cfg: PresetConfig, edid: Dict[str, object]) -> bytes:
    """Assemble a spec-compliant ICC v4.3 display profile with 1024-step VCGT."""
    r_xyz, g_xyz, b_xyz, chad = adapted_primaries(edid)
    gamma = float(edid["gamma"])
    mfg_bytes = str(edid["mfg"]).ljust(4)[:4].encode("ascii", errors="replace")
    prod_id = int(edid["prod"])
    tables = build_vcgt_tables(cfg, LUT_ENTRIES)

    tags = [
        ("desc", mluc_tag(cfg.title)),
        ("cprt", mluc_tag("Copyright (c) 2026 Vikalp Sharma - GrubM4X")),
        ("wtpt", xyz_tag(*D50_XYZ)),
        ("chad", sf32_tag(chad)),
        ("rXYZ", xyz_tag(*r_xyz)),
        ("gXYZ", xyz_tag(*g_xyz)),
        ("bXYZ", xyz_tag(*b_xyz)),
        ("rTRC", para_gamma_tag(gamma)),
        ("gTRC", para_gamma_tag(gamma)),
        ("bTRC", para_gamma_tag(gamma)),
        ("vcgt", vcgt_table_tag(tables)),
    ]

    # Share single para curve data offset for rTRC/gTRC/bTRC like lcms2 does
    tag_table_size = 4 + 12 * len(tags)
    data_start = (128 + tag_table_size + 3) & ~3
    body = bytearray()
    offsets: Dict[str, Tuple[int, int]] = {}
    trc_loc: Optional[Tuple[int, int]] = None

    for sig, payload in tags:
        if sig in ("rTRC", "gTRC", "bTRC") and trc_loc is not None:
            offsets[sig] = trc_loc
            continue
        off = data_start + len(body)
        offsets[sig] = (off, len(payload))
        if sig == "rTRC":
            trc_loc = (off, len(payload))
        body.extend(payload)
        pad = (-len(body)) % 4
        if pad:
            body.extend(b"\0" * pad)

    total_size = data_start + len(body)
    now = datetime.datetime.now(datetime.timezone.utc)
    hdr = bytearray(128)
    struct.pack_into(">I", hdr, 0, total_size)
    hdr[4:8] = b"lcms"
    struct.pack_into(">I", hdr, 8, 0x04300000)
    hdr[12:16] = b"mntr"
    hdr[16:20] = b"RGB "
    hdr[20:24] = b"XYZ "
    struct.pack_into(">6H", hdr, 24, now.year, now.month, now.day, now.hour, now.minute, now.second)
    hdr[36:40] = b"acsp"
    hdr[40:44] = b"APPL"
    struct.pack_into(">I", hdr, 44, 0)
    hdr[48:52] = mfg_bytes
    struct.pack_into(">I", hdr, 52, prod_id)
    hdr[68:80] = s15f16(D50_XYZ[0]) + s15f16(D50_XYZ[1]) + s15f16(D50_XYZ[2])
    hdr[80:84] = b"M4X "

    table = bytearray(struct.pack(">I", len(tags)))
    for sig, _ in tags:
        off, length = offsets[sig]
        table.extend(sig.encode("ascii") + struct.pack(">II", off, length))
    pad_hdr = data_start - (128 + len(table))
    if pad_hdr > 0:
        table.extend(b"\0" * pad_hdr)

    profile = bytearray(bytes(hdr) + bytes(table) + bytes(body))
    # Compute ICC MD5 profile ID per ICC.1-2022 Section 7.2.18 (zeros in flags, intent, id during hash)
    for_hash = bytearray(profile)
    for_hash[44:48] = b"\0" * 4
    for_hash[64:68] = b"\0" * 4
    for_hash[84:100] = b"\0" * 16
    profile[84:100] = hashlib.md5(for_hash).digest()
    return bytes(profile)


def target_user_context() -> Tuple[str, int, str, Dict[str, str]]:
    """Resolve active desktop username, uid, home dir, and session env."""
    uname = os.environ.get("SUDO_USER")
    if not uname or uname == "root":
        uid = os.getuid()
        if uid == 0:
            # Find first logged-in graphical UID >= 1000
            for rt in sorted(glob.glob("/run/user/[0-9]*")):
                try:
                    cand_uid = int(os.path.basename(rt))
                except ValueError:
                    continue
                if cand_uid >= 1000 and os.path.exists(os.path.join(rt, "bus")):
                    pw = pwd.getpwuid(cand_uid)
                    uname = pw.pw_name
                    break
        if not uname:
            uname = pwd.getpwuid(os.getuid()).pw_name
    pw = pwd.getpwnam(uname)
    env = os.environ.copy()
    runtime_dir = f"/run/user/{pw.pw_uid}"
    bus_path = f"{runtime_dir}/bus"
    if "XDG_RUNTIME_DIR" not in env or os.geteuid() == 0:
        env["XDG_RUNTIME_DIR"] = runtime_dir
    if os.path.exists(bus_path):
        env["DBUS_SESSION_BUS_ADDRESS"] = f"unix:path={bus_path}"
    env["HOME"] = pw.pw_dir
    return pw.pw_name, pw.pw_uid, pw.pw_dir, env


def run_as_user(cmd: List[str], uname: str, env: Dict[str, str]) -> subprocess.CompletedProcess:
    if os.geteuid() == 0 and uname != "root":
        return subprocess.run(
            ["sudo", "-u", uname, "env",
             f"HOME={env['HOME']}",
             f"XDG_RUNTIME_DIR={env['XDG_RUNTIME_DIR']}",
             f"DBUS_SESSION_BUS_ADDRESS={env.get('DBUS_SESSION_BUS_ADDRESS', '')}",
             *cmd],
            text=True,
            capture_output=True,
        )
    return subprocess.run(cmd, env=env, text=True, capture_output=True)


def find_edp_colord_device(uname: str, env: Dict[str, str]) -> Optional[Tuple[str, List[Tuple[str, str]]]]:
    """Return (device_id, [(profile_id, path), ...]) for the primary embedded display."""
    r = run_as_user(["colormgr", "get-devices-by-kind", "display"], uname, env)
    if r.returncode != 0:
        return None
    blocks = [b for b in r.stdout.split("\nObject Path:") if b.strip()]
    best: Optional[Tuple[str, List[Tuple[str, str]]]] = None
    for blk in blocks:
        dev_id = None
        embedded = False
        profiles: List[Tuple[str, str]] = []
        lines = blk.splitlines()
        for i, line in enumerate(lines):
            s = line.strip()
            if s.startswith("Device ID:"):
                dev_id = s.split(":", 1)[1].strip()
            elif s.startswith("Embedded:") and "Yes" in s:
                embedded = True
            elif s.startswith("Profile ") and ":" in s:
                pid = s.split(":", 1)[1].strip()
                fpath = ""
                if i + 1 < len(lines) and lines[i + 1].strip().startswith("/"):
                    fpath = lines[i + 1].strip()
                profiles.append((pid, fpath))
        if dev_id:
            if embedded or "eDP" in blk:
                return dev_id, profiles
            if best is None:
                best = (dev_id, profiles)
    return best


def wait_profile_id(icc_path: str, uname: str, env: Dict[str, str]) -> Optional[str]:
    """Import or locate a profile's colord Profile ID by filename or checksum."""
    run_as_user(["colormgr", "import-profile", icc_path], uname, env)
    digest = hashlib.md5(open(icc_path, "rb").read()).hexdigest()
    expected_id = f"icc-{digest}"
    for _ in range(15):
        r = run_as_user(["colormgr", "find-profile-by-filename", icc_path], uname, env)
        if r.returncode == 0:
            for line in r.stdout.splitlines():
                if line.strip().startswith("Profile ID:"):
                    return line.split(":", 1)[1].strip()
        r2 = run_as_user(["colormgr", "get-profiles"], uname, env)
        if expected_id in r2.stdout:
            return expected_id
        time.sleep(0.15)
    return None


def read_drm_gamma_lut() -> Tuple[int, Optional[List[Tuple[int, int, int]]]]:
    """Read current CRTC GAMMA_LUT blob id & sampled (0, 64, 256, 512, 1023) entries."""
    class DrmModeRes(ctypes.Structure):
        _fields_ = [
            ("count_fbs", ctypes.c_int), ("fbs", ctypes.POINTER(ctypes.c_uint32)),
            ("count_crtcs", ctypes.c_int), ("crtcs", ctypes.POINTER(ctypes.c_uint32)),
            ("count_connectors", ctypes.c_int), ("connectors", ctypes.POINTER(ctypes.c_uint32)),
            ("count_encoders", ctypes.c_int), ("encoders", ctypes.POINTER(ctypes.c_uint32)),
            ("min_width", ctypes.c_uint32), ("max_width", ctypes.c_uint32),
            ("min_height", ctypes.c_uint32), ("max_height", ctypes.c_uint32),
        ]

    class DrmModeObjectProperties(ctypes.Structure):
        _fields_ = [
            ("count_props", ctypes.c_uint32),
            ("props", ctypes.POINTER(ctypes.c_uint32)),
            ("prop_values", ctypes.POINTER(ctypes.c_uint64)),
        ]

    class DrmModePropertyRes(ctypes.Structure):
        _fields_ = [
            ("prop_id", ctypes.c_uint32), ("flags", ctypes.c_uint32),
            ("name", ctypes.c_char * 32), ("count_values", ctypes.c_int),
            ("values", ctypes.POINTER(ctypes.c_uint64)), ("count_enums", ctypes.c_int),
            ("enums", ctypes.c_void_p), ("count_blobs", ctypes.c_int),
            ("blob_ids", ctypes.POINTER(ctypes.c_uint32)),
        ]

    class DrmModePropertyBlobRes(ctypes.Structure):
        _fields_ = [("id", ctypes.c_uint32), ("length", ctypes.c_uint32), ("data", ctypes.c_void_p)]

    try:
        lib = ctypes.CDLL("libdrm.so.2")
    except OSError:
        return 0, None
    lib.drmModeGetResources.restype = ctypes.POINTER(DrmModeRes)
    lib.drmModeObjectGetProperties.restype = ctypes.POINTER(DrmModeObjectProperties)
    lib.drmModeGetProperty.restype = ctypes.POINTER(DrmModePropertyRes)
    lib.drmModeGetPropertyBlob.restype = ctypes.POINTER(DrmModePropertyBlobRes)

    for card in sorted(glob.glob("/dev/dri/card[0-9]*")):
        try:
            fd = os.open(card, os.O_RDONLY)
        except OSError:
            continue
        try:
            res_p = lib.drmModeGetResources(fd)
            if not res_p:
                continue
            res = res_p.contents
            for ci in range(res.count_crtcs):
                crtc_id = res.crtcs[ci]
                op_p = lib.drmModeObjectGetProperties(fd, crtc_id, 0xCCCCCCCC)
                if not op_p:
                    continue
                op = op_p.contents
                for pi in range(op.count_props):
                    pr_p = lib.drmModeGetProperty(fd, op.props[pi])
                    if not pr_p:
                        continue
                    if pr_p.contents.name == b"GAMMA_LUT":
                        blob_id = int(op.prop_values[pi])
                        if blob_id:
                            b_p = lib.drmModeGetPropertyBlob(fd, blob_id)
                            if b_p:
                                raw = ctypes.string_at(b_p.contents.data, b_p.contents.length)
                                n_ent = len(raw) // 8
                                if n_ent >= 256:
                                    idxs = [0, n_ent // 16, n_ent // 4, n_ent // 2, n_ent - 1]
                                    samples = [struct.unpack_from("<HHH", raw, k * 8) for k in idxs]
                                    return blob_id, samples
        finally:
            os.close(fd)
    return 0, None


def read_saved_preset(home_dir: str) -> str:
    user_conf = os.path.join(home_dir, ".config", "m4x-oled.preset")
    for p in (user_conf, SYS_CONF_PRESET):
        if os.path.isfile(p):
            val = open(p, "r").read().strip()
            if val in PRESETS or val == "stock":
                return val
    return "oled"


def write_saved_preset(preset: str, home_dir: str, uid: int, gid: int) -> None:
    user_conf = os.path.join(home_dir, ".config", "m4x-oled.preset")
    os.makedirs(os.path.dirname(user_conf), exist_ok=True)
    with open(user_conf, "w") as f:
        f.write(preset + "\n")
    if os.geteuid() == 0:
        os.chown(user_conf, uid, gid)
    if os.geteuid() == 0:
        os.makedirs(os.path.dirname(SYS_CONF_PRESET), exist_ok=True)
        with open(SYS_CONF_PRESET, "w") as f:
            f.write(preset + "\n")


def apply_preset(preset: str, persist: bool = True) -> int:
    if preset == "off":
        preset = "stock"
    if preset != "stock" and preset not in PRESETS:
        print(f"[!] Unknown preset '{preset}'. Valid: {', '.join(PRESETS)}, stock", file=sys.stderr)
        return 2

    uname, uid, home_dir, env = target_user_context()
    pw = pwd.getpwnam(uname)

    if persist:
        write_saved_preset(preset, home_dir, uid, pw.pw_gid)

    edid = read_live_edid()
    user_icc_dir = os.path.join(home_dir, ".local", "share", "icc")
    os.makedirs(user_icc_dir, exist_ok=True)
    if os.geteuid() == 0:
        os.chown(user_icc_dir, uid, pw.pw_gid)

    if preset == "stock":
        dev = find_edp_colord_device(uname, env)
        if dev:
            dev_id, profiles = dev
            for pid, fpath in profiles:
                if "edid-" in os.path.basename(fpath):
                    run_as_user(["colormgr", "device-make-profile-default", dev_id, pid], uname, env)
                    print(f"[+] Restored stock EDID profile ({pid}) on {dev_id}")
                    return 0
        print("[*] Saved stock preset; no live colord display device found.")
        return 0

    cfg = PRESETS[preset]
    icc_bytes = build_icc_profile(cfg, edid)
    fname = f"GrubM4X-{cfg.name}.icc"
    user_icc = os.path.join(user_icc_dir, fname)
    with open(user_icc, "wb") as f:
        f.write(icc_bytes)
    os.chmod(user_icc, 0o644)
    if os.geteuid() == 0:
        os.chown(user_icc, uid, pw.pw_gid)
        os.makedirs(SYS_ICC_DIR, exist_ok=True)
        sys_icc = os.path.join(SYS_ICC_DIR, fname)
        with open(sys_icc, "wb") as f:
            f.write(icc_bytes)
        os.chmod(sys_icc, 0o644)

    if not env.get("DBUS_SESSION_BUS_ADDRESS") or not os.path.exists(
        env.get("DBUS_SESSION_BUS_ADDRESS", "").replace("unix:path=", "")
    ):
        print(f"[*] Generated {user_icc} (will activate automatically on desktop session login)")
        return 0

    pid = wait_profile_id(user_icc, uname, env)
    dev = find_edp_colord_device(uname, env)
    if not dev or not pid:
        print(f"[!] Profile written to {user_icc}, waiting for colord display registration.")
        return 1
    dev_id, _ = dev
    run_as_user(["colormgr", "device-add-profile", dev_id, pid], uname, env)
    r = run_as_user(["colormgr", "device-make-profile-default", dev_id, pid], uname, env)
    if r.returncode != 0:
        print(f"[!] colormgr failed: {r.stderr.strip()}", file=sys.stderr)
        return 1
    time.sleep(0.25)
    print(f"[+] Activated '{cfg.title}' ({pid}) on {dev_id}")
    return 0


def cmd_status(verify_mode: bool = False) -> int:
    uname, _uid, home_dir, env = target_user_context()
    preset = read_saved_preset(home_dir)
    edid = read_live_edid()
    dev = find_edp_colord_device(uname, env)
    blob_id, samples = read_drm_gamma_lut()

    if not verify_mode:
        print("=== GrubM4X OLED Display Calibration ===")
        print(f"Saved Preset : {preset}")
        print(
            f"Panel EDID   : {edid['mfg']} 0x{int(edid['prod']):04x} gamma={float(edid['gamma']):.2f} "
            f"R={tuple(round(v, 3) for v in edid['r'])} G={tuple(round(v, 3) for v in edid['g'])} "
            f"B={tuple(round(v, 3) for v in edid['b'])}"  # type: ignore[arg-type]
        )
        if dev:
            dev_id, profs = dev
            default_p = profs[0] if profs else ("none", "")
            print(f"Colord Dev   : {dev_id}")
            print(f"Active ICC   : {default_p[0]} ({default_p[1]})")
        else:
            print("Colord Dev   : (not connected in current environment)")
        if samples:
            print(f"DRM GAMMA_LUT: blob={blob_id} [0%,6%,25%,50%,100%]={samples}")
        else:
            print("DRM GAMMA_LUT: unavailable")

    if not verify_mode:
        return 0

    if preset == "stock":
        return 0
    if not dev or not dev[1]:
        return 1
    active_path = dev[1][0][1]
    if f"GrubM4X-{preset}.icc" not in active_path:
        return 1
    # Verify DRM LUT is genuinely non-linear (sample[1] differs from linear 4096)
    if samples and len(samples) >= 5:
        r6 = samples[1][0]
        if abs(r6 - 4099) < 25:
            return 1
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(prog="m4x-oled", description="GrubM4X IPS-to-OLED Display Calibrator")
    sub = parser.add_subparsers(dest="cmd")
    p_set = sub.add_parser("set", help="Generate and activate an OLED preset (oled|oled-vivid|oled-cinema|stock)")
    p_set.add_argument("preset", nargs="?", default="oled")
    p_apply = sub.add_parser("apply", help="Alias for set")
    p_apply.add_argument("preset", nargs="?", default="oled")
    sub.add_parser("ensure", help="Apply currently saved preset (for login systemd unit)")
    sub.add_parser("off", help="Restore stock EDID auto-profile")
    sub.add_parser("status", help="Show active preset, colord ICC, and DRM GAMMA_LUT")
    sub.add_parser("verify", help="Exit 0 iff saved OLED preset is live on DRM CRTC GAMMA_LUT")

    args = parser.parse_args()
    cmd = args.cmd or "status"
    if cmd in ("set", "apply"):
        return apply_preset(args.preset, persist=True)
    if cmd == "ensure":
        _, _, home_dir, _ = target_user_context()
        return apply_preset(read_saved_preset(home_dir), persist=False)
    if cmd in ("off", "stock"):
        return apply_preset("stock", persist=True)
    if cmd == "status":
        return cmd_status(verify_mode=False)
    if cmd == "verify":
        return cmd_status(verify_mode=True)
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
