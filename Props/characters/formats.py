"""Reads .skel / .mesh / .anim (see Tools/ModelConverter/bake_core.py) and poses them the way Core/Animation.cpp does."""
import struct, numpy as np

class _R:
    def __init__(s, path): s.b, s.i = open(path, "rb").read(), 0
    def u(s, f): v = struct.unpack_from("<"+f, s.b, s.i); s.i += struct.calcsize("<"+f); return v if len(v) > 1 else v[0]
    def s(s): n = s.u("H"); v = s.b[s.i:s.i+n].decode(); s.i += n; return v
    def f(s, n): v = np.frombuffer(s.b, "<f4", n, s.i).astype(float); s.i += 4*n; return v

VERTEX = np.dtype([("pos", "<f4", 3), ("nrm", "<f4", 3), ("uv", "<f4", 2), ("j", "<u2", 4), ("w", "<f4", 4)])

class Skel:
    def __init__(s, path):
        r = _R(path); assert r.b[:4] == b"SKEL"; r.i = 4; _, n = r.u("II")
        s.names, s.parent, s.bind, s.ibm = [], [], [], []
        for _ in range(n):
            s.names.append(r.s()); s.parent.append(r.u("i")); s.bind.append((r.f(3), r.f(4), r.f(3))); s.ibm.append(r.f(16).reshape(4, 4).T)
        s.index = {k: i for i, k in enumerate(s.names)}
        s.rest = [np.linalg.inv(m) for m in s.ibm]      # model-space bind matrices the mesh is skinned to
    def pos(s, name): return s.rest[s.index[name]][:3, 3]
    def children(s, name): return [s.names[i] for i, p in enumerate(s.parent) if p == s.index[name]]
    def skin(s, pose):
        W = []
        for i, (t, q, k) in enumerate(pose): W.append((W[s.parent[i]] if s.parent[i] >= 0 else np.eye(4)) @ trs(t, q, k))
        return np.array([w @ m for w, m in zip(W, s.ibm)]), W

class Anim:
    def __init__(s, path):
        r = _R(path); assert r.b[:4] == b"ANIM"; r.i = 4; _, s.fps, s.duration, s.frames, n = r.u("IffII"); s.tracks = {}
        for _ in range(n):
            name = r.s(); fl = r.u("B"); s.tracks[name] = [r.f(w*(1 if fl >> k & 1 else s.frames)).reshape(-1, w) for k, w in enumerate((3, 4, 3))]
    def pose(s, skel, frame):
        p = list(skel.bind)
        for n, ch in s.tracks.items():
            if n in skel.index: p[skel.index[n]] = tuple(c[0 if len(c) == 1 else frame] for c in ch)
        return p

class Mesh:
    def __init__(s, path):
        r = _R(path); assert r.b[:4] == b"MESH"; r.i = 4; _, nv, ni, ns, s.bones = r.u("IIIII")
        s.subs = [dict(name=r.s(), mat=r.s(), color=r.f(4), tex=r.s(), first=r.u("I"), count=r.u("I")) for _ in range(ns)]
        s.v = np.frombuffer(r.b, VERTEX, nv, r.i); r.i += nv*56; s.i = np.frombuffer(r.b, "<u4", ni, r.i).reshape(-1, 3)
    def posed(s, M):
        h = np.c_[s.v["pos"], np.ones(len(s.v))]; return np.einsum("vk,vkij,vj->vi", s.v["w"], M[s.v["j"]], h)[:, :3]

def trs(t, q, k):
    x, y, z, w = q/np.linalg.norm(q); m = np.eye(4)
    m[:3, :3] = np.array([[1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w)], [2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w)], [2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)]])*k
    m[:3, 3] = t; return m
