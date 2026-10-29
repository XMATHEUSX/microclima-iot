"""
Gera docs/img/ligacoes-esquema.svg: esquema de ligações do MVP (fonte, ESP32,
sensores, boia, I²C, driver das bombas). Sem dependências além da biblioteca padrão.

Uso: python3 esquema_ligacoes.py
Pinos e cores seguem firmware/esp32-irrigacao/include/config.h e hardware/ligacoes.md.
"""
from pathlib import Path

W, H = 1400, 820
C = {
    "5v": "#d7263d", "3v3": "#f49d1a", "gnd": "#222222", "sig": "#1f6feb",
    "i2c": "#2a9d8f", "box": "#ffffff", "borda": "#333333", "txt": "#222222",
    "fundo": "#fbfbfb", "esp": "#e8f0fe", "drv": "#fff4e5", "sens": "#e9f7ef", "pump": "#f3e8ff",
}
out = []


def add(s):
    out.append(s)


def box(x, y, w, h, titulo, fill=C["box"], sub=None, r=8):
    add(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{fill}" stroke="{C["borda"]}" stroke-width="1.6"/>')
    add(f'<text x="{x + w / 2}" y="{y + 20}" text-anchor="middle" class="t">{titulo}</text>')
    if sub:
        add(f'<text x="{x + w / 2}" y="{y + 36}" text-anchor="middle" class="s">{sub}</text>')


def pin(x, y, nome, lado="r", cor=C["sig"]):
    """ponto de conexão com rótulo. lado: r = pino na borda direita (rótulo à esquerda),
    l = borda esquerda (rótulo à direita), t = borda superior (rótulo abaixo)"""
    add(f'<circle cx="{x}" cy="{y}" r="3.2" fill="{cor}"/>')
    if not nome:
        return
    if lado == "r":
        add(f'<text x="{x - 7}" y="{y + 4}" text-anchor="end" class="p">{nome}</text>')
    elif lado == "l":
        add(f'<text x="{x + 7}" y="{y + 4}" text-anchor="start" class="p">{nome}</text>')
    else:
        add(f'<text x="{x}" y="{y + 16}" text-anchor="middle" class="p">{nome}</text>')


def fio(pontos, cor, larg=2):
    d = " ".join(f"{'M' if i == 0 else 'L'}{x},{y}" for i, (x, y) in enumerate(pontos))
    add(f'<path d="{d}" fill="none" stroke="{cor}" stroke-width="{larg}" stroke-linejoin="round"/>')


def rotulo(x, y, s, cls="n", anchor="start"):
    add(f'<text x="{x}" y="{y}" text-anchor="{anchor}" class="{cls}">{s}</text>')


def junc(x, y, cor):
    add(f'<circle cx="{x}" cy="{y}" r="3" fill="{cor}"/>')


add(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" font-family="Inter, Helvetica, Arial, sans-serif">')
add(f'''<style>
.t{{font-size:15px;font-weight:700;fill:{C["txt"]}}} .s{{font-size:11.5px;fill:#555}}
.p{{font-size:11.5px;fill:{C["txt"]};font-family:ui-monospace,Menlo,Consolas,monospace}}
.n{{font-size:12px;fill:#444}} .h{{font-size:20px;font-weight:700;fill:{C["txt"]}}}
.l{{font-size:12px;fill:#333}} .w{{font-size:11.5px;fill:#8a2d0b;font-style:italic}}
</style>''')
add(f'<rect width="{W}" height="{H}" fill="{C["fundo"]}"/>')
rotulo(24, 34, "Microclima IoT — esquema de ligações do MVP", "h")
rotulo(24, 54, "Pinos de include/config.h · driver mostrado: módulo relé de 4 canais HW-316A (polaridade a conferir com multímetro antes de ligar as bombas) · alternativas ULN2003 e MOSFET em ligacoes.md", "n")

Y5V, Y3V3 = 76, 94          # trilhos superiores
XGND_L, XGND_R, YGND = 300, 1360, 760   # barramento de GND

# ---------------- Fonte ----------------
box(40, 120, 170, 96, "Fonte 5 V · 3 A")
rotulo(125, 206, "plugue P4 → borne", "s", "middle")
pin(210, 150, "+5 V", "r", C["5v"]); pin(210, 190, "GND", "r", C["gnd"])
add('<line x1="262" y1="150" x2="262" y2="166" stroke="#222" stroke-width="2"/>')
add('<line x1="250" y1="166" x2="274" y2="166" stroke="#222" stroke-width="3"/>')
add('<line x1="250" y1="174" x2="274" y2="174" stroke="#222" stroke-width="3"/>')
add('<line x1="262" y1="174" x2="262" y2="190" stroke="#222" stroke-width="2"/>')
rotulo(280, 173, "470–1000 µF", "n")
fio([(210, 150), (262, 150)], C["5v"]); junc(262, 150, C["5v"])
fio([(210, 190), (262, 190)], C["gnd"]); junc(262, 190, C["gnd"])
# +5 V: VIN do ESP32 e trilho superior até o driver
fio([(262, 150), (330, 150), (330, 300), (400, 300)], C["5v"]); junc(330, 150, C["5v"])
fio([(330, 150), (330, Y5V), (1110, Y5V)], C["5v"])
# GND: barramento inferior
fio([(262, 190), (XGND_L, 190), (XGND_L, YGND), (XGND_R, YGND)], C["gnd"], 2.5)
rotulo(520, 778, "GND comum: fonte, ESP32, driver, sensores e módulos I²C (terra comum obrigatório)", "l")

# ---------------- ESP32 ----------------
ex, ey, ew, eh = 400, 220, 260, 400
box(ex, ey, ew, eh, "ESP32 DevKit v1", fill=C["esp"], sub="ESP32-WROOM-32 · Wi-Fi · MQTT/TLS")
pin(ex, 300, "VIN", "l", C["5v"]); pin(ex, 340, "3V3", "l", C["3v3"]); pin(ex, 380, "GND", "l", C["gnd"])
pin(ex, 440, "GPIO21 SDA", "l", C["i2c"]); pin(ex, 470, "GPIO22 SCL", "l", C["i2c"])
pin(ex, 540, "GPIO4 boia", "l", C["sig"])
pin(ex, 590, "GPIO2 LED", "l", "#999")
for i, g in enumerate([32, 33, 34, 35]):
    pin(ex + ew, 290 + i * 30, f"GPIO{g} ADC1", "r", C["sig"])
for i, g in enumerate([25, 26, 27, 13]):
    pin(ex + ew, 450 + i * 30, f"GPIO{g} bomba {i + 1}", "r", C["sig"])
rotulo(ex + 8, ey + eh - 10, "ADC2 evitado: perde a leitura com o Wi-Fi ligado", "w")
fio([(ex, 380), (XGND_L, 380)], C["gnd"]); junc(XGND_L, 380, C["gnd"])
# 3V3: trilho superior (sensores, driver) e inferior (I²C)
fio([(ex, 340), (365, 340), (365, Y3V3), (935, Y3V3)], C["3v3"]); junc(365, 340, C["3v3"])
fio([(365, 340), (365, 714), (120, 714)], C["3v3"])

# ---------------- Boia ----------------
box(60, 476, 150, 70, "Boia de nível", sub="reed · fechado = normal")
pin(210, 511, "", "r", C["sig"]); pin(210, 533, "", "r", C["gnd"])
fio([(210, 511), (345, 511), (345, 540), (ex, 540)], C["sig"])
fio([(210, 533), (XGND_L, 533)], C["gnd"]); junc(XGND_L, 533, C["gnd"])
rotulo(62, 562, "pull-up interno · fio solto = \"baixo\" = bombas bloqueadas", "w")

# ---------------- I²C ----------------
mods = [("RTC DS3231", "0x68 · bateria"), ("SHT31", "0x44 · temp/umid. ar"), ("BH1750", "0x23 · lux")]
for k, (n, s) in enumerate(mods):
    bx = 40 + k * 118
    box(bx, 640, 108, 64, n, sub=s)
    px = bx + 54
    fio([(px - 24, 640), (px - 24, 604)], C["i2c"]); junc(px - 24, 604, C["i2c"])
    fio([(px - 8, 640), (px - 8, 618)], C["i2c"]); junc(px - 8, 618, C["i2c"])
    fio([(px + 8, 704), (px + 8, 728)], C["gnd"]); junc(px + 8, 728, C["gnd"])
    fio([(px + 24, 704), (px + 24, 714)], C["3v3"]); junc(px + 24, 714, C["3v3"])
fio([(70, 604), (ex, 604), (ex, 440)], C["i2c"])
fio([(86, 618), (382, 618), (382, 470), (ex, 470)], C["i2c"])
rotulo(44, 600, "SDA", "l"); rotulo(44, 632, "SCL", "l")
fio([(70, 728), (XGND_L, 728)], C["gnd"]); junc(XGND_L, 728, C["gnd"])
rotulo(40, 748, "I²C compartilhado, lido pela tarefa de rede · alimentado em 3V3", "n")

# ---------------- Sensores capacitivos ----------------
for i in range(4):
    sx, sy = 760, 118 + i * 56
    box(sx, sy, 150, 46, f"Sensor solo {i + 1}", fill=C["sens"], sub="capacitivo · AOUT")
    pin(sx, sy + 23, "", "l", C["sig"])
    fio([(ex + ew, 290 + i * 30), (700 + i * 12, 290 + i * 30), (700 + i * 12, sy + 23), (sx, sy + 23)], C["sig"], 1.8)
    pin(sx + 150, sy + 14, "", "l", C["3v3"]); pin(sx + 150, sy + 34, "", "l", C["gnd"])
    fio([(sx + 150, sy + 14), (935, sy + 14), (935, Y3V3)], C["3v3"], 1.6)
    fio([(sx + 150, sy + 34), (950, sy + 34), (950, 370), (XGND_R, 370), (XGND_R, YGND)], C["gnd"], 1.6)
junc(935, Y3V3, C["3v3"]); rotulo(1125, 98, "sensores em 3V3, nunca 5 V: o ADC lê até 3,3 V", "w")
rotulo(760, 352, "cabos ≤ 1 m, longe das bombas", "w")

# ---------------- Driver + bombas ----------------
dx, dy, dw, dh = 960, 400, 200, 230
box(dx, dy, dw, dh, "Módulo relé 4 canais", fill=C["drv"], sub="HW-316A · optoacoplado")
pin(dx, 450, "IN1", "l", C["sig"]); pin(dx, 480, "IN2", "l", C["sig"]); pin(dx, 510, "IN3", "l", C["sig"]); pin(dx, 540, "IN4", "l", C["sig"])
pin(dx, 580, "VCC", "l", C["3v3"]); pin(dx, 608, "GND", "l", C["gnd"])
for i in range(4):
    fio([(ex + ew, 450 + i * 30), (dx, 450 + i * 30)], C["sig"], 1.8)
# VCC lógico em 3V3 (jumper removido)
fio([(935, Y3V3), (942, Y3V3), (942, 580), (dx, 580)], C["3v3"], 1.6)
rotulo(dx + dw / 2, 626, "jumper VCC–JD-VCC removido", "w", "middle")
fio([(dx, 608), (947, 608), (947, YGND)], C["gnd"]); junc(947, YGND, C["gnd"])
# JD-VCC e COM pelo topo, vindos do trilho +5 V
pin(dx + 60, dy, "", "t", C["5v"]); pin(dx + 150, dy, "", "t", C["5v"])
rotulo(dx + 52, dy - 8, "JD-VCC", "p", "end"); rotulo(dx + 158, dy - 8, "COM 1–4", "p", "start")
fio([(dx + 60, dy), (dx + 60, Y5V)], C["5v"]); junc(dx + 60, Y5V, C["5v"])
fio([(dx + 150, dy), (dx + 150, Y5V)], C["5v"])
# contatos NO -> bombas
for i in range(4):
    by = 450 + i * 46
    pin(dx + dw, by, f"NO{i + 1}", "r", C["5v"])
    bx = 1230
    box(bx, by - 16, 84, 32, f"Bomba {i + 1}", fill=C["pump"], r=16)
    fio([(dx + dw, by), (bx, by)], C["5v"], 1.8)
    fio([(bx + 84, by), (XGND_R, by)], C["gnd"], 1.6); junc(XGND_R, by, C["gnd"])
rotulo(dx, 660, "COM ← +5 V da fonte · NO → (+) da bomba · (−) → GND", "n")
rotulo(dx, 676, "diodo 1N4007 em paralelo com cada bomba, catodo no (+)", "w")
rotulo(dx, 692, "uma bomba por vez · teto de 30 s · timer de hardware desliga o GPIO", "w")
rotulo(dx, 708, "primeiro boot com as bombas desconectadas (estalo no reset)", "w")

# ---------------- Legenda ----------------
lx, ly = 420, 650
box(lx, ly, 500, 90, "Legenda")
for k, (cor, nome) in enumerate([(C["5v"], "+5 V (fonte)"), (C["3v3"], "3,3 V (ESP32)"), (C["gnd"], "GND comum"), (C["sig"], "sinal GPIO/ADC"), (C["i2c"], "I²C SDA/SCL")]):
    cx = lx + 16 + (k % 3) * 160; cy = ly + 42 + (k // 3) * 24
    add(f'<line x1="{cx}" y1="{cy}" x2="{cx + 28}" y2="{cy}" stroke="{cor}" stroke-width="3"/>')
    rotulo(cx + 36, cy + 4, nome, "l")
rotulo(lx + 16, ly + 84, "Regra de ouro: nunca ligue uma bomba direto no GPIO.", "w")

add("</svg>")
Path(__file__).resolve().parent.parent.joinpath("ligacoes-esquema.svg").write_text("\n".join(out), encoding="utf-8")
print("ok")
