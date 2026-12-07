"""
Gera docs/img/umidade-2026-12-07.svg: umidade dos vasos 1 e 2 e os acionamentos
de bomba no dia de testes de bancada (07/12/2026). Sem dependências além da
biblioteca padrão.

Uso: python3 grafico_umidade.py
Dados: evidencias/dados/2026-12-07-umidade.csv (média a cada 5 min, do InfluxDB)
       evidencias/dados/2026-12-07-regas.csv   (eventos de bomba e de boia)
Horários convertidos de UTC para o horário local (UTC-3).
"""
import csv
from datetime import datetime, timedelta, timezone
from pathlib import Path

RAIZ = Path(__file__).resolve().parents[3]
DADOS = RAIZ / "evidencias" / "dados"
SAIDA = RAIZ / "docs" / "img" / "umidade-2026-12-07.svg"
LOCAL = timezone(timedelta(hours=-3))

W, H = 1100, 520
ME, MD, MT, MB = 92, 150, 56, 96          # margens: esquerda, direita, topo, base
T0 = datetime(2026, 12, 7, 0, 0, tzinfo=LOCAL)
T1 = datetime(2026, 12, 7, 16, 0, tzinfo=LOCAL)
COR = {"1": "#1f6feb", "2": "#b2561b"}
TINTA, GRADE, SUAVE = "#222222", "#dddddd", "#666666"


def ler_hora(s):
    return datetime.fromisoformat(s.replace("Z", "+00:00")[:19] + "+00:00").astimezone(LOCAL)


def x(t):
    return ME + (t - T0) / (T1 - T0) * (W - ME - MD)


def y(v):
    return H - MB - v / 100 * (H - MT - MB)


series = {"1": [], "2": []}
with open(DADOS / "2026-12-07-umidade.csv", newline="") as f:
    for r in csv.DictReader(f):
        series[r["vaso_id"]].append((ler_hora(r["_time"]), float(r["_value"])))

eventos = []
with open(DADOS / "2026-12-07-regas.csv", newline="") as f:
    for r in csv.DictReader(f):
        eventos.append((ler_hora(r["_time"]), r["evento"], r["vaso_id"]))

o = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" font-family="system-ui, sans-serif" font-size="13">',
     f'<rect width="{W}" height="{H}" fill="#ffffff"/>',
     f'<text x="{ME}" y="26" font-size="17" font-weight="700" fill="{TINTA}">Umidade do solo e acionamentos em 07/12/2026 (bancada)</text>',
     f'<text x="{ME}" y="44" fill="{SUAVE}">Média a cada 5 min, relativa à calibração. Trechos sem linha: placa desligada ou sensor desconectado.</text>']

for v in (0, 25, 50, 75, 100):
    o.append(f'<line x1="{ME}" y1="{y(v):.1f}" x2="{W - MD}" y2="{y(v):.1f}" stroke="{GRADE}"/>')
    o.append(f'<text x="{ME - 8}" y="{y(v) + 4:.1f}" text-anchor="end" fill="{SUAVE}">{v} %</text>')
for h in range(0, 17, 2):
    t = T0 + timedelta(hours=h)
    o.append(f'<line x1="{x(t):.1f}" y1="{H - MB}" x2="{x(t):.1f}" y2="{H - MB + 5}" stroke="{SUAVE}"/>')
    o.append(f'<text x="{x(t):.1f}" y="{H - MB + 20}" text-anchor="middle" fill="{SUAVE}">{h:02d}h</text>')

# Linhas: quebra o traço quando falta mais de 15 min de dados.
for vaso, pontos in series.items():
    pontos = [p for p in pontos if T0 <= p[0] <= T1]
    trecho, anterior = [], None
    for t, v in pontos + [(None, None)]:
        if t is None or (anterior and t - anterior > timedelta(minutes=15)):
            if len(trecho) > 1:
                o.append(f'<polyline points="{" ".join(trecho)}" fill="none" stroke="{COR[vaso]}" stroke-width="2" stroke-linejoin="round"/>')
            trecho = []
        if t is not None:
            trecho.append(f"{x(t):.1f},{y(v):.1f}")
            anterior = t
    if pontos:
        t, v = pontos[-1]
        o.append(f'<text x="{x(t) + 8:.1f}" y="{y(v) + (4 if vaso == "1" else -6):.1f}" fill="{COR[vaso]}" font-weight="700">Vaso {vaso}: {v:.0f} %</text>')

# Faixas de eventos abaixo do eixo: uma por vaso e uma para a boia.
faixas = {"1": H - MB + 38, "2": H - MB + 54, "boia": H - MB + 70}
rotulos = {"1": "Bomba 1", "2": "Bomba 2", "boia": "Boia baixa"}
for chave, yy in faixas.items():
    cor = COR.get(chave, "#9c2f26")
    o.append(f'<text x="{ME - 8}" y="{yy + 4}" text-anchor="end" fill="{cor}">{rotulos[chave]}</text>')
for t, ev, vaso in eventos:
    if not (T0 <= t <= T1):
        continue
    if ev == "boia_baixa":
        o.append(f'<rect x="{x(t) - 2:.1f}" y="{faixas["boia"] - 5}" width="4" height="10" fill="#9c2f26"/>')
    elif vaso in COR:
        if ev == "rega_manual":
            o.append(f'<circle cx="{x(t):.1f}" cy="{faixas[vaso]}" r="5" fill="none" stroke="{COR[vaso]}" stroke-width="2"/>')
        else:
            o.append(f'<circle cx="{x(t):.1f}" cy="{faixas[vaso]}" r="3.5" fill="{COR[vaso]}"/>')

lx = W - MD + 14
o.append(f'<circle cx="{lx}" cy="{faixas["1"]}" r="3.5" fill="{SUAVE}"/><text x="{lx + 10}" y="{faixas["1"] + 4}" fill="{SUAVE}">rega automática</text>')
o.append(f'<circle cx="{lx}" cy="{faixas["2"]}" r="5" fill="none" stroke="{SUAVE}" stroke-width="2"/><text x="{lx + 10}" y="{faixas["2"] + 4}" fill="{SUAVE}">rega pelo app</text>')
o.append("</svg>")

SAIDA.write_text("\n".join(o), encoding="utf-8")
print(f"gravado: {SAIDA.relative_to(RAIZ)}")
