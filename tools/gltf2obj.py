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

13주차 추가 (부품 고르기·움직임 종류):
  "pick": [{"node": "노드이름", "boxes": [[[x0,y0,z0],[x1,y1,z1]], ...]}]
      한 노드 메쉬 안에 여러 부품이 붙어 있을 때, 서로 이어진 조각(connected component) 중
      경계 상자가 boxes 중 하나에 완전히 들어가는 조각만 이 부품으로 떼어 온다 (좌표는 원본 glTF 월드 좌표)
  "pivot_src": [x,y,z], "axis_src": [x,y,z]   원본 좌표로 준 회전 중심·축 (정규화는 자동)
  "axis_pca_of": "노드이름"                     그 노드 꼭짓점이 이루는 평면의 법선을 회전축으로 (기울어진 다이얼)
  "axis_sign": [x,y,z]                          axis_pca_of 축 방향을 이 벡터 쪽으로 맞춤
  "pre_rotate": {"axis": [1,0,0], "deg": -90}  변환 전에 모델 전체를 돌림 (세워진 카세트 플레이어를 눕히기)
      pivot_src / axis_src / pivot_center_of 는 돌리기 전 원본 좌표로 적으면 같이 돌아감.
      motion 의 move 값은 최종(돌린 뒤) 좌표
  "speed": 도/초,  "motion": "swing 5 2.0" 처럼 parts.txt 줄 끝에 붙일 움직임 (Model.h 설명 참고)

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
# "pre_rotate": 모델 전체를 먼저 돌림 (원본 좌표 기준)
PRE = np.eye(4)
_rots = cfg.get("pre_rotate", [])
for r in (_rots if isinstance(_rots, list) else [_rots]):      # 여러 개면 적힌 순서대로
    ax = np.array(r["axis"], float); ax /= np.linalg.norm(ax)
    th = np.radians(r["deg"]); K = np.array([[0, -ax[2], ax[1]], [ax[2], 0, -ax[0]], [-ax[1], ax[0], 0]])
    R = np.eye(4); R[:3, :3] = np.eye(3) + np.sin(th) * K + (1 - np.cos(th)) * K @ K
    PRE = R @ PRE
world = {}
def Wsrc(i):   # 원본 좌표 (pre_rotate 전)
    if i not in world:
        world[i] = (Wsrc(parent[i]) if i in parent else np.eye(4)) @ local(nodes[i])
    return world[i]
def W(i):
    return PRE @ Wsrc(i)
def pre(v, point=True):   # 원본 좌표 → 돌린 좌표
    v = np.array(v, float)
    return PRE[:3, :3] @ v + (PRE[:3, 3] if point else 0)
def descendants(i):
    out = [i]
    for c in nodes[i].get("children", []): out += descendants(c)
    return out
idx = {nm: i for i, nm in enumerate(names)}

# ---- 메쉬 노드를 부품에 배정 ----
mesh_nodes = [i for i, n in enumerate(nodes) if "mesh" in n]
assign = {}
for pname, p in cfg["parts"].items():
    for nm in p.get("nodes", []):
        for d in descendants(idx[nm]):
            if "mesh" in nodes[d]: assign[d] = pname
# "exclude": [노드 이름] → 그 노드와 하위 메쉬는 빼고 변환 (예: 모델에 딸려 온 바닥판)
excluded = set()
for nm in cfg.get("exclude", []):
    excluded.update(descendants(idx[nm]))
mesh_nodes = [i for i in mesh_nodes if i not in excluded]
for i in mesh_nodes: assign.setdefault(i, "body")

# "pick": 노드 메쉬 안의 이어진 조각 중 상자에 들어가는 것만 그 부품으로
picks = {}   # node index -> list of (part, boxes)
for pname, p in cfg["parts"].items():
    for pk in p.get("pick", []):
        picks.setdefault(idx[pk["node"]], []).append((pname, [np.array(b, float) for b in pk["boxes"]]))

def components(P, T):
    # 같은 위치(소수 5자리 기준)를 공유하면 이어진 것으로 보고 삼각형을 조각별로 묶음
    key = np.round(P / max(np.abs(P).max(), 1e-9), 5)
    _, weld = np.unique(key, axis=0, return_inverse=True); weld = weld.reshape(-1)
    par = np.arange(weld.max() + 1)
    def find(a):
        r = a
        while par[r] != r: r = par[r]
        while par[a] != r: par[a], a = r, par[a]
        return r
    for a, b, c in weld[T]:
        ra, rb, rc = find(a), find(b), find(c)
        par[rb] = ra; par[find(rc)] = ra
    return np.array([find(weld[t[0]]) for t in T])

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
        parts_T = {assign[i]: T}
        if i in picks:
            comp = components(P, T); left = np.ones(len(T), bool)
            for pname, boxes in picks[i]:
                sel = np.zeros(len(T), bool)
                for cid in np.unique(comp[left]):
                    m = (comp == cid) & left
                    vs = P[np.unique(T[m])]
                    if any((vs.min(0) >= b[0]).all() and (vs.max(0) <= b[1]).all() for b in boxes): sel |= m
                if sel.any(): parts_T[pname] = T[sel]; left &= ~sel
            parts_T[assign[i]] = T[left]
        for pname, Tp in parts_T.items():
            if len(Tp) == 0: continue
            used = np.unique(Tp); remap = np.full(len(P), -1); remap[used] = np.arange(len(used))
            geo.setdefault(pname, []).append((P[used], N[used], UV[used], remap[Tp], mat))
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
info = {"body": {"pivot": np.zeros(3), "axis": None, "speed": 0.0, "motion": ""}}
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
        if "pivot_center_of" in p:     # 노드들 경계 상자의 중심 (원본 좌표), pivot_src 로 일부 축 덮어쓰기 가능
            pts = []
            for nm in p["pivot_center_of"]:
                for d in descendants(idx[nm]):
                    if "mesh" in nodes[d]:
                        M = Wsrc(d)
                        for pr in g["meshes"][nodes[d]["mesh"]]["primitives"]:
                            pts.append(acc(pr["attributes"]["POSITION"]).astype(float) @ M[:3, :3].T + M[:3, 3])
            pts = np.vstack(pts); c = (pts.min(0) + pts.max(0)) / 2
            for k, v in enumerate(p.get("pivot_src", [None] * 3)):
                if v is not None: c[k] = v
            pivot = norm(pre(c))
        elif "pivot_src" in p: pivot = norm(pre(p["pivot_src"]))
        else: pivot = np.array(p.get("pivot", [0, 0, 0]), float)
        axis = None
        if "axis_src" in p: axis = pre(p["axis_src"], point=False)
        elif "axis" in p: axis = np.array(p["axis"], float)
        if "axis_pca_of" in p:
            ni = idx[p["axis_pca_of"]]; M = W(ni)
            pts = np.vstack([acc(pr["attributes"]["POSITION"]).astype(float) @ M[:3, :3].T + M[:3, 3]
                             for pr in g["meshes"][nodes[ni]["mesh"]]["primitives"]])
            pts = pts - pts.mean(0)
            axis = np.linalg.svd(pts, full_matrices=False)[2][-1]   # 가장 얇은 방향 = 원판의 법선
            if "axis_sign" in p and np.dot(axis, p["axis_sign"]) < 0: axis = -axis
        if axis is not None: axis = axis / np.linalg.norm(axis)
        info[pname] = {"pivot": pivot, "axis": axis, "speed": float(p.get("speed", 0.0))}
    info[pname]["motion"] = p.get("motion", "")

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
                f"{a[0]:.4f} {a[1]:.4f} {a[2]:.4f} {i['speed']:.1f}"
                + (" " + i["motion"] if i.get("motion") else "") + "\n")

print("scale", s)
for pname, nv, nt, mn, mx in summary:
    i = info[pname]
    print(f"{pname:8s} verts {nv:6d} tris {nt:6d}  local bbox {np.round(mn,3)} .. {np.round(mx,3)}"
          f"  pivot {np.round(i['pivot'],4)} axis {None if i['axis'] is None else np.round(i['axis'],3)} speed {i['speed']:.1f}")
print(open(os.path.join(out, "parts.txt")).read())
