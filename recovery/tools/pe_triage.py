"""Phase 1 PE triage: headers, sections, imports, Rich header, debug dir, compiler hints.

Usage: python -I pe_triage.py <exe> [<exe> ...]   (writes JSON + text summary to stdout)
"""
import sys, json, hashlib, math, re, datetime
import pefile

MACHINES = {0x14c: "x86 (i386)", 0x8664: "x64 (AMD64)", 0x1c0: "ARM", 0xaa64: "ARM64"}
SUBSYS = {2: "Windows GUI", 3: "Windows console"}

# Rich header product IDs (subset) -> toolchain. Source: community "comp_id" tables.
def rich_product(prod_id):
    if 0x00fd <= prod_id <= 0x0106: return "VS2015-2022 (14.x)"
    if 0x00db <= prod_id <= 0x00e8: return "VS2013 (12.0)"
    if 0x00cd <= prod_id <= 0x00da: return "VS2012 (11.0)"
    if 0x009a <= prod_id <= 0x00ab: return "VS2010 (10.0)"
    if 0x0083 <= prod_id <= 0x0099: return "VS2008 (9.0)"
    if 0x006d <= prod_id <= 0x0082: return "VS2005 (8.0)"
    return "unknown"

RICH_KIND = {0x0102: "Linker", 0x0103: "Cvtres", 0x0104: "C (cl)", 0x0105: "C++ (cl)",
             0x0106: "Exports", 0x0101: "Import lib", 0x00ff: "MASM", 0x0100: "Linker(alt)"}

def entropy(b):
    if not b: return 0.0
    c = [0]*256
    for x in b: c[x] += 1
    return -sum(n/len(b)*math.log2(n/len(b)) for n in c if n)

def triage(path):
    data = open(path, "rb").read()
    pe = pefile.PE(data=data)
    fh, oh = pe.FILE_HEADER, pe.OPTIONAL_HEADER
    r = {
        "file": path, "size": len(data),
        "sha256": hashlib.sha256(data).hexdigest(),
        "machine": MACHINES.get(fh.Machine, hex(fh.Machine)),
        "pe_type": "PE32+" if oh.Magic == 0x20b else "PE32",
        "timestamp": datetime.datetime.utcfromtimestamp(fh.TimeDateStamp).isoformat() + "Z",
        "timestamp_raw": hex(fh.TimeDateStamp),
        "characteristics": hex(fh.Characteristics),
        "linker": f"{oh.MajorLinkerVersion}.{oh.MinorLinkerVersion}",
        "os_version": f"{oh.MajorOperatingSystemVersion}.{oh.MinorOperatingSystemVersion}",
        "subsystem": SUBSYS.get(oh.Subsystem, oh.Subsystem),
        "image_base": hex(oh.ImageBase), "entry_rva": hex(oh.AddressOfEntryPoint),
        "dll_characteristics": hex(oh.DllCharacteristics),
        "aslr": bool(oh.DllCharacteristics & 0x40), "nx": bool(oh.DllCharacteristics & 0x100),
        "large_address_aware": bool(fh.Characteristics & 0x20),
        "checksum": hex(oh.CheckSum),
        "sections": [], "imports": {}, "rich": [], "debug": [], "hints": [],
    }
    for s in pe.sections:
        r["sections"].append({
            "name": s.Name.rstrip(b"\0").decode(errors="replace"),
            "va": hex(s.VirtualAddress), "vsize": hex(s.Misc_VirtualSize),
            "rawsize": hex(s.SizeOfRawData), "flags": hex(s.Characteristics),
            "entropy": round(entropy(s.get_data()), 3)})
    if hasattr(pe, "DIRECTORY_ENTRY_IMPORT"):
        for imp in pe.DIRECTORY_ENTRY_IMPORT:
            names = [(i.name.decode() if i.name else f"#{i.ordinal}") for i in imp.imports]
            r["imports"][imp.dll.decode()] = names
    rich = pe.parse_rich_header()
    if rich:
        v = rich["values"]
        for i in range(0, len(v), 2):
            comp, cnt = v[i], v[i+1]
            prod, build = comp >> 16, comp & 0xffff
            r["rich"].append({"prod": hex(prod), "build": build, "count": cnt,
                              "tool": RICH_KIND.get(prod, "") , "vs": rich_product(prod)})
    if hasattr(pe, "DIRECTORY_ENTRY_DEBUG"):
        for d in pe.DIRECTORY_ENTRY_DEBUG:
            e = {"type": d.struct.Type}
            if d.entry and hasattr(d.entry, "PdbFileName"):
                e["pdb"] = d.entry.PdbFileName.rstrip(b"\0").decode(errors="replace")
                e["guid"] = f"{d.entry.Signature_Data1:08x}-{d.entry.Signature_Data2:04x}-{d.entry.Signature_Data3:04x}"
                e["age"] = d.entry.Age
            r["debug"].append(e)
    r["exports"] = [e.name.decode() if e.name else f"#{e.ordinal}"
                    for e in getattr(getattr(pe, "DIRECTORY_ENTRY_EXPORT", None), "symbols", [])]
    # string-based framework hints
    for pat, label in [(rb"\.\?AV", "MSVC RTTI type descriptors present"),
                       (rb"Microsoft Visual C\+\+ Runtime Library", "MSVC CRT (static)"),
                       (rb"GCC: \(", "GCC/MinGW"), (rb"Borland", "Borland/Embarcadero"),
                       (rb"SDL_", "SDL"), (rb"FMOD", "FMOD"), (rb"glut", "GLUT"),
                       (rb"Direct3DCreate9", "Direct3D 9"), (rb"wxWidgets|wxWindow", "wxWidgets"),
                       (rb"Qt5|QWidget", "Qt"), (rb"ImGui", "Dear ImGui"), (rb"discord", "Discord SDK"),
                       (rb"zlib|inflate ", "zlib"), (rb"libpng", "libpng"), (rb"nlohmann|json", "JSON lib"),
                       (rb"UPX!", "UPX packed"), (rb"Steam", "Steam"), (rb"boost", "Boost"),
                       (rb"std::|basic_string", "C++ STL")]:
        n = len(re.findall(pat, data, re.I if label in ("SDL","FMOD","GLUT","Discord SDK","JSON lib") else 0))
        if n: r["hints"].append(f"{label} ({n} hits)")
    r["rtti_classes"] = sorted(set(m.decode() for m in re.findall(rb"\.\?AV([A-Za-z0-9_@?$]{2,80})@@", data)))
    return r

if __name__ == "__main__":
    out = [triage(p) for p in sys.argv[1:]]
    json.dump(out, sys.stdout, indent=1)
