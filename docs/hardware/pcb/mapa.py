#!/usr/bin/env python3
"""Gera impressao/6-mapa-dos-furos.pdf: o nome de cada furo da placa principal.
Página 1: vista por BAIXO (lado das soldas), para testar com o multímetro.
Página 2: vista por CIMA (lado das peças), para montar e ligar os cabos.
Sem Q1, R3 e R4 (decisão de 09/12/2026)."""
import os
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.backends.backend_pdf import PdfPages
from matplotlib.patches import Circle, Rectangle
import pcbnew

AQUI = os.path.dirname(os.path.abspath(__file__))
b = pcbnew.LoadBoard(os.path.join(AQUI, "soundwatch.kicad_pcb"))
mm = pcbnew.ToMM
EN = ["EN", "VP·36", "VN·39", "D34", "D35", "D32", "D33", "D25", "D26", "D27", "D14", "D12", "D13", "GND", "VIN"]
D23 = ["D23", "D22", "TX0", "RX0", "D21", "D19", "D18", "D5", "TX2·17", "RX2·16", "D4", "D2", "D15", "GND", "3V3"]
SINAL = {"SD_MOSI": "microSD DI", "SD_MISO": "microSD DO", "SD_SCK": "microSD CLK", "SD_CS": "microSD CS",
         "SD_DET": "microSD DET", "BTN_LEFT": "anel ESQ", "BTN_RIGHT": "anel DIR", "BTN_UP": "anel CIMA",
         "BTN_DOWN": "anel BAIXO", "BTN_POWER": "LIGA", "BTN_VOL_UP": "VOL+", "BTN_VOL_DOWN": "VOL−",
         "ENC_A": "giratório A", "ENC_B": "giratório B", "BAT_SENSE": "bateria (R1/R2)", "LCD_CS": "tela CS",
         "LCD_DC": "tela DC", "LCD_RST": "tela RST", "LCD_SCL": "tela SCL", "LCD_SDA": "tela SDA",
         "GND": "GND", "+3V3": "3V3"}
CURTO = {"+3V3": "3V3", "GND": "GND", "VBAT_OUT": "OUT+ bat", "BAT_SENSE": "D35", "V3V3_BAT": "TPS VOUT",
         "LCD_VCC": "VCC tela", "BTN_VOL_UP": "VOL+", "BTN_VOL_DOWN": "VOL−"}
FIXO = {"J1": {"1": "RST", "2": "CS", "3": "DC", "4": "SDA", "5": "SCL", "6": "GND", "7": "VCC"},
        "J2": {"1": "DIR", "2": "ESQ", "3": "CIMA", "4": "BAIXO", "5": "A", "6": "B", "7": "GND"},
        "J3": {"1": "LIGA", "2": "VOL+", "3": "VOL−", "4": "GND"},
        "U3": {"1": "OUT+", "2": "OUT−", "3": "B−", "4": "B+"}, "U4": {"1": "VIN", "2": "GND", "3": "VOUT"},
        "J4": {"1": "B+", "2": "B−"},
        "U2": {"1": "3V", "2": "GND", "3": "CLK", "4": "DO", "5": "DI", "6": "CS", "7": "DAT1 (livre)",
               "8": "DAT2 (livre)", "9": "DET"},
        "JP1": {"1": "3V3", "2": "VCC tela"}, "JP2": {"1": "TPS", "2": "3V3"},
        "C1": {"1": "+", "2": "−"}}
# direção do nome em relação ao furo (vista de cima, coordenadas do KiCad: y para baixo)
DIR = {"U1a": (0, 1), "U1b": (0, 1), "J1": (0, -1), "U2": (-1, 0), "J2": (0, 1), "J3": (0, -1), "U3": (0, -1),
       "U4": (0, -1), "JP2": (0, -1), "JP1": (-1, 0), "C1": (0, -1), "R1": (1, 0), "R2": (-1, 0), "R6": (1, 0),
       "R7": (-1, 0), "J4": (0, 1)}
TITULO_MOD = {"U1": "ESP32", "U2": "microSD", "J1": "J1 · TELA", "J2": "J2 · ANEL", "J3": "J3 · LATERAIS",
              "U3": "U3 · fios do TP4056", "U4": "U4 · TPS63020", "J4": "J4 · BATERIA", "JP1": "JP1 fechar",
              "JP2": "JP2 aberto", "C1": "C1", "R1": "R1 100k", "R2": "R2 100k", "R6": "R6 10k", "R7": "R7 10k"}
FORA = {"Q1", "R3", "R4"}


def rotulo(ref, num, net):
    n = int(num)
    if ref == "U1":
        nome = EN[n - 1] if n <= 15 else D23[n - 16]
        s = SINAL.get(net)
        return f"{nome} · {s}" if s else f"{nome} (livre)"
    if ref in FIXO:
        return FIXO[ref][num]
    return CURTO.get(net, net)


furos = []
for fp in b.GetFootprints():
    ref = fp.GetReference()
    for pd in fp.Pads():
        x, y = mm(pd.GetPosition().x), mm(pd.GetPosition().y)
        if pd.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH:
            furos.append(("H", "", "", x, y, True))
            continue
        furos.append((ref, pd.GetNumber(), pd.GetNetname(), x, y, pd.GetShape() == pcbnew.PAD_SHAPE_RECT))
trilhas = [(t.GetLayer() == pcbnew.F_Cu, mm(t.GetStart().x), mm(t.GetStart().y), mm(t.GetEnd().x), mm(t.GetEnd().y))
           for t in b.GetTracks() if t.GetClass() != "PCB_VIA"]
vias = [(mm(t.GetPosition().x), mm(t.GetPosition().y)) for t in b.GetTracks() if t.GetClass() == "PCB_VIA"]
bordas = [(mm(d.GetStart().x), mm(d.GetStart().y), mm(d.GetEnd().x), mm(d.GetEnd().y)) for d in b.GetDrawings()
          if d.GetLayer() == pcbnew.Edge_Cuts]
xs = [v for bd in bordas for v in (bd[0], bd[2])]
ys = [v for bd in bordas for v in (bd[1], bd[3])]
cx, cy = (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2
E = 2.3


def pagina(pdf, por_baixo):
    fig = plt.figure(figsize=(297 / 25.4, 210 / 25.4))
    ax = fig.add_axes([0, 0, 1, 1])
    ax.set_xlim(0, 297)
    ax.set_ylim(210, 0)
    ax.axis("off")
    s = -1 if por_baixo else 1

    def T(x, y):
        return 148.5 + s * (x - cx) * E, 104 + (y - cy) * E
    for top, x0, y0, x1, y1 in trilhas:
        (a, b_), (c, d) = T(x0, y0), T(x1, y1)
        ax.plot([a, c], [b_, d], color="#f3d0cb" if top else "#d6e2f2", lw=2.2, solid_capstyle="round", zorder=1)
    for x, y in vias:
        px, py = T(x, y)
        ax.add_patch(Circle((px, py), 0.95 * E, fc="#cfe9d4", ec="#8cc79a", lw=0.4, zorder=2))
    for x0, y0, x1, y1 in bordas:
        (a, b_), (c, d) = T(x0, y0), T(x1, y1)
        ax.plot([a, c], [b_, d], color="k", lw=0.8, zorder=2)
    caixas = {}
    for ref, num, net, x, y, quad in furos:
        px, py = T(x, y)
        if ref == "H":
            ax.add_patch(Circle((px, py), 1.2 * E, fill=False, ec="k", lw=0.6))
            continue
        livre = ref in FORA
        cor = "#eeeeee" if livre else ("#333333" if net == "GND" else "#d62728" if net == "+3V3" else "#f2c14e")
        if quad:
            ax.add_patch(Rectangle((px - 0.95 * E, py - 0.95 * E), 1.9 * E, 1.9 * E, fc=cor, ec="#7a5d10", lw=0.5,
                                   zorder=4))
        else:
            ax.add_patch(Circle((px, py), 0.95 * E, fc=cor, ec="#7a5d10", lw=0.5, zorder=4))
        ax.add_patch(Circle((px, py), 0.4 * E, fc="white", lw=0, zorder=5))
        caixas.setdefault(ref, []).append((px, py))
        if livre:
            continue
        chave = ("U1a" if int(num) <= 15 else "U1b") if ref == "U1" else ref
        dx, dy = DIR.get(chave, (0, 1))
        dx *= s
        txt = rotulo(ref, num, net)
        if dy:
            ax.text(px, py + dy * 1.4 * E, txt, fontsize=5.6, rotation=90, ha="center",
                    va="top" if dy > 0 else "bottom", zorder=6)
        else:
            ax.text(px + dx * 1.4 * E, py, txt, fontsize=5.6, va="center", ha="left" if dx > 0 else "right",
                    zorder=6)
    for ref, pts in caixas.items():
        if ref in FORA:
            continue
        x0 = min(p[0] for p in pts) - 1.5 * E
        x1 = max(p[0] for p in pts) + 1.5 * E
        y0 = min(p[1] for p in pts) - 1.5 * E
        y1 = max(p[1] for p in pts) + 1.5 * E
        ax.add_patch(Rectangle((x0, y0), x1 - x0, y1 - y0, fill=False, ec="#6a3d9a", lw=0.8, ls="--", zorder=3))
    # nomes dos módulos (posição escolhida à mão, em coordenadas do KiCad)
    nomes = {"U1": (78, 103.5), "U2": (66, 60.5), "J1": (82.3, 87.9), "J2": (122, 109.6), "J3": (121.8, 105.0),
             "U3": (123.8, 84.5), "U4": (80.5, 66.0), "J4": (126.5, 98.5), "JP1": (77.6, 68.4), "JP2": (89.6, 66.0),
             "C1": (92.6, 73.0), "R1": (134.6, 103.5), "R2": (127.0, 108.0), "R6": (114.6, 95.0), "R7": (109.5, 95.0)}
    for ref, (x, y) in nomes.items():
        px, py = T(x, y)
        ax.text(px, py, TITULO_MOD[ref], fontsize=6.8, weight="bold", color="#6a3d9a", ha="center", va="center",
                zorder=7, bbox=dict(fc="white", ec="none", alpha=0.85, pad=0.5))
    vista = "por BAIXO (lado das soldas): use para testar com o multímetro" if por_baixo else \
        "por CIMA (lado das peças): use para montar e ligar os cabos"
    ax.text(10, 10, f"SoundWatch · mapa dos furos · vista {vista}", fontsize=11.5, weight="bold")
    ax.text(10, 15.5, "Vermelho = 3V3 · preto = GND (todos os vermelhos bipam entre si, todos os pretos também, e "
            "vermelho NUNCA bipa com preto) · quadrado = pino 1 · \"(livre)\" = sem ligação · Q1, R3, R4 (cinza): "
            "não usar", fontsize=7)
    ax.text(10, 196, "No ESP32: nome do pino · o que liga nele. Nos conectores: o fio que vai em cada furo. "
            "J2 e J3: o GND é o fio comum (a outra perna de todos os botões e o pino do meio do giratório).", fontsize=7)
    ax.text(10, 201, "U3: fios do TP4056 (OUT+, OUT−, B−, B+) · U4: fios do TPS63020 (VIN, GND, VOUT) · "
            "J4: bateria · JP1: fechar com fio · JP2: aberto até a Parte 6. Confira com a lista 5-conferir-ligacoes.",
            fontsize=7)
    pdf.savefig(fig)
    fig.savefig(os.path.join(AQUI, "impressao", "6-mapa-dos-furos-" + ("baixo" if por_baixo else "cima") + ".png"),
                dpi=160)
    plt.close(fig)


with PdfPages(os.path.join(AQUI, "impressao", "6-mapa-dos-furos.pdf")) as pdf:
    pagina(pdf, True)
    pagina(pdf, False)
print("ok")
