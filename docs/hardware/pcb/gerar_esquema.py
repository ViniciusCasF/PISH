#!/usr/bin/env python3
"""Gera o esquema da SoundWatch no formato do KiCad 7 (soundwatch.kicad_sch).

Os símbolos são próprios (ficam dentro do arquivo), então não depende das
bibliotecas do KiCad. Cada pino ligado recebe um fio curto e um rótulo com o
nome da rede: pinos com o mesmo rótulo estão ligados.

As ligações seguem a tabela de pinos de docs/hardware/README.md (seção 4.2).
Para mudar uma ligação, mude a tabela primeiro e depois este arquivo.

Uso: python3 gerar_esquema.py   (gera soundwatch.kicad_sch e soundwatch.kicad_pro)
"""
import json
import os
import uuid

AQUI = os.path.dirname(os.path.abspath(__file__))
G = 2.54
NS = uuid.UUID("6f1c2a3e-58b1-4f5e-9d7e-3c1a5e0b7a11")


def uid(*partes):
    return str(uuid.uuid5(NS, "/".join(str(p) for p in partes)))


ROOT = uid("root")


def q(t):
    return '"' + str(t).replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'


def fonte(tam=1.27, extra=""):
    return f"(effects (font (size {tam} {tam})){extra})"


# ------------------------------------------------------------------
# Símbolos: (nome, prefixo, largura, pinos[(número, nome, lado)])
# lado: L, R (pinos espaçados em 2,54 mm) ou T, B (em cima e embaixo)
# ------------------------------------------------------------------
SIMBOLOS = {}


def simbolo(nome, prefixo, largura, pinos, rotulo_dentro=True):
    lados = {s: [p for p in pinos if p[2] == s] for s in "LRTB"}
    n = max(len(lados["L"]), len(lados["R"]), 1)
    altura = max(n * G, 2 * G) if (lados["L"] or lados["R"]) else 2 * G
    meia_h = round((altura / 2) / G + 0.5) * G
    meia_w = largura / 2
    pos = {}
    for s, lst in lados.items():
        for i, (num, nm, _) in enumerate(lst):
            if s == "L":
                pos[num] = (-meia_w - G, meia_h - G - i * G, 0)
            elif s == "R":
                pos[num] = (meia_w + G, meia_h - G - i * G, 180)
            elif s == "T":
                x = (i - (len(lst) - 1) / 2) * 2 * G
                pos[num] = (x, meia_h + G, 270)
            else:
                x = (i - (len(lst) - 1) / 2) * 2 * G
                pos[num] = (x, -meia_h - G, 90)
    SIMBOLOS[nome] = dict(prefixo=prefixo, pinos=pinos, pos=pos, meia_w=meia_w, meia_h=meia_h,
                          rotulo_dentro=rotulo_dentro)


def lib_symbol(nome):
    s = SIMBOLOS[nome]
    curto = nome
    out = [f'(symbol {q("SoundWatch:" + nome)} (pin_names (offset 0.762)) (in_bom yes) (on_board yes)']
    out.append(f'(property "Reference" {q(s["prefixo"])} (at 0 {s["meia_h"] + 1.27} 0) {fonte()})')
    out.append(f'(property "Value" {q(nome)} (at 0 {-s["meia_h"] - 1.27} 0) {fonte()})')
    out.append(f'(property "Footprint" "" (at 0 0 0) {fonte(extra=" hide")})')
    out.append(f'(property "Datasheet" "" (at 0 0 0) {fonte(extra=" hide")})')
    out.append(f'(symbol {q(curto + "_0_1")} (rectangle (start {-s["meia_w"]} {s["meia_h"]}) (end {s["meia_w"]} {-s["meia_h"]}) '
               f'(stroke (width 0.254) (type default)) (fill (type background))))')
    out.append(f'(symbol {q(curto + "_1_1")}')
    for num, nm, _ in s["pinos"]:
        x, y, a = s["pos"][num]
        mostra = "" if s["rotulo_dentro"] else " hide"
        out.append(f'(pin passive line (at {x} {y} {a}) (length {G}) (name {q(nm)} {fonte(extra=mostra)}) (number {q(num)} {fonte()}))')
    out.append("))")
    return "\n".join(out)


# ESP32 DevKit V1 de 30 pinos (DOIT; micro-USB, CP2102), conferido na foto de 07/12/2026.
# Pino 1 = EN, na ponta da antena; 1 a 15 de um lado, 16 a 30 do outro.
simbolo("ESP32_DevKit_V1_30", "U", 22.86, [
    ("1", "EN", "L"), ("2", "VP_GPIO36", "L"), ("3", "VN_GPIO39", "L"), ("4", "D34", "L"),
    ("5", "D35", "L"), ("6", "D32", "L"), ("7", "D33", "L"), ("8", "D25", "L"),
    ("9", "D26", "L"), ("10", "D27", "L"), ("11", "D14", "L"), ("12", "D12", "L"),
    ("13", "D13", "L"), ("14", "GND", "L"), ("15", "VIN", "L"),
    ("16", "D23", "R"), ("17", "D22", "R"), ("18", "TX0", "R"), ("19", "RX0", "R"),
    ("20", "D21", "R"), ("21", "D19", "R"), ("22", "D18", "R"), ("23", "D5", "R"),
    ("24", "TX2_GPIO17", "R"), ("25", "RX2_GPIO16", "R"), ("26", "D4", "R"), ("27", "D2", "R"),
    ("28", "D15", "R"), ("29", "GND", "R"), ("30", "3V3", "R")])
simbolo("MicroSD_Breakout", "U", 15.24, [
    ("1", "3V", "L"), ("2", "GND", "L"), ("3", "CLK", "L"), ("4", "DO_DAT0", "L"), ("5", "DI_CMD", "L"),
    ("6", "CS_DAT3", "L"), ("7", "DAT1", "L"), ("8", "DAT2", "L"), ("9", "DET", "L")])
simbolo("TP4056_USB-C_Protecao", "U", 15.24, [
    ("1", "IN+", "L"), ("2", "IN-", "L"), ("3", "B+", "L"), ("4", "B-", "L"),
    ("5", "OUT+", "R"), ("6", "OUT-", "R")])
simbolo("TPS63020_Modulo_3V3", "U", 15.24, [
    ("1", "VIN", "L"), ("2", "EN", "L"), ("3", "GND", "L"), ("4", "VOUT", "R"), ("5", "GND", "R")])
simbolo("Conector_7", "J", 7.62, [(str(i), f"P{i}", "R") for i in range(1, 8)])
simbolo("Conector_4", "J", 7.62, [(str(i), f"P{i}", "R") for i in range(1, 5)])
simbolo("Conector_2", "J", 7.62, [("1", "P1", "R"), ("2", "P2", "R")])
simbolo("Resistor", "R", 2.54, [("1", "~", "T"), ("2", "~", "B")], rotulo_dentro=False)
simbolo("Capacitor_Eletrolitico", "C", 2.54, [("1", "+", "T"), ("2", "-", "B")])
simbolo("Jumper_2", "JP", 2.54, [("1", "1", "T"), ("2", "2", "B")], rotulo_dentro=False)
simbolo("PNP_BC327", "Q", 7.62, [("1", "B", "L"), ("2", "C", "B"), ("3", "E", "T")])
simbolo("NPN_BC337", "Q", 7.62, [("1", "B", "L"), ("2", "C", "T"), ("3", "E", "B")])
simbolo("Diodo_1N4148", "D", 2.54, [("1", "K", "T"), ("2", "A", "B")])
simbolo("Push_Button", "SW", 5.08, [("1", "1", "T"), ("2", "2", "B")], rotulo_dentro=False)
simbolo("Encoder_EC11_Clique", "ENC", 12.7, [
    ("A", "A", "L"), ("C", "C", "L"), ("B", "B", "L"), ("S1", "S1", "R"), ("S2", "S2", "R")])
simbolo("Tela_GC9A01_Modulo", "DS", 12.7, [
    ("1", "RST", "L"), ("2", "CS", "L"), ("3", "DC", "L"), ("4", "SDA", "L"),
    ("5", "SCL", "L"), ("6", "GND", "L"), ("7", "VCC", "L")])
simbolo("Bateria_2x18650_Paralelo", "BT", 7.62, [("1", "+", "T"), ("2", "-", "B")])

# ------------------------------------------------------------------
# Peças: (ref, símbolo, valor, x, y, {pino: rede ou None (não ligado)}, opções)
# ------------------------------------------------------------------
PECAS = []


def peca(ref, sim, valor, x, y, redes, na_placa=True, nao_montar=False, nota=""):
    PECAS.append(dict(ref=ref, sim=sim, valor=valor, x=x, y=y, redes=redes,
                      na_placa=na_placa, dnp=nao_montar, nota=nota))


NC = None

# --- Placa principal ---------------------------------------------------
peca("U1", "ESP32_DevKit_V1_30", "ESP32 DevKit V1 (30 pinos, micro-USB)", 152.4, 101.6, {
    "1": NC, "2": "BTN_VOL_DOWN", "3": "SD_DET", "4": "BTN_VOL_UP", "5": "BAT_SENSE",
    "6": "ENC_A", "7": "ENC_B", "8": "LCD_PWR", "9": "LCD_RST", "10": "LCD_DC", "11": "LCD_SCL",
    "12": "VIB", "13": "LCD_SDA", "14": "GND", "15": NC,
    "16": "SD_MOSI", "17": "BTN_LEFT", "18": NC, "19": NC, "20": "BTN_RIGHT", "21": "SD_MISO",
    "22": "SD_SCK", "23": "SD_CS", "24": "BTN_DOWN", "25": "BTN_UP", "26": "BTN_POWER", "27": NC,
    "28": "LCD_CS", "29": "GND", "30": "+3V3"})

peca("U2", "MicroSD_Breakout", "Breakout microSD 3V (Adafruit 4682)", 254.0, 50.8, {
    "1": "+3V3", "2": "GND", "3": "SD_SCK", "4": "SD_MISO", "5": "SD_MOSI", "6": "SD_CS",
    "7": NC, "8": NC, "9": "SD_DET"})

peca("J1", "Conector_7", "Tela (cabo de 7 vias)", 254.0, 96.52, {
    "1": "LCD_RST", "2": "LCD_CS", "3": "LCD_DC", "4": "LCD_SDA", "5": "LCD_SCL", "6": "GND", "7": "LCD_VCC"})
peca("J2", "Conector_7", "Anel: 4 botões + EC11 (cabo de 7 vias)", 254.0, 132.08, {
    "1": "BTN_RIGHT", "2": "BTN_LEFT", "3": "BTN_UP", "4": "BTN_DOWN", "5": "ENC_A", "6": "ENC_B", "7": "GND"})
peca("J3", "Conector_4", "Botões laterais (cabo de 4 vias)", 254.0, 165.1, {
    "1": "BTN_POWER", "2": "BTN_VOL_UP", "3": "BTN_VOL_DOWN", "4": "GND"})
peca("R6", "Resistor", "10k", 220.98, 152.4, {"1": "+3V3", "2": "BTN_VOL_UP"})
peca("R7", "Resistor", "10k", 233.68, 152.4, {"1": "+3V3", "2": "BTN_VOL_DOWN"})

# tela: liga direto (JP1) nas Partes 0 a 5; na Parte 6, pelo transistor Q1 (GPIO 25)
peca("JP1", "Jumper_2", "Tela direto (fechado)", 314.96, 83.82, {"1": "+3V3", "2": "LCD_VCC"})
peca("Q1", "PNP_BC327", "BC327 (ou AO3401)", 365.76, 99.06, {"1": "Q1_B", "2": "LCD_VCC", "3": "+3V3"},
     nao_montar=True)
peca("R3", "Resistor", "1k", 332.74, 111.76, {"1": "Q1_B", "2": "LCD_PWR"}, nao_montar=True)
peca("R4", "Resistor", "10k", 345.44, 81.28, {"1": "+3V3", "2": "Q1_B"}, nao_montar=True)

# vibração (opcional)
peca("Q2", "NPN_BC337", "BC337 (opcional)", 365.76, 157.48, {"1": "Q2_B", "2": "VIB_MOTOR", "3": "GND"},
     nao_montar=True)
peca("R5", "Resistor", "1k", 337.82, 162.56, {"1": "Q2_B", "2": "VIB"}, nao_montar=True)
peca("D1", "Diodo_1N4148", "1N4148", 337.82, 142.24, {"1": "+3V3", "2": "VIB_MOTOR"}, nao_montar=True)
peca("J5", "Conector_2", "Motor (opcional)", 381.0, 175.26, {"1": "+3V3", "2": "VIB_MOTOR"},
     nao_montar=True)

# energia (Parte 6)
peca("J4", "Conector_2", "Bateria 2 × 18650 (JST-PH)", 38.1, 50.8, {"1": "BAT_P", "2": "BAT_N"})
peca("U3", "TP4056_USB-C_Protecao", "TP4056 com proteção (USB-C)", 76.2, 53.34, {
    "1": NC, "2": NC, "3": "BAT_P", "4": "BAT_N", "5": "VBAT_OUT", "6": "GND"})
peca("U4", "TPS63020_Modulo_3V3", "TPS63020 (jumper de saída em 3V3)", 76.2, 88.9, {
    "1": "VBAT_OUT", "2": NC, "3": "GND", "4": "V3V3_BAT", "5": "GND"})
peca("JP2", "Jumper_2", "Bateria→3V3 (aberto)", 38.1, 127.0, {"1": "V3V3_BAT", "2": "+3V3"})
peca("C1", "Capacitor_Eletrolitico", "220 µF 10 V", 66.04, 127.0, {"1": "+3V3", "2": "GND"})
peca("R1", "Resistor", "100k", 96.52, 124.46, {"1": "VBAT_OUT", "2": "BAT_SENSE"})
peca("R2", "Resistor", "100k", 111.76, 144.78, {"1": "BAT_SENSE", "2": "GND"})

# --- Fora da placa (ligados pelos cabos) ---------------------------------
X0 = 60.96
peca("DS1", "Tela_GC9A01_Modulo", "Tela redonda 1,28\" GC9A01", 50.8, 213.36, {
    "1": "LCD_RST", "2": "LCD_CS", "3": "LCD_DC", "4": "LCD_SDA", "5": "LCD_SCL", "6": "GND", "7": "LCD_VCC"},
     na_placa=False)
peca("ENC1", "Encoder_EC11_Clique", "EC11 (clique não usado, RH-22)", 106.68, 210.82, {
    "A": "ENC_A", "C": "GND", "B": "ENC_B", "S1": NC, "S2": NC}, na_placa=False)
for i, (ref, rede, val) in enumerate([
        ("SW1", "BTN_RIGHT", "Direita: próxima"), ("SW2", "BTN_LEFT", "Esquerda: anterior"),
        ("SW3", "BTN_UP", "Cima: confirmar"), ("SW4", "BTN_DOWN", "Baixo: voltar"),
        ("SW5", "BTN_POWER", "Lateral: liga/desliga"), ("SW6", "BTN_VOL_UP", "Lateral: volume +"),
        ("SW7", "BTN_VOL_DOWN", "Lateral: volume −")]):
    peca(ref, "Push_Button", val, 160.02 + i * 25.4, 213.36, {"1": rede, "2": "GND"}, na_placa=False)
peca("BT1", "Bateria_2x18650_Paralelo", "2 × 18650 em paralelo", 345.44, 213.36,
     {"1": "BAT_P", "2": "BAT_N"}, na_placa=False)

# ------------------------------------------------------------------
# Textos do esquema
# ------------------------------------------------------------------
TEXTOS = [
    (25.4, 22.86, 2.0, "SoundWatch · esquema da placa principal (proposta 2, 07/12/2026)"),
    (25.4, 30.48, 1.27,
     "Ligações da tabela de pinos (docs/hardware/README.md, seção 4.2). Rótulos iguais = mesma rede.\n"
     "ESP32 DevKit V1 de 30 pinos (micro-USB, CP2102), pinagem conferida na foto de 07/12/2026."),
    (25.4, 38.1, 1.5, "Energia (Parte 6)"),
    (25.4, 172.72, 1.27,
     "JP2 fica ABERTO até a Parte 6: até lá a placa funciona só pelo USB do ESP32.\n"
     "Nunca feche o JP2 com o USB do ESP32 ligado (as duas fontes juntas ficam para a placa final).\n"
     "Divisor R1/R2: metade da tensão da bateria no GPIO 35 (ADC1).\n"
     "U4: o módulo escolhe a saída por jumper de solda (5V, 4V2, 3V3). Tem que estar em 3V3: em 5V queima o ESP32.\n"
     "U4 EN fica solto (o módulo já liga sozinho); o PS (modo economia) também fica solto."),
    (213.36, 38.1, 1.5, "Cartão, tela e controles"),
    (198.12, 182.88, 1.27,
     "R6 e R7: os GPIO 34 e 36 não têm resistor interno (botões de volume, RH-24).\n"
     "Os outros botões usam o pull-up interno do ESP32."),
    (309.88, 63.5, 1.5, "Liga/desliga da tela (Parte 6)"),
    (309.88, 124.46, 1.27,
     "Partes 0 a 5: JP1 fechado, Q1, R3 e R4 não montados.\n"
     "Parte 6: JP1 aberto; GPIO 25 em nível baixo liga a tela."),
    (309.88, 134.62, 1.5, "Vibração (opcional)"),
    (309.88, 185.42, 1.27, "GPIO 12 é lido ao ligar: só pode ir na base do NPN, pelo R5."),
    (25.4, 190.5, 1.5, "Fora da placa: ligados pelos cabos J1 a J4 (não entram na PCB)"),
]

# ------------------------------------------------------------------
# Montagem do arquivo
# ------------------------------------------------------------------
partes = [f'(kicad_sch (version 20230121) (generator eeschema)\n(uuid {ROOT})\n(paper "A3")',
          '(title_block (title "SoundWatch · placa principal") (date "2026-12-07") (rev "1") '
          '(company "PISH · SoundWatch") (comment 1 "Proposta 2: ESP32 DevKit V1 de 30 pinos") '
          '(comment 2 "Gerado por docs/hardware/pcb/gerar_esquema.py"))',
          "(lib_symbols"]
usados = sorted({p["sim"] for p in PECAS})
partes += [lib_symbol(n) for n in usados]
partes.append(")")


def ponto(p, num):
    s = SIMBOLOS[p["sim"]]
    x, y, a = s["pos"][num]
    return p["x"] + x, p["y"] - y, a


for p in PECAS:
    s = SIMBOLOS[p["sim"]]
    ref, x, y = p["ref"], p["x"], p["y"]
    na = "yes" if p["na_placa"] else "no"
    dnp = "yes" if p["dnp"] else "no"
    partes.append(f'(symbol (lib_id {q("SoundWatch:" + p["sim"])}) (at {x} {y} 0) (unit 1) '
                  f'(in_bom yes) (on_board {na}) (dnp {dnp}) (uuid {uid("sym", ref)})')
    lados = {lado for _, _, lado in s["pinos"]}
    if not (lados & {"R"}) and (lados & {"T", "B"}):
        # peça pequena em pé: textos à direita
        xr = x + s["meia_w"] + 1.27
        partes.append(f'(property "Reference" {q(ref)} (at {xr} {y - 1.27} 0) {fonte(extra=" (justify left)")})')
        partes.append(f'(property "Value" {q(p["valor"])} (at {xr} {y + 1.27} 0) {fonte(extra=" (justify left)")})')
    else:
        partes.append(f'(property "Reference" {q(ref)} (at {x} {y - s["meia_h"] - 1.27} 0) {fonte()})')
        partes.append(f'(property "Value" {q(p["valor"])} (at {x} {y + s["meia_h"] + 1.27} 0) {fonte()})')
    partes.append(f'(property "Footprint" "" (at {x} {y} 0) {fonte(extra=" hide")})')
    partes.append(f'(property "Datasheet" "" (at {x} {y} 0) {fonte(extra=" hide")})')
    for num, _, _ in s["pinos"]:
        partes.append(f'(pin {q(num)} (uuid {uid("pin", ref, num)}))')
    partes.append(f'(instances (project "soundwatch" (path "/{ROOT}" (reference {q(ref)}) (unit 1))))')
    partes.append(")")
    # fios curtos e rótulos
    for num, _, _ in s["pinos"]:
        px, py, a = ponto(p, num)
        rede = p["redes"].get(num, NC)
        if rede is None:
            partes.append(f'(no_connect (at {px} {py}) (uuid {uid("nc", ref, num)}))')
            continue
        dx, dy, ang, just = {0: (-2 * G, 0, 180, "right"), 180: (2 * G, 0, 0, "left"),
                             270: (0, -2 * G, 90, "left"), 90: (0, 2 * G, 270, "right")}[a]
        ex, ey = round(px + dx, 2), round(py + dy, 2)
        partes.append(f'(wire (pts (xy {px} {py}) (xy {ex} {ey})) (stroke (width 0) (type default)) '
                      f'(uuid {uid("w", ref, num)}))')
        partes.append(f'(label {q(rede)} (at {ex} {ey} {ang}) (fields_autoplaced) '
                      f'{fonte(extra=f" (justify {just} bottom)")} (uuid {uid("l", ref, num)}))')

for i, (x, y, tam, t) in enumerate(TEXTOS):
    partes.append(f'(text {q(t)} (at {x} {y} 0) {fonte(tam, " (justify left bottom)")} (uuid {uid("t", i)}))')

partes.append('(sheet_instances (path "/" (page "1")))')
partes.append(")")

with open(os.path.join(AQUI, "soundwatch.kicad_sch"), "w", encoding="utf-8") as f:
    f.write("\n".join(partes) + "\n")
with open(os.path.join(AQUI, "soundwatch.kicad_pro"), "w", encoding="utf-8") as f:
    json.dump({"meta": {"filename": "soundwatch.kicad_pro", "version": 1}}, f, indent=2)

# lista de ligações em texto, para conferir sem abrir o KiCad
redes = {}
for p in PECAS:
    for num, rede in p["redes"].items():
        if rede:
            nome = dict((n, nm) for n, nm, _ in SIMBOLOS[p["sim"]]["pinos"])[num]
            redes.setdefault(rede, []).append(f'{p["ref"]}.{nome}')
with open(os.path.join(AQUI, "ligacoes.txt"), "w", encoding="utf-8") as f:
    f.write("SoundWatch · ligações do esquema (rede: pinos)\n\n")
    for rede in sorted(redes):
        f.write(f"{rede}: {', '.join(redes[rede])}\n")
print(f"{len(PECAS)} peças, {len(redes)} redes")
