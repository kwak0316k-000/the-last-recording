"""단순화(decimation)로 법선이 사라진 OBJ에 부드러운 법선을 다시 넣는다.

사용법:  python3 -I obj_smooth_normals.py 입력.obj 출력.obj [각도(도), 기본 60]

- 같은 위치(v)를 공유하는 면들의 법선을 면적 가중 평균 → 부드러운 곡면
- 단, 면끼리 각도가 [각도]보다 크게 꺾이면 평균에 넣지 않음 → 모서리는 날카롭게 유지
- 같은 값의 vt 는 하나로 합쳐 파일 크기를 줄임
- mtllib / usemtl 줄은 그대로 유지
"""
import sys
import numpy as np

src, dst = sys.argv[1], sys.argv[2]
cos_lim = np.cos(np.radians(float(sys.argv[3]) if len(sys.argv) > 3 else 60.0))

V, VT, faces, header, groups = [], [], [], [], []   # groups: (face_start, "usemtl ...")
for line in open(src, encoding="utf-8", errors="ignore"):
    if line.startswith("v "):
        V.append([float(x) for x in line.split()[1:4]])
    elif line.startswith("vt "):
        VT.append([float(x) for x in line.split()[1:3]])
    elif line.startswith("f "):
        corners = []
        for tok in line.split()[1:]:
            parts = tok.split("/")
            vi = int(parts[0]) - 1
            ti = int(parts[1]) - 1 if len(parts) > 1 and parts[1] else -1
            corners.append((vi, ti))
        for k in range(1, len(corners) - 1):          # 다각형은 부채꼴로 삼각형 분할
            faces.append([corners[0], corners[k], corners[k + 1]])
    elif line.startswith("usemtl"):
        groups.append((len(faces), line.strip()))
    elif line.startswith("mtllib"):
        header.append(line.strip())

V = np.array(V); VT = np.array(VT) if VT else np.zeros((0, 2))
F = np.array([[c[0] for c in f] for f in faces])          # 위치 인덱스 (n,3)
FT = np.array([[c[1] for c in f] for f in faces])         # UV 인덱스 (n,3)

# 면 법선 (길이 = 2 * 면적 → 면적 가중)
fn = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]])
fn_unit = fn / np.maximum(np.linalg.norm(fn, axis=1, keepdims=True), 1e-20)

# 위치별로 인접 면 목록
from collections import defaultdict
adj = defaultdict(list)
for fi, tri in enumerate(F):
    for v in tri:
        adj[v].append(fi)

# 꼭짓점(면의 각 모서리)마다 법선: 각도 제한 안의 인접 면만 평균
corner_n = np.zeros((len(F), 3, 3))
for v, flist in adj.items():
    flist = np.array(flist)
    units = fn_unit[flist]
    weights = fn[flist]
    dots = units @ units.T                       # 인접 면끼리 코사인
    for a, fi in enumerate(flist):
        sel = dots[a] >= cos_lim
        n = weights[sel].sum(axis=0)
        n /= max(np.linalg.norm(n), 1e-20)
        corner_n[fi][list(F[fi]).index(v)] = n

# 법선 값 양자화 후 중복 제거, vt 도 값 기준 중복 제거
def dedupe(arr, decimals):
    key = np.round(arr, decimals)
    uniq, inv = np.unique(key, axis=0, return_inverse=True)
    return uniq, inv.reshape(-1)

N_uniq, N_inv = dedupe(corner_n.reshape(-1, 3), 4)
if len(VT):
    VT_uniq, VT_inv = dedupe(VT, 6)
    FT_new = np.where(FT >= 0, VT_inv[np.maximum(FT, 0)], -1)
else:
    VT_uniq, FT_new = VT, FT

with open(dst, "w") as f:
    for h in header: f.write(h + "\n")
    f.write("".join(f"v {x:.6f} {y:.6f} {z:.6f}\n" for x, y, z in V))
    f.write("".join(f"vt {u:.6f} {w:.6f}\n" for u, w in VT_uniq))
    f.write("".join(f"vn {x:.4f} {y:.4f} {z:.4f}\n" for x, y, z in N_uniq))
    gi = 0
    for fi in range(len(F)):
        while gi < len(groups) and groups[gi][0] == fi:
            f.write(groups[gi][1] + "\n"); gi += 1
        cs = []
        for c in range(3):
            vt = FT_new[fi][c]
            cs.append(f"{F[fi][c]+1}/{(vt+1) if vt >= 0 else ''}/{N_inv[fi*3+c]+1}")
        f.write("f " + " ".join(cs) + "\n")
print(f"faces {len(F)}, v {len(V)}, vt {len(VT)}->{len(VT_uniq)}, vn {len(N_uniq)}")
