#!/usr/bin/env python3
"""Gera a placa principal da SoundWatch (soundwatch.kicad_pcb) para o KiCad 7, sem as trilhas.

Placa de cobre nas duas faces, para fazer em casa (transferência de toner e percloreto):
- trilhas de 0,8 mm, folga de 0,5 mm e ilhas de 1,9 mm (furo de 1,0 mm);
- área sem cobre embaixo da antena do ESP32 (o GND vai em trilhas, sem malha);
- o TP4056 e o TPS63020 ficam colados na placa e ligam por fios curtos em ilhas
  próprias (a ordem dos pinos dos módulos não foi conferida).

As posições vêm do modelo da caixa (docs/hardware/caixa-3d/soundwatch-caixa.scad):
coordenadas da caixa em mm, x para a direita e y para cima (vista de cima).
As redes seguem o esquema (gerar_esquema.py); o fim do script confere as duas.

Uso: python3 gerar_placa.py && python3 rotear.py && python3 imprimir.py
(precisa do KiCad 7 instalado, para o módulo pcbnew)
"""
import os
import re
import pcbnew

AQUI = os.path.dirname(os.path.abspath(__file__))
SAIDA = os.path.join(AQUI, "soundwatch.kicad_pcb")

# ------------------------------------------------------------------
# Medidas (do modelo da caixa, 07/12/2026)
# ------------------------------------------------------------------
# contorno: retângulo de 0,5 a 85 × 7,5 a 67, mais a faixa de baixo (até y = 1,0) entre os
# pilares dos cantos da caixa, para as trilhas passarem por baixo dos pinos do ESP32
CONTORNO = [(7.5, 1.0), (78.0, 1.0), (78.0, 7.5), (85.0, 7.5), (85.0, 67.0),
            (0.5, 67.0), (0.5, 7.5), (7.5, 7.5)]
PCB = (0.5, 1.0, 85.0, 67.0)
# o pino de (4, 63,5) fica sem parafuso (o TPS63020 fica em cima dele); a placa só apoia nele
FUROS = [(4, 11), (81.5, 11), (81.5, 63.5)]
DK_PINO_X0 = 46.7                            # pino 1 (EN) e pino 16 (D23), na ponta da antena
FILA_EN, FILA_D23 = 34.2, 8.8                # fileira EN..VIN e fileira D23..3V3
SD_X, SD_Y0 = 22.73, 38.5 + (26 - 9 * 2.54) / 2 + 1.27   # 9 pinos do microSD (3V embaixo)
ANTENA = (45.5, 10.5, 57.5, 32.5)            # sem cobre embaixo da antena
MODULOS = {                                  # contornos só para referência (F.Fab)
    "U1 ESP32 DevKit V1": (0.5, 7.5, 52.5, 35.5),
    "U2 microSD (13 mm acima)": (0.5, 38.5, 24.0, 64.5),
    "TPS63020 (colado, embaixo do microSD)": (2.0, 38.5, 21.0, 65.5),
    "TP4056 (colado)": (46.0, 38.5, 85.0, 58.5),
}
P = 2.54
PAD, FURO = 1.9, 1.0

# placa no KiCad: x à direita, y para baixo; deslocada para ficar dentro da folha
def k(x, y):
    return pcbnew.VECTOR2I(pcbnew.FromMM(50 + x), pcbnew.FromMM(50 + (75 - y)))


def poe(pd, fp, x, y):
    """Põe a ilha na posição (x, y) da caixa, relativa à peça (o KiCad guarda a posição relativa)."""
    v, o = k(x, y), fp.GetPosition()
    pd.SetPos0(pcbnew.VECTOR2I(v.x - o.x, v.y - o.y))
    pd.SetPosition(v)


board = pcbnew.BOARD()
board.SetCopperLayerCount(2)
redes = {}


def rede(nome):
    if nome not in redes:
        n = pcbnew.NETINFO_ITEM(board, nome)
        board.Add(n)
        redes[nome] = n
    return redes[nome]


def peca(ref, valor, pads, nao_montar=False, nota=None):
    """pads: lista de (número, x, y, rede ou None)"""
    fp = pcbnew.FOOTPRINT(board)
    fp.SetReference(ref)
    fp.SetValue(valor)
    x0, y0 = pads[0][1], pads[0][2]
    fp.SetPosition(k(x0, y0))
    fp.Reference().SetPosition(k(x0, y0 + 2.4))
    fp.Reference().SetLayer(pcbnew.F_SilkS)
    fp.Value().SetLayer(pcbnew.F_Fab)
    fp.Value().SetVisible(False)
    if nao_montar:
        fp.SetAttributes(fp.GetAttributes() | pcbnew.FP_DNP if hasattr(pcbnew, "FP_DNP") else fp.GetAttributes())
    board.Add(fp)
    for num, x, y, nome in pads:
        pd = pcbnew.PAD(fp)
        pd.SetAttribute(pcbnew.PAD_ATTRIB_PTH)
        pd.SetShape(pcbnew.PAD_SHAPE_RECT if num == "1" else pcbnew.PAD_SHAPE_CIRCLE)
        pd.SetSize(pcbnew.VECTOR2I(pcbnew.FromMM(PAD), pcbnew.FromMM(PAD)))
        pd.SetDrillSize(pcbnew.VECTOR2I(pcbnew.FromMM(FURO), pcbnew.FromMM(FURO)))
        pd.SetLayerSet(pd.PTHMask())
        pd.SetNumber(num)
        fp.Add(pd)
        poe(pd, fp, x, y)
        if nome:
            pd.SetNet(rede(nome))
    return fp


def fileira(x, y, n, redes_, dx=0.0, dy=P, numeros=None):
    return [((numeros[i] if numeros else str(i + 1)), x + i * dx, y + i * dy, redes_[i]) for i in range(n)]


# ------------------------------------------------------------------
# ESP32 DevKit V1 (30 pinos) em 2 barras fêmea de 15
# ------------------------------------------------------------------
lado_en = ["", "BTN_VOL_DOWN", "SD_DET", "BTN_VOL_UP", "BAT_SENSE", "ENC_A", "ENC_B", "LCD_PWR",
           "LCD_RST", "LCD_DC", "LCD_SCL", "VIB", "LCD_SDA", "GND", ""]          # pinos 1..15
lado_d23 = ["SD_MOSI", "BTN_LEFT", "", "", "BTN_RIGHT", "SD_MISO", "SD_SCK", "SD_CS",
            "BTN_DOWN", "BTN_UP", "BTN_POWER", "", "LCD_CS", "GND", "+3V3"]       # pinos 16..30
pads = [(str(i + 1), DK_PINO_X0 - i * P, FILA_EN, lado_en[i] or None) for i in range(15)]
pads += [(str(i + 16), DK_PINO_X0 - i * P, FILA_D23, lado_d23[i] or None) for i in range(15)]
peca("U1", "ESP32 DevKit V1 30 pinos (barra fêmea 2 × 15)", pads)

# ------------------------------------------------------------------
# microSD (barra fêmea de 9): 3V, GND, CLK, DO, DI, CS, DAT1, DAT2, DET
# ------------------------------------------------------------------
sd = ["+3V3", "GND", "SD_SCK", "SD_MISO", "SD_MOSI", "SD_CS", None, None, "SD_DET"]
peca("U2", "microSD Adafruit 4682 (barra fêmea 9)", fileira(SD_X, SD_Y0, 9, sd))

# ------------------------------------------------------------------
# Conectores e peças pequenas. Os números dos pinos são os do esquema; a ordem na placa
# segue a ordem dos GPIOs no ESP32, para as trilhas saírem retas.
# ------------------------------------------------------------------
# J1 (tela): fileira logo acima da fileira EN, cada fio em cima do seu GPIO
# (entre a borda do DevKit, em y = 35,5, e o microSD, em y = 38,5: fios soldados ou barra baixa)
peca("J1", "Tela (fios): CS GND SDA VCC SCL DC RST", [
    ("2", 11.14, 37.0, "LCD_CS"), ("6", 13.68, 37.0, "GND"), ("4", 16.22, 37.0, "LCD_SDA"),
    ("7", 18.76, 37.0, "LCD_VCC"), ("5", 21.30, 37.0, "LCD_SCL"), ("3", 23.84, 37.0, "LCD_DC"),
    ("1", 26.38, 37.0, "LCD_RST")])
# tela direto no 3V3 (JP1) e, para a Parte 6, o transistor Q1 com R3 e R4 (não montar agora)
peca("R3", "1k (Parte 6)", [("2", 28.92, 39.5, "LCD_PWR"), ("1", 28.92, 42.04, "Q1_B")], nao_montar=True)
peca("Q1", "BC327 (Parte 6, não montar)", [("1", 26.38, 46.5, "LCD_VCC"), ("2", 28.92, 46.5, "Q1_B"),
                                            ("3", 31.46, 46.5, "+3V3")], nao_montar=True)
peca("R4", "10k (Parte 6)", [("2", 28.92, 51.0, "Q1_B"), ("1", 31.46, 51.0, "+3V3")], nao_montar=True)
peca("JP1", "Tela direto no 3V3 (fechado até a Parte 6)", [("2", 26.38, 51.0, "LCD_VCC"),
                                                         ("1", 26.38, 53.54, "+3V3")])
peca("C1", "220 µF 10 V", [("1", 36.0, 52.0, "+3V3"), ("2", 38.5, 52.0, "GND")])
# fios do TPS63020 (colado embaixo do microSD) e o jumper da bateria
peca("U4", "TPS63020 (saída em 3V3): fios VIN, GND, VOUT",
     fileira(28.0, 62.0, 3, ["VBAT_OUT", "GND", "V3V3_BAT"], dx=P, dy=0.0))
peca("JP2", "Bateria no 3V3 (ABERTO até a Parte 6)", fileira(37.0, 62.0, 2, ["V3V3_BAT", "+3V3"], dx=P, dy=0.0))

# Lado direito (depois da antena): anel (J2), botões laterais (J3), bateria e TP4056
peca("J2", "Anel: ESQ DIR BAIXO CIMA A B GND", [
    ("2", 59.5, 12.0, "BTN_LEFT"), ("1", 62.04, 12.0, "BTN_RIGHT"), ("4", 64.58, 12.0, "BTN_DOWN"),
    ("3", 67.12, 12.0, "BTN_UP"), ("5", 69.66, 12.0, "ENC_A"), ("6", 72.2, 12.0, "ENC_B"),
    ("7", 74.74, 12.0, "GND")])
peca("J3", "Laterais: VOL- VOL+ GND LIGA", [
    ("3", 59.5, 20.0, "BTN_VOL_DOWN"), ("2", 62.04, 20.0, "BTN_VOL_UP"), ("4", 64.58, 20.0, "GND"),
    ("1", 67.12, 20.0, "BTN_POWER")])
peca("R7", "10k", [("2", 59.5, 25.5, "BTN_VOL_DOWN"), ("1", 59.5, 28.04, "+3V3")])
peca("R6", "10k", [("2", 64.58, 25.5, "BTN_VOL_UP"), ("1", 64.58, 28.04, "+3V3")])
peca("U3", "TP4056: fios OUT+ OUT- B- B+",
     fileira(70.0, 36.0, 4, ["VBAT_OUT", "GND", "BAT_N", "BAT_P"], dx=P, dy=0.0))
peca("J4", "Bateria: B+ B-", [("1", 77.62, 30.5, "BAT_P"), ("2", 75.08, 30.5, "BAT_N")])
peca("R1", "100k", [("1", 82.5, 33.0, "VBAT_OUT"), ("2", 82.5, 25.0, "BAT_SENSE")])
peca("R2", "100k", [("1", 80.0, 22.0, "BAT_SENSE"), ("2", 80.0, 19.46, "GND")])

# ------------------------------------------------------------------
# Furos de fixação (parafuso M2, sem cobre)
# ------------------------------------------------------------------
for i, (x, y) in enumerate(FUROS):
    fp = pcbnew.FOOTPRINT(board)
    fp.SetReference(f"H{i + 1}")
    fp.Reference().SetVisible(False)
    fp.Value().SetVisible(False)
    fp.SetPosition(k(x, y))
    board.Add(fp)
    pd = pcbnew.PAD(fp)
    pd.SetAttribute(pcbnew.PAD_ATTRIB_NPTH)
    pd.SetShape(pcbnew.PAD_SHAPE_CIRCLE)
    pd.SetSize(pcbnew.VECTOR2I(pcbnew.FromMM(2.4), pcbnew.FromMM(2.4)))
    pd.SetDrillSize(pcbnew.VECTOR2I(pcbnew.FromMM(2.4), pcbnew.FromMM(2.4)))
    pd.SetLayerSet(pd.UnplatedHoleMask())
    fp.Add(pd)
    poe(pd, fp, x, y)


# ------------------------------------------------------------------
# Contorno, contornos dos módulos, malha de GND e área sem cobre da antena
# ------------------------------------------------------------------
def retangulo(x0, y0, x1, y1, camada, largura=0.15):
    for a, b in [((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))]:
        s = pcbnew.PCB_SHAPE(board)
        s.SetShape(pcbnew.SHAPE_T_SEGMENT)
        s.SetStart(k(*a))
        s.SetEnd(k(*b))
        s.SetLayer(camada)
        s.SetWidth(pcbnew.FromMM(largura))
        board.Add(s)


for a_, b_ in zip(CONTORNO, CONTORNO[1:] + CONTORNO[:1]):
    s_ = pcbnew.PCB_SHAPE(board)
    s_.SetShape(pcbnew.SHAPE_T_SEGMENT)
    s_.SetStart(k(*a_))
    s_.SetEnd(k(*b_))
    s_.SetLayer(pcbnew.Edge_Cuts)
    s_.SetWidth(pcbnew.FromMM(0.1))
    board.Add(s_)
for nome, r in MODULOS.items():
    retangulo(*r, pcbnew.F_Fab, 0.12)
    t = pcbnew.PCB_TEXT(board)
    t.SetText(nome)
    t.SetPosition(k((r[0] + r[2]) / 2, (r[1] + r[3]) / 2))
    t.SetLayer(pcbnew.F_Fab)
    board.Add(t)


def cantos(zona, x0, y0, x1, y1):
    for x, y in [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]:
        zona.AppendCorner(k(x, y), -1)


# Sem malha de GND: o KiCad 7 sem tela não preenche a malha, e o PDF para imprimir
# tem que sair igual ao arquivo. O GND vai em trilhas, como as outras redes.

ant = pcbnew.ZONE(board)
ant.SetIsRuleArea(True)
ant.SetDoNotAllowCopperPour(True)
ant.SetDoNotAllowTracks(True)
ant.SetDoNotAllowVias(True)
ant.SetDoNotAllowPads(False)
ant.SetDoNotAllowFootprints(False)
ls = pcbnew.LSET()
ls.AddLayer(pcbnew.B_Cu)
ls.AddLayer(pcbnew.F_Cu)
ant.SetLayerSet(ls)
cantos(ant, *ANTENA)
board.Add(ant)

# ------------------------------------------------------------------
# Regras para placa caseira
# ------------------------------------------------------------------
ds = board.GetDesignSettings()
nc = ds.m_NetSettings.m_DefaultNetClass
nc.SetTrackWidth(pcbnew.FromMM(0.8))
nc.SetClearance(pcbnew.FromMM(0.5))
nc.SetViaDiameter(pcbnew.FromMM(1.9))
nc.SetViaDrill(pcbnew.FromMM(1.0))
ds.m_TrackMinWidth = pcbnew.FromMM(0.6)
ds.m_MinClearance = pcbnew.FromMM(0.4)
ds.m_CopperEdgeClearance = pcbnew.FromMM(0.8)

board.Save(SAIDA)

# ------------------------------------------------------------------
# Confere as redes com o esquema (ligacoes.txt, gerado pelo gerar_esquema.py)
# ------------------------------------------------------------------
esquema = {}
for linha in open(os.path.join(AQUI, "ligacoes.txt"), encoding="utf-8"):
    m = re.match(r"^([^:\s]+): (.*)$", linha.strip())
    if m:
        # só as peças que estão na placa (fora da placa: DS1, ENC1, SW*, BT1; vibração: Q2, R5, D1, J5)
        refs = sorted({p.split(".")[0] for p in m.group(2).split(", ")
                       if not re.match(r"^(DS|ENC|SW|BT)\d|^(Q2|R5|D1|J5)\.", p)})
        esquema[m.group(1)] = refs
placa = {}
for fp in board.GetFootprints():
    for pd in fp.Pads():
        n = pd.GetNetname()
        if n:
            placa.setdefault(n, set()).add(fp.GetReference())
problemas = []
for n, refs in esquema.items():
    r = set(refs)
    if n in ("VIB", "VIB_MOTOR", "Q2_B"):
        continue
    if placa.get(n, set()) != r:
        problemas.append(f"{n}: esquema {sorted(r)} · placa {sorted(placa.get(n, set()))}")
print(f"{len(board.GetFootprints())} peças, {len(redes)} redes na placa")
print("Redes iguais ao esquema" if not problemas else "DIFERENÇAS:\n  " + "\n  ".join(problemas))
