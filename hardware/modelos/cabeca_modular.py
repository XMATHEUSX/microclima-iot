"""
Cabeça modular do vaso — Microclima IoT (v2)
Peça que prende na borda do vaso (encaixe em C), segura o sensor capacitivo de solo
logo depois da parede e leva a mangueira por cima da borda até uma saída inclinada
voltada para o centro do vaso.

Uso:  python3 cabeca_modular.py [param=valor ...] [saida=arquivo.stl]
Ex.:  python3 cabeca_modular.py borda=3 mang_od=7 vaso=2

Eixos (em uso): X para o centro do vaso (X=0 é a face interna da parede),
Y ao longo da borda, Z para cima.
Impressão: deitada sobre a face Y=0 (frente plana). Sem suportes. O STL já sai assim.
"""
import sys
import numpy as np
import trimesh
from manifold3d import Manifold, CrossSection

P = dict(
    # sensor capacitivo v1.2 (medir o lote!)
    pcb_w=23.0, pcb_t=1.6, folga=0.35,
    luva_h=22.0,          # altura da luva; a placa desce até os componentes (batente)
    parede=2.4,
    # borda do vaso
    borda=4.0,            # espessura da parede/borda do vaso
    borda_folga=0.3,      # PLA é rígido: um pouco de folga
    c_prof=24.0,          # quanto o C desce pela borda
    c_larg=20.0,          # largura do C ao longo da borda
    c_perna=3.0,
    mola=0.5,             # ressalto de trava na perna externa
    # mangueira
    mang_od=8.0,
    aperto=0.3,           # furo = mang_od - aperto
    dist=50.0,            # face interna da parede -> centro da saída de água
    incl=25.0,            # inclinação da saída, para o centro do vaso
    braco_h=8.0,
    braco_w=12.0,
    # cabo do sensor (alívio de tração em S)
    cabo_d=2.6,           # diâmetro do cabo de 3 vias torcido (26 AWG ~2,4 mm)
    labio=0.9,            # espessura dos lábios que seguram o cabo no canal
    placa_s=5.0,          # espessura da placa do S (fora do vaso)
    vaso=1,
)
saida = None
for a in sys.argv[1:]:
    k, v = a.split("=")
    if k == "saida": saida = v
    else: P[k] = float(v)

SEG = 64
def box(x0, x1, y0, y1, z0, z1):
    return Manifold.cube([x1-x0, y1-y0, z1-z0]).translate([x0, y0, z0])
def ccw(pts):
    a = sum(x0*y1-x1*y0 for (x0, y0), (x1, y1) in zip(pts, pts[1:]+pts[:1]))
    return pts if a > 0 else pts[::-1]
def perfil_xz(pts, y0, y1):
    """Polígono no plano (X,Z) extrudado ao longo de Y."""
    m = CrossSection([ccw(pts)]).extrude(y1-y0)          # (u,v,w) -> (X,Z,Y)
    m = m.warp_batch(lambda v: np.column_stack([v[:, 0], -v[:, 2], v[:, 1]]))
    return m.translate([0, y1, 0])
def cyl(r, h, seg=SEG):
    return Manifold.cylinder(h, r, r, seg)

ZT = 30.0
b, cp = P["borda"]+P["borda_folga"], P["c_perna"]
zc0 = ZT-P["c_prof"]
W = P["c_larg"]
bw = P["braco_w"]; hose_y = bw/2
od = P["mang_od"]; ri = (od-P["aperto"])/2

# ---------- 1. Encaixe em C (perfil XZ, extrudado ao longo da borda) ----------
c_pts = [
    [cp, zc0], [cp, ZT], [-b-cp, ZT], [-b-cp, zc0],
    [-b-1.5, zc0],                 # chanfro de entrada (lado externo)
    [-b+P["mola"], zc0+3],         # ressalto de trava
    [-b, zc0+5],
    [-b, ZT-cp], [0, ZT-cp],       # teto: apoia no topo da borda
    [0, zc0+1.5], [1.5, zc0],      # chanfro de entrada (lado interno)
]
encaixe = perfil_xz(c_pts, 0, W)

# ---------- 2. Luva + batente (logo depois da parede) ----------
sw, st = P["pcb_w"]+P["folga"], P["pcb_t"]+P["folga"]
p = P["parede"]
lx0 = cp-0.01; lx1 = lx0+sw+2*p
ly1 = st+2*p
pcb_x, pcb_y = (lx0+lx1)/2, ly1/2
zl0 = ZT-P["luva_h"]
luva = box(lx0, lx1, 0, ly1, zl0, ZT) - box(pcb_x-sw/2, pcb_x+sw/2, pcb_y-st/2, pcb_y+st/2, zl0-1, ZT+1)
# chanfro de entrada da placa (no topo)
luva = luva - perfil_xz([[pcb_x-sw/2-0.8, ZT+0.01], [pcb_x-sw/2, ZT-0.8], [pcb_x+sw/2, ZT-0.8],
                         [pcb_x+sw/2+0.8, ZT+0.01]], pcb_y-st/2, pcb_y+st/2)
# janela frontal para ver a linha de limite do sensor
luva = luva - box(pcb_x-sw/2+3, pcb_x+sw/2-3, -1, pcb_y, zl0+4, ZT-6)

# ---------- 3. Braço com canaleta (do C até a saída, passando por cima da borda) ----------
xe = P["dist"]
bloco = 16.0
az0 = ZT-P["braco_h"]
braco = box(lx1-0.01, xe-bloco/2+0.01, 0, bw, az0, ZT)
# reforço triangular sob o braço, junto à luva
braco = braco + perfil_xz([[lx1-0.01, az0+0.01], [lx1+10, az0+0.01], [lx1-0.01, az0-10]], 0, bw)
# canaleta contínua no topo, desde a borda externa do C até o clipe
canal = cyl(od/2, xe-bloco/2+b+cp+P['placa_s']+4).rotate([0, 90, 0]).translate([-b-cp-P['placa_s']-2, hose_y, ZT+od/2-2.5])

# ---------- 4. Clipe da mangueira com saída inclinada ----------
bz0 = az0-8
clipe = box(xe-bloco/2, xe+bloco/2, 0, bw, bz0, ZT)
zc = (bz0+ZT)/2
furo = cyl(ri, 80).translate([0, 0, -40]).rotate([0, -P["incl"], 0]).translate([xe-2, hose_y, zc])
entrada = cyl(ri, bloco/2+1).rotate([0, 90, 0]).translate([xe-bloco/2-1, hose_y, ZT-ri+0.5])
# fenda de pressão abrindo para +Y (topo na impressão)
fw = od*0.65
fenda = Manifold.cube([80, bw-hose_y+1, fw]).translate([-40, hose_y, -fw/2]) \
        .rotate([0, -P["incl"]-90, 0]).translate([xe-2, 0, zc])
clipe = clipe - furo - entrada - fenda

# ---------- 5. Alívio de tração: canal em S na face de fora do C ----------
# O cabo sai do conector, cruza o topo do C por um sulco (atrás da mangueira) e desce
# pelo lado de fora do vaso fazendo um S. O canal é aberto para fora; o cabo entra
# por pressão e fica preso pelos lábios.
cabo = P["cabo_d"]
pe = P["placa_s"]                          # espessura da placa do S
px1 = -b-cp+0.01; px0 = px1-pe-0.01
placa = box(px0, px1, 0, W, zc0, ZT)
ya, yb = W-2.2-cabo/2, hose_y+od/2+1.6+cabo/2   # as duas descidas (atrás da mangueira)
z1, z2 = ZT-8, zc0+8
caminho = [(ya, ZT+1), (ya, z1), (yb, z1), (yb, z2), (ya, z2), (ya, zc0-1)]
def canal_s(larg, x0, x1):
    r = larg/2
    m = Manifold()
    for (y0, z0), (y1, z1_) in zip(caminho, caminho[1:]):
        if y0 == y1:
            m = m + box(x0, x1, y0-r, y0+r, min(z0, z1_), max(z0, z1_))
        else:
            m = m + box(x0, x1, min(y0, y1), max(y0, y1), z0-r, z0+r)
    for (y, z) in caminho[1:-1]:           # curvas arredondadas
        m = m + cyl(r, x1-x0).rotate([0, 90, 0]).translate([x0, y, z])
    return m
fundo = px0+P["labio"]                     # o sulco começa depois do lábio
placa = placa - canal_s(cabo, fundo, px1-pe+cabo+0.3) - canal_s(cabo-0.7, px0-1, fundo+0.01)
# sulco no topo do C para o cabo atravessar a borda
sulco = cyl(cabo/2, cp+b+pe+12).rotate([0, 90, 0]).translate([px0-1, ya, ZT+cabo/2-1.6])
pinos = placa

# ---------- 6. Número do vaso (pontos rebaixados na face de trás do braço) ----------
num = Manifold()
for i in range(int(P["vaso"])):
    num = num + cyl(1.1, 1.2, 24).rotate([-90, 0, 0]).translate([lx1+6+i*3.5, bw-0.6, az0+4])

peca = encaixe + luva + pinos + braco + clipe - canal - sulco - num
m = peca.to_mesh()
t = trimesh.Trimesh(m.vert_properties[:, :3], m.tri_verts, process=True)
t.merge_vertices()
t = max(t.split(only_watertight=False), key=lambda c: abs(c.volume))
print(f"estanque: {t.is_watertight}  volume: {t.volume/1000:.1f} cm³  "
      f"(~{t.volume/1000*1.24:.0f} g PLA)  dimensões: {np.round(t.extents, 1)} mm")
nome = saida or f"cabeca_modular_vaso{int(P['vaso'])}.stl"
if not nome.endswith("_uso.stl"):
    # deita a peça sobre a face Y=0 (vira Z=0 no fatiador)
    t.apply_transform(trimesh.transformations.rotation_matrix(np.pi/2, [1, 0, 0]))
    t.apply_translation(-t.bounds[0])
t.export(nome)
print("gerado:", nome)
