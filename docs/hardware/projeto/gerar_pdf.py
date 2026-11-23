# Gera o PDF "SoundWatch - Projeto de Hardware".
import sys

from reportlab.lib import colors
from reportlab.lib.enums import TA_CENTER
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.units import cm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import (Image, KeepTogether, ListFlowable, ListItem, PageBreak, Paragraph,
                                SimpleDocTemplate, Spacer, Table, TableStyle)

D = sys.argv[1]
OUT = sys.argv[2]

pdfmetrics.registerFont(TTFont("DV", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"))
pdfmetrics.registerFont(TTFont("DVB", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"))
pdfmetrics.registerFont(TTFont("DVI", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"))
pdfmetrics.registerFontFamily("DV", normal="DV", bold="DVB", italic="DVI", boldItalic="DVB")

INK = colors.HexColor("#1f2328")
MUTED = colors.HexColor("#5b6470")
ACC = colors.HexColor("#c58a00")
LINE = colors.HexColor("#d0d7de")
HEAD = colors.HexColor("#363636")
ZEBRA = colors.HexColor("#f6f8fa")

st = {
    "title": ParagraphStyle("title", fontName="DVB", fontSize=24, leading=29, textColor=INK, spaceAfter=4),
    "sub": ParagraphStyle("sub", fontName="DV", fontSize=12, leading=16, textColor=MUTED, spaceAfter=2),
    "h1": ParagraphStyle("h1", fontName="DVB", fontSize=15, leading=19, textColor=INK, spaceBefore=14, spaceAfter=6),
    "h2": ParagraphStyle("h2", fontName="DVB", fontSize=11.5, leading=15, textColor=INK, spaceBefore=10, spaceAfter=4),
    "p": ParagraphStyle("p", fontName="DV", fontSize=9.6, leading=14, textColor=INK, spaceAfter=5),
    "small": ParagraphStyle("small", fontName="DV", fontSize=8.2, leading=11, textColor=MUTED),
    "cap": ParagraphStyle("cap", fontName="DVI", fontSize=8.2, leading=11, textColor=MUTED, alignment=TA_CENTER, spaceBefore=3, spaceAfter=8),
    "cell": ParagraphStyle("cell", fontName="DV", fontSize=8.4, leading=11, textColor=INK),
    "cellb": ParagraphStyle("cellb", fontName="DVB", fontSize=8.4, leading=11, textColor=INK),
    "th": ParagraphStyle("th", fontName="DVB", fontSize=8.4, leading=11, textColor=colors.white),
}

W = A4[0] - 4 * cm


def P(t, s="p"):
    return Paragraph(t, st[s])


def bullets(items):
    return ListFlowable([ListItem(P(i), leftIndent=12, value="•") for i in items], bulletType="bullet",
                        start="•", leftIndent=12, bulletFontName="DV", bulletFontSize=9, spaceAfter=4)


def table(rows, widths, bold_first_col=True):
    data = [[P(c, "th") for c in rows[0]]]
    for r in rows[1:]:
        data.append([P(c, "cellb" if (j == 0 and bold_first_col) else "cell") for j, c in enumerate(r)])
    t = Table(data, colWidths=[w * W for w in widths], repeatRows=1)
    style = [
        ("BACKGROUND", (0, 0), (-1, 0), HEAD),
        ("VALIGN", (0, 0), (-1, -1), "TOP"),
        ("LINEBELOW", (0, 0), (-1, -1), 0.4, LINE),
        ("TOPPADDING", (0, 0), (-1, -1), 4),
        ("BOTTOMPADDING", (0, 0), (-1, -1), 4),
        ("LEFTPADDING", (0, 0), (-1, -1), 5),
        ("RIGHTPADDING", (0, 0), (-1, -1), 5),
    ]
    for i in range(2, len(data), 2):
        style.append(("BACKGROUND", (0, i), (-1, i), ZEBRA))
    t.setStyle(TableStyle(style))
    return t


def figure(path, caption, width=W):
    img = Image(path)
    ratio = img.imageHeight / img.imageWidth
    img.drawWidth = width
    img.drawHeight = width * ratio
    return KeepTogether([img, P(caption, "cap")])


def on_page(c, doc):
    c.saveState()
    c.setStrokeColor(ACC)
    c.setLineWidth(2)
    c.line(2 * cm, A4[1] - 1.3 * cm, 4 * cm, A4[1] - 1.3 * cm)
    c.setFont("DV", 7.5)
    c.setFillColor(MUTED)
    c.drawString(2 * cm, 1.2 * cm, "SoundWatch · Projeto de Hardware")
    c.drawRightString(A4[0] - 2 * cm, 1.2 * cm, f"{doc.page}")
    c.restoreState()


story = []

# ------------------------------------------------------------------ capa
story += [
    Spacer(1, 0.6 * cm),
    P("SoundWatch", "title"),
    P("Projeto de Hardware da pulseira de música", "sub"),
    Spacer(1, 4),
    P("Rammid Andrew · Vinicius Castro · Vitor Augusto", "small"),
    P("Novembro de 2026 · protótipo alimentado pelo cabo USB", "small"),
    Spacer(1, 10),
]

# ------------------------------------------------------------------ 1
story.append(P("1. Descrição do projeto de hardware", "h1"))
story.append(P("1.1 Objetivo", "h2"))
story.append(P(
    "A SoundWatch é uma pulseira que toca músicas sem depender do celular. As músicas ficam guardadas num "
    "cartão microSD dentro da pulseira, e o próprio dispositivo lê os arquivos MP3, decodifica o áudio e envia "
    "o som para um fone Bluetooth comum. Assim, a pessoa pode treinar ou se movimentar levando só a pulseira "
    "e o fone, a qualquer distância do celular."))
story.append(P("O hardware tem quatro funções principais:"))
story.append(bullets([
    "<b>Armazenar</b> as músicas no cartão microSD, organizadas em pastas (cada pasta vira uma playlist).",
    "<b>Processar</b> o áudio: ler o MP3, decodificar e converter para 44,1 kHz estéreo, o formato do Bluetooth.",
    "<b>Transmitir</b> o áudio ao fone Bluetooth (perfil A2DP), reconectando sozinho ao último fone usado.",
    "<b>Interagir</b> com o usuário por uma tela redonda, quatro botões e um botão giratório.",
]))
story.append(P(
    "Numa etapa seguinte, a pulseira também vai receber músicas do aplicativo pelo Wi-Fi (modo de download) "
    "e funcionar com bateria recarregável."))

story.append(P("1.2 Forma de interação com o usuário", "h2"))
story.append(P(
    "A interação é toda feita na própria pulseira, sem precisar do computador ou do celular. O usuário vê as "
    "informações numa <b>tela redonda de 1,28\"</b> e comanda pelos <b>quatro botões em cruz</b>, com o "
    "<b>botão giratório (encoder)</b> no meio. O som sai no <b>fone Bluetooth</b>."))
story.append(table([
    ["Controle", "Ação", "Função"],
    ["Botão giratório", "Girar", "Navega pelas playlists e músicas; na tela de volume, aumenta ou diminui"],
    ["", "Segurar o clique 5 s", "Abre a tela de Bluetooth para buscar e escolher o fone"],
    ["Cima", "Toque", "Confirma: abre a playlist ou toca a música escolhida, em ordem. Na tela \"Tocando\", toca ou pausa"],
    ["", "Segurar", "Toca no modo aleatório"],
    ["Baixo", "Toque", "Volta uma tela"],
    ["", "Segurar", "Abre o volume (fecha com um toque no baixo)"],
    ["Direita / esquerda", "Toque", "Próxima música / música anterior, em qualquer tela, mesmo tocando"],
], [0.2, 0.2, 0.6]))
story.append(Spacer(1, 6))
story.append(P(
    "<b>Telas:</b> Playlists (inicial), Músicas da playlist, Tocando (título, tempo, barra de progresso e "
    "estado), Volume (arco de 0 a 100) e Bluetooth (quantidade de fones encontrados, nome de cada um e "
    "estado da conexão). Depois de 10 s sem uso, a interface volta sozinha para a tela \"Tocando\"."))
story.append(P(
    "<b>Projeto oficial:</b> está previsto um botão lateral para ligar e desligar (com sono profundo) e "
    "botões laterais para o volume, deixando os quatro botões da frente só para a navegação."))

# ------------------------------------------------------------------ 2
story.append(P("2. Requisitos do hardware", "h1"))
story.append(P("2.1 Microcontrolador", "h2"))
story.append(table([
    ["Item", "Especificação"],
    ["Placa", "ESP32 DevKit com USB-C (conversor CH340C), módulo ESP32-WROOM-32"],
    ["Processador", "Xtensa LX6 de 2 núcleos, até 240 MHz. Núcleo 0: Bluetooth; núcleo 1: decodificação do MP3"],
    ["Memória", "520 KB de SRAM (sem PSRAM) e 4 MB de flash para o firmware e as configurações (NVS)"],
    ["Rádio", "2,4 GHz: Bluetooth Clássico (BR/EDR), Bluetooth Low Energy e Wi-Fi 802.11 b/g/n"],
    ["Periféricos usados", "2 barramentos SPI (cartão e tela), GPIOs com pull-up interno, contador de pulsos (PCNT) "
                           "para o encoder, ADC para a bateria"],
    ["Firmware", "ESP-IDF 6.1 (C, FreeRTOS); decodificador MP3 minimp3; pilha Bluetooth Bluedroid"],
], [0.22, 0.78]))
story.append(Spacer(1, 4))
story.append(P(
    "<b>Por que o ESP32 clássico:</b> fones Bluetooth comuns recebem música pelo perfil A2DP, que usa o "
    "Bluetooth Clássico. Os modelos mais novos da família (ESP32-S3, C3, C6) só têm Bluetooth Low Energy e "
    "não conseguem enviar áudio a esses fones. O ESP32-WROOM-32 tem Bluetooth Clássico, Wi-Fi e dois "
    "núcleos, o que permite decodificar o MP3 num núcleo enquanto o outro cuida do rádio."))

story.append(P("2.2 Sensores e entradas", "h2"))
story.append(P(
    "A pulseira não mede grandezas do ambiente: as entradas são os comandos do usuário e duas medições "
    "internas."))
story.append(table([
    ["Componente", "Tipo", "Ligação", "Uso"],
    ["4 push buttons de silicone", "Entrada digital", "GPIO 21, 22, 16 e 17, pull-up interno", "Próxima, anterior, confirmar, voltar e volume"],
    ["Encoder EC11 com clique", "Encoder rotativo em quadratura (2 canais) + chave", "GPIO 32 e 33 (PCNT), clique no GPIO 4", "Navegar nas listas e ajustar o volume; segurar abre o Bluetooth"],
    ["Detecção do cartão (DET)", "Chave do slot microSD", "GPIO 39 (só entrada)", "Saber se há cartão inserido (opcional)"],
    ["Divisor de tensão da bateria", "Medição analógica", "GPIO 35 (ADC1), divisor 100 kΩ / 100 kΩ", "Nível da bateria (Parte 6)"],
], [0.24, 0.24, 0.26, 0.26]))

story.append(P("2.3 Atuadores e saídas", "h2"))
story.append(table([
    ["Componente", "Especificação", "Ligação", "Uso"],
    ["Tela LCD redonda", "1,28\", 240 × 240, controlador GC9A01, 65 mil cores", "SPI (HSPI) a 20 MHz: GPIO 14, 13, 15, 27, 26", "Interface com o usuário"],
    ["Fone Bluetooth", "Qualquer fone com A2DP", "Sem fio: áudio SBC, 44,1 kHz estéreo, ~229 kbit/s", "Saída de som"],
    ["Chave da tela", "Transistor PNP BC327 (ou MOSFET AO3401)", "GPIO 25", "Desligar a tela, que não tem pino de luz de fundo (Parte 6)"],
    ["Motor de vibração", "Tipo moeda, com transistor NPN BC337 e diodo 1N4148", "GPIO 12", "Avisos por vibração (opcional)"],
], [0.2, 0.3, 0.3, 0.2]))

story.append(P("2.4 Componentes adicionais", "h2"))
story.append(table([
    ["Componente", "Modelo", "Função", "Situação"],
    ["Leitor de cartão", "Breakout microSD 3V (Adafruit 4682 ou compatível)", "Guardar as músicas (FAT32, 16 a 32 GB), SPI (VSPI) a 20 MHz", "Em uso"],
    ["Alimentação atual", "Cabo USB-C do computador + regulador da placa", "5 V para a placa e 3,3 V para a tela e o cartão", "Em uso"],
    ["Bateria", "2 × 18650 iguais, em paralelo (3,7 V)", "Energia da pulseira", "Parte 6"],
    ["Carregador", "TP4056 com proteção, USB-C", "Carregar e proteger a bateria", "Parte 6"],
    ["Regulador", "TPS63020 buck-boost, 3,3 V", "Gerar 3,3 V estáveis de 3,0 a 4,2 V da bateria", "Parte 6"],
    ["Passivos", "Capacitor 220 µF / 10 V; resistores de 100 kΩ, 10 kΩ e 1 kΩ", "Filtro da saída de 3,3 V, divisor da bateria, polarização dos transistores", "Parte 6"],
], [0.18, 0.3, 0.37, 0.15]))

story.append(P("2.5 Requisitos funcionais atendidos pelo hardware", "h2"))
story.append(table([
    ["ID", "Requisito", "Situação"],
    ["RH-01", "Tocar as músicas do cartão num fone Bluetooth comum, sem o celular por perto", "Funcionando"],
    ["RH-03", "Reconectar sozinha ao último fone e continuar a música de onde parou", "Funcionando"],
    ["RH-04", "Controlar a reprodução (tocar, pausar, próxima, anterior, volume, playlists) pelos botões", "Funcionando"],
    ["RH-13", "Tocar músicas em MP3", "Funcionando"],
    ["RH-17 / RH-18", "Quatro botões em cruz com o giratório no meio; mapa de controles e tela \"Tocando\"", "Funcionando"],
    ["RH-20", "Escolher o fone Bluetooth pela própria tela, sem o computador", "Implementado, em teste"],
    ["RH-06 / RH-07", "Receber músicas do app pelo Wi-Fi e conferir cada arquivo", "Planejado (Parte 4)"],
    ["RH-10 / RH-15", "Autonomia de 3 a 4 h com bateria; ligar e desligar por botão com sono profundo", "Planejado (Parte 6)"],
], [0.17, 0.63, 0.2]))

# ------------------------------------------------------------------ 3
story.append(PageBreak())
story.append(P("3. Projeto do hardware", "h1"))
story.append(P("3.1 Diagrama em blocos", "h2"))
story.append(P(
    "O ESP32 fica no centro. À esquerda estão as entradas (botões e encoder) e o armazenamento (cartão "
    "microSD); à direita, as saídas (tela, fone e vibração). As linhas tracejadas indicam a ligação sem fio "
    "com o fone e os blocos planejados para as próximas etapas."))
story.append(figure(f"{D}/blocos.png", "Figura 1 · Diagrama em blocos da pulseira SoundWatch."))
story.append(P("<b>Caminho do áudio:</b>"))
story.append(bullets([
    "O ESP32 lê o arquivo MP3 do cartão pelo SPI, em blocos (cerca de 1,5 MB/s; um MP3 precisa de só 40 KB/s).",
    "O núcleo 1 decodifica o MP3 em áudio PCM e converte para 44,1 kHz estéreo. Um buffer guarda cerca de 93 ms de áudio pronto.",
    "O núcleo 0 comprime o áudio em SBC e envia ao fone a cada 30 ms, no ritmo exato da música. O fone toca no "
    "próprio relógio, e o buffer dele absorve as pequenas variações.",
]))

story.append(PageBreak())
story.append(P("3.2 Diagrama esquemático · protótipo atual", "h2"))
story.append(P(
    "Ligações do protótipo como está montado hoje, alimentado pelo USB. Os botões e o encoder ligam o pino ao "
    "GND quando apertados; o pull-up interno do ESP32 mantém o pino em 1 quando estão soltos, então não há "
    "resistores externos. A tela e o cartão ficam em barramentos SPI separados para um não disputar o "
    "barramento com o outro."))
story.append(figure(f"{D}/esquematico.png", "Figura 2 · Esquemático do protótipo (ESP32 DevKit, cartão, tela, botões e encoder)."))
story.append(P("Tabela de pinos", "h2"))
story.append(table([
    ["Bloco", "Sinal → GPIO", "Observação"],
    ["Cartão microSD (VSPI)", "CLK → 18 · DO → 19 · DI → 23 · CS → 5 · DET → 39", "Alimentado no 3V3. D1 e D2 ficam soltos (só servem no modo SDIO)"],
    ["Tela GC9A01 (HSPI)", "SCL → 14 · SDA → 13 · CS → 15 · DC → 27 · RST → 26", "VCC no 3V3 (na Parte 6, pela chave no GPIO 25)"],
    ["Encoder EC11", "A → 32 · B → 33 · clique → 4 · comum → GND", "O GPIO 4 é RTC: no projeto oficial, fica para o botão de liga/desliga"],
    ["Botões", "Direita → 21 · esquerda → 22 · cima → 16 · baixo → 17", "O outro terminal de cada botão vai no GND"],
    ["Parte 6 / opcionais", "Chave da tela → 25 · bateria → 35 · vibração → 12", "O 12 é lido ao ligar: só pode ir na base do transistor"],
    ["Não usar", "0, 2, 6 a 11, 1 e 3", "Pinos de boot, memória flash e serial do USB"],
], [0.22, 0.43, 0.35]))

story.append(PageBreak())
story.append(P("3.3 Diagrama esquemático · bateria, chave da tela e vibração", "h2"))
story.append(P(
    "Circuitos que entram na Parte 6, quando a bateria substituir o cabo USB, e o circuito opcional de "
    "vibração. Os rótulos (GPIO25, GPIO35, GPIO12, +3V3) ligam estes circuitos aos pinos da Figura 2."))
story.append(figure(f"{D}/energia_a.png", "Figura 3 · Alimentação por bateria e medição da tensão (A).", width=W * 0.82))
story.append(figure(f"{D}/energia_bc.png", "Figura 4 · Chave da tela (B) e vibração opcional (C).", width=W * 0.58))
story.append(bullets([
    "<b>A · Alimentação:</b> as duas 18650 ficam em paralelo (3,7 V) e passam pelo TP4056, que carrega pelo USB-C e "
    "corta a energia se a bateria esvaziar. O TPS63020 gera 3,3 V estáveis de toda a faixa da bateria (3,0 a 4,2 V) "
    "e alimenta o pino 3V3 do DevKit, com um capacitor de 220 µF para os picos do rádio.",
    "<b>Medição da bateria:</b> o divisor de 100 kΩ / 100 kΩ entrega metade da tensão (até 2,1 V) ao GPIO 35, um "
    "canal do ADC1, que funciona com o Wi-Fi ligado.",
    "<b>B · Chave da tela:</b> a tela não tem pino de luz de fundo. Um PNP (BC327) no lado positivo corta a "
    "alimentação dela: GPIO 25 em 0 liga, em 1 desliga. O resistor de 10 kΩ mantém a tela desligada enquanto o ESP32 "
    "inicia.",
    "<b>C · Vibração (opcional):</b> o motor é acionado por um NPN (BC337), com o diodo 1N4148 protegendo o "
    "transistor do pico de tensão do motor ao desligar.",
]))
story.append(P("3.4 Cuidados do projeto", "h2"))
story.append(bullets([
    "Até a Parte 6, o hardware funciona só pelo USB; a bateria fica desconectada para as duas fontes não se ligarem juntas.",
    "Sem PSRAM, não há memória para guardar a tela inteira (115 KB): a interface redesenha só as partes que mudam.",
    "Antes de ligar a bateria: conferir que o suporte dá 3,7 V (e não 7,4 V, que seria em série) e que a saída do "
    "TPS63020 dá 3,3 V.",
]))

doc = SimpleDocTemplate(OUT, pagesize=A4, leftMargin=2 * cm, rightMargin=2 * cm, topMargin=1.8 * cm,
                        bottomMargin=1.8 * cm, title="SoundWatch - Projeto de Hardware",
                        author="Rammid Andrew, Vinicius Castro, Vitor Augusto")
doc.build(story, onFirstPage=on_page, onLaterPages=on_page)
print("ok")
