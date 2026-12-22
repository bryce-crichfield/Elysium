"""python check_char.py Name:Clips[:tris] ...   Reads exported characters back and tests them against every frame of
their clips: file integrity, weights, and how badly edges stretch (compare with the Mixamo originals)."""
import sys, os, glob, numpy as np
from formats import *
B = os.path.normpath(os.path.dirname(os.path.abspath(__file__)) + "/../../Projects/Battler"); bad = 0
for arg in sys.argv[1:]:
    n, clips, *rest = arg.split(":"); d = f"{B}/Models/Characters/{n}"; e = []
    m, s = Mesh(f"{d}/{n}.mesh"), Skel(f"{d}/{n}.skel"); v = m.v; P = v["pos"].astype(float); T = m.i
    if m.bones != len(s.names): e.append("bone count differs from .skel")
    if T.max() >= len(v): e.append("index out of range")
    if v["j"].max() >= min(256, len(s.names)): e.append("joint index out of range")
    if abs(v["w"].sum(1)-1).max() > 1e-3 or v["w"].min() < 0: e.append("weights don't sum to 1")
    if not np.isfinite(P).all() or abs(np.linalg.norm(v["nrm"], axis=1)-1).max() > .02: e.append("bad positions or normals")
    if v["uv"].min() < -1e-3 or v["uv"].max() > 1.001: e.append("UVs outside 0..1")
    for x in m.subs:
        if x["tex"] and not os.path.exists(f"{d}/{x['tex']}"): e.append(f"missing {x['tex']}")
    c = np.cross(P[T[:, 1]]-P[T[:, 0]], P[T[:, 2]]-P[T[:, 0]]); A = np.linalg.norm(c, axis=1)/2
    if ((c*v["nrm"][T].sum(1)).sum(1) < 0)[A > 1e-8].mean() > .01: e.append("faces wound against their normals")
    if rest and len(T) > int(rest[0]): e.append(f"{len(T)} tris > {rest[0]}")
    if s.names and len(rest) > 1 and open(f"{d}/{n}.skel", "rb").read() != open(f"{B}/Models/Characters/{rest[1]}/{rest[1]}.skel", "rb").read(): e.append("skeleton isn't an exact copy")
    E = np.unique(np.sort(np.concatenate([T[:, :2], T[:, 1:], T[:, ::2]]), axis=1), axis=0); L = np.linalg.norm(P[E[:, 0]]-P[E[:, 1]], axis=1); E, L = E[L > .004], L[L > .004]
    grow = np.zeros(len(E)); low = 9.; where = {}
    for f in glob.glob(f"{B}/Animations/{clips}/*.anim"):
        a = Anim(f); un = [k for k in a.tracks if k not in s.index]
        if un: e.append(f"{os.path.basename(f)}: no bones {un[:3]}")
        for k in range(0, a.frames, 6):
            Q = m.posed(s.skin(a.pose(s, k))[0]); g = np.linalg.norm(Q[E[:, 0]]-Q[E[:, 1]], axis=1)-L; new = g > grow; grow = np.maximum(grow, g)
            if new.any() and g.max() >= grow.max()-1e-9: where = (os.path.basename(f), k, int(E[g.argmax(), 0]))
            if "Death" not in f: low = min(low, np.percentile(Q[:, 1], .5))
    w = where[2]; bone = s.names[v["j"][w][v["w"][w].argmax()]]
    print(f"{'FAIL' if e else 'ok  '} {n}: {len(T)} tris, {len(v)} verts, height {np.ptp(P[:, 1]):.2f}; edge stretch p99 {np.percentile(grow, 99)*100:.1f} cm, max {grow.max()*100:.1f} cm at {where[0]} frame {where[1]} near {P[w].round(2)} ({bone}); lowest standing point {low:.2f} {'; '.join(e)}"); bad += bool(e)
sys.exit(bool(bad))
