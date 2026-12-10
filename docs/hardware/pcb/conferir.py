#!/usr/bin/env python3
"""Gera impressao/5-conferir-ligacoes.pdf: cada ligação da placa, com o nome de cada furo, para
conferir uma placa desenhada à mão (antes de corroer e, depois, com o multímetro).
Sem Q1, R3 e R4 (decisão de 09/12/2026: a tela fica sempre no 3V3)."""
import os
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import pcbnew

AQUI = os.path.dirname(os.path.abspath(__file__))
b = pcbnew.LoadBoard(os.path.join(AQUI, "soundwatch.kicad_pcb"))
EN = ["EN", "VP (36)", "VN (39)", "D34", "D35", "D32", "D33", "D25", "D26", "D27", "D14", "D12", "D13", "GND (fileira EN)", "VIN"]
D23 = ["D23", "D22", "TX0", "RX0", "D21", "D19", "D18", "D5", "TX2 (17)", "RX2 (16)", "D4", "D2", "D15", "GND (fileira D23)", "3V3"]
SD = ["3V", "GND", "CLK", "DO", "DI", "CS", "DAT1", "DAT2", "DET"]
NOMES = {"U3": ["OUT+", "OUT-", "B-", "B+"], "U4": ["VIN", "GND", "VOUT"], "J4": ["B+", "B-"]}
FORA = {"Q1", "R3", "R4"}


def nome(ref, num, net):
    n = int(num)
    if ref == "U1":
        return f"ESP32 {EN[n - 1]}" if n <= 15 else f"ESP32 {D23[n - 16]}"
    if ref == "U2":
        return f"microSD {SD[n - 1]}"
    if ref in NOMES:
        return f"{ref} {NOMES[ref][n - 1]}"
    if ref == "C1":
        return "C1 " + ("+ (perna longa)" if n == 1 else "− (faixa)")
    if ref.startswith("J"):
        return f"{ref} {net.replace('BTN_', '').replace('LCD_', '')}"
    return ref


redes = {}
for fp in b.GetFootprints():
    if fp.GetReference() in FORA:
        continue
    for pd in fp.Pads():
        if pd.GetNetname():
            redes.setdefault(pd.GetNetname(), []).append(nome(fp.GetReference(), pd.GetNumber(), pd.GetNetname()))
linhas = []
for n in sorted(redes, key=lambda n: (n not in ("GND", "+3V3"), n)):
    furos = sorted(set(redes[n]))
    if n == "LCD_VCC":
        furos = sorted(set(furos) | {"(JP1 fechado: liga no 3V3)"})
    if len(furos) < 2:
        continue
    linhas.append((n, furos))

fig = plt.figure(figsize=(210 / 25.4, 297 / 25.4))
ax = fig.add_axes([0, 0, 1, 1])
ax.set_xlim(0, 210)
ax.set_ylim(297, 0)
ax.axis("off")
ax.text(12, 14, "SoundWatch · conferir as ligações da placa principal", fontsize=13, weight="bold")
ax.text(12, 20, "Cada linha é um fio só: todos os furos da linha têm que estar ligados entre si, e NÃO podem "
        "encostar em nenhuma outra linha.", fontsize=7.5)
ax.text(12, 24.5, "Ticar 1: no desenho, antes de corroer. Ticar 2: com o multímetro (bip), depois de corroer. "
        "Sem Q1, R3 e R4. Posições: folha 4-guia.", fontsize=7.5)
y = 33
for n, furos in linhas:
    txt = " · ".join(furos)
    partes, atual = [], ""
    for f in furos:
        cand = (atual + " · " + f) if atual else f
        if len(cand) > 92:
            partes.append(atual)
            atual = f
        else:
            atual = cand
    partes.append(atual)
    ax.text(12, y, "☐  ☐", fontsize=9, va="top")
    ax.text(27, y, n, fontsize=8, weight="bold", va="top")
    for k, p in enumerate(partes):
        ax.text(57, y + k * 3.6, p, fontsize=7.2, va="top")
    y += max(1, len(partes)) * 3.6 + 2.6
    ax.plot([12, 198], [y - 1.3, y - 1.3], color="#dddddd", lw=0.4)
ax.text(12, y + 4, "Furos SEM ligação nenhuma: ESP32 EN, VIN, TX0, RX0, D2, D12, D25; microSD DAT1 e DAT2.",
        fontsize=7.5, weight="bold")
ax.text(12, y + 8.5, "Atenção: J1 VCC fica em cima do D12 e J1 CS em cima do VIN: esses dois pares NÃO se ligam. "
        "Os outros 5 furos do J1 ligam no furo do ESP32 logo embaixo.", fontsize=7.5)
fig.savefig(os.path.join(AQUI, "impressao", "5-conferir-ligacoes.pdf"))
fig.savefig(os.path.join(AQUI, "impressao", "5-conferir-ligacoes.png"), dpi=130)
print(len(linhas), "ligações")
