"""
Caixa da eletrônica — Microclima IoT
Guarda o módulo relé de 4 canais (7,5 x 5,5 x 2 cm) e a protoboard de 830 furos (16,5 x 5,5 cm) com o ESP32.
Protoboard encostada no fundo, relé na frente à direita.
Gera dois STLs: caixa_base.stl e caixa_tampa.stl (PLA, sem suportes).

Uso: python3 caixa_eletronica.py [param=valor ...]
Ex.: python3 caixa_eletronica.py int_c=200 int_h=50

Eixos: X = comprimento, Y = largura (frente em Y=0), Z = altura.
A frente tem 8 entalhes: sensores 1-4 à esquerda, no corredor livre que leva
à protoboard (1 a 4 pontos redondos), e bombas 1-4 embaixo do relé (1 a 4 pontos quadrados). A lateral
esquerda (X=0) tem o entalhe da alimentação (fonte de 5 V e carregador do
ESP32) e, perto da frente, o da boia (marcado com um traço). A lateral direita
tem o entalhe do cabo I2C do SHT31 e do BH1750 (marcado com dois traços).
Os entalhes abrem para cima: o cabo entra por cima e a tampa fecha.
"""
import sys
import numpy as np
import trimesh
from manifold3d import Manifold

P = dict(
    int_c=178.0,    # comprimento interno (X)
    int_l=156.0,    # largura interna (Y): inclui ~2 cm atrás do relé para os conectores dos jumpers
    int_h=50.0,     # altura interna (Z)
    parede=2.4,
    fundo=2.4,
    raio=4.0,       # arredondamento dos cantos verticais (externo)
    # tampa
    tampa_e=2.4,    # espessura da placa da tampa
    aba_h=7.0,      # altura da aba que entra na caixa
    aba_e=1.6,      # espessura da aba
    folga=0.2,      # folga da aba: 0,35 ficou um pouco frouxa no teste (07/12); aumente se ficar apertada
    # relé HW-316A 4 canais (medir!)
    rele_c=75.0, rele_l=55.0,   # medido: 7,5 x 5,5 x 2 cm (pinos virados para a protoboard)
    # protoboard 400 furos (medir!)
    pb_c=165.0, pb_l=55.0,     # medido: 16,5 x 5,5 x 1 cm (830 furos)
    trilho_h=3.0,   # altura das guias no fundo
    folga_peca=2.0, # folga de cada lado das peças (medidas em cm redondos)
    # entalhes de cabos
    ent_cabo=7.0,   # largura de cada entalhe de cabo (sensor ou bomba)
    ent_boia=7.0,
    ent_energia=13.0,
    ent_i2c=7.0,    # cabo de 4 fios do SHT31 + BH1750 (3V3, GND, SDA, SCL)
    ent_prof=16.0,  # profundidade a partir da borda de cima
)
for a in sys.argv[1:]:
    k, v = a.split("=")
    P[k] = float(v)

SEG = 48
p, f = P["parede"], P["fundo"]
EC, EL = P["int_c"] + 2 * p, P["int_l"] + 2 * p   # externo
EH = P["int_h"] + f


def caixa_arred(c, l, h, r, x=0, y=0, z=0):
    r = min(r, c / 2 - 0.01, l / 2 - 0.01)
    if r <= 0.05:
        return Manifold.cube([c, l, h]).translate([x, y, z])
    m = Manifold()
    for cx in (r, c - r):
        for cy in (r, l - r):
            m = m + Manifold.cylinder(h, r, r, SEG).translate([cx, cy, 0])
    m = m + Manifold.cube([c - 2 * r, l, h]).translate([r, 0, 0])
    m = m + Manifold.cube([c, l - 2 * r, h]).translate([0, r, 0])
    return m.translate([x, y, z])


def entalhe_frente(xc, w):
    """Entalhe em U na parede da frente (Y=0), aberto para cima."""
    zb = EH - P["ent_prof"]
    r = w / 2
    corpo = Manifold.cube([w, p + 2, P["ent_prof"] - r + 1]).translate([xc - r, -1, zb + r])
    fundo = Manifold.cylinder(p + 2, r, r, SEG).rotate([-90, 0, 0]).translate([xc, -1, zb + r])
    return corpo + fundo


def entalhe_lado(yc, w):
    """Entalhe em U na lateral esquerda (X=0)."""
    zb = EH - P["ent_prof"]
    r = w / 2
    corpo = Manifold.cube([p + 2, w, P["ent_prof"] - r + 1]).translate([-1, yc - r, zb + r])
    fundo = Manifold.cylinder(p + 2, r, r, SEG).rotate([0, 90, 0]).translate([-1, yc, zb + r])
    return corpo + fundo


def entalhe_lado_dir(yc, w):
    """Entalhe em U na lateral direita (X=EC)."""
    zb = EH - P["ent_prof"]
    r = w / 2
    corpo = Manifold.cube([p + 2, w, P["ent_prof"] - r + 1]).translate([EC - p - 1, yc - r, zb + r])
    fundo = Manifold.cylinder(p + 2, r, r, SEG).rotate([0, 90, 0]).translate([EC - p - 1, yc, zb + r])
    return corpo + fundo


def pontos_frente(xc, n, z):
    """n pontos rebaixados na face externa da frente, centrados em xc."""
    m = Manifold()
    passo = 3.6
    x0 = xc - (n - 1) * passo / 2
    for i in range(n):
        m = m + Manifold.cylinder(0.8, 1.1, 1.1, 24).rotate([-90, 0, 0]).translate([x0 + i * passo, -0.01, z])
    return m


# ---------------- base ----------------
base = caixa_arred(EC, EL, EH, P["raio"]) - caixa_arred(P["int_c"], P["int_l"], EH, max(P["raio"] - p, 0.5), p, p, f)

# guias no fundo: bolsões para o relé (à direita) e a protoboard (à esquerda)
g = 2.0  # espessura das guias
th = P["trilho_h"]
def bolsao(x0, y0, c, l):
    folga = P["folga_peca"]
    c2, l2 = c + 2 * folga, l + 2 * folga
    m = Manifold()
    seg = 14.0  # cantoneiras em L, não uma moldura inteira (economiza plástico)
    for (cx, cy, sx, sy) in [(x0, y0, 1, 1), (x0 + c2, y0, -1, 1), (x0, y0 + l2, 1, -1), (x0 + c2, y0 + l2, -1, -1)]:
        bx = cx - g if sx > 0 else cx
        by = cy - g if sy > 0 else cy
        m = m + Manifold.cube([seg, g, th + 0.01]).translate([cx if sx > 0 else cx - seg, by, f - 0.01])
        m = m + Manifold.cube([g, seg + g, th + 0.01]).translate([bx, cy - g if sy > 0 else cy - seg, f - 0.01])
    return m

# protoboard encostada no fundo (trás); relé na frente à direita;
# a frente à esquerda fica livre para os cabos dos sensores chegarem à protoboard.
pb_x0 = p + (P["int_c"] - P["pb_c"] - 2 * P["folga_peca"]) / 2
yb = p + P["int_l"] - P["pb_l"] - 2 * P["folga_peca"] - 4
rele_x0 = p + P["int_c"] - P["rele_c"] - 2 * P["folga_peca"] - 4
yr = p + 6
base = base + bolsao(pb_x0, yb, P["pb_c"], P["pb_l"]) + bolsao(rele_x0, yr, P["rele_c"], P["rele_l"])

# entalhes na frente: sensores 1-4 embaixo da protoboard (pontos redondos),
# bombas 1-4 embaixo do relé (pontos quadrados). Sinal longe do motor = menos ruído.
w_c = P["ent_cabo"]
xs_s = np.linspace(p + 14, rele_x0 - 14, 4)
xs_b = np.linspace(rele_x0 + 12, rele_x0 + P["rele_c"] - 8, 4)
for i, x in enumerate(xs_s):
    base = base - entalhe_frente(x, w_c)
    base = base - pontos_frente(x, i + 1, EH - P["ent_prof"] - 6)
for i, x in enumerate(xs_b):
    base = base - entalhe_frente(x, w_c)
    passo = 3.6
    x0 = x - i * passo / 2
    for k in range(i + 1):
        base = base - Manifold.cube([2, 0.8, 2]).translate([x0 + k * passo - 1, -0.01, EH - P["ent_prof"] - 7])
# lateral esquerda: energia no meio, boia perto da frente (marcada com um traço)
y_en = yb + P["pb_l"] / 2
y_bo = p + 14
base = base - entalhe_lado(y_en, P["ent_energia"])
base = base - entalhe_lado(y_bo, P["ent_boia"])
base = base - Manifold.cube([0.8, 7, 1.6]).translate([-0.01, y_bo - 3.5, EH - P["ent_prof"] - 6.8])
# lateral direita: cabo I2C dos sensores de ambiente, na altura da protoboard
# (marcado com dois traços)
y_i2c = yb + P["pb_l"] / 2
base = base - entalhe_lado_dir(y_i2c, P["ent_i2c"])
for d in (-2.0, 2.0):
    base = base - Manifold.cube([0.8, 1.2, 6]).translate([EC - 0.79, y_i2c + d - 0.6, EH - P["ent_prof"] - 10])

# dreno: dois furos no fundo, no canto da frente (se entrar água, ela sai)
for x in (p + 4, p + P["int_c"] - 4):
    base = base - Manifold.cylinder(f + 2, 1.6, 1.6, 24).translate([x, p + 4, -1])

# ventilação: fendas altas na parede de trás
for i in range(8):
    x = p + 50 + i * 12
    base = base - caixa_arred(6, p + 2, 18, 0, x, EL - p - 1, EH - 26)

# ---------------- tampa ----------------
fo, ae = P["folga"], P["aba_e"]
ic, il = P["int_c"] - 2 * fo, P["int_l"] - 2 * fo
rin = max(P["raio"] - p - fo, 0.5)
tampa = caixa_arred(EC, EL, P["tampa_e"], P["raio"])
aba = caixa_arred(ic, il, P["aba_h"], rin, p + fo, p + fo, P["tampa_e"]) - \
      caixa_arred(ic - 2 * ae, il - 2 * ae, P["aba_h"] + 1, max(rin - ae, 0.5), p + fo + ae, p + fo + ae, P["tampa_e"] - 0.5)
tampa = tampa + aba
# a aba não pode tapar os entalhes: recorte na aba em frente a cada entalhe
for x in list(xs_s) + list(xs_b):
    tampa = tampa - Manifold.cube([w_c + 1, ae + 2, P["aba_h"] + 1]).translate([x - (w_c + 1) / 2, p + fo - 1, P["tampa_e"]])
for (yc, w) in ((y_en, P["ent_energia"]), (y_bo, P["ent_boia"])):
    tampa = tampa - Manifold.cube([ae + 2, w + 1, P["aba_h"] + 1]).translate([p + fo - 1, yc - (w + 1) / 2, P["tampa_e"]])
tampa = tampa - Manifold.cube([ae + 2, P["ent_i2c"] + 1, P["aba_h"] + 1]).translate([EC - p - fo - ae - 1, y_i2c - (P["ent_i2c"] + 1) / 2, P["tampa_e"]])
# pega para abrir: rebaixo em meia-lua na borda da frente (face de cima da tampa impressa = face lisa)
# fica entre o entalhe S4 e o B1, para não abrir a tampa em cima de um cabo
x_pega = (xs_s[-1] + xs_b[0]) / 2
tampa = tampa - Manifold.cylinder(P["tampa_e"] + 2, 7, 7, SEG).translate([x_pega, -4, -1])


def salvar(m, nome):
    mm = m.to_mesh()
    t = trimesh.Trimesh(mm.vert_properties[:, :3], mm.tri_verts, process=True)
    t.apply_translation(-t.bounds[0])
    t.export(nome)
    print(f"{nome}: estanque={t.is_watertight} volume={t.volume/1000:.0f} cm³ (~{t.volume/1000*1.24:.0f} g PLA) "
          f"dimensões={np.round(t.extents, 1)} mm")
    return t


salvar(base, "caixa_base.stl")
salvar(tampa, "caixa_tampa.stl")


# ---------------- teste de encaixe ----------------
# Só os 12 mm de cima da base, onde a tampa encaixa, com uma aba interna no pé
# que mantém o anel inteiro (os entalhes cortam a parede de cima a baixo).
# Imprima, teste a tampa nele e só então imprima a base inteira.
h_t = 12.0
anel = base ^ Manifold.cube([EC + 2, EL + 2, h_t]).translate([-1, -1, EH - h_t])
aba_pe = caixa_arred(P["int_c"] + 0.2, P["int_l"] + 0.2, 2.0, max(P["raio"] - p, 0.5), p - 0.1, p - 0.1, EH - h_t) - \
         caixa_arred(P["int_c"] - 12, P["int_l"] - 12, 4.0, 2.0, p + 6, p + 6, EH - h_t - 1)
anel = (anel + aba_pe).translate([0, 0, -(EH - h_t)])
salvar(anel, "teste_base.stl")

# Teste da tampa: só a moldura da tampa (borda de 12 mm + a aba inteira).
# Imprima depois da base e encaixe nela: se ficar bom, imprima a tampa inteira
# com a mesma folga; se não, ajuste `folga` e reimprima só este teste.
janela = caixa_arred(EC - 24, EL - 24, P["tampa_e"] + P["aba_h"] + 2, 2.0, 12, 12, -1)
salvar(tampa - janela, "teste_tampa.stl")
