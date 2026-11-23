# Desenha o diagrama em blocos e os esquemáticos da pulseira SoundWatch.
# Uso: python3 desenhos.py <pasta de saída>
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Circle, FancyArrowPatch, FancyBboxPatch, Polygon, Rectangle

OUT = sys.argv[1] if len(sys.argv) > 1 else "."
plt.rcParams["font.family"] = "DejaVu Sans"

INK = "#1f2328"
MUTED = "#5b6470"
LW = 1.4


# ------------------------------------------------------------------ primitivas
class Sch:
    def __init__(self, ax):
        self.ax = ax

    def wire(self, *pts, color=INK, lw=LW, ls="-"):
        xs, ys = zip(*pts)
        self.ax.plot(xs, ys, color=color, lw=lw, ls=ls, solid_capstyle="round", zorder=2)

    def dot(self, x, y):
        self.ax.add_patch(Circle((x, y), 0.09, color=INK, zorder=4))

    def text(self, x, y, s, size=9, ha="center", va="center", color=INK, weight="normal", **kw):
        self.ax.text(x, y, s, fontsize=size, ha=ha, va=va, color=color, weight=weight, zorder=5, clip_on=True, **kw)

    def box(self, x0, y0, x1, y1, title, size=10, fill="#f6f8fa"):
        self.ax.add_patch(Rectangle((x0, y0), x1 - x0, y1 - y0, fc=fill, ec=INK, lw=LW, zorder=1))
        self.text((x0 + x1) / 2, (y0 + y1) / 2, title, size=size, weight="bold")

    def pin(self, x, y, side, name, stub=0.7, size=8.5):
        """Pino de um bloco: x,y na borda; side = 'L','R','T','B'. Devolve a ponta."""
        dx, dy = {"L": (-stub, 0), "R": (stub, 0), "T": (0, stub), "B": (0, -stub)}[side]
        self.wire((x, y), (x + dx, y + dy))
        if side == "L":
            self.text(x + 0.12, y, name, size=size, ha="left")
        elif side == "R":
            self.text(x - 0.12, y, name, size=size, ha="right")
        elif side == "T":
            self.text(x, y - 0.25, name, size=size, va="top")
        else:
            self.text(x, y + 0.25, name, size=size, va="bottom")
        return (x + dx, y + dy)

    def gnd(self, x, y):
        self.wire((x, y), (x, y - 0.3))
        for i, w in enumerate((0.36, 0.24, 0.12)):
            self.wire((x - w, y - 0.3 - i * 0.12), (x + w, y - 0.3 - i * 0.12))

    def vcc(self, x, y, label="+3V3"):
        self.wire((x, y), (x, y + 0.35))
        self.wire((x - 0.3, y + 0.35), (x + 0.3, y + 0.35))
        self.text(x, y + 0.55, label, size=8.5, va="bottom")

    def tag(self, x, y, label, direction="R", size=8.5):
        """Rótulo de rede (bandeira). x,y = ponta onde o fio chega."""
        w = 0.235 * len(label) + 0.6
        h = 0.34
        if direction == "R":
            pts = [(x, y), (x + 0.25, y + h), (x + w, y + h), (x + w, y - h), (x + 0.25, y - h)]
            tx = x + 0.25 + (w - 0.25) / 2
        else:
            pts = [(x, y), (x - 0.25, y + h), (x - w, y + h), (x - w, y - h), (x - 0.25, y - h)]
            tx = x - 0.25 - (w - 0.25) / 2
        self.ax.add_patch(Polygon(pts, closed=True, fc="#fff8e1", ec=INK, lw=1.1, zorder=3))
        self.text(tx, y, label, size=size)

    def button(self, x0, x1, y, label=None):
        """Botão de pressão horizontal entre x0 e x1 (x0 < x1)."""
        r = 0.09
        a, b = x0 + 0.35, x1 - 0.35
        self.wire((x0, y), (a - r, y))
        self.wire((b + r, y), (x1, y))
        self.ax.add_patch(Circle((a, y), r, fc="white", ec=INK, lw=LW, zorder=3))
        self.ax.add_patch(Circle((b, y), r, fc="white", ec=INK, lw=LW, zorder=3))
        self.wire((a - 0.05, y + 0.28), (b + 0.05, y + 0.28))
        self.wire(((a + b) / 2, y + 0.28), ((a + b) / 2, y + 0.5))
        if label:
            self.text((x0 + x1) / 2, y + 0.62, label, size=8, va="bottom")

    def resistor(self, p0, p1, label=None, side=1):
        """Resistor (zigue-zague) entre p0 e p1, na horizontal ou na vertical."""
        (x0, y0), (x1, y1) = p0, p1
        horiz = abs(y1 - y0) < 1e-6
        L = abs(x1 - x0) if horiz else abs(y1 - y0)
        body = min(1.0, L * 0.6)
        lead = (L - body) / 2
        n = 6
        pts = []
        for i in range(n + 1):
            t = lead + body * i / n
            off = 0 if i in (0, n) else (0.18 if i % 2 else -0.18)
            pts.append((t, off))
        s = 1 if (x1 - x0 if horiz else y1 - y0) > 0 else -1
        if horiz:
            path = [(x0, y0)] + [(x0 + s * t, y0 + o) for t, o in pts] + [(x1, y1)]
        else:
            path = [(x0, y0)] + [(x0 + o, y0 + s * t) for t, o in pts] + [(x1, y1)]
        self.wire(*path)
        if label:
            mx, my = (x0 + x1) / 2, (y0 + y1) / 2
            if horiz:
                self.text(mx, my + 0.32 * side, label, size=8, va="bottom" if side > 0 else "top")
            else:
                self.text(mx + 0.32 * side, my, label, size=8, ha="left" if side > 0 else "right")

    def cap_polar(self, x, ytop, ybot, label=None):
        mid = (ytop + ybot) / 2
        self.wire((x, ytop), (x, mid + 0.1))
        self.wire((x - 0.35, mid + 0.1), (x + 0.35, mid + 0.1), lw=2)
        self.ax.plot([x - 0.35, x, x + 0.35], [mid - 0.2, mid - 0.1, mid - 0.2], color=INK, lw=2, zorder=2)
        self.wire((x, mid - 0.1), (x, ybot))
        self.text(x - 0.25, mid + 0.35, "+", size=8)
        if label:
            self.text(x + 0.5, mid, label, size=8, ha="left")

    def battery(self, x, ytop, ybot, label=None):
        mid = (ytop + ybot) / 2
        self.wire((x, ytop), (x, mid + 0.15))
        self.wire((x - 0.4, mid + 0.15), (x + 0.4, mid + 0.15), lw=1.6)
        self.wire((x - 0.22, mid - 0.05), (x + 0.22, mid - 0.05), lw=3)
        self.wire((x - 0.4, mid - 0.25), (x + 0.4, mid - 0.25), lw=1.6)
        self.wire((x - 0.22, mid - 0.45), (x + 0.22, mid - 0.45), lw=3)
        self.wire((x, mid - 0.45), (x, ybot))
        self.text(x + 0.3, mid + 0.4, "+", size=9)
        if label:
            self.text(x - 0.6, mid - 0.15, label, size=8, ha="right")

    def diode_v(self, x, ytop, ybot, label=None):
        """Diodo vertical com o catodo em cima."""
        mid = (ytop + ybot) / 2
        self.wire((x, ytop), (x, mid + 0.22))
        self.wire((x, mid - 0.22), (x, ybot))
        self.ax.add_patch(Polygon([(x - 0.25, mid - 0.22), (x + 0.25, mid - 0.22), (x, mid + 0.2)], closed=True, fc=INK, ec=INK, zorder=3))
        self.wire((x - 0.25, mid + 0.22), (x + 0.25, mid + 0.22), lw=1.8)
        if label:
            self.text(x - 0.4, mid, label, size=8, ha="right")

    def motor(self, x, ytop, ybot, label=None):
        mid = (ytop + ybot) / 2
        self.wire((x, ytop), (x, mid + 0.4))
        self.wire((x, mid - 0.4), (x, ybot))
        self.ax.add_patch(Circle((x, mid), 0.4, fc="white", ec=INK, lw=LW, zorder=3))
        self.text(x, mid, "M", size=9, weight="bold")
        if label:
            self.text(x + 0.6, mid, label, size=8, ha="left")

    def bjt(self, x, y, kind, label=None):
        """Transistor com a base à esquerda em (x-0.6, y). Devolve (base, coletor/emissor de cima, de baixo)."""
        self.ax.add_patch(Circle((x, y), 0.55, fc="white", ec=INK, lw=LW, zorder=2))
        self.wire((x - 0.6, y), (x - 0.2, y))
        self.wire((x - 0.2, y - 0.3), (x - 0.2, y + 0.3), lw=2.2)
        self.wire((x - 0.2, y + 0.13), (x + 0.25, y + 0.42), (x + 0.25, y + 0.8))
        self.wire((x - 0.2, y - 0.13), (x + 0.25, y - 0.42), (x + 0.25, y - 0.8))
        if kind == "npn":  # seta no emissor (embaixo), saindo
            self.ax.add_patch(FancyArrowPatch((x - 0.05, y - 0.23), (x + 0.2, y - 0.39), arrowstyle="-|>", mutation_scale=9, color=INK, zorder=4))
        else:  # pnp: seta no emissor (em cima), entrando
            self.ax.add_patch(FancyArrowPatch((x + 0.2, y + 0.39), (x - 0.05, y + 0.23), arrowstyle="-|>", mutation_scale=9, color=INK, zorder=4))
        if label:
            self.text(x + 0.75, y, label, size=8, ha="left")
        return (x - 0.6, y), (x + 0.25, y + 0.8), (x + 0.25, y - 0.8)


def new_fig(w, h, xlim, ylim):
    fig, ax = plt.subplots(figsize=(w, h))
    ax.set_xlim(*xlim)
    ax.set_ylim(*ylim)
    ax.set_aspect("equal")
    ax.axis("off")
    return fig, ax, Sch(ax)


# ------------------------------------------------------------------ esquemático principal
def esquematico():
    fig, ax, s = new_fig(11.5, 8.4, (-0.5, 32.5), (0, 23.6))

    # ESP32
    ex0, ex1, ey0, ey1 = 10.5, 18.5, 2.5, 21.5
    s.box(ex0, ey0, ex1, ey1, "", size=10)
    s.text((ex0 + ex1) / 2, 15.3, "ESP32 DevKit", size=11, weight="bold")
    s.text((ex0 + ex1) / 2, 4.9, "ESP32-WROOM-32\n2 núcleos · 240 MHz\nBluetooth Clássico · Wi-Fi", size=8.5, color=MUTED)

    # topo: alimentação
    p3 = s.pin(12.5, ey1, "T", "3V3")
    p5 = s.pin(16.5, ey1, "T", "VIN")
    s.vcc(*p3)
    s.wire(p5, (16.5, 22.6))
    ax.add_patch(Rectangle((15.2, 22.6), 2.6, 0.75, fc="#eef6ee", ec=INK, lw=LW))
    s.text(16.5, 22.97, "USB-C 5 V", size=8.5, weight="bold")
    s.text(12.0, 22.15, "regulador\nda placa", size=7, color=MUTED, ha="right")
    pg = s.pin(14.5, ey0, "B", "GND")
    s.gnd(*pg)

    # direita: cartão e tela
    right = {"GPIO18": 20, "GPIO19": 19.2, "GPIO23": 18.4, "GPIO5": 17.6, "GPIO39": 16.8,
             "GPIO14": 13.8, "GPIO13": 13.0, "GPIO15": 12.2, "GPIO27": 11.4, "GPIO26": 10.6,
             "GPIO25": 7.4, "GPIO35": 6.4, "GPIO12": 5.4}
    ends = {k: s.pin(ex1, y, "R", k) for k, y in right.items()}

    mx0, mx1 = 23, 28.5
    # cartão
    s.box(mx0, 16.3, mx1, 20.5, "Breakout\nmicroSD 3V", size=9)
    for g, n in [("GPIO18", "CLK"), ("GPIO19", "DO"), ("GPIO23", "DI"), ("GPIO5", "CS"), ("GPIO39", "DET")]:
        y = right[g]
        s.wire(ends[g], (mx0 - 0.7, y))
        s.pin(mx0, y, "L", n)
    v = s.pin(mx1, 19.6, "R", "3V")
    s.wire(v, (mx1 + 1.2, 19.6))
    s.vcc(mx1 + 1.2, 19.6)
    g = s.pin(mx1, 17.2, "R", "GND")
    s.wire(g, (mx1 + 1.2, 17.2))
    s.gnd(mx1 + 1.2, 17.2)
    s.text(20.7, 20.55, "SPI (VSPI) · 20 MHz", size=7.5, color=MUTED)

    # tela
    s.box(mx0, 10.1, mx1, 14.3, "Tela redonda\n1,28\" GC9A01\n240×240", size=9)
    for g_, n in [("GPIO14", "SCL"), ("GPIO13", "SDA"), ("GPIO15", "CS"), ("GPIO27", "DC"), ("GPIO26", "RST")]:
        y = right[g_]
        s.wire(ends[g_], (mx0 - 0.7, y))
        s.pin(mx0, y, "L", n)
    v = s.pin(mx1, 13.4, "R", "VCC")
    s.wire(v, (mx1 + 1.2, 13.4))
    s.vcc(mx1 + 1.2, 13.4)
    g = s.pin(mx1, 11.0, "R", "GND")
    s.wire(g, (mx1 + 1.2, 11.0))
    s.gnd(mx1 + 1.2, 11.0)
    s.text(20.7, 14.35, "SPI (HSPI) · 20 MHz", size=7.5, color=MUTED)

    # sinais da Parte 6 e opcionais
    for g_, lab in [("GPIO25", "TFT_EN · Parte 6"), ("GPIO35", "VBAT_SENSE · Parte 6"), ("GPIO12", "VIB · opcional")]:
        y = right[g_]
        s.wire(ends[g_], (20.6, y))
        s.tag(20.6, y, lab)
    s.text(20.6, 8.35, "ligações na página seguinte", size=7.5, color=MUTED, ha="left")

    # esquerda: encoder e botões
    left = [("GPIO32", 19.6, "Encoder A"), ("GPIO33", 18.2, "Encoder B"), ("GPIO4", 16.8, "Clique do encoder"),
            ("GPIO21", 13.6, "Direita · próxima"), ("GPIO22", 12.2, "Esquerda · anterior"),
            ("GPIO16", 10.8, "Cima · confirmar"), ("GPIO17", 9.4, "Baixo · voltar e volume")]
    busx = 3.2
    for g_, y, lab in left:
        e = s.pin(ex0, y, "L", g_)
        s.wire(e, (8.4, y))
        s.button(5.6, 8.4, y, lab)
        s.wire((5.6, y), (busx, y))
        s.dot(busx, y)
    s.wire((busx, 19.6), (busx, 8.2))
    s.gnd(busx, 8.2)
    ax.add_patch(FancyBboxPatch((4.6, 16.2), 5.0, 4.6, boxstyle="round,pad=0.1", fc="none", ec=MUTED, lw=1, ls="--"))
    s.text(4.7, 21.15, "Encoder EC11 (comum no GND)", size=8, color=MUTED, ha="left")
    ax.add_patch(FancyBboxPatch((4.6, 8.8), 5.0, 6.0, boxstyle="round,pad=0.1", fc="none", ec=MUTED, lw=1, ls="--"))
    s.text(4.7, 15.15, "4 botões em cruz", size=8, color=MUTED, ha="left")
    s.text(0.2, 6.6, "Todas as entradas usam o pull-up\ninterno do ESP32: botão solto = 1,\napertado = 0 (ligado ao GND).",
           size=8, color=MUTED, ha="left", va="top")

    # fone (sem fio)
    s.text(5.8, 3.6, "Fone Bluetooth (A2DP)", size=9, weight="bold")
    s.text(5.8, 3.0, "ligação sem fio, pelo rádio do ESP32", size=7.5, color=MUTED)
    ax.annotate("", xy=(8.6, 3.3), xytext=(ex0, 3.3), arrowprops=dict(arrowstyle="-|>", ls="--", color=INK, lw=1.2))

    fig.savefig(f"{OUT}/esquematico.png", dpi=220, bbox_inches="tight", pad_inches=0.05)
    plt.close(fig)


# ------------------------------------------------------------------ energia, tela e vibração
def energia(name="energia", xlim=(-1.3, 37.5), w=11.5):
    fig, ax, s = new_fig(w, 4.8, xlim, (0, 15.0))

    # --- A: bateria, carregador e regulador
    s.text(0, 14.6, "A · Alimentação por bateria", size=10, weight="bold", ha="left")
    bx = 1.5
    s.battery(bx, 10.6, 7.4, "2 × 18650\nem paralelo\n3,7 V")
    s.gnd(bx, 7.4)
    s.wire((bx, 10.6), (bx, 11.2), (4.3, 11.2))
    s.dot(bx, 11.2)
    s.box(5, 7.8, 9, 12.6, "TP4056\ncom proteção", size=9)
    s.pin(5, 11.2, "L", "B+")
    e = s.pin(5, 8.6, "L", "B−")
    s.gnd(*e)
    s.pin(7, 12.6, "T", "USB-C (carga)")
    o = s.pin(9, 11.2, "R", "OUT+")
    e = s.pin(9, 8.6, "R", "OUT−")
    s.gnd(*e)
    s.wire(o, (10.8, 11.2))
    s.box(11.5, 7.8, 15.5, 12.0, "TPS63020\nbuck-boost\n3,3 V", size=9)
    s.pin(11.5, 11.2, "L", "VIN")
    e = s.pin(13.5, 7.8, "B", "GND")
    s.gnd(*e)
    o = s.pin(15.5, 11.2, "R", "VOUT")
    s.wire(o, (17.3, 11.2))
    s.dot(17.3, 11.2)
    s.cap_polar(17.3, 11.2, 8.8, "220 µF\n10 V")
    s.gnd(17.3, 8.8)
    s.wire((17.3, 11.2), (19.0, 11.2))
    s.tag(19.0, 11.2, "+3V3")

    # divisor da bateria
    s.wire((bx, 11.2), (bx, 12.2), (2.2, 12.2))
    s.tag(2.2, 12.2, "VBAT")
    s.text(0, 5.9, "Divisor de tensão da bateria", size=8.5, weight="bold", ha="left")
    s.tag(1.0, 4.6, "VBAT", direction="L")
    s.wire((1.0, 4.6), (2.0, 4.6))
    s.resistor((2.0, 4.6), (4.4, 4.6), "100 kΩ")
    s.dot(4.4, 4.6)
    s.resistor((4.4, 4.6), (4.4, 2.2), "100 kΩ", side=1)
    s.gnd(4.4, 2.2)
    s.wire((4.4, 4.6), (6.4, 4.6))
    s.tag(6.4, 4.6, "GPIO35 (ADC)")
    s.text(0, 1.0, "metade da tensão da bateria (até 2,1 V)", size=7.5, color=MUTED, ha="left")

    # --- B: chave da tela (PNP no lado alto)
    s.text(24.2, 14.6, "B · Chave da tela", size=10, weight="bold", ha="left")
    qx, qy = 28.6, 8.6
    base, top, bot = s.bjt(qx, qy, "pnp", "BC327")
    s.wire(top, (top[0], 11.2))
    s.vcc(top[0], 11.2)
    s.wire((top[0], 10.6), (26.6, 10.6))
    s.dot(top[0], 10.6)
    s.resistor((26.6, 10.6), (26.6, qy), "10 kΩ", side=-1)
    s.wire(base, (26.6, qy))
    s.dot(26.6, qy)
    s.resistor((26.6, qy), (24.6, qy), "1 kΩ", side=-1)
    s.tag(24.6, qy, "GPIO25", direction="L")
    s.wire(bot, (bot[0], 6.6))
    s.tag(bot[0], 6.6, "VCC da tela")
    s.text(24.2, 5.2, "GPIO25 em 0: tela ligada\nGPIO25 em 1: tela desligada", size=7.5, color=MUTED, ha="left", va="top")

    # --- C: vibração (opcional)
    s.text(31.4, 14.6, "C · Vibração (opcional)", size=10, weight="bold", ha="left")
    mx = 34.2
    s.vcc(mx, 11.4)
    s.wire((mx, 11.4), (mx, 11.0))
    s.dot(mx, 11.0)
    s.motor(mx, 11.0, 8.8)
    s.wire((mx, 11.0), (32.9, 11.0))
    s.diode_v(32.9, 11.0, 8.8, "1N4148")
    s.wire((32.9, 8.8), (mx, 8.8))
    s.dot(mx, 8.8)
    base, top, bot = s.bjt(mx - 0.25, 7.6, "npn", "BC337")
    s.wire((mx, 8.8), top)
    s.gnd(*bot)
    s.resistor(base, (31.8, 7.6), "1 kΩ", side=1)
    s.wire((31.8, 7.6), (31.6, 7.6))
    s.tag(31.6, 7.6, "GPIO12", direction="L")

    fig.savefig(f"{OUT}/{name}.png", dpi=220, bbox_inches="tight", pad_inches=0.05)
    plt.close(fig)


# ------------------------------------------------------------------ diagrama em blocos
def blocos():
    fig, ax = plt.subplots(figsize=(11.5, 6.6))
    ax.set_xlim(0, 23)
    ax.set_ylim(0, 13.2)
    ax.axis("off")

    C = {"proc": ("#fff4d6", "#c58a00"), "in": ("#e7f0fb", "#3a6fb0"), "out": ("#e8f5ea", "#3c8a4a"),
         "mem": ("#f1ebfa", "#7a55b5"), "pwr": ("#fdeceb", "#b5473f"), "ext": ("#f3f4f6", "#6b7280")}

    def block(x, y, w, h, title, sub, kind, dashed=False):
        fc, ec = C[kind]
        ax.add_patch(FancyBboxPatch((x, y), w, h, boxstyle="round,pad=0.02,rounding_size=0.25", fc=fc, ec=ec,
                                    lw=1.8, ls="--" if dashed else "-"))
        ax.text(x + w / 2, y + h - 0.42, title, ha="center", va="top", fontsize=10.5, weight="bold", color=INK)
        ax.text(x + w / 2, y + h - 1.0, sub, ha="center", va="top", fontsize=8.2, color=MUTED, linespacing=1.35)
        return (x, y, w, h)

    def arrow(p0, p1, label=None, dashed=False, both=False, lpos=0.5, loff=(0, 0.28)):
        ax.add_patch(FancyArrowPatch(p0, p1, arrowstyle="<|-|>" if both else "-|>", mutation_scale=13,
                                     lw=1.5, color=INK, ls="--" if dashed else "-", shrinkA=2, shrinkB=2))
        if label:
            mx = p0[0] + (p1[0] - p0[0]) * lpos + loff[0]
            my = p0[1] + (p1[1] - p0[1]) * lpos + loff[1]
            ax.text(mx, my, label, ha="center", va="bottom", fontsize=7.8, color=INK,
                    bbox=dict(boxstyle="round,pad=0.15", fc="white", ec="none"))

    # processador
    block(8.3, 4.4, 6.4, 4.6, "ESP32-WROOM-32",
          "Núcleo 0: Bluetooth\nNúcleo 1: decodificação do MP3\nFlash 4 MB: firmware e configurações\n(NVS: volume, último fone, posição)\nRádio 2,4 GHz: BT Clássico, BLE, Wi-Fi", "proc")

    # entradas
    block(0.4, 8.2, 5.4, 2.6, "4 botões em cruz", "direita, esquerda, cima, baixo\nGPIO 21, 22, 16, 17", "in")
    block(0.4, 4.9, 5.4, 2.6, "Encoder EC11", "girar (A/B) + clique\nGPIO 32, 33, 4 · contador PCNT", "in")

    # memória
    block(0.4, 1.0, 5.4, 3.0, "Cartão microSD", "músicas MP3 em pastas\n(cada pasta = playlist)\nFAT32 · SPI (VSPI)", "mem")

    # saídas
    block(17.2, 8.2, 5.4, 2.6, "Tela redonda 1,28\"", "GC9A01 · 240×240\nSPI (HSPI) · 20 MHz", "out")
    block(17.2, 4.9, 5.4, 2.6, "Fone Bluetooth", "A2DP · áudio SBC\n44,1 kHz estéreo", "out")
    block(17.2, 1.0, 5.4, 3.0, "Motor de vibração", "opcional · GPIO 12\npor transistor NPN", "out", dashed=True)

    # energia
    block(8.3, 10.3, 6.4, 2.6, "Energia (hoje)", "USB-C do computador, 5 V\nregulador da placa → 3,3 V", "pwr")
    block(8.3, 0.4, 6.4, 3.0, "Energia (Parte 6)", "2 × 18650 → TP4056 → TPS63020\n3,3 V · tensão da bateria no GPIO 35\nliga/desliga da tela no GPIO 25", "pwr", dashed=True)

    # setas
    arrow((5.8, 9.5), (8.3, 7.9), "GPIO")
    arrow((5.8, 6.2), (8.3, 6.2), "GPIO")
    arrow((5.8, 2.5), (8.3, 5.0), "SPI", both=True, lpos=0.4)
    arrow((14.7, 7.9), (17.2, 9.5), "SPI")
    arrow((14.7, 6.2), (17.2, 6.2), "Bluetooth", dashed=True)
    arrow((14.7, 5.0), (17.2, 2.5), "GPIO", dashed=True, lpos=0.6)
    arrow((11.5, 10.3), (11.5, 9.0), "3,3 V", loff=(0.6, -0.1))
    arrow((11.5, 3.4), (11.5, 4.4), dashed=True)

    # legenda
    lx = 15.3
    ax.text(lx, 12.65, "Legenda", fontsize=8.5, weight="bold", color=INK)
    for i, (k, t) in enumerate([("proc", "processamento"), ("in", "entrada"), ("mem", "armazenamento"),
                                ("out", "saída"), ("pwr", "energia")]):
        fc, ec = C[k]
        y = 12.0 - i * 0.48
        ax.add_patch(Rectangle((lx, y), 0.42, 0.3, fc=fc, ec=ec, lw=1.4))
        ax.text(lx + 0.6, y + 0.15, t, fontsize=8, va="center", color=INK)
    ax.plot([lx + 3.3, lx + 3.9], [12.15, 12.15], color=INK, lw=1.4, ls="--")
    ax.text(lx + 4.05, 12.15, "planejado / sem fio", fontsize=8, va="center", color=INK)

    fig.savefig(f"{OUT}/blocos.png", dpi=220, bbox_inches="tight", pad_inches=0.05)
    plt.close(fig)


if __name__ == "__main__":
    blocos()
    esquematico()
    energia()
    energia("energia_a", (-2.8, 21.2), 8.0)
    energia("energia_bc", (22.2, 38.8), 5.6)
