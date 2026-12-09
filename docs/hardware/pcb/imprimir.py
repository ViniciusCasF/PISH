#!/usr/bin/env python3
"""Confere a placa roteada e gera os PDFs para imprimir em tamanho real (transferência de toner).

Uso: python3 gerar_placa.py && python3 rotear.py && python3 imprimir.py

Confere:
- se todas as ilhas de cada rede estão ligadas (pelo KiCad);
- a folga entre cobres de redes diferentes (mínimo 0,45 mm) e do cobre até a borda.

Gera, em impressao/:
- 1-cobre-baixo.pdf: face de baixo (B.Cu), vista de cima, SEM espelhar (ao passar o toner
  para a placa ela fica espelhada do jeito certo, como se vê por baixo);
- 2-cobre-cima.pdf: face de cima (F.Cu), espelhada;
- 3-montagem.pdf: posição das peças, das passagens e o que liga em cada conector;
- soundwatch-placa-impressao.pdf: as duas faces juntas; os .png são só prévias.
Imprima em 100 % (sem "ajustar à página") e meça a régua de 50 mm antes de passar o toner.
"""
import math
import os
import sys

import pcbnew

AQUI = os.path.dirname(os.path.abspath(__file__))
ARQ = os.path.join(AQUI, "soundwatch.kicad_pcb")
SAIDA = os.path.join(AQUI, "impressao")
FOLGA_MIN = 0.45
BORDA_MIN = 0.7

board = pcbnew.LoadBoard(ARQ)
mm = pcbnew.ToMM

# ------------------------------------------------------------------
# 1. Ligações
# ------------------------------------------------------------------
board.BuildConnectivity()
conn = board.GetConnectivity()
conn.RecalculateRatsnest()
faltando = conn.GetUnconnectedCount(False)
print(f"Ligações faltando: {faltando}")

# ------------------------------------------------------------------
# 2. Folgas (cálculo próprio: trilhas como segmentos com largura, ilhas e passagens como círculos)
# ------------------------------------------------------------------
def dist_ponto_seg(p, a, b):
    ax, ay = a
    bx, by = b
    px, py = p
    dx, dy = bx - ax, by - ay
    L2 = dx * dx + dy * dy
    t = 0.0 if L2 == 0 else max(0.0, min(1.0, ((px - ax) * dx + (py - ay) * dy) / L2))
    return math.hypot(px - (ax + t * dx), py - (ay + t * dy))


def cruzam(a, b, c, d):
    def lado(p, q, r):
        return (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0])
    return (lado(a, b, c) * lado(a, b, d) < 0) and (lado(c, d, a) * lado(c, d, b) < 0)


def dist_seg_seg(a, b, c, d):
    if cruzam(a, b, c, d):
        return 0.0
    return min(dist_ponto_seg(a, c, d), dist_ponto_seg(b, c, d), dist_ponto_seg(c, a, b), dist_ponto_seg(d, a, b))


itens = []   # (camadas, rede, a, b, raio, descrição)
for t in board.GetTracks():
    net = t.GetNetname()
    if t.GetClass() == "PCB_VIA":
        p = (mm(t.GetPosition().x), mm(t.GetPosition().y))
        itens.append(({"B", "F"}, net, p, p, mm(t.GetWidth()) / 2, f"passagem {net} {p}"))
    else:
        a = (mm(t.GetStart().x), mm(t.GetStart().y))
        b = (mm(t.GetEnd().x), mm(t.GetEnd().y))
        L = "B" if t.GetLayer() == pcbnew.B_Cu else "F"
        itens.append(({L}, net, a, b, mm(t.GetWidth()) / 2, f"trilha {L} {net} {a}-{b}"))
for fp in board.GetFootprints():
    for pd in fp.Pads():
        if pd.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH:
            p = (mm(pd.GetPosition().x), mm(pd.GetPosition().y))
            itens.append(({"B", "F"}, "#furo", p, p, mm(pd.GetSize().x) / 2, f"furo {fp.GetReference()}"))
            continue
        p = (mm(pd.GetPosition().x), mm(pd.GetPosition().y))
        r = mm(pd.GetSize().x) / 2
        if pd.GetShape() == pcbnew.PAD_SHAPE_RECT:
            r *= math.sqrt(2)          # quadrada: conta pelo canto (mais exigente)
        itens.append(({"B", "F"}, pd.GetNetname() or f"#{fp.GetReference()}.{pd.GetNumber()}", p, p, r,
                      f"ilha {fp.GetReference()}.{pd.GetNumber()} {pd.GetNetname()}"))

problemas = []
for i in range(len(itens)):
    ci, ni, ai, bi, ri, di = itens[i]
    for j in range(i + 1, len(itens)):
        cj, nj, aj, bj, rj, dj = itens[j]
        if ni == nj or not (ci & cj):
            continue
        if min(ai[0], bi[0]) - ri > max(aj[0], bj[0]) + rj + 1 or min(aj[0], bj[0]) - rj > max(ai[0], bi[0]) + ri + 1:
            continue
        if min(ai[1], bi[1]) - ri > max(aj[1], bj[1]) + rj + 1 or min(aj[1], bj[1]) - rj > max(ai[1], bi[1]) + ri + 1:
            continue
        folga = dist_seg_seg(ai, bi, aj, bj) - ri - rj
        quadrada = ("ilha" in di and ri > 1.2) or ("ilha" in dj and rj > 1.2)
        if folga < FOLGA_MIN - (0.4 if quadrada else 0) - 1e-6:
            problemas.append(f"folga {folga:.2f} mm: {di} × {dj}")

# borda: distância do cobre ao contorno
bordas = []
for d in board.GetDrawings():
    if d.GetLayer() == pcbnew.Edge_Cuts:
        bordas.append(((mm(d.GetStart().x), mm(d.GetStart().y)), (mm(d.GetEnd().x), mm(d.GetEnd().y))))
for c, n, a, b, r, desc in itens:
    if n.startswith("#furo"):
        continue
    for e0, e1 in bordas:
        f = dist_seg_seg(a, b, e0, e1) - r
        if f < BORDA_MIN - 1e-6:
            problemas.append(f"borda {f:.2f} mm: {desc}")

# área sem cobre da antena (regra do KiCad)
for z in board.Zones():
    if z.GetIsRuleArea():
        o = z.Outline()
        xs = [mm(o.CVertex(i).x) for i in range(o.TotalVertices())]
        ys = [mm(o.CVertex(i).y) for i in range(o.TotalVertices())]
        ax0, ax1, ay0, ay1 = min(xs), max(xs), min(ys), max(ys)
        for c, n, a, b, r, desc in itens:
            if n.startswith("#"):
                continue
            for k in range(21):
                x = a[0] + (b[0] - a[0]) * k / 20
                y = a[1] + (b[1] - a[1]) * k / 20
                if ax0 - r < x < ax1 + r and ay0 - r < y < ay1 + r and "ilha" not in desc:
                    problemas.append(f"na área da antena: {desc}")
                    break
print(f"Folgas: {len(problemas)} problema(s)")
for p in problemas[:30]:
    print("  " + p)

n_vias = sum(1 for t in board.GetTracks() if t.GetClass() == "PCB_VIA")
n_cima = sum(1 for t in board.GetTracks() if t.GetClass() != "PCB_VIA" and t.GetLayer() == pcbnew.F_Cu)
print(f"Passagens: {n_vias} · trilhas na face de cima: {n_cima}")

if faltando or problemas:
    if "--forcar" not in sys.argv:
        sys.exit("A placa tem problemas: os PDFs não foram gerados (use --forcar para gerar assim mesmo).")

# ------------------------------------------------------------------
# 3. Folhas para imprimir (desenhadas aqui, em escala exata, numa folha A4 deitada)
# ------------------------------------------------------------------
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt                    # noqa: E402
from matplotlib.backends.backend_pdf import PdfPages  # noqa: E402
from matplotlib.patches import Circle, Rectangle  # noqa: E402

A4 = (297.0, 210.0)
PT = 72 / 25.4                                     # pontos por mm

trilhas = {"B": [], "F": []}
vias = []
for t in board.GetTracks():
    if t.GetClass() == "PCB_VIA":
        vias.append((mm(t.GetPosition().x), mm(t.GetPosition().y), mm(t.GetWidth()) / 2, mm(t.GetDrill()) / 2,
                     t.GetNetname()))
    else:
        L = "B" if t.GetLayer() == pcbnew.B_Cu else "F"
        trilhas[L].append(((mm(t.GetStart().x), mm(t.GetStart().y)), (mm(t.GetEnd().x), mm(t.GetEnd().y)),
                           mm(t.GetWidth())))
ilhas = []
furos = []
pecas = []
for fp in board.GetFootprints():
    ref = fp.GetReference()
    xs, ys = [], []
    for pd in fp.Pads():
        x, y = mm(pd.GetPosition().x), mm(pd.GetPosition().y)
        if pd.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH:
            furos.append((x, y, mm(pd.GetDrillSize().x) / 2))
            continue
        ilhas.append((x, y, mm(pd.GetSize().x) / 2, mm(pd.GetDrillSize().x) / 2,
                      pd.GetShape() == pcbnew.PAD_SHAPE_RECT, ref, pd.GetNumber(), pd.GetNetname()))
        xs.append(x)
        ys.append(y)
    if xs:
        pecas.append((ref, fp.GetValue(), min(xs), min(ys), max(xs), max(ys)))
fab = []
for d in board.GetDrawings():
    if d.GetLayer() == pcbnew.F_Fab:
        if d.GetClass() == "PCB_TEXT":
            fab.append(("t", mm(d.GetPosition().x), mm(d.GetPosition().y), d.GetText()))
        else:
            fab.append(("l", mm(d.GetStart().x), mm(d.GetStart().y), mm(d.GetEnd().x), mm(d.GetEnd().y)))

bx0, by0, bx1, by1 = (min(min(a[0], b[0]) for a, b in bordas), min(min(a[1], b[1]) for a, b in bordas),
                      max(max(a[0], b[0]) for a, b in bordas), max(max(a[1], b[1]) for a, b in bordas))


def nova_folha(escala=1.0, espelhar=False, desloc_y=0.0, centro_x=None, fig_ax=None):
    """Folha A4 deitada; devolve (fig, ax, T) com T(x, y) levando mm da placa para mm da folha."""
    if fig_ax:
        fig, ax = fig_ax
    else:
        fig = plt.figure(figsize=(A4[0] / 25.4, A4[1] / 25.4))
        ax = fig.add_axes([0, 0, 1, 1])
        ax.set_xlim(0, A4[0])
        ax.set_ylim(A4[1], 0)
        ax.axis("off")
    cx, cy = (bx0 + bx1) / 2, (by0 + by1) / 2
    ox, oy = (A4[0] / 2 if centro_x is None else centro_x), A4[1] / 2 - 10 + desloc_y

    def T(x, y):
        dx = (x - cx) * escala
        return (ox - dx if espelhar else ox + dx), oy + (y - cy) * escala
    return fig, ax, T


def contorno(ax, T, escala=1.0, cor="black", lw=0.2):
    for a, b in bordas:
        (x0, y0), (x1, y1) = T(*a), T(*b)
        ax.plot([x0, x1], [y0, y1], color=cor, lw=lw * PT, solid_capstyle="round")
    for x, y, r in furos:
        px, py = T(x, y)
        ax.add_patch(Circle((px, py), r * escala, fill=False, ec=cor, lw=0.15 * PT))
        ax.plot([px - r * escala, px + r * escala], [py, py], color=cor, lw=0.1 * PT)
        ax.plot([px, px], [py - r * escala, py + r * escala], color=cor, lw=0.1 * PT)


def regua(ax, x, y):
    ax.plot([x, x + 50], [y, y], color="black", lw=0.3 * PT)
    for k in range(0, 51, 10):
        ax.plot([x + k, x + k], [y - 1.5, y + 1.5], color="black", lw=0.2 * PT)
    ax.text(x + 52, y + 0.8, "50 mm", fontsize=7)


def face(L, fig, ax, T):
    for a, b, w in trilhas[L]:
        (x0, y0), (x1, y1) = T(*a), T(*b)
        ax.plot([x0, x1], [y0, y1], color="black", lw=w * PT, solid_capstyle="round")
    if L == "B":
        for x, y, r, rf, quad, *_ in ilhas:
            px, py = T(x, y)
            if quad:
                ax.add_patch(Rectangle((px - r, py - r), 2 * r, 2 * r, color="black", lw=0))
            else:
                ax.add_patch(Circle((px, py), r, color="black", lw=0))
            ax.add_patch(Circle((px, py), 0.3, color="white", lw=0))     # marca para o furo
    else:
        # na face de cima, as ilhas das peças não levam cobre: só um anel fino na marca do furo
        for x, y, r, rf, quad, *_ in ilhas:
            px, py = T(x, y)
            ax.add_patch(Circle((px, py), rf, fill=False, ec="black", lw=0.12 * PT))
    for x, y, r, rf, n in vias:
        px, py = T(x, y)
        ax.add_patch(Circle((px, py), r, color="black", lw=0))
        ax.add_patch(Circle((px, py), 0.3, color="white", lw=0))
    contorno(ax, T)


def cobre(L, espelhar, titulo, linhas):
    fig, ax, T = nova_folha(1.0, espelhar)
    face(L, fig, ax, T)
    ax.text(20, 14, titulo, fontsize=14, weight="bold")
    for k, t in enumerate(linhas):
        ax.text(20, 21 + k * 5, t, fontsize=8.5)
    regua(ax, 20, 185)
    ax.text(20, 195, "Imprima em 100 % (tamanho real, sem \"ajustar à página\") e confira a régua antes de passar o toner.",
            fontsize=8)
    return fig


os.makedirs(SAIDA, exist_ok=True)
for velho in os.listdir(SAIDA):
    if velho.endswith(".pdf") or velho.endswith(".png"):
        os.remove(os.path.join(SAIDA, velho))

folhas = [
    ("1-cobre-baixo", cobre("B", False, "SoundWatch · face de BAIXO (solda) · sem espelhar", [
        "Vista de cima, através da placa. Ao passar o toner, a imagem espelha sozinha e fica certa na face de baixo.",
        f"Trilhas de 0,8 mm, folga de 0,5 mm. {len(vias)} passagens (círculos cheios fora das peças).",
        "O ponto branco no meio de cada ilha é a marca para a broca (1,0 mm)."])),
    ("2-cobre-cima", cobre("F", True, "SoundWatch · face de CIMA (peças) · espelhada", [
        "Só trilhas entre passagens: nenhuma ilha de peça leva cobre nesta face (os aneis finos marcam os furos).",
        "Alinhe pelos furos: fure a placa já corroída por baixo e use os furos dos cantos e das passagens.",
        "Cada passagem: fio fino (perna de resistor) soldado dos dois lados."])),
]
with PdfPages(os.path.join(SAIDA, "soundwatch-placa-impressao.pdf")) as pdf:
    for nome, fig in folhas:
        fig.savefig(os.path.join(SAIDA, nome + ".pdf"))
        pdf.savefig(fig)
        fig.savefig(os.path.join(SAIDA, nome + ".png"), dpi=150)
        plt.close(fig)

# as duas faces numa folha A4 só, em tamanho real (é esta que se imprime)
fig, ax, T = nova_folha(1.0, False, 5.0, 74.0)
face("B", fig, ax, T)
_, _, T2 = nova_folha(1.0, True, 5.0, 223.0, (fig, ax))
face("F", fig, ax, T2)
ax.text(14, 12, "SoundWatch · placa principal · tamanho real", fontsize=13, weight="bold")
ax.text(14, 18, "Imprima em impressora a laser, em 100 % (\"tamanho real\", sem \"ajustar à página\"). "
        "Meça a régua: tem que dar 50 mm.", fontsize=8.5)
ax.text(74, 50, "1 · FACE DE BAIXO (solda) · sem espelhar", fontsize=9, weight="bold", ha="center")
ax.text(223, 50, "2 · FACE DE CIMA (peças) · já espelhada", fontsize=9, weight="bold", ha="center")
ax.text(14, 172, "Recorte as duas, cada uma com uns 5 mm em volta do contorno. Passe a 1 na face de baixo, corroa e fure;",
        fontsize=8)
ax.text(14, 177, "depois alinhe a 2 pelos furos na outra face. Ponto branco = marca da broca de 1 mm; "
        f"{len(vias)} passagens = fio soldado dos dois lados.", fontsize=8)
regua(ax, 14, 192)
fig.savefig(os.path.join(SAIDA, "PLACA-IMPRIMIR-A4.pdf"))
fig.savefig(os.path.join(SAIDA, "PLACA-IMPRIMIR-A4.png"), dpi=150)
plt.close(fig)

# ------------------------------------------------------------------
# 4. Folha de montagem (escala 2:1): peças, passagens e o que liga em cada ilha
# ------------------------------------------------------------------
E = 2.0
fig, ax, T = nova_folha(E, False, 14.0)
for a, b, w in trilhas["B"]:
    (x0, y0), (x1, y1) = T(*a), T(*b)
    ax.plot([x0, x1], [y0, y1], color="#7fa7e0", lw=w * E * PT, solid_capstyle="round", zorder=1)
for a, b, w in trilhas["F"]:
    (x0, y0), (x1, y1) = T(*a), T(*b)
    ax.plot([x0, x1], [y0, y1], color="#e08a7f", lw=w * E * PT * 0.6, solid_capstyle="round", zorder=2)
for item in fab:
    if item[0] == "l":
        (x0, y0), (x1, y1) = T(item[1], item[2]), T(item[3], item[4])
        ax.plot([x0, x1], [y0, y1], color="#999999", lw=0.4, ls="--", zorder=0)
    else:
        px, py = T(item[1], item[2])
        ax.text(px, py, item[3], fontsize=6, color="#888888", ha="center", va="center", zorder=0)
for x, y, r, rf, quad, ref, num, net in ilhas:
    px, py = T(x, y)
    if quad:
        ax.add_patch(Rectangle((px - r * E, py - r * E), 2 * r * E, 2 * r * E, fc="#f2c14e", ec="#8a6d1d",
                               lw=0.5, zorder=3))
    else:
        ax.add_patch(Circle((px, py), r * E, fc="#f2c14e", ec="#8a6d1d", lw=0.5, zorder=3))
    ax.add_patch(Circle((px, py), rf * E, fc="white", lw=0, zorder=4))
    if ref not in ("U1", "U2"):
        ax.text(px, py - r * E - 0.4, net.replace("BTN_", "").replace("LCD_", "")[:7], fontsize=3.6,
                ha="center", va="bottom", rotation=60, zorder=5)
for k, (x, y, r, rf, n) in enumerate(vias):
    px, py = T(x, y)
    ax.add_patch(Circle((px, py), r * E, fc="#3aa655", ec="#1e5e2e", lw=0.5, zorder=3))
    ax.add_patch(Circle((px, py), rf * E, fc="white", lw=0, zorder=4))
for ref, val, x0_, y0_, x1_, y1_ in pecas:
    px, py = T(x0_, y1_)
    ax.text(px - 1.5, py + 3.2, ref, fontsize=6.5, weight="bold", color="#5a2a82", zorder=6)
contorno(ax, T, E, "black", 0.3)
ax.text(12, 12, "SoundWatch · montagem da placa principal (escala 2:1, vista de cima)", fontsize=12, weight="bold")
leg = ["Azul: trilha embaixo · vermelho: trilha em cima · verde: passagem (fio soldado dos dois lados)",
       "Amarelo: ilha de peça (quadrada = pino 1). Nome em cada ilha: o sinal que vai ali.",
       "Q1, R3 e R4: Parte 6, não montar agora. JP1: fechar com um fio. JP2: deixar aberto até a Parte 6.",
       "Resistores de 2,54 mm (R2 a R7) vão em pé. TP4056 e TPS63020: colados com fita dupla face de espuma."]
for k, t in enumerate(leg):
    ax.text(12, 18 + k * 4, t, fontsize=7)
fig.savefig(os.path.join(SAIDA, "3-montagem.pdf"))
fig.savefig(os.path.join(SAIDA, "3-montagem.png"), dpi=150)
plt.close(fig)
print("Folhas em", SAIDA)

# ------------------------------------------------------------------
# 5. Guia (escala 1,9:1): o que é cada coisa na placa
# ------------------------------------------------------------------
import ast  # noqa: E402
import re as _re  # noqa: E402
from matplotlib.patches import FancyBboxPatch  # noqa: E402

src = open(os.path.join(AQUI, "gerar_placa.py"), encoding="utf-8").read()
MOD = ast.literal_eval(_re.search(r"MODULOS = (\{.*?\n\})", src, _re.S).group(1))
ANT = ast.literal_eval(_re.search(r"ANTENA = (\([^)]*\))", src).group(1))


def kc(x, y):                          # coordenada da caixa -> KiCad
    return 50 + x, 125 - y


E = 1.7
fig, ax, T = nova_folha(E, False, 15.0, 98.0)


def ret(x0, y0, x1, y1, **kw):         # retângulo em coordenadas da caixa
    (a, b), (c, d) = T(*kc(x0, y1)), T(*kc(x1, y0))
    ax.add_patch(Rectangle((a, b), c - a, d - b, **kw))
    return a, b, c, d


# módulos (ficam por cima da placa, encaixados ou colados): área tracejada
rotulos = []     # (x, y da ponta da seta na folha, texto, cor, em cima?)
for nome, r in MOD.items():
    if nome.startswith("U2"):
        continue                       # o microSD fica 13 mm acima do TPS63020: mostra a barra dele
    if nome.startswith("U1"):
        cor, txt = "#3d6fc4", "ESP32 DevKit\n(encaixa nas 2 barras\nde 15 pinos)"
    elif "TPS" in nome:
        cor, txt = "#1f8f86", "TPS63020 colado com fita\n(o microSD fica 13 mm\nacima dele)"
    else:
        cor, txt = "#d27a1c", "TP4056 (carregador)\ncolado com fita"
    a_, b_, c_, d_ = ret(*r, fc=cor, alpha=0.12, ec=cor, lw=1.0, ls="--", zorder=0)
    if nome.startswith("U1"):
        rotulos.append(((a_ + c_) / 2 - 20, d_, txt, cor, False))
    else:
        rotulos.append(((a_ + c_) / 2 - (8 if "TPS" in nome else 0), b_, txt, cor, True))
a_, b_, c_, d_ = ret(*ANT, fc="#d9534f", alpha=0.15, ec="#d9534f", lw=0.8, hatch="///", zorder=0)
rotulos.append(((a_ + c_) / 2, d_, "SEM COBRE: antena do\nESP32 (nada de trilha)", "#b52b27", False))

# trilhas
for a, b, w in trilhas["B"]:
    (x0, y0), (x1, y1) = T(*a), T(*b)
    ax.plot([x0, x1], [y0, y1], color="#5b8fd9", lw=w * E * PT, solid_capstyle="round", zorder=2, alpha=0.75)
for a, b, w in trilhas["F"]:
    (x0, y0), (x1, y1) = T(*a), T(*b)
    ax.plot([x0, x1], [y0, y1], color="#e06c5f", lw=w * E * PT * 0.55, solid_capstyle="round", zorder=3,
            alpha=0.9)

# peças pequenas e conectores: contorno colorido e nome fora da placa, com uma linha até a peça
grupos = {
    "U2": ("#7d4fb8", "barra de 9 pinos\ndo microSD"),
    "J1": ("#c0392b", "J1: fios\nda TELA"), "J2": ("#c0392b", "J2: fios do ANEL\n(4 botões + giratório)"),
    "J3": ("#c0392b", "J3: botões\nLATERAIS"), "J4": ("#c0392b", "J4:\nBATERIA"),
    "U3": ("#d27a1c", "U3: fios\ndo TP4056"), "U4": ("#1f8f86", "U4: fios do\nTPS63020"),
    "JP1": ("#a07400", "JP1: fechar\ncom um fio"), "JP2": ("#a07400", "JP2: deixar\nABERTO"),
    "C1": ("#555555", "C1: capacitor\n220 µF"), "R1": ("#8b5a2b", "R1 100k\n(deitado)"),
    "R2": ("#8b5a2b", "R2\n100k"), "R6": ("#8b5a2b", "R6\n10k"), "R7": ("#8b5a2b", "R7\n10k"),
    "Q1": ("#999999", "Q1, R3, R4:\nNÃO montar\n(Parte 6)"), "R3": ("#999999", None), "R4": ("#999999", None),
}
for ref, val, x0_, y0_, x1_, y1_ in pecas:
    g = grupos.get(ref)
    if not g:
        continue
    cor, txt = g
    (a, b), (c, d) = T(x0_ - 1.4, y0_ - 1.4), T(x1_ + 1.4, y1_ + 1.4)
    ax.add_patch(FancyBboxPatch((a, b), c - a, d - b, boxstyle="round,pad=0,rounding_size=1.0", fc="none",
                                ec=cor, lw=1.0, zorder=4))
    if txt:
        em_cima = (y0_ + y1_) / 2 < 95      # KiCad: y menor = mais para cima
        rotulos.append(((a + c) / 2, b if em_cima else d, txt, cor, em_cima))

# ilhas e passagens
for x, y, r, rf, quad, ref, num, net in ilhas:
    px, py = T(x, y)
    if quad:
        ax.add_patch(Rectangle((px - r * E, py - r * E), 2 * r * E, 2 * r * E, fc="#f2c14e", ec="#8a6d1d", lw=0.5,
                               zorder=5))
    else:
        ax.add_patch(Circle((px, py), r * E, fc="#f2c14e", ec="#8a6d1d", lw=0.5, zorder=5))
    ax.add_patch(Circle((px, py), rf * E, fc="white", lw=0, zorder=5))
for k, (x, y, r, rf, n) in enumerate(vias):
    px, py = T(x, y)
    ax.add_patch(Circle((px, py), r * E, fc="#3aa655", ec="#1e5e2e", lw=0.6, zorder=5))
    ax.add_patch(Circle((px, py), rf * E, fc="white", lw=0, zorder=5))
contorno(ax, T, E, "black", 0.35)

# rótulos em volta da placa, espalhados para não encostarem, com uma linha até a peça
(_, topo), (_, fundo) = T(0, by0), T(0, by1)
for em_cima in (True, False):
    grupo = sorted([r for r in rotulos if r[4] == em_cima], key=lambda r: r[0])
    xs = [r[0] for r in grupo]
    passo = 17.0
    if xs:
        xs[0] = max(xs[0], 16.0)          # não sai pela margem da esquerda
    for k in range(1, len(xs)):            # empurra para a direita quem encosta no anterior
        xs[k] = max(xs[k], xs[k - 1] + passo)
    excesso = xs[-1] - 188 if xs else 0
    if excesso > 0:                       # e, se passou da margem, puxa tudo de volta
        xs = [x - excesso for x in xs]
        for k in range(len(xs) - 2, -1, -1):
            xs[k] = min(xs[k], xs[k + 1] - passo)
    for (px, py, txt, cor, _), lx in zip(grupo, xs):
        ly = topo - 7 if em_cima else fundo + 5
        ax.text(lx, ly, txt, fontsize=5.8, color=cor, weight="bold", ha="center",
                va="bottom" if em_cima else "top", zorder=7, linespacing=1.15)
        ax.plot([lx, px], [ly + (1 if em_cima else -1), py], color=cor, lw=0.5, zorder=6)

# título e legenda
ax.text(10, 11, "SoundWatch · guia da placa principal: o que é cada coisa (vista de cima, lado das peças)",
        fontsize=12, weight="bold")
ax.text(10, 17, "Desenho ampliado (1,7 ×), só para entender. Para medir, use a folha em tamanho real.", fontsize=7.5)
LX, LY = 200, 30
itens_leg = [
    ("ilha", "Ilha de peça", "Furo com anel de cobre na face de BAIXO.\nO pino da peça entra por cima e é\nsoldado embaixo. Quadrada = pino 1."),
    ("via", "Passagem (verde)", "Furo que só liga a trilha de baixo\ncom a de cima. Não entra peça:\npasse um fio e solde dos dois lados."),
    ("tb", "Trilha embaixo (azul)", "Face de baixo, a das soldas.\nÉ a folha 1."),
    ("tc", "Trilha em cima (vermelha)", "Face de cima, a das peças. Sempre\nvai de uma passagem a outra.\nÉ a folha 2."),
    ("furo", "Furo de parafuso", "2,4 mm, sem cobre. A placa\nparafusa nos pinos da caixa."),
    ("ant", "Área sem cobre", "Embaixo da antena do ESP32:\nnada de trilha, nas duas faces."),
]
for k, (tipo, tit, txt) in enumerate(itens_leg):
    y = LY + k * 17
    if tipo == "ilha":
        ax.add_patch(Circle((LX, y), 1.9, fc="#f2c14e", ec="#8a6d1d", lw=0.5))
        ax.add_patch(Circle((LX, y), 1.0, fc="white", lw=0))
    elif tipo == "via":
        ax.add_patch(Circle((LX, y), 1.9, fc="#3aa655", ec="#1e5e2e", lw=0.5))
        ax.add_patch(Circle((LX, y), 1.0, fc="white", lw=0))
    elif tipo in ("tb", "tc"):
        ax.plot([LX - 3, LX + 3], [y, y], color="#5b8fd9" if tipo == "tb" else "#e06c5f",
                lw=(1.5 if tipo == "tb" else 0.85) * E * PT * 0.8, solid_capstyle="round")
    elif tipo == "furo":
        ax.add_patch(Circle((LX, y), 2.3, fill=False, ec="black", lw=0.6))
        ax.plot([LX - 2.3, LX + 2.3], [y, y], color="black", lw=0.4)
        ax.plot([LX, LX], [y - 2.3, y + 2.3], color="black", lw=0.4)
    else:
        ax.add_patch(Rectangle((LX - 3, y - 2.5), 6, 5, fc="#d9534f", alpha=0.2, ec="#d9534f", hatch="///"))
    ax.text(LX + 6, y - 2.6, tit, fontsize=8, weight="bold", va="top")
    ax.text(LX + 6, y + 1.2, txt, fontsize=6.6, va="top", linespacing=1.25)

# corte de uma passagem
cx0, cy0 = 202, 150
ax.text(cx0 - 6, cy0 - 12, "Passagem vista de lado (corte da placa)", fontsize=8, weight="bold")
ax.add_patch(Rectangle((cx0 - 4, cy0 - 3), 70, 6, fc="#d8c49a", ec="#8a7650", lw=0.6))              # fibra
ax.add_patch(Rectangle((cx0 - 4, cy0 - 3.6), 34, 0.8, fc="#e06c5f", lw=0))                         # cobre cima
ax.add_patch(Rectangle((cx0 + 36, cy0 - 3.6), 26, 0.8, fc="#e06c5f", lw=0))
ax.add_patch(Rectangle((cx0 - 4, cy0 + 2.8), 34, 0.8, fc="#5b8fd9", lw=0))                         # cobre baixo
ax.add_patch(Rectangle((cx0 + 36, cy0 + 2.8), 26, 0.8, fc="#5b8fd9", lw=0))
ax.add_patch(Rectangle((cx0 + 30, cy0 - 3.6), 6, 7.2, fc="white", lw=0))                           # furo
ax.add_patch(Rectangle((cx0 + 32.4, cy0 - 6), 1.2, 12, fc="#9a9a9a", lw=0))                        # fio
for yy in (cy0 - 4.2, cy0 + 4.2):
    ax.add_patch(Circle((cx0 + 33, yy), 2.4, fc="#c8c8c8", ec="#7a7a7a", lw=0.5))                   # solda
ax.text(cx0 + 66, cy0 - 4, "trilha de cima", fontsize=6.5, color="#c0392b", va="center")
ax.text(cx0 + 66, cy0 + 3.5, "trilha de baixo", fontsize=6.5, color="#2c5aa0", va="center")
ax.text(cx0 + 33, cy0 + 9, "fio (perna de resistor) soldado em cima e embaixo, cortado rente",
        fontsize=6.3, ha="center", va="top")
ax.text(cx0 - 6, cy0 + 17, "Os pinos das peças NÃO precisam disso: só são soldados embaixo.",
        fontsize=6.3, va="top")

fig.savefig(os.path.join(SAIDA, "4-guia.pdf"))
fig.savefig(os.path.join(SAIDA, "4-guia.png"), dpi=170)
plt.close(fig)
print("Guia em", os.path.join(SAIDA, "4-guia.png"))
