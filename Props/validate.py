"""Re-reads the exported GLB, OBJ/MTL and prefab files from disk and checks them against spec.json."""
import json, os, struct, io, sys, collections, xml.etree.ElementTree as ET
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__)); BATTLER = os.path.normpath(HERE + "/../Projects/Battler")
SPEC = json.load(open(HERE + "/spec.json"))["props"]
FLAME = {n for n, s in SPEC.items() if s["category"] == "Lighting"} | {"Lamp_Post"}
OPEN_OK = "open edges"

def glb(path):
    d = open(path, "rb").read(); n = struct.unpack("<I", d[12:16])[0]; return json.loads(d[20:20+n]), d[28+n:]
def acc(j, b, i):
    a = j["accessors"][i]; v = j["bufferViews"][a["bufferView"]]; k = {"SCALAR": 1, "VEC2": 2, "VEC3": 3}[a["type"]]
    t = {5123: np.uint16, 5125: np.uint32, 5126: np.float32, 5121: np.uint8}[a["componentType"]]
    r = np.frombuffer(b, t, a["count"]*k, v.get("byteOffset", 0) + a.get("byteOffset", 0)); return r.reshape(-1, k) if k > 1 else r

def check(n, s):
    e, w = [], []; path = f"{BATTLER}/Models/Props/{s['category']}/{n}.glb"
    if not os.path.exists(path): return ["missing GLB"], [], 0
    j, b = glb(path); tris = 0; P = []; names = [x["name"] for x in j["nodes"]]
    if len(j.get("materials", [])) != 1: e.append(f"{len(j.get('materials', []))} materials")
    if len(j.get("images", [])) != 1: e.append("no single image")
    else:
        v = j["bufferViews"][j["images"][0]["bufferView"]]; im = Image.open(io.BytesIO(b[v.get("byteOffset", 0):v.get("byteOffset", 0)+v["byteLength"]]))
        if im.size != (s["tex"],)*2: e.append(f"texture {im.size}")
        px = np.asarray(im.convert("RGB")).reshape(-1, 3).mean(1); lit = px[px > 2]
        if lit.size and not 45 < lit.mean() < 225: w.append(f"mean albedo {lit.mean():.0f}")
    if n not in names: e.append("no node named after the file")
    if n in FLAME and "Flame" not in names: e.append("no Flame node")
    for x in j["nodes"]:
        if "mesh" not in x: continue
        off = np.array(x.get("translation", (0, 0, 0)))
        if "rotation" in x or "scale" in x: e.append("unapplied transform")
        for p in j["meshes"][x["mesh"]]["primitives"]:
            at = p["attributes"]; pos = acc(j, b, at["POSITION"]).astype(float); I = acc(j, b, p["indices"]).reshape(-1, 3).astype(int)
            if "TEXCOORD_0" not in at: e.append("no UVs"); continue
            uv = acc(j, b, at["TEXCOORD_0"]); N = acc(j, b, at["NORMAL"])
            if uv.min() < -1e-4 or uv.max() > 1.0001: e.append("UVs outside 0..1")
            if p.get("material") is None: e.append("faces without a material")
            tris += len(I); P.append(pos + off)
            c = np.cross(pos[I[:, 1]]-pos[I[:, 0]], pos[I[:, 2]]-pos[I[:, 0]]); area = np.linalg.norm(c, axis=1)/2
            if (area < 1e-8).any(): e.append(f"{(area < 1e-8).sum()} degenerate tris")
            f = (c * N[I].sum(1)).sum(1) < 0
            if (f & (area > 1e-7)).any(): e.append(f"{f.sum()} tris wound against their normals")
            # Shells: welded components; closed ones must enclose positive volume.
            key = {}; weld = np.array([key.setdefault(tuple(q), len(key)) for q in np.round(pos, 5)]); T = weld[I]
            par = list(range(len(key)))
            def find(a):
                while par[a] != a: par[a] = par[par[a]]; a = par[a]
                return a
            for a, q, r in T: par[find(a)] = find(q); par[find(q)] = find(r)
            root = np.array([find(a) for a in T[:, 0]]); vol = np.einsum("ij,ij->i", pos[I[:, 0]], np.cross(pos[I[:, 1]], pos[I[:, 2]]))/6
            inv = opened = 0
            for r in set(root):
                sel = root == r; ed = collections.Counter(tuple(sorted(x)) for t in T[sel] for x in ((t[0], t[1]), (t[1], t[2]), (t[2], t[0])))
                if any(k == 1 for k in ed.values()): opened += 1
                elif vol[sel].sum() < -1e-9: inv += 1
            if inv: e.append(f"{inv} inside-out shells")
            if opened: w.append(f"{opened} open shells")
    P = np.concatenate(P); lo, hi = P.min(0), P.max(0); dim = (hi-lo)[[0, 2, 1]]; want = np.array(s["size"])
    if tris > s["tris"]: e.append(f"{tris} tris > {s['tris']}")
    if s["mode"] == "exact":
        if (abs(dim-want) > np.maximum(.02, .04*want) + 1e-4).any(): e.append(f"size {dim.round(3)} want {want}")
    else:
        if (dim > want + .0101).any(): e.append(f"size {dim.round(3)} over {want}")
        if not n.endswith(("_Awning", "_Cloth")) and dim.max() < .8*want.max(): e.append(f"size {dim.round(3)} small for {want}")
    if n == "Chandelier":
        if hi[1] > .001: e.append("above its hanging point")
    elif n not in ("Market_Stall_Awning", "Banner_Stand_Cloth") and abs(lo[1]) > .004: e.append(f"base at {lo[1]:.3f}")
    if "WALL MOUNT" in s["note"] and lo[2] < -.004: e.append("behind the wall face")
    if "WALL FURNITURE" in s["note"] and abs(lo[2]-.1) > .006: e.append(f"back at {lo[2]:.3f}, want 0.1")
    if n in ("Door_Wood", "Door_Iron") and abs(lo[0]) > .03: e.append(f"hinge edge at x {lo[0]:.3f}")
    if s["mode"] == "exact" and not any(k in s["note"] for k in ("WALL", "HINGE", "hinge")) and max(abs(lo[0]+hi[0]), abs(lo[2]+hi[2]))/2 > .02: e.append("footprint not centered")
    # OBJ set
    o, m = f"{HERE}/out/obj/{n}.obj", f"{HERE}/out/obj/{n}.mtl"
    if os.path.exists(o):
        use, lib, nf, bad = set(), None, 0, 0
        for l in open(o):
            if l.startswith("mtllib"): lib = l.split()[1]
            elif l.startswith("usemtl"): use.add(l.split()[1])
            elif l.startswith("f "): nf += 1; bad += any(len(q.split("/")) != 3 or not q.split("/")[1] for q in l.split()[1:])
        if lib != f"{n}.mtl" or use != {n} or f"newmtl {n}\n" not in open(m).read(): e.append("OBJ/MTL names disagree")
        if nf != tris: e.append(f"OBJ has {nf} tris, GLB {tris}")
        if bad: e.append(f"OBJ: {bad} faces without UVs or normals")
        if not os.path.exists(f"{HERE}/out/textures/{n}.png"): e.append("OBJ texture missing")
    else: e.append("missing OBJ")
    # Prefab
    if n not in ("Market_Stall_Awning", "Banner_Stand_Cloth"):
        x = f"{BATTLER}/Prefabs/Props/{n}.xml"
        if not os.path.exists(x): e.append("missing prefab")
        else:
            r = ET.parse(x)
            for mc in r.iter("ModelComponent"):
                if not os.path.exists(f"{BATTLER}/{mc.get('model')}"): e.append("prefab model path broken")
            if n in FLAME and r.find(".//LightComponent") is None: e.append("prefab has no light")
    return e, w, tris

bad = 0; total = 0
for n, s in SPEC.items():
    if len(sys.argv) > 1 and s["category"] not in sys.argv[1:] and n not in sys.argv[1:]: continue
    e, w, t = check(n, s); bad += bool(e); total += t
    if e or w: print(("FAIL " if e else "note ") + n + ": " + "; ".join(e + [f"({x})" for x in w]))
print(f"{bad} failing, {total} tris"); sys.exit(bool(bad))
