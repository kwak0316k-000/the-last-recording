"""glTF -> 부품별 OBJ 변환기 (The Last Recording / Pixelz)

사용법:  python3 -I gltf2obj.py config.json

config 예시:
{
  "gltf": "/home/claude/models/gramophone/scene.gltf",
  "out": "/home/claude/out/exhibits/gramophone",
  "name": "gramophone",
  "height_m": 0.55,                 # 완성 모델의 실제 높이(미터)로 크기 통일
  "parts": {                        # 부품 이름 -> 포함할 glTF 노드 이름들
    "disc":  {"nodes": ["Object001"], "anim_node": "Object001"},
    "crank": {"nodes": ["Object002"], "anim_node": "Object002"}
  }                                 # 나머지 메쉬는 전부 "body"로 들어감
}

부품마다 회전 중심(pivot)을 원점으로 옮겨서 저장하고,
pivot 위치와 회전축을 parts.txt 에 적는다.
  - anim_node 가 있으면: glTF 애니메이션 키에서 회전축/속도를 뽑는다.
  - 없으면 "pivot": [x,y,z] (정규화 후 좌표, 미터) 와 "axis": [x,y,z] 를 직접 준다.
"""
import json, os, shutil, sys
import numpy as np

cfg = json.load(open(sys.argv[1]))
gpath = cfg["gltf"]; gdir = os.path.dirname(gpath)
g = json.load(open(gpath))
bins = [open(os.path.join(gdir, b["uri"]), "rb").read() for b in g["buffers"]]

CT = {5126: np.float32, 5125: np.uint32, 5123: np.uint16, 5121: np.uint8}
NC = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}

def acc(i):
    a = g["accessors"][i]; bv = g["bufferViews"][a["bufferView"]]
    dt = np.dtype(CT[a["componentType"]]); n = NC[a["type"]]
    off = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
    stride = bv.get("byteStride", 0)
    buf = bins[bv["buffer"]]
    if stride and stride != dt.itemsize * n:
        raw = np.frombuffer(buf, np.uint8, count=stride * a["count"], offset=off).reshape(-1, stride)
        return raw[:, : dt.itemsize * n].copy().view(dt).reshape(-1, n)
    return np.frombuffer(buf, dt, count=a["count"] * n, offset=off).reshape(-1, n).copy()

def qmat(q):
    x, y, z, w = q
    return np.array([[1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w)],
                     [2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w)],
                     [2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)]])

def local(n):
    if "matrix" in n:
        return np.array(n["matrix"], float).reshape(4, 4).T
    M = np.eye(4)
    R = qmat(n.get("rotation", [0, 0, 0, 1])) * np.array(n.get("scale", [1, 1, 1]))
    M[:3, :3] = R; M[:3, 3] = n.get("translation", [0, 0, 0])
    return M

nodes = g["nodes"]; names = [n.get("name", f"node{i}") for i, n in enumerate(nodes)]
parent = {}
for i, n in enumerate(nodes):
    for c in n.get("children", []): parent[c] = i
world = {}
def W(i):
    if i not in world:
        world[i] = (W(parent[i]) if i in parent else np.eye(4)) @ local(nodes[i])
    return world[i]
def descendants(i):
    out = [i]
    for c in nodes[i].get("children", []): out += descendants(c)
    return out
idx = {nm: i for i, nm in enumerate(names)}

# ---- 메쉬 노드를 부품에 배정 ----
mesh_nodes = [i for i, n in enumerate(nodes) if "mesh" in n]
assign = {}
for pname, p in cfg["parts"].items():
    for nm in p["nodes"]:
        for d in descendants(idx[nm]):
            if "mesh" in nodes[d]: assign[d] = pname
# "exclude": [노드 이름] → 그 노드와 하위 메쉬는 빼고 변환 (예: 모델에 딸려 온 바닥판)
excluded = set()
for nm in cfg.get("exclude", []):
    excluded.update(descendants(idx[nm]))
mesh_nodes = [i for i in mesh_nodes if i not in excluded]
for i in mesh_nodes: assign.setdefault(i, "body")

# ---- 월드 좌표로 모든 꼭짓점 모으기 ----
geo = {}  # part -> list of (P, N, UV, tris, material)
allP = []
for i in mesh_nodes:
    M = W(i); R = M[:3, :3]; Ninv = np.linalg.inv(R).T; flip = np.linalg.det(R) < 0
    for prim in g["meshes"][nodes[i]["mesh"]]["primitives"]:
        at = prim["attributes"]
        P = acc(at["POSITION"]).astype(float) @ M[:3, :3].T + M[:3, 3]
        N = acc(at["NORMAL"]).astype(float) @ Ninv.T if "NORMAL" in at else np.zeros_like(P)
        N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)
        UV = acc(at["TEXCOORD_0"]).astype(float) if "TEXCOORD_0" in at else np.zeros((len(P), 2))
        T = acc(prim["indices"]).ravel().astype(np.int64) if "indices" in prim else np.arange(len(P))
        T = T.reshape(-1, 3)
        if flip: T = T[:, ::-1]
        mat = g["materials"][prim["material"]]["name"] if "material" in prim else "default"
        geo.setdefault(assign[i], []).append((P, N, UV, T, mat))
        allP.append(P)

# ---- 크기·위치 통일: 바닥 y=0, x/z 중심 0, 높이 = height_m ----
allP = np.vstack(allP); lo, hi = allP.min(0), allP.max(0)
if "scale" in cfg:            # 원본 단위를 그대로 (Poly Haven처럼 이미 미터인 모델)
    s = cfg["scale"]
elif "width_m" in cfg:        # 가로·세로 중 긴 쪽을 이 길이(미터)로
    s = cfg["width_m"] / max(hi[0] - lo[0], hi[2] - lo[2])
else:                         # 높이를 이 길이(미터)로
    s = cfg["height_m"] / (hi[1] - lo[1])   # "scale": 원본 단위를 그대로 쓸 때
off = np.array([-(lo[0] + hi[0]) / 2, -lo[1], -(lo[2] + hi[2]) / 2])
norm = lambda p: (p + off) * s

# ---- 부품별 pivot / 회전축 ----
info = {"body": {"pivot": np.zeros(3), "axis": None, "speed": 0.0}}
for pname, p in cfg["parts"].items():
    if "anim_node" in p:
        ni = idx[p["anim_node"]]
        pivot = norm(W(ni)[:3, 3])
        anim = sampler = None
        for a in g.get("animations", []):
            for c in a["channels"]:
                if c["target"]["node"] == ni and c["target"]["path"] == "rotation":
                    anim, sampler = a, a["samplers"][c["sampler"]]
        t = acc(sampler["input"]).ravel(); q = acc(sampler["output"]).astype(float)
        # 첫 두 키의 차이로 회전축 계산 (부모 공간) -> 월드
        R0, R1 = qmat(q[0]), qmat(q[1])
        D = R1 @ R0.T
        ang = np.arccos(np.clip((np.trace(D) - 1) / 2, -1, 1))
        ax = np.array([D[2, 1] - D[1, 2], D[0, 2] - D[2, 0], D[1, 0] - D[0, 1]]) / (2 * np.sin(ang))
        Rp = W(parent[ni])[:3, :3]
        axw = Rp @ ax; axw /= np.linalg.norm(axw)
        # 전체 회전량 / 시간 = 속도(도/초)
        tot = sum(2 * np.arccos(min(1, abs(np.dot(q[k], q[k - 1])))) for k in range(1, len(q)))
        speed = np.degrees(tot) / (t[-1] - t[0])
        info[pname] = {"pivot": pivot, "axis": axw, "speed": speed}
    else:
        info[pname] = {"pivot": np.array(p["pivot"], float),
                       "axis": np.array(p["axis"], float) if "axis" in p else None, "speed": 0.0}

# ---- 쓰기 ----
out = cfg["out"]; os.makedirs(out, exist_ok=True)
mtlname = cfg["name"] + ".mtl"
texdir = os.path.join(out, "textures"); os.makedirs(texdir, exist_ok=True)
tex_of = {}
for m in g["materials"]:
    pbr = m.get("pbrMetallicRoughness", {}); entry = {}
    def texfile(ti):
        img = g["images"][g["textures"][ti["index"]]["source"]]
        src = os.path.join(gdir, img["uri"]); dst = os.path.join(texdir, os.path.basename(img["uri"]))
        shutil.copy(src, dst); return "textures/" + os.path.basename(img["uri"])
    if "baseColorTexture" in pbr: entry["map_Kd"] = texfile(pbr["baseColorTexture"])
    if "normalTexture" in m: entry["norm"] = texfile(m["normalTexture"])
    if "metallicRoughnessTexture" in pbr: entry["map_Pr"] = texfile(pbr["metallicRoughnessTexture"])
    entry["Kd"] = pbr.get("baseColorFactor", [1, 1, 1, 1])[:3]
    tex_of[m["name"]] = entry
with open(os.path.join(out, mtlname), "w") as f:
    for name, e in tex_of.items():
        f.write(f"newmtl {name}\nKd {e['Kd'][0]:.4f} {e['Kd'][1]:.4f} {e['Kd'][2]:.4f}\n")
        if "map_Kd" in e: f.write(f"map_Kd {e['map_Kd']}\n")
        if "norm" in e: f.write(f"norm {e['norm']}\nmap_Bump {e['norm']}\n")
        if "map_Pr" in e: f.write(f"map_Pr {e['map_Pr']}   # roughness = G channel (glTF metallicRoughness / Poly Haven ARM)\n")
        f.write("\n")

summary = []
for pname, prims in geo.items():
    piv = info[pname]["pivot"]
    path = os.path.join(out, pname + ".obj")
    with open(path, "w") as f:
        f.write(f"# {cfg['name']} / {pname}  (pivot at origin, meters, +Y up)\nmtllib {mtlname}\n")
        base = 1; nv = 0; nt = 0; mn = np.full(3, 1e9); mx = -mn
        for P, N, UV, T, mat in prims:
            Q = norm(P) - piv
            mn = np.minimum(mn, Q.min(0)); mx = np.maximum(mx, Q.max(0))
            f.write("".join(f"v {x:.6f} {y:.6f} {z:.6f}\n" for x, y, z in Q))
            f.write("".join(f"vt {u:.6f} {1 - v:.6f}\n" for u, v in UV))   # glTF(위가 0) -> OBJ(아래가 0)
            f.write("".join(f"vn {x:.5f} {y:.5f} {z:.5f}\n" for x, y, z in N))
            f.write(f"usemtl {mat}\n")
            Tb = T + base
            f.write("".join(f"f {a}/{a}/{a} {b}/{b}/{b} {c}/{c}/{c}\n" for a, b, c in Tb))
            base += len(P); nv += len(P); nt += len(T)
    summary.append((pname, nv, nt, mn, mx))

with open(os.path.join(out, "parts.txt"), "w") as f:
    f.write(f"# {cfg['name']}  height {(hi[1]-lo[1])*s:.4f} m\n")
    f.write("# part  file  pivot_x pivot_y pivot_z  axis_x axis_y axis_z  speed_deg_per_s\n")
    for pname, *_ in summary:
        i = info[pname]; a = i["axis"] if i["axis"] is not None else np.zeros(3)
        p = i["pivot"]
        f.write(f"{pname} {pname}.obj {p[0]:.5f} {p[1]:.5f} {p[2]:.5f} "
                f"{a[0]:.4f} {a[1]:.4f} {a[2]:.4f} {i['speed']:.1f}\n")

print("scale", s)
for pname, nv, nt, mn, mx in summary:
    i = info[pname]
    print(f"{pname:8s} verts {nv:6d} tris {nt:6d}  local bbox {np.round(mn,3)} .. {np.round(mx,3)}"
          f"  pivot {np.round(i['pivot'],4)} axis {None if i['axis'] is None else np.round(i['axis'],3)} speed {i['speed']:.1f}")
print(open(os.path.join(out, "parts.txt")).read())
