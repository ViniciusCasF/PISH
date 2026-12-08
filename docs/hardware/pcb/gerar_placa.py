#!/usr/bin/env python3
"""Gera a placa principal da SoundWatch (soundwatch.kicad_pcb) para o KiCad 7.

Placa de face única, para fazer em casa (placa de cobre e percloreto):
- cobre só na face de baixo (B.Cu); os componentes ficam por cima;
- trilhas de 1,0 mm, folga de 0,5 mm e ilhas de 1,9 mm (furo de 1,0 mm);
- malha de GND na face de baixo e área sem cobre embaixo da antena do ESP32;
- o TP4056 e o TPS63020 ficam colados na placa e ligam por fios curtos em ilhas
  próprias (a ordem dos pinos dos módulos não foi conferida).

As posições vêm do modelo da caixa (docs/hardware/caixa-3d/soundwatch-caixa.scad):
coordenadas da caixa em mm, x para a direita e y para cima (vista de cima).
As redes seguem o esquema (gerar_esquema.py); o fim do script confere as duas.

Uso: python3 gerar_placa.py   (precisa do KiCad 7 instalado, para o módulo pcbnew)
As trilhas ainda não estão desenhadas: veja o README.md desta pasta.
"""
import os
import re
import pcbnew

AQUI = os.path.dirname(os.path.abspath(__file__))
SAIDA = os.path.join(AQUI, "soundwatch.kicad_pcb")

# ------------------------------------------------------------------
# Medidas (do modelo da caixa, 07/12/2026)
# ------------------------------------------------------------------
PCB = (0.5, 7.5, 85.0, 67.0)                 # x0, y0, x1, y1 da placa na caixa
FUROS = [(4, 11), (81.5, 11), (4, 63.5), (81.5, 63.5)]
DK_PINO_X0 = 46.7                            # pino 1 (EN) e pino 16 (D23), na ponta da antena
FILA_EN, FILA_D23 = 34.2, 8.8                # fileira EN..VIN e fileira D23..3V3
SD_X, SD_Y0 = 22.73, 38.5 + (26 - 9 * 2.54) / 2 + 1.27   # 9 pinos do microSD (3V embaixo)
ANTENA = (45.5, 10.5, 57.5, 32.5)            # sem cobre embaixo da antena
MODULOS = {                                  # contornos só para referência (F.Fab)
    "U1 ESP32 DevKit V1": (0.5, 7.5, 52.5, 35.5),
    "U2 microSD": (0.5, 38.5, 24.0, 64.5),
    "U4 TPS63020": (25.5, 38.5, 44.5, 65.5),
    "U3 TP4056": (46.0, 38.5, 85.0, 58.5),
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
# Ilhas para os fios do TP4056 e do TPS63020 (na faixa livre entre o ESP32 e os módulos)
# ------------------------------------------------------------------
peca("U3", "TP4056: fios para OUT-, B-, B+, OUT+",
     [("1", 47.6 + 0 * 2.8, 37.0, "GND"), ("2", 47.6 + 1 * 2.8, 37.0, "BAT_N"),
      ("3", 47.6 + 2 * 2.8, 37.0, "BAT_P"), ("4", 47.6 + 3 * 2.8, 37.0, "VBAT_OUT")])
peca("U4", "TPS63020 (saída em 3V3): fios para VIN, GND, VOUT",
     [("1", 29.0, 37.0, "VBAT_OUT"), ("2", 31.8, 37.0, "GND"), ("3", 34.6, 37.0, "V3V3_BAT")])

# ------------------------------------------------------------------
# Conectores dos cabos e peças pequenas (entre a antena e a parede da direita)
# ------------------------------------------------------------------
peca("J1", "Tela: RST CS DC SDA SCL GND VCC",
     fileira(60.5, 12.0, 7, ["LCD_RST", "LCD_CS", "LCD_DC", "LCD_SDA", "LCD_SCL", "GND", "LCD_VCC"]))
peca("J2", "Anel: DIR ESQ CIMA BAIXO A B GND",
     fileira(64.0, 12.0, 7, ["BTN_RIGHT", "BTN_LEFT", "BTN_UP", "BTN_DOWN", "ENC_A", "ENC_B", "GND"]))
peca("J3", "Laterais: LIGA VOL+ VOL- GND",
     fileira(67.5, 12.0, 4, ["BTN_POWER", "BTN_VOL_UP", "BTN_VOL_DOWN", "GND"]))
peca("J4", "Bateria: B+ B-", fileira(67.5, 24.5, 2, ["BAT_P", "BAT_N"]))
peca("JP1", "Tela direto no 3V3 (fechado até a Parte 6)", fileira(71.0, 24.5, 2, ["+3V3", "LCD_VCC"]))
peca("JP2", "Bateria no 3V3 (ABERTO até a Parte 6)", fileira(74.5, 24.5, 2, ["V3V3_BAT", "+3V3"]))
peca("C1", "220 µF 10 V", [("1", 71.5, 13.0, "+3V3"), ("2", 74.0, 13.0, "GND")])
peca("R6", "10k", fileira(71.0, 17.5, 2, ["+3V3", "BTN_VOL_UP"]))
peca("R7", "10k", fileira(74.5, 17.5, 2, ["+3V3", "BTN_VOL_DOWN"]))
peca("R1", "100k", fileira(78.0, 17.5, 2, ["VBAT_OUT", "BAT_SENSE"]))
peca("R2", "100k", fileira(81.5, 17.5, 2, ["BAT_SENSE", "GND"]))
# liga/desliga da tela (Parte 6, não montar agora): BC327 em TO-92, pinos C, B, E
peca("Q1", "BC327 (Parte 6, não montar)", fileira(71.0, 31.0, 3, ["LCD_VCC", "Q1_B", "+3V3"], dx=P, dy=0.0),
     nao_montar=True)
peca("R3", "1k (Parte 6)", fileira(78.0, 24.5, 2, ["Q1_B", "LCD_PWR"]), nao_montar=True)
peca("R4", "10k (Parte 6)", fileira(81.5, 24.5, 2, ["+3V3", "Q1_B"]), nao_montar=True)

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


retangulo(*PCB, pcbnew.Edge_Cuts, 0.1)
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


gnd = pcbnew.ZONE(board)
gnd.SetLayer(pcbnew.B_Cu)
gnd.SetNet(rede("GND"))
cantos(gnd, *PCB)
gnd.SetLocalClearance(pcbnew.FromMM(0.8))
gnd.SetMinThickness(pcbnew.FromMM(0.6))
gnd.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
gnd.SetThermalReliefGap(pcbnew.FromMM(0.6))
gnd.SetThermalReliefSpokeWidth(pcbnew.FromMM(0.8))
board.Add(gnd)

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
nc.SetTrackWidth(pcbnew.FromMM(1.0))
nc.SetClearance(pcbnew.FromMM(0.5))
nc.SetViaDiameter(pcbnew.FromMM(1.9))
nc.SetViaDrill(pcbnew.FromMM(1.0))
ds.m_TrackMinWidth = pcbnew.FromMM(0.8)
ds.m_MinClearance = pcbnew.FromMM(0.4)
ds.m_CopperEdgeClearance = pcbnew.FromMM(0.8)

# (preencher a malha aqui trava o KiCad 7 sem tela: no KiCad, aperte B para preencher)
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
