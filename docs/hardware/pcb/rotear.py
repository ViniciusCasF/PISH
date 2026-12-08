#!/usr/bin/env python3
"""Desenha as trilhas e as passagens da placa principal (soundwatch.kicad_pcb).

Roteador próprio, em grade de 0,25 mm, para placa feita em casa com as duas faces de cobre:
- a face de baixo (B.Cu) é a principal: todas as ilhas dos componentes ligam por ela;
- a face de cima (F.Cu) só liga passagens (furo com um fio soldado dos dois lados), nunca
  ilhas de componentes, porque em cima delas ficam as barras e os corpos das peças;
- roteamento negociado (PathFinder): as redes disputam o espaço e quem encosta em outra
  paga mais na volta seguinte, até ninguém encostar em ninguém;
- no fim, as escadinhas da grade viram retas, conferindo a folga exata com as outras redes;
- trilha de 0,8 mm, folga de 0,5 mm, passagem de 1,9 mm com furo de 1,0 mm.

Uso: python3 gerar_placa.py && python3 rotear.py && python3 imprimir.py
"""
import os
import sys

# O resultado depende da ordem de iteração dos conjuntos do Python: a semente fixa deixa o
# roteamento sempre igual (a semente escolhida foi a que deu menos passagens).
SEMENTE = os.environ.get("SEMENTE", "3")
if os.environ.get("PYTHONHASHSEED") != SEMENTE:
    os.environ["PYTHONHASHSEED"] = SEMENTE
    os.execv(sys.executable, [sys.executable] + sys.argv)

import heapq
import math
import random

import numpy as np
import pcbnew

AQUI = os.path.dirname(os.path.abspath(__file__))
ARQ = os.environ.get("PLACA", os.path.join(AQUI, "soundwatch.kicad_pcb"))

RES = 0.25           # passo da grade (mm)
TRILHA = 0.8         # largura da trilha
FOLGA = 0.5          # folga entre cobres de redes diferentes
BORDA = 0.8          # folga do cobre até a borda da placa
VIA_D, VIA_FURO = 1.9, 1.0
CUSTO_CIMA = float(os.environ.get("CUSTO_CIMA", "1.5"))  # andar pela face de cima custa mais
CUSTO_VIA = float(os.environ.get("CUSTO_VIA", "100"))   # custo de cada passagem (em passos de 0,25 mm)
VOLTAS = int(os.environ.get("VOLTAS", "120"))
BAIXO, CIMA = 0, 1
ANTENA = (95.5, 92.5, 107.5, 114.5)  # x0, y0, x1, y1 no KiCad (mm), área sem cobre

board = pcbnew.LoadBoard(ARQ)
for t in list(board.GetTracks()):
    board.Remove(t)

# ------------------------------------------------------------------
# Grade
# ------------------------------------------------------------------
_ex = [(pcbnew.ToMM(p.x), pcbnew.ToMM(p.y)) for d in board.GetDrawings() if d.GetLayer() == pcbnew.Edge_Cuts
       for p in (d.GetStart(), d.GetEnd())]
X0, Y0 = min(p[0] for p in _ex), min(p[1] for p in _ex)
X1, Y1 = max(p[0] for p in _ex), max(p[1] for p in _ex)
NX, NY = int(round((X1 - X0) / RES)) + 1, int(round((Y1 - Y0) / RES)) + 1
LIVRE, PROIBIDO, VARIAS = -1, -2, -3


def cel(x, y):
    return int(round((x - X0) / RES)), int(round((y - Y0) / RES))


def mm(i, j):
    return X0 + i * RES, Y0 + j * RES


II, JJ = np.meshgrid(np.arange(NX), np.arange(NY), indexing="ij")
XX, YY = X0 + II * RES, Y0 + JJ * RES

# bloq[c]: LIVRE, PROIBIDO, VARIAS ou o número da rede dona da área (a linha central de
# outra rede não pode passar ali)
bloq = np.full((2, NX, NY), LIVRE, dtype=np.int32)
margem_borda = BORDA + TRILHA / 2
borda = (XX < X0 + margem_borda) | (XX > X1 - margem_borda) | (YY < Y0 + margem_borda) | (YY > Y1 - margem_borda)
bloq[:, borda] = PROIBIDO
a = ANTENA
ant = (XX > a[0] - TRILHA / 2) & (XX < a[2] + TRILHA / 2) & (YY > a[1] - TRILHA / 2) & (YY < a[3] + TRILHA / 2)
bloq[:, ant] = PROIBIDO


def marcar(camadas, mascara, rede):
    for L in camadas:
        b = bloq[L]
        m = mascara & (b != PROIBIDO)
        livre = m & (b == LIVRE)
        outra = m & (b != LIVRE) & (b != rede)
        b[livre] = rede
        b[outra] = VARIAS


def disco(cx, cy, r):
    return (XX - cx) ** 2 + (YY - cy) ** 2 < r * r - 1e-6


def quadrado(cx, cy, meio, r):
    dx = np.maximum(np.abs(XX - cx) - meio, 0)
    dy = np.maximum(np.abs(YY - cy) - meio, 0)
    return dx * dx + dy * dy < r * r - 1e-6


# ------------------------------------------------------------------
# Ilhas e furos
# ------------------------------------------------------------------
redes = {}       # nome -> lista de (x, y)
ilhas = []
for fp in board.GetFootprints():
    for pd in fp.Pads():
        p = pd.GetPosition()
        x, y = pcbnew.ToMM(p.x), pcbnew.ToMM(p.y)
        raio = pcbnew.ToMM(pd.GetSize().x) / 2
        if pd.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH:
            bloq[:, disco(x, y, raio + FOLGA + TRILHA / 2)] = PROIBIDO
            continue
        nome = pd.GetNetname()
        quad = pd.GetShape() == pcbnew.PAD_SHAPE_RECT
        ilhas.append((x, y, raio, quad, nome))
        if nome:
            redes.setdefault(nome, []).append((x, y))

# ordem fixa (o KiCad grava as peças em ordem diferente a cada geração da placa)
ilhas.sort(key=lambda t: (t[4], round(t[0], 3), round(t[1], 3)))
redes = {n: sorted(redes[n]) for n in sorted(redes)}
numero = {n: i for i, n in enumerate(sorted(redes))}
for x, y, raio, quad, nome in ilhas:
    n = numero.get(nome, VARIAS)
    area = quadrado(x, y, raio, FOLGA + TRILHA / 2) if quad else disco(x, y, raio + FOLGA + TRILHA / 2)
    marcar([BAIXO], area, n)
    bloq[CIMA][area] = PROIBIDO          # nada na face de cima perto de ilhas de componentes

# passagens: nada embaixo dos módulos colados na placa (TPS63020 e TP4056)
COLADOS = []   # módulos colados com fita dupla face de espuma: podem ficar em cima de passagens
sem_via = np.zeros((NX, NY), dtype=bool)
for c_ in COLADOS:
    sem_via |= (XX[:, :] > c_[0] - 1) & (XX < c_[2] + 1) & (YY > c_[1] - 1) & (YY < c_[3] + 1)

base = bloq.copy()

# ------------------------------------------------------------------
# Roteamento negociado (PathFinder): todas as redes são desenhadas, podendo encostar umas
# nas outras com um custo; a cada volta o custo de disputar um lugar sobe, até ninguém
# mais encostar em ninguém.
# ------------------------------------------------------------------
NN = NX * NY
PESO_H = 1.5        # A* um pouco guloso: bem mais rápido, caminhos quase tão curtos
INF = float("inf")


def offsets(r):
    k = int(math.ceil(r / RES))
    return [(di, dj) for di in range(-k, k + 1) for dj in range(-k, k + 1)
            if (di * RES) ** 2 + (dj * RES) ** 2 < r * r - 1e-6]


OFF_TR = offsets(TRILHA + FOLGA)                    # linha central de outra rede fica fora disso
OFF_VIA = offsets(VIA_D / 2 + FOLGA + TRILHA / 2)
OFFS = [OFF_TR, OFF_VIA]
OFF_VM = offsets(VIA_D / 2 + FOLGA - (FOLGA + TRILHA / 2) + 0.15)   # o que a passagem pede a mais (+ arredondamento da grade)
VIZ = [(1, 0, 1.0), (-1, 0, 1.0), (0, 1, 1.0), (0, -1, 1.0),
       (1, 1, math.sqrt(2)), (1, -1, math.sqrt(2)), (-1, 1, math.sqrt(2)), (-1, -1, math.sqrt(2))]
VIZ_F = [(di * NY + dj, c) for di, dj, c in VIZ]


def deslocar(m, di, dj):
    """m[i+di, j+dj] para cada (i, j), com False fora da grade."""
    out = np.zeros_like(m)
    xs = slice(max(0, -di), NX - max(0, di)), slice(max(0, -dj), NY - max(0, dj))
    xd = slice(max(0, di), NX - max(0, -di) + 0), slice(max(0, dj), NY - max(0, -dj))
    out[xs] = m[xd]
    return out


def area(cam):
    """Células (índice plano) que o caminho ocupa: a faixa da trilha e o círculo das passagens."""
    OFF_TR, OFF_VIA = OFFS[0], OFFS[1]
    cel_ = set()
    for idx, (L, i, j) in enumerate(cam):
        via = (idx > 0 and cam[idx - 1][0] != L) or (idx + 1 < len(cam) and cam[idx + 1][0] != L)
        for LL in ((BAIXO, CIMA) if via else (L,)):
            for di, dj in (OFF_VIA if via else OFF_TR):
                a_, b_ = i + di, j + dj
                if 0 <= a_ < NX and 0 <= b_ < NY:
                    cel_.add(LL * NN + a_ * NY + b_)
    return np.fromiter(cel_, dtype=np.int64)


def astar(custo, cvia, origens, alvos):
    """custo: lista plana (2*NN); cvia: lista (NN). origens: índices planos; alvos: {índice: k}."""
    alvos_xy = list({((t % NN) // NY, t % NY) for t in alvos})

    def h(t):
        i, j = (t % NN) // NY, t % NY
        return PESO_H * min(max(abs(i - a_), abs(j - b_)) + 0.4142 * min(abs(i - a_), abs(j - b_)) for a_, b_ in alvos_xy)

    dist, pai, fila = {}, {}, []
    for s_ in origens:
        dist[s_] = 0.0
        heapq.heappush(fila, (h(s_), 0.0, s_))
    while fila:
        f, g, s_ = heapq.heappop(fila)
        if g > dist[s_]:
            continue
        if s_ in alvos:
            cam = [s_]
            while cam[-1] in pai:
                cam.append(pai[cam[-1]])
            return cam[::-1], alvos[s_]
        for d, c in VIZ_F:
            t = s_ + d
            ct = custo[t]
            if ct == INF:
                continue
            ng = g + c * ct
            if ng < dist.get(t, INF):
                dist[t], pai[t] = ng, s_
                heapq.heappush(fila, (ng + h(t), ng, t))
        p = s_ % NN
        cv = cvia[p]
        if cv != INF:
            t = p + NN if s_ < NN else p
            ng = g + cv
            if ng < dist.get(t, INF):
                dist[t], pai[t] = ng, s_
                heapq.heappush(fila, (ng + h(t), ng, t))
    return None, None


ocup = np.zeros(2 * NN, dtype=np.int32)      # quantas redes ocupam cada célula
hist = np.zeros(2 * NN, dtype=np.float64)    # custo histórico de disputa
fator_cima = np.concatenate([np.ones(NN), np.full(NN, CUSTO_CIMA)])
hard = {}
for nome in redes:
    n = numero[nome]
    hb = ((base != LIVRE) & (base != n))
    hard[nome] = hb
# Caminhos combinados de antemão (coordenadas da caixa, x0, y0, x1, y1): os sinais do microSD,
# o CS da tela, o SD_DET e o 3V3 saem pelo vão entre as fileiras do ESP32 e sobem pela esquerda;
# os botões do anel e o liga/desliga passam pela faixa de baixo e sobem pela direita.
FAIXA = (0, 0, 90, 7.2)              # abaixo da fileira D23
VAO = (10.0, 10.2, 46.0, 32.8)       # entre as fileiras, embaixo do ESP32
ESQUERDA = (0, 7.5, 10.0, 67)
proibido = {n: [FAIXA] for n in ("SD_CS", "SD_SCK", "SD_MISO", "LCD_CS", "SD_DET", "+3V3")}
for n in ("BTN_LEFT", "BTN_RIGHT", "BTN_UP", "BTN_DOWN", "BTN_POWER", "ENC_A", "ENC_B", "BAT_SENSE",
          "BTN_VOL_UP", "BTN_VOL_DOWN"):
    proibido[n] = [VAO, ESQUERDA]
for nome, rets in proibido.items():
    for x0, y0, x1, y1 in rets:
        m = (XX >= 50 + x0) & (XX <= 50 + x1) & (YY >= 125 - y1) & (YY <= 125 - y0)
        hard[nome][:, m] = True

via_ruim = {}
for nome, hb in hard.items():
    qualquer = hb[0] | hb[1]
    m = np.zeros_like(qualquer)
    for di, dj in OFF_VM:
        m |= deslocar(qualquer, di, dj)
    via_ruim[nome] = (m | sem_via).reshape(-1)

rotas = {}       # nome -> lista de caminhos (cada um lista de (L, i, j))
areas = {}       # nome -> células ocupadas
faltas = {}


def plano(L, i, j):
    return L * NN + i * NY + j


def desplano(t):
    return (t // NN, (t % NN) // NY, t % NY)


def rotear_rede(nome, pf):
    hb = hard[nome].reshape(-1)
    c = fator_cima * (1.0 + hist) * (1.0 + pf * ocup)
    c[hb] = INF
    oc2 = ocup.reshape(2, NN)
    # a passagem é mais larga que a trilha: olha a ocupação num círculo em volta do centro
    oc = np.maximum(oc2[0], oc2[1]).reshape(NX, NY)
    ocv = np.zeros_like(oc)
    for di, dj in OFF_VM:
        np.maximum(ocv, deslocar(oc, di, dj), out=ocv)
    cv = CUSTO_VIA * (1.0 + pf * ocv.reshape(-1))
    cv[via_ruim[nome]] = INF
    custo, cvia = c.tolist(), cv.tolist()
    pinos = redes[nome]
    falta = list(pinos[1:])
    arvore = {plano(BAIXO, *cel(*pinos[0]))}
    cams = []
    while falta:
        alvos = {plano(BAIXO, *cel(*p)): k for k, p in enumerate(falta)}
        cam, k = astar(custo, cvia, arvore, alvos)
        if cam is None:
            return cams, len(falta)
        cams.append([desplano(t) for t in cam])
        arvore.update(cam)
        falta.pop(k)
    return cams, 0


def tirar(nome):
    if nome in areas:
        np.subtract.at(ocup, areas.pop(nome), 1)


def por(nome, cams):
    rotas[nome] = cams
    if cams:
        ar = np.unique(np.concatenate([area(c) for c in cams]))
        areas[nome] = ar
        np.add.at(ocup, ar, 1)


def conflitos():
    """Redes cuja linha central passa na área de outra rede."""
    ruins = {}
    for nome, cams in rotas.items():
        if nome in areas:
            np.subtract.at(ocup, areas[nome], 1)
        pts = np.array([plano(*p) for c in cams for p in c], dtype=np.int64) if cams else np.zeros(0, np.int64)
        if len(pts):
            q = pts[ocup[pts] > 0]
            if len(q):
                ruins[nome] = q
        if nome in areas:
            np.add.at(ocup, areas[nome], 1)
    return ruins


def comprimento(nome):
    ps = redes[nome]
    xs, ys = [p[0] for p in ps], [p[1] for p in ps]
    return (max(xs) - min(xs)) + (max(ys) - min(ys))


nomes = [n for n in redes if len(redes[n]) >= 2]
ordem = sorted(nomes, key=comprimento)
if SEMENTE != "0":
    random.Random(int(SEMENTE)).shuffle(ordem)   # outra ordem de partida
pf = 0.3
melhor = None
for volta in range(VOLTAS):
    for nome in ordem:
        tirar(nome)
        cams, falta = rotear_rede(nome, pf)
        por(nome, cams)
        if falta:
            faltas[nome] = falta
        else:
            faltas.pop(nome, None)
    ruins = conflitos()
    nvias = sum(1 for c in (x for cs in rotas.values() for x in cs) for p, q in zip(c, c[1:]) if p[0] != q[0])
    nota_v = (len(ruins) + sum(faltas.values()), nvias)
    print(f"volta {volta + 1}: {len(ruins)} redes encostando, {sum(faltas.values())} sem caminho, {nvias} passagens", flush=True)
    if melhor is None or nota_v < melhor[0]:
        melhor = (nota_v, {k: list(v) for k, v in rotas.items()}, dict(faltas))
    if not ruins and not faltas:
        break
    for q in ruins.values():
        hist[q] += 1.0
    pf *= 1.6

if os.environ.get("DEPURAR"):
    dono = {}
    for nome, ar in areas.items():
        for t in ar.tolist():
            dono.setdefault(t, []).append(nome)
    for nome, q in conflitos().items():
        outras = {}
        for t in q.tolist():
            for o in dono.get(t, []):
                if o != nome:
                    outras.setdefault(o, []).append(desplano(t))
        for o, pts in outras.items():
            L = sorted({p[0] for p in pts})
            x, y = mm(pts[0][1], pts[0][2])
            print(f"  {nome} encosta em {o}: {len(pts)} células, face {L}, perto de ({x:.1f}, {y:.1f})")
(nota, res, faltas) = melhor

# ------------------------------------------------------------------
# Grava as trilhas e as passagens no KiCad
# ------------------------------------------------------------------
camada = {BAIXO: pcbnew.B_Cu, CIMA: pcbnew.F_Cu}
info = {n: board.FindNet(n) for n in redes}


def v2(i, j):
    x, y = mm(i, j)
    return pcbnew.VECTOR2I(pcbnew.FromMM(x), pcbnew.FromMM(y))


n_trilhas = n_vias = 0


def trilha(nome, L, p, q):
    global n_trilhas
    t = pcbnew.PCB_TRACK(board)
    t.SetStart(v2(*p))
    t.SetEnd(v2(*q))
    t.SetWidth(pcbnew.FromMM(TRILHA))
    t.SetLayer(camada[L])
    t.SetNet(info[nome])
    board.Add(t)
    n_trilhas += 1


def passagem(nome, p):
    global n_vias
    v = pcbnew.PCB_VIA(board)
    v.SetPosition(v2(*p))
    v.SetViaType(pcbnew.VIATYPE_THROUGH)
    v.SetLayerPair(pcbnew.F_Cu, pcbnew.B_Cu)
    v.SetWidth(pcbnew.FromMM(VIA_D))
    v.SetDrill(pcbnew.FromMM(VIA_FURO))
    v.SetNet(info[nome])
    board.Add(v)
    n_vias += 1


# ------------------------------------------------------------------
# Alisa as trilhas: troca as escadinhas da grade por retas, sem chegar perto das outras redes
# ------------------------------------------------------------------
ANT_MM = ANTENA
furos_npth = []
for fp in board.GetFootprints():
    for pd in fp.Pads():
        if pd.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH:
            furos_npth.append((pcbnew.ToMM(pd.GetPosition().x), pcbnew.ToMM(pd.GetPosition().y),
                               pcbnew.ToMM(pd.GetSize().x) / 2))
bordas = [((pcbnew.ToMM(d.GetStart().x), pcbnew.ToMM(d.GetStart().y)),
           (pcbnew.ToMM(d.GetEnd().x), pcbnew.ToMM(d.GetEnd().y)))
          for d in board.GetDrawings() if d.GetLayer() == pcbnew.Edge_Cuts]
MARGEM = 0.03     # sobra além da folga exata


def obstaculos(nome, desenho_atual):
    """Por face: arrays (x0, y0, x1, y1, distância mínima da linha central) de tudo que não é da rede."""
    porL = {BAIXO: [], CIMA: []}
    for x, y, raio, quad, n in ilhas:
        r = raio * (math.sqrt(2) if quad else 1.0)
        # ilhas da própria rede só contam na face de cima (lá nada encosta em ilha)
        for L in ((CIMA,) if (n == nome and n) else (BAIXO, CIMA)):
            porL[L].append((x, y, x, y, r + FOLGA + TRILHA / 2 + MARGEM))
    for x, y, r in furos_npth:
        for L in (BAIXO, CIMA):
            porL[L].append((x, y, x, y, r + FOLGA + TRILHA / 2 + MARGEM))
    for p, q in bordas:
        for L in (BAIXO, CIMA):
            porL[L].append(p + q + (BORDA + TRILHA / 2 + MARGEM,))
    a0, b0, a1, b1 = ANT_MM
    for p, q in [((a0, b0), (a1, b0)), ((a1, b0), (a1, b1)), ((a1, b1), (a0, b1)), ((a0, b1), (a0, b0))]:
        for L in (BAIXO, CIMA):
            porL[L].append(p + q + (TRILHA / 2 + MARGEM,))
    for n, (linhas, vias_) in desenho_atual.items():
        if n == nome:
            continue
        for L, pts in linhas:
            ps = [mm(*p) for p in pts]
            for p, q in zip(ps, ps[1:]):
                porL[L].append(p + q + (TRILHA + FOLGA + MARGEM,))
        for v in vias_:
            x, y = mm(*v)
            for L in (BAIXO, CIMA):
                porL[L].append((x, y, x, y, VIA_D / 2 + FOLGA + TRILHA / 2 + MARGEM))
    return {L: np.array(v, dtype=float) for L, v in porL.items()}


def dist_pontos_segs(px, py, S):
    """Distância de cada ponto (vetor) a cada segmento de S: matriz pontos × segmentos."""
    ax, ay, bx, by = S[:, 0], S[:, 1], S[:, 2], S[:, 3]
    dx, dy = bx - ax, by - ay
    L2 = dx * dx + dy * dy
    L2 = np.where(L2 == 0, 1e-12, L2)
    t = ((px[:, None] - ax) * dx + (py[:, None] - ay) * dy) / L2
    t = np.clip(t, 0, 1)
    return np.hypot(px[:, None] - (ax + t * dx), py[:, None] - (ay + t * dy))


def livre(obs, L, p, q):
    """A reta p-q (em mm) fica longe o bastante de todos os obstáculos da face L?"""
    S = obs[L]
    x0, x1 = min(p[0], q[0]), max(p[0], q[0])
    y0, y1 = min(p[1], q[1]), max(p[1], q[1])
    perto = ((np.minimum(S[:, 0], S[:, 2]) - S[:, 4] <= x1) & (np.maximum(S[:, 0], S[:, 2]) + S[:, 4] >= x0) &
             (np.minimum(S[:, 1], S[:, 3]) - S[:, 4] <= y1) & (np.maximum(S[:, 1], S[:, 3]) + S[:, 4] >= y0))
    S = S[perto]
    if len(S) == 0:
        return True
    n = int(math.hypot(q[0] - p[0], q[1] - p[1]) / 0.05) + 2
    ts = np.linspace(0, 1, n)
    px = p[0] + (q[0] - p[0]) * ts
    py = p[1] + (q[1] - p[1]) * ts
    d = dist_pontos_segs(px, py, S)
    return bool(np.all(d >= S[None, :, 4] - 0.0))


def alisar(obs, L, pts, inicio_ok):
    """Troca a escadinha por retas; inicio_ok: as pontas (ilhas/passagens/junções) ficam."""
    out, k = [pts[0]], 0
    while k < len(pts) - 1:
        melhor_t = k + 1
        for t in range(k + 2, len(pts)):
            if livre(obs, L, mm(*pts[k]), mm(*pts[t])):
                melhor_t = t
            elif t - melhor_t > 16:
                break
        out.append(pts[melhor_t])
        k = melhor_t
    return out


# desenho de partida: os caminhos da grade, só sem os pontos do meio das retas
def sem_meio(pts):
    g = [pts[0]]
    for k in range(1, len(pts) - 1):
        d1 = (pts[k][0] - pts[k - 1][0], pts[k][1] - pts[k - 1][1])
        d2 = (pts[k + 1][0] - pts[k][0], pts[k + 1][1] - pts[k][1])
        if d1 != d2:
            g.append(pts[k])
    if len(pts) > 1:
        g.append(pts[-1])
    return g


desenho = {}
pedacos = {}     # nome -> lista de (L, pontos da grade, pontos fixos)
for nome, cams in res.items():
    linhas, vias_, peds = [], [], []
    fixos = {c[0] for c in cams} | {c[-1] for c in cams}
    for cam in cams:
        trechos, atual = [], [cam[0]]
        for a, b in zip(cam, cam[1:]):
            if a[0] != b[0]:
                trechos.append(atual)
                vias_.append((a[1], a[2]))
                atual = [b]
            else:
                atual.append(b)
        trechos.append(atual)
        for tr in trechos:
            L = tr[0][0]
            bruto = [(c[1], c[2]) for c in tr]
            # corta nos pontos onde outro ramo da mesma rede encosta (não podem sumir)
            ini = 0
            for k in range(1, len(bruto)):
                if (L,) + bruto[k] in fixos or k == len(bruto) - 1:
                    peds.append((L, bruto[ini:k + 1]))
                    ini = k
            if len(bruto) == 1:
                peds.append((L, bruto))
    pedacos[nome] = peds
    desenho[nome] = ([(L, sem_meio(p)) for L, p in peds], vias_)

for passada in range(2):
    for nome in res:
        obs = obstaculos(nome, desenho)
        linhas = [(L, alisar(obs, L, p, True) if len(p) > 1 else p) for L, p in pedacos[nome]]
        desenho[nome] = (linhas, desenho[nome][1])
        pedacos[nome] = linhas if passada == 0 else pedacos[nome]

for nome, (linhas, vias_) in desenho.items():
    for p in vias_:
        passagem(nome, p)
    for L, pts in linhas:
        for p, q in zip(pts, pts[1:]):
            if p != q:
                trilha(nome, L, p, q)

board.Save(ARQ)
print(f"\nResultado: {n_trilhas} trilhas, {n_vias} passagens; ligações faltando: {nota[0]}")
for n, f in faltas.items():
    print(f"  falta ligar {f} ilha(s) da rede {n}")
