"""Compile the HouseNX HOME loader and package its public, fixed SD target."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
HBL = ROOT / "vendor/sphaira/hbl"
BUILD = ROOT / "build/forwarder"
PUBLIC = ROOT / "dist/public"
NSP = "HouseNX-Forwarder.nsp"
TARGET = b"sdmc:/switch/HouseNX/HouseNX.nro"
TITLE_ID = 0x054635818CF73000
PACKER = ROOT / "build/forwarder-tools/hacbrewpack"
FILES = ("exefs/main", "exefs/main.npdm", "control/control.nacp",
         "control/icon_AmericanEnglish.dat", "romfs/nextNroPath", "romfs/nextArgv",
         "romfs/Sphaira-LICENSE.txt", "romfs/nx-hbloader-LICENSE.txt", "romfs/libnx-LICENSE.txt")


def require(condition, message):
    if not condition:
        raise ValueError(message)


def control(version):
    """Reuse only the NACP and the icon from the checked launcher."""
    nro = (PUBLIC / "HouseNX.nro").read_bytes()
    aset, = struct.unpack_from("<I", nro, 24)
    require(nro[16:20] == b"NRO0" and nro[aset:aset+4] == b"ASET", "Invalid launcher")
    io, il, no, nl = struct.unpack_from("<4Q", nro, aset+8)
    icon = nro[aset+io:aset+io+il]
    nacp = bytearray(nro[aset+no:aset+no+nl])
    require(icon == (ROOT / "docs/icon.jpg").read_bytes(), "Unexpected launcher icon")
    require(len(nacp) == 0x4000 and nacp.startswith(b"HouseNX\0"), "Wrong NACP")
    require(nacp[0x3060:0x3070].split(b"\0")[0] == version.encode(), "Version mismatch")
    # The loader uses no Switch account, custom startup logo or console save.
    nacp[0x3025:0x3028] = bytes((0, 0, 1))
    nacp[0x30f1:0x30f4] = bytes(3)
    for offset in (0x3080, 0x3088, 0x3090, 0x3098, 0x3148, 0x3150, 0x3158, 0x3160):
        struct.pack_into("<Q", nacp, offset, 0)
    return icon, nacp


def stage(version):
    sdk = Path(os.environ.get("DEVKITPRO", "C:/devkitPro"))
    if os.name == "nt" and not sdk.is_dir():
        sdk = Path("C:/devkitPro")
    os.environ["DEVKITPRO"] = sdk.as_posix()
    for name in FILES:
        (BUILD / name).parent.mkdir(exist_ok=True, parents=True)
    icon, nacp = control(version)
    (BUILD / "control/icon_AmericanEnglish.dat").write_bytes(icon)
    (BUILD / "control/control.nacp").write_bytes(nacp)
    for name in ("nextNroPath", "nextArgv"):
        (BUILD / "romfs" / name).write_bytes(TARGET)
    shutil.copyfile(HBL.parent / "LICENSE", BUILD / "romfs/Sphaira-LICENSE.txt")
    shutil.copyfile(HBL / "nx-hbloader.LICENSE.md", BUILD / "romfs/nx-hbloader-LICENSE.txt")
    shutil.copyfile(ROOT / "vendor/LICENSE-libnx.txt", BUILD / "romfs/libnx-LICENSE.txt")
    cfg = json.loads((HBL / "hbl.json").read_text())
    cfg["name"] = "HouseNX"
    for key in ("title_id", "title_id_range_min", "title_id_range_max"):
        cfg[key] = f"0x{TITLE_ID:016x}"
    spec = BUILD / "forwarder.json"
    spec.write_text(json.dumps(cfg, indent=2) + "\n")

    def run(*args):
        subprocess.run([p.as_posix() if isinstance(p, Path) else p for p in args], check=True)

    cc = sdk / "devkitA64/bin/aarch64-none-elf-gcc"
    flags = ["-O2", "-march=armv8-a+crc", "-mtune=cortex-a57", "-ffixed-x18",
             "-fPIE", "-ffunction-sections", "-fdata-sections", "-D__SWITCH__",
             '-DVERSION="3.0.0"', "-isystem", sdk / "libnx/include"]
    objects = []
    for src in ("main.c", "trampoline.s"):
        obj = BUILD / (src + ".o")
        run(cc, *flags, "-c", HBL / "source" / src, "-o", obj)
        objects.append(obj)
    elf = BUILD / "hbl.elf"
    run(cc, *flags, "-specs=" + (sdk / "libnx/switch.specs").as_posix(),
        "-Wl,-wrap,exit", *objects, "-L" + (sdk / "libnx/lib").as_posix(), "-lnx", "-o", elf)
    run(sdk / "tools/bin/elf2nso", elf, BUILD / "exefs/main")
    run(sdk / "tools/bin/npdmtool", spec, BUILD / "exefs/main.npdm")
    verify_stage(version)


def verify_stage(version):
    icon, nacp = control(version)
    require((BUILD / "control/control.nacp").read_bytes() == nacp, "Invalid control")
    require((BUILD / "control/icon_AmericanEnglish.dat").read_bytes() == icon, "Wrong icon")
    require((BUILD / "exefs/main").read_bytes()[:4] == b"NSO0", "Invalid loader")
    spec = (BUILD / "exefs/main.npdm").read_bytes()
    require(spec[:4] == b"META" and spec[12] & 1, "Expected an AArch64 loader")
    aci, acid = struct.unpack_from("<I4xI", spec, 0x70)
    require(spec[aci:aci+4] == b"ACI0" and spec[acid+512:acid+516] == b"ACID", "Invalid NPDM")
    require(struct.unpack_from("<Q", spec, aci+0x10) == (TITLE_ID,) and
            struct.unpack_from("<QQ", spec, acid+0x210) == (TITLE_ID, TITLE_ID), "Invalid title ID")
    for name in ("nextNroPath", "nextArgv"):
        require((BUILD / "romfs" / name).read_bytes() == TARGET, "Wrong SD path")
    print(f"Verified HouseNX {version} loader {TITLE_ID:016X} -> {TARGET.decode()}")


def verify_nsp(payload, version):
    """Validate PFS0, all three content IDs and the visible homebrew payload."""
    require(0x100 < len(payload) <= 2*1024*1024 and payload[:4] == b"PFS0", "Invalid NSP")
    count, size = struct.unpack_from("<II", payload, 4)
    require(count == 3 and 0 < size < 1024, "Wrong number of NSP entries")
    strings = 16 + 24*count
    begin = strings + size
    used, names, entries = 0, set(), []
    for i in range(count):
        off, n, name_off = struct.unpack_from("<QQI", payload, 16 + 24*i)
        require(name_off < size and off == used and n >= 0xc00 and begin+off+n <= len(payload),
                "Invalid NCA extent")
        start = strings + name_off
        name = payload[start:payload.index(b"\0", start, begin)].decode("ascii")
        require(re.fullmatch(r"[0-9a-f]{32}(?:\.cnmt)?\.nca", name) and name not in names,
                "Unexpected NSP entry")
        data = payload[begin+off:begin+off+n]
        require(hashlib.sha256(data).hexdigest()[:32] == name[:32], "NCA checksum mismatch")
        entries.append(data)
        names.add(name)
        used += n
    require(begin+used == len(payload) and sum(".cnmt." in n for n in names) == 1, "Invalid NSP layout")
    icon, _ = control(version)
    require(any(icon in e and version.encode()+b"\0" in e and b"HouseNX\0" in e for e in entries),
            "Missing HouseNX control data")
    loader = (BUILD / "exefs/main").read_bytes()
    require(any(loader in e and e.count(TARGET) >= 2 and b"nextNroPath" in e and
                b"nextArgv" in e and struct.pack("<Q", TITLE_ID) in e for e in entries),
            "Invalid embedded loader or SD path")
    print(f"Verified {NSP} ({len(payload)} bytes)")


def package(version, destination):
    verify_stage(version)
    # The caller supplies exactly two lines via stdin, never command-line secrets.
    keys = sys.stdin.buffer.read(256).splitlines()
    require(len(keys) == 2 and all(re.fullmatch(rb"[0-9a-fA-F]+", k) and len(k) == size
                                   for k, size in zip(keys, (64, 32))), "Invalid packaging inputs")
    with tempfile.TemporaryDirectory(prefix="housenx-") as tmp:
        work = Path(tmp)
        for name in FILES:
            (work / name).parent.mkdir(exist_ok=True)
            shutil.copyfile(BUILD / name, work / name)
        keyfile = work / "keys.dat"
        with keyfile.open("xb") as f:
            keyfile.chmod(0o600)
            f.write(b"header_key = " + keys[0] + b"\nkey_area_key_application_00 = " + keys[1] + b"\n")
        # Never send packer output, environment or intermediate files to CI logs.
        packed = subprocess.run([PACKER, "--keyset", keyfile, "--titleid", f"{TITLE_ID:016x}",
                                 "--nologo", "--nopatchnacplogo", "--plaintext"],
                                cwd=work, env={"HOME": tmp, "PATH": "/usr/bin:/bin"},
                                stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                                stderr=subprocess.DEVNULL, timeout=90)
        require(packed.returncode == 0, "hacBrewPack failed")
        payload = (work / "hacbrewpack_nsp" / f"{TITLE_ID:016x}.nsp").read_bytes()
    require(all(k not in payload and bytes.fromhex(k.decode()) not in payload for k in keys),
            "Refusing to publish sensitive data")
    verify_nsp(payload, version)
    destination.mkdir(parents=True, exist_ok=True)
    (destination / NSP).write_bytes(payload)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("stage", "package", "verify"))
    parser.add_argument("version")
    parser.add_argument("--out", type=Path, default=PUBLIC)
    args = parser.parse_args()
    if args.command == "stage":
        stage(args.version)
    elif args.command == "package":
        package(args.version, args.out)
    else:
        verify_stage(args.version)
        verify_nsp((args.out / NSP).read_bytes(), args.version)
