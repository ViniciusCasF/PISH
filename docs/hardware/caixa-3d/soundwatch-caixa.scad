// SoundWatch · caixa de demonstração (protótipo impresso em 3D)
// Versão 3 · 07/12/2026 · OpenSCAD 2021.01 ou mais novo
//
// Anel giratório em volta da tela (RH-22):
//   - girar o anel gira o encoder EC11 por uma engrenagem (o EC11 fica fora do
//     centro, porque os fios da tela travariam um eixo no meio);
//   - apertar o anel em cima, embaixo, à esquerda ou à direita aperta um dos
//     4 push buttons que ficam embaixo dele;
//   - não há botão no centro: o clique do EC11 não é usado.
// Peças compradas: ESP32 DevKit, tela GC9A01 1,28", breakout microSD,
// 4 push buttons e o EC11. Energia só pelo USB-C (a bateria entra na Parte 6).
//
// Como usar: veja o README.md desta pasta.
//   - Escolha a peça na variável "peca" (ou pelo Customizer do OpenSCAD).
//   - F5 = prévia, F6 = render, depois File > Export > STL.
//   - Ou rode ./exportar.sh para gerar todos os STL e as imagens.
//
// Todas as medidas em milímetros.
// >>> Os valores marcados "MEDIR COM PAQUÍMETRO" são típicos de catálogo: <<<
// >>> meça as peças reais e troque antes de mandar imprimir.              <<<
// O "echo" no console do OpenSCAD mostra o tamanho final e os avisos.

/* [Peça para exportar] */
// montagem, explodida e corte são só para ver; o resto vira STL
peca = "montagem"; // [montagem, explodida, corte, engrenagens, planta_placa, base, tampa, moldura, anel, pinhao, suporte_botoes, pino, tecla_lateral, presilha_tela, placa_impressao]

/* [Impressão FDM] */
folga = 0.3;          // folga de encaixe entre peças impressas e as placas
parede = 2.0;         // espessura das paredes da base
fundo = 2.0;          // espessura do fundo da base
tampa_e = 2.0;        // espessura da tampa
raio_canto = 3.0;     // arredondamento dos cantos de fora
aba_e = 1.2;          // aba de encaixe por baixo da tampa (espessura)
aba_h = 3.0;          // aba de encaixe por baixo da tampa (altura)
pilar = 7.0;          // lado dos pilares dos cantos (parafusos da tampa)
pilar_furo = 2.5;     // furo-piloto para parafuso M3 auto-atarraxante em PLA
parafuso_furo = 3.4;  // furo do parafuso na tampa e na moldura
parafuso_cabeca = 6.2;// escareado da cabeça do parafuso (cabeça chata M3)
alcas = true;         // abas com rasgo no fundo para passar uma tira de velcro de 20 mm
alca_rasgo = 22;      // largura do rasgo da alça (tira de 20 mm + folga)

/* [Anel giratório e engrenagem] */
eng_m = 1.25;         // módulo da engrenagem (1,25 imprime bem com bico de 0,4 mm)
z_pinhao = 20;        // dentes do pinhão no eixo do EC11 (mínimo 17)
eng_h = 4.0;          // altura dos dentes
eng_folga = 0.35;     // folga entre os dentes (backlash), generosa para a primeira impressão
eng_folga_centro = 0.2; // afasta um pouco o EC11 do anel (folga a mais entre os dentes)
pinhao_folga_extra = 0.25; // o "pinhao_folgado" tem esta folga a mais, para o caso de a engrenagem ficar dura
moldura_pele = 2.0;   // espessura do topo da moldura, que segura o anel
anel_sai = 2.5;       // quanto o anel sai acima da moldura
folga_v = 0.3;        // folga vertical do anel dentro da moldura
pino_d = 3.5;         // pinos que levam o aperto do anel até os push buttons
pino_aba_d = 7.0;     // aba do pino, que segura por baixo da tampa
pino_aba_e = 1.0;
lado_giratorio = 240; // direção do EC11 a partir do centro da tela, em graus (270 = embaixo; 240 = embaixo, à esquerda, longe da antena)
pino_ajuste = 0.0;     // alonga (+) ou encurta (−) os pinos; o exportar.sh gera também ±0,5 e ±1,0

/* [Botões laterais (RH-24): liga/desliga e volume] */
laterais = true;
lat_parede = "cima";  // [cima, direita] parede dos botões (cima = a das 12 horas, em cima da tela)
lat_pos = [15.875, 3.175, -15.875]; // posição de cada botão ao longo da parede, a partir do centro da tela: volume −, volume +, liga/desliga
                      // (na parede de cima, valores negativos ficam à direita)
lat_tecla_d = 5.0;    // tecla lateral (parte que aparece)
lat_aba_d = 8.5;      // aba da tecla, por dentro da parede
lat_aba_e = 0.8;
lat_sai = 1.5;        // quanto a tecla sai da parede
lat_ajuste = 0.0;      // alonga (+) ou encurta (−) a tecla por dentro; o exportar.sh gera também ±0,5 e ±1,0
lat_placa_e = 1.6;    // MEDIR COM PAQUÍMETRO · espessura da placa perfurada dos botões laterais

/* [ESP32 DevKit (USB-C, CH340C, ESP32-WROOM-32)] */
dk_c = 52.0;           // MEDIDO 07/12/2026 · comprimento do ESP32 DevKit V1 de 30 pinos (micro-USB)
dk_l = 28.0;           // MEDIDO 07/12/2026 · largura (a foto anotava 3,8 cm, mas a escala da foto dá 2,8 cm)
dk_pcb = 1.6;         // MEDIR COM PAQUÍMETRO · espessura da placa
dk_topo_h = 3.5;       // módulo WROOM (~3,2 mm) e o micro-USB
dk_pinos_h = 11.0;    // MEDIR COM PAQUÍMETRO · espaço embaixo da placa: pinos do header + fios soldados
dk_apoio = 1.5;       // MEDIR COM PAQUÍMETRO · borda livre de pinos em cada ponta (a placa apoia aí)
usb_z = 1.5;           // centro do micro-USB acima da placa (típico)
usb_desvio = 0.0;     // MEDIR COM PAQUÍMETRO · desvio do USB-C em relação ao centro da largura
usb_abert_l = 12.0;    // capa do plugue micro-USB (típico; medir o cabo)
usb_abert_h = 8.0;     // capa do plugue micro-USB (típico; medir o cabo)
modulo_l = 18.0;      // módulo ESP32-WROOM-32 (só para a prévia)
modulo_c = 25.5;
antena_c = 6.5;       // ponta do módulo com a antena (sem cobre), só para a prévia

/* [Tela redonda GC9A01 1,28"] */
tela_vidro_d = 36.0;  // MEDIR COM PAQUÍMETRO · diâmetro do painel (vidro)
tela_vidro_e = 2.0;   // MEDIR COM PAQUÍMETRO · espessura do painel (vidro + luz de fundo)
tela_ativa_d = 32.4;  // área que acende (datasheet do painel 1,28")
tela_janela_d = 33.4; // abertura na tampa: área ativa + 1 mm
tela_pcb_d = 38.0;     // MEDIDO 07/12/2026 · placa redonda (vidro de 36 mm + borda azul)
tela_pcb_e = 1.6;     // MEDIR COM PAQUÍMETRO · espessura da placa do módulo
tela_aba = 8.0;        // MEDIDO 07/12/2026 · comprimento total de 46 mm menos a placa redonda de 38 mm
tela_aba_l = 24.0;     // MEDIDO 07/12/2026 · largura da parte dos 7 pinos (tem 2 furos de fixação)
tela_traseira_h = 10.5; // MEDIDO 07/12/2026 · barra de pinos atrás da placa (~2,5 mm de plástico + 6 mm de pino) + fios
presilha_r = 23.0;    // distância do centro da tela até os pinos da presilha (fica fora da placa)

/* [Breakout microSD (Adafruit 4682 ou compatível)] */
sd_c = 23.5;           // MEDIDO 07/12/2026 · placa na direção do cartão (25 mm com o cartão para fora)
sd_l = 26.0;           // MEDIDO 07/12/2026 · largura, na direção da fileira de 9 pinos
sd_pcb = 1.6;         // MEDIR COM PAQUÍMETRO · espessura da placa
sd_soquete_h = 2.0;    // soquete push-push (típico)
sd_soquete_l = 14.0;  // largura do soquete (só para a prévia)
sd_traseira_h = 6.0;  // MEDIR COM PAQUÍMETRO · fios soldados por cima da placa
sd_apoio_h = 3.0;     // altura dos trilhos embaixo da placa (solda dos pinos)
sd_cartao_sai = 1.5;   // MEDIDO 07/12/2026 · o cartão encaixado passa uns 1,5 mm da borda
sd_abert_l = 15.0;     // abertura do cartão na parede (cartão tem 11 mm; push-push)
sd_abert_h = 5.0;      // abertura do cartão na parede

/* [Encoder EC11 e push buttons] */
enc_corpo = 12.0;      // MEDIDO 07/12/2026 · corpo de 12 mm (14 mm com as abas de metal)
enc_corpo_h = 6.5;     // MEDIDO 07/12/2026 · base do corpo até a face da rosca (estimado na foto, ±1 mm)
enc_bucha_d = 7.0;    // rosca M7 do EC11
enc_bucha_h = 6.5;     // MEDIDO 07/12/2026 · rosca (estimado na foto, ±1 mm; total da base até a ponta do eixo: 22 mm)
enc_eixo_d = 6.0;     // diâmetro do eixo
enc_eixo_chato = 4.5; // MEDIR COM PAQUÍMETRO · espessura do eixo no lado chato (eixo em D)
eixo_tipo = "estriado"; // [D, estriado] eixo serrilhado com fenda (foto de 07/12/2026)
enc_pinos_a = 5.0;    // MEDIR COM PAQUÍMETRO · largura da fileira de 3 pinos (A, comum, B)
enc_pinos_b = 5.0;    // MEDIR COM PAQUÍMETRO · largura da fileira de 2 pinos (clique)
enc_pinos_y = 7.0;    // MEDIR COM PAQUÍMETRO · distância do centro até cada fileira de pinos
enc_abas_x = 7.0;      // MEDIDO 07/12/2026 · abas de metal nas laterais (14 mm de uma à outra)
bt_corpo = 8.0;        // MEDIDO 07/12/2026 · push button de 8 × 8 mm
bt_h = 6.0;            // MEDIDO 07/12/2026 · da base até o topo da parte que afunda
bt_curso = 0.5;       // MEDIR COM PAQUÍMETRO · quanto o botão afunda até clicar
bt_pernas_x = 8.0;     // MEDIDO 07/12/2026 · pernas nas bordas do corpo, dobradas para fora
bt_pernas_y = 5.0;     // distância entre as pernas do mesmo lado (estimado)
suporte_e = 2.0;      // espessura do suporte impresso dos botões e do EC11
bt_extra_aba = 2.5;   // o botão de cima (lado dos pinos da tela) fica mais para fora, longe dos pinos dela
suporte_traseira_h = 3.0; // pernas soldadas e fios embaixo do suporte

/* [Bateria (Parte 6: só o espaço; nada fica ligado antes disso)] */
bateria = true;       // reserva o espaço do suporte 2 × 18650, do TP4056 e do TPS63020
bat_c = 76.0;          // MEDIDO 07/12/2026 · comprimento do suporte de 2 × 18650
bat_l = 41.0;          // MEDIDO 07/12/2026 · largura do suporte
bat_h = 20.0;          // MEDIDO 07/12/2026 · altura do suporte com as pilhas
tp_c = 39.0;           // MEDIDO 07/12/2026 · TP4056 na direção do USB-C, com o conector
tp_l = 20.0;           // MEDIDO 07/12/2026 · largura do TP4056
tp_pcb = 1.0;          // espessura da placa do TP4056 (4 mm com o USB-C, medido)
tp_usb_z = 1.5;        // centro do USB-C acima da placa
tp_apoio = 3.0;       // trilhos embaixo do TP4056 (solda e fios)
tps_c = 19.0;          // MEDIDO 07/12/2026 · TPS63020 no comprimento da caixa (pinos nas pontas de 19 mm)
tps_l = 27.0;          // MEDIDO 07/12/2026 · TPS63020 na largura da caixa
tps_h = 5.0;           // MEDIDO 07/12/2026 · altura da placa até o topo do indutor
bat_fios_h = 3.0;     // fios soldados por cima do TP4056 e do TPS63020

/* [Placa principal (RH-25)] */
placa_principal = true; // placa de cobre (ou perfurada) no fundo, com os módulos em barra de pinos fêmea
placa_e = 1.6;        // espessura da placa de cobre
placa_apoio = 3.0;    // altura dos pinos do fundo que seguram a placa (parafusos M2)
barra_femea_h = 11.0; // MEDIDO 07/12/2026 · altura da barra de pinos fêmea
barra_macho_h = 2.5;  // plástico da barra de pinos macho embaixo do ESP32 e do microSD
dk_pino1 = 5.8;       // MEDIDO 07/12/2026 (foto) · da ponta da antena até o primeiro pino (EN e D23)
dk_pinos_n = 15;      // pinos por fileira (DevKit de 30 pinos)
dk_fileiras = 25.4;   // distância entre as duas fileiras de pinos

$fn = 64;

// ------------------------------------------------------------------
// Contas (não precisa mexer daqui para baixo)
// ------------------------------------------------------------------

margem_aba = aba_e + folga + 0.5;   // afasta as peças da aba de encaixe da tampa

// Botões embaixo do anel, fora da placa da tela e da parte dos pinos dela
bt_r = tela_pcb_d / 2 + tela_aba + bt_corpo / 2 - 0.5;
// Engrenagem do anel: o pé dos dentes fica fora dos pinos dos botões
z_anel = ceil(2 * (bt_r + bt_extra_aba + pino_d / 2 + 1.0 + 1.25 * eng_m) / eng_m);
anel_rp = z_anel * eng_m / 2;
anel_ra = anel_rp + eng_m;
anel_rf = anel_rp - 1.25 * eng_m;
anel_furo_d = tela_janela_d + 1.0;
pegada_d = 2 * (anel_rf - 2.5);         // parte do anel que sai pela moldura
pin_rp = z_pinhao * eng_m / 2;
pin_ra = pin_rp + eng_m;
dist_eng = anel_rp + pin_rp + eng_folga_centro;

anel_b0 = bt_curso + 0.5;                // fundo do anel acima da tampa (sobra para o clique)
bolso_h = anel_b0 + eng_h + folga_v;     // altura do vão da moldura (anel + pinhão)
moldura_h = bolso_h + moldura_pele;
pegada_h = moldura_pele + folga_v + anel_sai;
pinhao_e = bolso_h - 0.6;

// O suporte dos botões e do EC11 fica a esta profundidade abaixo da tampa:
// a rosca do EC11 termina rente à face de cima da tampa (o pinhão encosta na tampa)
// (+1 mm: se o EC11 for até 1 mm mais alto que o medido, a rosca ainda não passa da tampa)
sup_prof = max(enc_corpo_h + enc_bucha_h - tampa_e + 1.0, bt_h + pino_aba_e + 1);
pino_baixo = sup_prof - bt_h - pino_aba_e - 0.1 + pino_ajuste;   // pino abaixo da aba
pino_cima = tampa_e + anel_b0 - 0.1;              // pino acima da aba
sup_rin = bt_r - bt_corpo / 2 - 1.5;
sup_rout = bt_r + bt_corpo / 2 + 2.5;

// Planta: x = comprimento (USB-C do ESP32 e cartão na parede x = 0)
//         y = largura (tela em cima, EC11 embaixo com lado_giratorio = 270)
// No fundo, de y = 0 para cima: ESP32 | faixa do meio (microSD, TPS63020, TP4056) | bateria
r_bolso_anel = anel_ra + 0.6;
r_bolso_pin = pin_ra + 0.6;
guia = folga + 1.2;                  // folga + parede das guias que seguram as placas
dk_x0 = 0.5;
dk_y0 = pilar + 0.5;
dk_y1 = dk_y0 + dk_l;
meio_y0 = dk_y1 + 1.5;               // começo da faixa do meio
meio_l = max(sd_l, tp_l, tps_l) + 2 * guia;
bat_y0 = meio_y0 + meio_l + 1.5;     // começo do suporte das pilhas (já com a guia)
gx = cos(lado_giratorio) * dist_eng;
gy = sin(lado_giratorio) * dist_eng;
enc_raio = max(r_bolso_pin + 1, enc_corpo / 2 + 4 + margem_aba);   // EC11 e pinhão, a partir do centro deles
lat_prof = lat_aba_e + 1.4 + 0.1 + bt_h + lat_placa_e + folga + 1.6;   // tecla, botão, plaquinha e trilho
bt_cima = bt_r + bt_extra_aba + bt_corpo / 2 + 3;                    // borda de cima do suporte (botão de cima)
// a tela e o anel ficam no centro da tampa: cada lado precisa caber em meia caixa
meio_x = max(r_bolso_anel + 1, sup_rout + margem_aba, abs(gx) + enc_raio,
             (laterais && lat_parede == "direita") ? sup_rout + lat_prof + 1 : 0);
meio_y = max(r_bolso_anel + 1, sup_rout + margem_aba, abs(gy) + enc_raio, bt_cima + margem_aba,
             (laterais && lat_parede == "cima") ? bt_cima + lat_prof + 1 : 0);
in_L = max(dk_c + 1.0, 2 * meio_x,
           bateria ? bat_c + 2 * guia + 1 : 0,
           bateria ? 0.5 + sd_c + 1.5 + tps_c + 1.5 + tp_c + 0.5 : 0);
in_W = max(2 * meio_y,
           bateria ? bat_y0 + bat_l + 2 * guia + pilar + 0.5 : 0);   // a bateria não chega nos pilares
tela_x = in_L / 2;
tela_y = in_W / 2;
enc_x = tela_x + gx;
enc_y = tela_y + gy;

pilha_cima = max(sup_prof + suporte_e + suporte_traseira_h, tela_vidro_e + tela_pcb_e + tela_traseira_h);
placa_topo = placa_apoio + placa_e;                     // face de cima da placa, acima do fundo
modulo_alt = placa_topo + barra_femea_h + barra_macho_h;  // fundo do ESP32 e do microSD, acima do fundo
pilha_dk = (placa_principal ? modulo_alt : dk_pinos_h) + dk_pcb + dk_topo_h;
pilha_sd = placa_principal ? modulo_alt + sd_pcb + sd_soquete_h + 1 : sd_apoio_h + sd_pcb + max(sd_soquete_h, sd_traseira_h);
pilha_tp = (placa_principal ? placa_topo + 2.5 : tp_apoio) + tp_pcb + max(3.5, tps_h) + bat_fios_h;
in_H = pilha_cima + max(pilha_dk, pilha_sd, bateria ? bat_h + 0.5 : 0, bateria ? pilha_tp : 0) + 1.5;
z_topo = fundo + in_H;          // topo da parede = face de baixo da tampa
z_tampa = z_topo + tampa_e;     // face de cima da tampa

// ESP32 na parte de baixo (perto do EC11), sem bater no pilar do canto
dk_z = fundo + (placa_principal ? modulo_alt : dk_pinos_h);
// microSD com o cartão virado para a parede x = 0 (na faixa do meio, se houver bateria)
sd_x0 = 0.5;
sd_y0 = bateria ? meio_y0 + guia : max(tela_y - sd_l / 2, dk_y1 + 2);
sd_z = fundo + (placa_principal ? modulo_alt : sd_apoio_h);
// bateria: suporte centrado no comprimento
bat_x0 = (in_L - bat_c) / 2;
// TP4056 com o USB-C de carga na parede x = in_L; TPS63020 entre o microSD e o TP4056
tp_x0 = in_L - 0.5 - tp_c;
tp_y0 = meio_y0 + guia;
tp_z = fundo + (placa_principal ? placa_topo + 0.5 : tp_apoio);
// com a placa principal, o TPS63020 fica colado nela embaixo do microSD (que está 13 mm acima),
// para o meio da placa ficar livre para os conectores e as trilhas
tps_x0 = placa_principal ? sd_x0 + 1.5 : (sd_x0 + sd_c + tp_x0 - tps_c) / 2;
tps_z = fundo + (placa_principal ? placa_topo + 2.5 : 0.5);
// placa principal: do ESP32 até o fim da faixa do meio, fora dos pilares dos cantos
pp_x0 = 0.5;
pp_x1 = in_L - 0.5;
pp_y0 = pilar + 0.5;
pp_faixa_y0 = 1.0;     // a placa desce até aqui entre os pilares dos cantos
pp_y1 = meio_y0 + meio_l;
pp_z = fundo + placa_apoio;
function furos_placa() = [[pp_x0 + 3.5, pp_y0 + 3.5], [pp_x1 - 3.5, pp_y0 + 3.5],
                          [pp_x0 + 3.5, pp_y1 - 3.5], [pp_x1 - 3.5, pp_y1 - 3.5]];
// pinos do ESP32 (x de cada pino; a antena fica na ponta x = dk_x0 + dk_c)
function dk_pino_x(i) = dk_x0 + dk_c - dk_pino1 - i * 2.54;
dk_fila_y = [(dk_y0 + dk_y1) / 2 - dk_fileiras / 2, (dk_y0 + dk_y1) / 2 + dk_fileiras / 2];
tps_y0 = meio_y0 + guia;
carga_zc = tp_z + tp_pcb + tp_usb_z;
carga_yc = tp_y0 + tp_l / 2;

ext_L = in_L + 2 * parede;
ext_W = in_W + 2 * parede;
ext_H = fundo + in_H + tampa_e + moldura_h;

usb_zc = dk_z + dk_pcb + usb_z;
usb_yc = (dk_y0 + dk_y1) / 2 + usb_desvio;
sd_zc = sd_z + sd_pcb + sd_soquete_h / 2;
eixo_max = enc_bucha_h + bolso_h - 0.3;
// botões laterais: a plaquinha fica pendurada na tampa e a tecla atravessa a parede.
// As contas usam coordenadas da parede: x = em direção à parede (face de dentro em lat_W),
// y = ao longo da parede, a partir do centro da tela. lat_tf() leva para a caixa.
lat_W = lat_parede == "direita" ? in_L : in_W;
lat_nub = 1.4 + lat_ajuste;                        // pino atrás da aba da tecla (dá para encurtar até 1,0 mm)
lat_xf = lat_W - lat_aba_e - 1.4 - 0.1 - bt_h;     // face da plaquinha onde ficam os botões
lat_z = z_topo - aba_h - lat_aba_d / 2 - 0.6;      // altura do centro das teclas (abaixo da aba da tampa)
lat_y0 = min(lat_pos) - 7;
lat_y1 = max(lat_pos) + 7;
module lat_tf() {
    if (lat_parede == "direita") translate([0, tela_y, 0]) children();
    else translate([tela_x, 0, 0]) rotate([0, 0, 90]) children();
}
lat_zb = lat_z - bt_corpo / 2 - 3;                 // borda de baixo da plaquinha   // comprimento máximo do eixo a partir da face da rosca

echo(str("SoundWatch · caixa externa: ", ext_L, " x ", ext_W, " x ", ext_H, " mm (comprimento x largura x altura), mais ", anel_sai, " mm do anel"));
echo(str("Interno: ", in_L, " x ", in_W, " x ", in_H, " mm"));
echo(str("Anel: ", z_anel, " dentes, pegada de ", pegada_d, " mm · pinhão: ", z_pinhao, " dentes · relação ", z_anel / z_pinhao,
         " (", round(20 * z_anel / z_pinhao), " cliques por volta com um EC11 de 20 posições)"));
echo(str("Botões a ", bt_r, " mm do centro da tela · EC11 a ", dist_eng, " mm"));
if (laterais) echo(str("Botões laterais: plaquinha perfurada de ", lat_y1 - lat_y0, " x ", z_topo - 0.2 - lat_zb, " mm, botões a ", lat_pos, " mm do centro da tela"));
if (laterais && max(abs(lat_y0), abs(lat_y1)) + 2.5 > (lat_parede == "direita" ? in_W : in_L) / 2 - pilar)
    echo("AVISO: os botões laterais batem no pilar do canto. Diminua lat_pos.");
if (placa_principal) echo(str("Placa principal: ", pp_x1 - pp_x0, " x ", pp_y1 - pp_y0, " mm, presa em ", len(furos_placa()), " pinos de ", placa_apoio, " mm"));
if (bateria) echo(str("Bateria: suporte a ", bat_y0 - (dk_y0 + (dk_l + modulo_l) / 2), " mm do módulo do ESP32 · USB-C de carga na parede da direita"));
if (bateria && !placa_principal && tps_x0 < sd_x0 + sd_c + guia)
    echo("AVISO: o TPS63020 não cabe entre o microSD e o TP4056. Confira tps_c, sd_c e tp_c.");
echo(str("Corte o eixo do EC11 com no máximo ", eixo_max, " mm a partir da face da rosca"));
if (pino_baixo < 0.5)
    echo("AVISO: o push button é alto demais para o espaço embaixo da tampa. Confira bt_h e enc_corpo_h.");
if (z_pinhao < 17)
    echo("AVISO: pinhão com menos de 17 dentes fica com o pé dos dentes fraco.");
if (usb_zc - usb_abert_h / 2 < fundo + 1)
    echo("AVISO: a abertura do USB-C invade o fundo da caixa.");
if (pegada_d - anel_furo_d < 8)
    echo("AVISO: sobra pouco anel para o dedo. Aumente z_anel ou diminua a janela.");

// ------------------------------------------------------------------
// Utilitários
// ------------------------------------------------------------------

module caixa_arred(x, y, h, r) {
    rr = max(r, 0.01);
    hull() for (i = [rr, x - rr], j = [rr, y - rr])
        translate([i, j, 0]) cylinder(r = rr, h = h);
}

module cantos_pilares() {
    for (p = [[0, 0], [in_L - pilar, 0], [0, in_W - pilar], [in_L - pilar, in_W - pilar]])
        translate([p[0], p[1], 0]) children();
}

function centros_pilares() = [
    [pilar / 2, pilar / 2], [in_L - pilar / 2, pilar / 2],
    [pilar / 2, in_W - pilar / 2], [in_L - pilar / 2, in_W - pilar / 2]];

// botões: direita (próxima), cima (confirmar), esquerda (anterior), baixo (voltar)
function posicoes_botoes() = [for (a = [0, 90, 180, 270]) let(r = a == 90 ? bt_r + bt_extra_aba : bt_r) [r * cos(a), r * sin(a)]];
// pinos da presilha da tela, na diagonal (fora dos botões e da parte dos pinos)
function posicoes_presilha() = [for (a = [0, 180]) [presilha_r * cos(a), presilha_r * sin(a)]];
// pinos que seguram o suporte dos botões (relativos ao centro da tela)
function posicoes_suporte() = concat(
    [for (a = [135, 315]) [bt_r * cos(a), bt_r * sin(a)]],
    [for (s = [-1, 1]) [gx + s * (enc_corpo / 2 + 4) * cos(lado_giratorio + 90),
                        gy + s * (enc_corpo / 2 + 4) * sin(lado_giratorio + 90)]]);

// Engrenagem de dentes retos com perfil evolvente (ângulo de pressão de 20°)
function evolv(rb, t) = rb * [cos(t * 180 / PI) + t * sin(t * 180 / PI),
                              sin(t * 180 / PI) - t * cos(t * 180 / PI)];
module engrenagem2d(z, m, folga_dente = 0.15) {
    rp = z * m / 2;
    rb = rp * cos(20);
    ra = rp + m;
    rf = rp - 1.25 * m;
    inv20 = (tan(20) - 20 * PI / 180) * 180 / PI;          // em graus
    meio = 90 / z + inv20 - (folga_dente / 2) / rp * 180 / PI;
    tmax = sqrt(pow(ra / rb, 2) - 1);
    n = 8;
    flanco = [for (i = [0 : n]) let(t = tmax * i / n, p = evolv(rb, t))
              [norm(p), atan2(p[1], p[0])]];
    union() {
        circle(r = rf, $fn = z * 4);
        for (k = [0 : z - 1]) rotate(k * 360 / z)
            polygon(concat([[0, 0]],
                [for (q = flanco) q[0] * [cos(-meio + q[1]), sin(-meio + q[1])]],
                [for (i = [n : -1 : 0]) let(q = flanco[i]) q[0] * [cos(meio - q[1]), sin(meio - q[1])]]));
    }
}

// retângulo de cantos arredondados, extrudado no eixo z (centrado em x e y)
module abertura_arred(l, h, prof) {
    r = min(h / 2 - 0.01, 2);
    translate([-l / 2, -h / 2, 0]) caixa_arred(l, h, prof, r);
}

module furos_parafusos(z0, h) {
    for (c = centros_pilares()) translate([c[0], c[1], z0]) cylinder(d = parafuso_furo, h = h);
}

// ------------------------------------------------------------------
// Base
// ------------------------------------------------------------------

module base() {
    difference() {
        union() {
            difference() {
                translate([-parede, -parede, 0])
                    caixa_arred(ext_L, ext_W, z_topo, raio_canto);
                translate([0, 0, fundo])
                    caixa_arred(in_L, in_W, in_H + 1, max(raio_canto - parede, 0.5));
            }
            cantos_pilares() cube([pilar, pilar, z_topo]);
            if (placa_principal)
                for (f = furos_placa()) translate([f[0], f[1], fundo - 0.01]) cylinder(d = 6, h = placa_apoio + 0.01);
            // apoios do ESP32 nas duas pontas (a placa apoia só na borda sem pinos)
            if (!placa_principal) for (xa = [[0, dk_x0 + dk_apoio], [dk_x0 + dk_c - dk_apoio, dk_x0 + dk_c + 0.5]]) {
                translate([xa[0], dk_y0 - 1.0 - 1.2, fundo - 0.01])
                    cube([xa[1] - xa[0], dk_l + 2.0 + 2.4, dk_pinos_h + 0.01]);
                for (yg = [dk_y0 - 1.0 - 1.2, dk_y1 + 1.0])
                    translate([xa[0], yg, fundo]) cube([xa[1] - xa[0], 1.2, dk_pinos_h + dk_pcb + 1.0]);
            }
            // trilhos do microSD
            if (!placa_principal) {
                for (yr = [sd_y0, sd_y0 + sd_l - 1.5])
                    translate([0, yr, fundo - 0.01]) cube([sd_x0 + sd_c, 1.5, sd_apoio_h + 0.01]);
                for (yg = [sd_y0 - 0.8 - 1.2, sd_y0 + sd_l + 0.8])
                    translate([0, yg, fundo]) cube([sd_x0 + sd_c * 0.6, 1.2, sd_apoio_h + sd_pcb + 0.8]);
            }
            if (alcas) for (lado = [0, 1]) alca(lado);
            if (bateria) bateria_apoios();
        }
        for (c = centros_pilares())
            translate([c[0], c[1], z_topo - 12]) cylinder(d = pilar_furo, h = 13);
        if (placa_principal)
            for (f = furos_placa()) translate([f[0], f[1], fundo + 0.6]) cylinder(d = 1.6, h = placa_apoio + 1);
        // abertura do USB-C
        translate([-parede - 1, usb_yc, usb_zc])
            rotate([0, 90, 0]) rotate([0, 0, 90])
                abertura_arred(usb_abert_l, usb_abert_h, parede + 1 + dk_x0 + 1);
        // abertura do cartão microSD + rebaixo para a unha
        translate([-parede - 1, sd_y0 + sd_l / 2, sd_zc])
            rotate([0, 90, 0]) rotate([0, 0, 90])
                abertura_arred(sd_abert_l, sd_abert_h, parede + 2);
        translate([-parede - 0.01, sd_y0 + sd_l / 2, sd_zc])
            rotate([0, 90, 0]) rotate([0, 0, 90])
                abertura_arred(sd_abert_l + 6, sd_abert_h + 5, 1.0);
        // furos das teclas laterais
        if (laterais) lat_tf() for (yy = lat_pos)
            translate([lat_W - 1, yy, lat_z]) rotate([0, 90, 0]) cylinder(d = lat_tecla_d + 0.8, h = parede + 2);
        // abertura do USB-C de carga (TP4056), na parede x = in_L
        if (bateria) translate([in_L - 1, carga_yc, carga_zc])
            rotate([0, 90, 0]) rotate([0, 0, 90])
                abertura_arred(usb_abert_l, usb_abert_h, parede + 2);
    }
}

// cantoneiras que seguram o suporte das pilhas, trilhos do TP4056 e guias do TPS63020
module bateria_apoios() {
    hg = 8;
    for (cx = [0, 1], cy = [0, 1]) {
        x = cx == 0 ? bat_x0 - guia : bat_x0 + bat_c + folga;
        y = cy == 0 ? bat_y0 - guia : bat_y0 + bat_l + folga;
        translate([x, cx == 0 ? (cy == 0 ? y : y - 7) : (cy == 0 ? y : y - 7), fundo - 0.01])
            cube([1.2, 8.2, hg]);
        translate([cx == 0 ? x : x - 7, y, fundo - 0.01]) cube([8.2, 1.2, hg]);
    }
    if (!placa_principal) {
        for (yr = [tp_y0, tp_y0 + tp_l - 1.5])
            translate([tp_x0 + 3, yr, fundo - 0.01]) cube([tp_c - 3, 1.5, tp_apoio + 0.01]);
        for (yg = [tp_y0 - guia, tp_y0 + tp_l + folga])
            translate([tp_x0 + tp_c * 0.4, yg, fundo]) cube([tp_c * 0.6 + 0.5, 1.2, tp_apoio + tp_pcb + 0.8]);
        for (yg = [tps_y0 - guia, tps_y0 + tps_l + folga])
            translate([tps_x0, yg, fundo]) cube([tps_c, 1.2, 2.5]);
    }
}

module alca(lado) {
    comp = alca_rasgo + 8;
    sai = 8;
    e = fundo + 1;
    x0 = lado == 0 ? -parede - sai : in_L + 0.5;   // a aba termina dentro da parede, sem entrar na caixa
    difference() {
        translate([x0, in_W / 2 - comp / 2, 0])
            caixa_arred(sai + parede - 0.5, comp, e, 2);
        translate([lado == 0 ? -parede - sai / 2 - 1.5 : in_L + parede + sai / 2 - 1.5,
                   in_W / 2 - alca_rasgo / 2, -1])
            cube([3, alca_rasgo, e + 2]);
    }
}

// ------------------------------------------------------------------
// Tampa (desenhada na posição montada; para imprimir, vira de cabeça para baixo)
// ------------------------------------------------------------------

module tampa() {
    difference() {
        union() {
            translate([-parede, -parede, z_topo])
                caixa_arred(ext_L, ext_W, tampa_e, raio_canto);
            // aba de encaixe (interrompida nos pilares)
            difference() {
                translate([folga, folga, z_topo - aba_h])
                    caixa_arred(in_L - 2 * folga, in_W - 2 * folga, aba_h + 0.01, max(raio_canto - parede - folga, 0.3));
                translate([folga + aba_e, folga + aba_e, z_topo - aba_h - 1])
                    cube([in_L - 2 * (folga + aba_e), in_W - 2 * (folga + aba_e), aba_h + 2]);
                cantos_pilares() translate([-folga - 0.5, -folga - 0.5, z_topo - aba_h - 1])
                    cube([pilar + 2 * folga + 1, pilar + 2 * folga + 1, aba_h + 2]);
            }
            translate([tela_x, tela_y, 0]) {
                // anel que centraliza o vidro da tela
                translate([0, 0, z_topo - tela_vidro_e])
                    difference() {
                        cylinder(d = tela_vidro_d + 2.0 + 2.4, h = tela_vidro_e + 0.01);
                        translate([0, 0, -1]) cylinder(d = tela_vidro_d + 2.0, h = tela_vidro_e + 2);
                    }
                for (p = posicoes_presilha())
                    translate([p[0], p[1], z_topo - tela_vidro_e - tela_pcb_e])
                        cylinder(d = 6, h = tela_vidro_e + tela_pcb_e + 0.01);
                for (p = posicoes_suporte())
                    translate([p[0], p[1], z_topo - sup_prof])
                        cylinder(d = 5, h = sup_prof + 0.01);
            }
            if (laterais) lat_tf() trilhos_laterais();
        }
        translate([tela_x, tela_y, 0]) {
            // janela da tela
            translate([0, 0, z_topo - 1]) cylinder(d = tela_janela_d, h = tampa_e + 2);
            // furo do EC11 (a rosca serve de mancal)
            translate([gx, gy, z_topo - 1]) cylinder(d = enc_bucha_d + 0.6, h = tampa_e + 2);
            // furos dos pinos dos botões
            for (p = posicoes_botoes())
                translate([p[0], p[1], z_topo - 1]) cylinder(d = pino_d + 0.8, h = tampa_e + 2);
            // furos-piloto M2 da presilha e do suporte
            for (p = posicoes_presilha())
                translate([p[0], p[1], z_topo - 10]) cylinder(d = 1.6, h = 10 + tampa_e - 0.6);
            for (p = posicoes_suporte())
                translate([p[0], p[1], z_topo - sup_prof - 1]) cylinder(d = 1.6, h = sup_prof + tampa_e - 0.6);
        }
        furos_parafusos(z_topo - aba_h - 1, tampa_e + aba_h + 2);
    }
}

// ------------------------------------------------------------------
// Moldura: fica sobre a tampa, esconde a engrenagem e segura o anel
// ------------------------------------------------------------------

module moldura() {
    difference() {
        translate([-parede, -parede, z_tampa]) caixa_arred(ext_L, ext_W, moldura_h, raio_canto);
        translate([tela_x, tela_y, z_tampa - 1]) {
            // vão do anel e do pinhão
            cylinder(r = r_bolso_anel, h = bolso_h + 1, $fn = 160);
            translate([gx, gy, 0]) cylinder(r = r_bolso_pin, h = bolso_h + 1);
            // abertura do anel
            cylinder(d = pegada_d + 0.8, h = moldura_h + 2, $fn = 160);
        }
        furos_parafusos(z_tampa - 1, moldura_h + 2);
        for (c = centros_pilares())
            translate([c[0], c[1], z_tampa + moldura_h - (parafuso_cabeca - parafuso_furo) / 2])
                cylinder(d1 = parafuso_furo, d2 = parafuso_cabeca, h = (parafuso_cabeca - parafuso_furo) / 2 + 0.01);
    }
}

// trilhos pendurados na tampa onde a plaquinha dos botões laterais entra por baixo
module trilhos_laterais() {
    for (lado = [0, 1]) {
        y = lado == 0 ? lat_y0 - 2.4 : lat_y1 - 2;
        difference() {
            translate([lat_xf - lat_placa_e - folga - 1.6, y, lat_zb + 2])
                cube([lat_placa_e + 2 * folga + 3.2, 4.4, z_topo - lat_zb - 2 + 0.01]);
            translate([lat_xf - lat_placa_e - folga, lado == 0 ? lat_y0 - 0.01 : lat_y1 - 2 - 1, lat_zb])
                cube([lat_placa_e + 2 * folga, 3.01, z_topo - lat_zb + 1]);
        }
    }
}

// tecla lateral: impressa em pé, com a aba na mesa
module tecla_lateral() {
    union() {
        if (lat_nub > 0.05) cylinder(d = 3, h = lat_nub);
        translate([0, 0, max(lat_nub, 0)]) {
            cylinder(d = lat_aba_d, h = lat_aba_e);
            translate([0, 0, lat_aba_e - 0.01]) {
                cylinder(d = lat_tecla_d, h = parede + lat_sai - 0.5 + 0.01);
                translate([0, 0, parede + lat_sai - 0.5]) cylinder(d1 = lat_tecla_d, d2 = lat_tecla_d - 1, h = 0.5);
            }
        }
    }
}

// ------------------------------------------------------------------
// Peças móveis
// ------------------------------------------------------------------

// anel giratório: impresso com os dentes na mesa
module anel() {
    difference() {
        union() {
            linear_extrude(eng_h) engrenagem2d(z_anel, eng_m, eng_folga);
            translate([0, 0, eng_h - 0.01]) cylinder(d = pegada_d, h = pegada_h, $fn = 160);
        }
        translate([0, 0, -1]) cylinder(d = anel_furo_d, h = eng_h + pegada_h + 2, $fn = 160);
        // chanfro de dentro, em cima
        translate([0, 0, eng_h + pegada_h - 1])
            cylinder(d1 = anel_furo_d, d2 = anel_furo_d + 2.4, h = 1.01, $fn = 160);
        // serrilhado para o dedo, só na parte que sai da moldura
        for (a = [0 : 360 / 72 : 359])
            rotate([0, 0, a]) translate([pegada_d / 2 + 0.2, 0, eng_h + moldura_pele + folga_v])
                cylinder(d = 1.4, h = pegada_h, $fn = 10);
    }
}

// pinhão no eixo do EC11: impresso deitado
module pinhao(extra = 0) {
    difference() {
        linear_extrude(pinhao_e) engrenagem2d(z_pinhao, eng_m, eng_folga + extra);
        translate([0, 0, -1])
            if (eixo_tipo == "D")
                intersection() {
                    cylinder(d = enc_eixo_d + 0.2, h = pinhao_e + 2);
                    translate([-(enc_eixo_d + 1) / 2, -(enc_eixo_d + 0.2) / 2, 0])
                        cube([enc_eixo_d + 1, enc_eixo_chato + 0.2, pinhao_e + 2]);
                }
            else
                cylinder(d = enc_eixo_d - 0.1, h = pinhao_e + 2);
    }
}

// pino que leva o aperto do anel até o push button: impresso em pé, aba na mesa
module pino() {
    union() {
        if (pino_baixo > 0.05) cylinder(d = pino_d, h = pino_baixo);
        translate([0, 0, max(pino_baixo, 0)]) {
            cylinder(d = pino_aba_d, h = pino_aba_e);
            translate([0, 0, pino_aba_e - 0.01]) {
                cylinder(d = pino_d, h = pino_cima - 0.5 + 0.01);
                translate([0, 0, pino_cima - 0.5]) cylinder(d1 = pino_d, d2 = pino_d - 1.0, h = 0.5);
            }
        }
    }
}

// ------------------------------------------------------------------
// Suporte dos 4 push buttons e do EC11 (preso embaixo da tampa)
// Desenhado com o centro da tela na origem e a face de cima em z = 0
// ------------------------------------------------------------------

module suporte_botoes() {
    difference() {
        union() {
            translate([0, 0, -suporte_e]) {
                difference() {
                    cylinder(r = sup_rout, h = suporte_e, $fn = 120);
                    translate([0, 0, -1]) cylinder(r = sup_rin, h = suporte_e + 2, $fn = 120);
                }
                // braço até o EC11
                hull() {
                    rotate([0, 0, lado_giratorio]) translate([sup_rin + 2, -(enc_corpo / 2 + 7), 0])
                        cube([1, enc_corpo + 14, suporte_e]);
                    translate([gx, gy, 0]) rotate([0, 0, lado_giratorio])
                        translate([-(enc_corpo / 2 + 7), -(enc_corpo / 2 + 7), 0])
                            cube([enc_corpo + 14, enc_corpo + 14, suporte_e]);
                }
            }
            // base embaixo de cada push button (o de cima fica mais para fora)
            for (p = posicoes_botoes()) translate([p[0], p[1], -suporte_e])
                rotate([0, 0, atan2(p[1], p[0])])
                    translate([-bt_corpo / 2 - 3, -bt_corpo / 2 - 3, 0]) cube([bt_corpo + 6, bt_corpo + 6, suporte_e]);
            // moldurinhas que posicionam cada push button
            for (p = posicoes_botoes()) translate([p[0], p[1], 0])
                rotate([0, 0, atan2(p[1], p[0])])
                    difference() {
                        translate([-bt_corpo / 2 - 1.0 - 1, -bt_corpo / 2 - 1.0 - 1, -0.01])
                            cube([bt_corpo + 2 * 1.0 + 2, bt_corpo + 2 * 1.0 + 2, 1.2]);
                        translate([-bt_corpo / 2 - 1.0, -bt_corpo / 2 - 1.0, -1])
                            cube([bt_corpo + 2 * 1.0, bt_corpo + 2 * 1.0, 3]);
                        // saída das pernas, que podem passar do corpo
                        for (s = [-1, 1]) translate([s * (bt_corpo / 2 + 0.5) - 1.5, -bt_corpo / 2 + 0.5, -1])
                            cube([3, bt_corpo - 1, 3]);
                    }
            // moldurinha do EC11
            translate([gx, gy, 0]) rotate([0, 0, lado_giratorio + 90])
                difference() {
                    translate([-enc_corpo / 2 - 1.0 - 1, -enc_corpo / 2 - 1.0 - 1, -0.01])
                        cube([enc_corpo + 2 * 1.0 + 2, enc_corpo + 2 * 1.0 + 2, 1.5]);
                    translate([-enc_corpo / 2 - 1.0, -enc_corpo / 2 - 1.0, -1])
                        cube([enc_corpo + 2 * 1.0, enc_corpo + 2 * 1.0, 3]);
                    // passagem das abas de metal
                    for (s = [-1, 1]) translate([s * (enc_corpo / 2 + 0.5) - 1.5, -2, -1]) cube([3, 4, 3]);
                }
        }
        // recorte para os pinos e os fios da tela (a parte dos pinos fica para cima, em +y)
        translate([-tela_aba_l / 2 - 1, tela_pcb_d / 2 - 2, -suporte_e - 1])
            cube([tela_aba_l + 2, tela_aba + 2, suporte_e + 4]);
        // furos das pernas dos push buttons (rasgos, para aceitar variação)
        for (p = posicoes_botoes()) translate([p[0], p[1], -suporte_e - 1])
            rotate([0, 0, atan2(p[1], p[0])])
                for (sx = [-1, 1]) translate([sx * bt_pernas_x / 2 - 1.2, -bt_pernas_y / 2 - 1.0, 0])
                    cube([2.4, bt_pernas_y + 2.0, suporte_e + 2]);
        // EC11: fileiras de pinos e abas de metal
        translate([gx, gy, -suporte_e - 1]) rotate([0, 0, lado_giratorio + 90]) {
            translate([-enc_pinos_a / 2 - 1, -enc_pinos_y - 0.8, 0]) cube([enc_pinos_a + 2, 1.6, suporte_e + 2]);
            translate([-enc_pinos_b / 2 - 1, enc_pinos_y - 0.8, 0]) cube([enc_pinos_b + 2, 1.6, suporte_e + 2]);
            for (s = [-1, 1]) translate([s * enc_abas_x - 0.8, -1.5, 0]) cube([1.6, 3, suporte_e + 2]);
        }
        // furos dos parafusos M2
        for (p = posicoes_suporte()) translate([p[0], p[1], -suporte_e - 1]) cylinder(d = 2.4, h = suporte_e + 2);
    }
}

module presilha_tela() {
    // barra que segura a placa da tela contra a tampa; impressa deitada
    comp = 2 * presilha_r + 7;
    l = 7;
    e = 2.4;
    rebaixo = tela_pcb_d - 6; // só as pontas encostam na placa (o meio tem peças)
    difference() {
        translate([-comp / 2, -l / 2, 0]) caixa_arred(comp, l, e, 2);
        for (s = [-1, 1]) translate([s * presilha_r, 0, -1]) cylinder(d = 2.4, h = e + 2);
        translate([-rebaixo / 2, -l / 2 - 1, e - 1.0]) cube([rebaixo, l + 2, 2]);
    }
}

// ------------------------------------------------------------------
// Peças compradas, só para a prévia
// ------------------------------------------------------------------

module fantasma_devkit(zona = true) {
    translate([dk_x0, dk_y0, dk_z]) {
        color("#1d4fa0") cube([dk_c, dk_l, dk_pcb]);
        translate([dk_c - modulo_c, (dk_l - modulo_l) / 2, dk_pcb]) {
            color("silver") cube([modulo_c - antena_c, modulo_l, 3.1]);
            color("#2b2b2b") translate([modulo_c - antena_c, 0, 0]) cube([antena_c, modulo_l, 0.8]);
        }
        color("silver") translate([-0.5, dk_l / 2 + usb_desvio - 4.5, dk_pcb]) cube([7.5, 9, 3.2]);
        color("#222") for (yy = dk_fila_y) translate([dk_pino_x(dk_pinos_n - 1) - dk_x0 - 1.27, yy - dk_y0 - 1.27, -barra_macho_h])
            cube([(dk_pinos_n - 1) * 2.54 + 2.54, 2.54, barra_macho_h]);
    }
    // zona da antena: sem metal em volta
    if (zona) color([0.2, 0.9, 0.3, 0.25])
        translate([dk_x0 + dk_c - antena_c, dk_y0 + (dk_l - modulo_l) / 2 - 3, dk_z - 3])
            cube([antena_c + 0.5, modulo_l + 6, 9]);
}

module fantasma_tela() {
    translate([tela_x, tela_y, z_topo - tela_vidro_e]) {
        color("#111") cylinder(d = tela_vidro_d, h = tela_vidro_e);
        color("#3b2a8a") translate([0, 0, tela_vidro_e - 0.01]) cylinder(d = tela_ativa_d, h = 0.05);
        translate([0, 0, -tela_pcb_e]) color("#1d4fa0") hull() {
            cylinder(d = tela_pcb_d, h = tela_pcb_e);
            translate([-tela_aba_l / 2, tela_pcb_d / 2 + tela_aba - 2, 0]) cube([tela_aba_l, 2, tela_pcb_e]);
        }
        color("#222") translate([-8.9, tela_pcb_d / 2 + tela_aba - 3.5, -tela_pcb_e - 8.5]) cube([17.8, 2.54, 8.5]);
    }
}

module fantasma_sd() {
    translate([sd_x0, sd_y0, sd_z]) {
        color("#1d4fa0") cube([sd_c, sd_l, sd_pcb]);
        color("silver") translate([0, (sd_l - sd_soquete_l) / 2, sd_pcb]) cube([15, sd_soquete_l, sd_soquete_h]);
        color("#333") translate([-sd_cartao_sai, (sd_l - 11) / 2, sd_pcb + 0.5]) cube([15, 11, 0.8]);
    }
}

module fantasma_bateria() {
    translate([bat_x0, bat_y0, fundo]) {
        color("#222") difference() {
            cube([bat_c, bat_l, bat_h - 2]);
            for (j = [0, 1]) translate([3, bat_l / 4 + j * bat_l / 2, bat_h / 2 + 1.5])
                rotate([0, 90, 0]) cylinder(d = 18.6, h = bat_c - 6);
        }
        for (j = [0, 1]) translate([(bat_c - 65) / 2, bat_l / 4 + j * bat_l / 2, bat_h / 2 + 1.5])
            rotate([0, 90, 0]) {
                color("#2a8f4a") cylinder(d = 18, h = 64);
                color("silver") translate([0, 0, 64]) cylinder(d = 8, h = 1);
            }
    }
    translate([tp_x0, tp_y0, tp_z]) {
        color("#1d4fa0") cube([tp_c, tp_l, tp_pcb]);
        color("silver") translate([tp_c - 7, tp_l / 2 - 4.5, tp_pcb]) cube([7.5, 9, 3.2]);
        color("#333") translate([6, 4, tp_pcb]) cube([5, 5, 1.5]);
    }
    translate([tps_x0, tps_y0, tps_z]) {
        color("#5b2a86") cube([tps_c, tps_l, 1.6]);
        color("#333") translate([tps_c / 2 - 2, tps_l / 2 - 2, 1.6]) cube([4, 4, tps_h - 1.6]);
    }
}

module fantasma_laterais() {
    color("#2e7d32") translate([lat_xf - lat_placa_e, lat_y0, lat_zb]) cube([lat_placa_e, lat_y1 - lat_y0, z_topo - 0.2 - lat_zb]);
    for (yy = lat_pos) translate([lat_xf, yy, lat_z]) rotate([0, 90, 0]) {
        color("#222") translate([-bt_corpo / 2, -bt_corpo / 2, 0]) cube([bt_corpo, bt_corpo, bt_h - 1.5]);
        color("#555") cylinder(d = 3.5, h = bt_h);
    }
}

module teclas_laterais_montadas() {
    for (yy = lat_pos) translate([lat_W - lat_aba_e - max(lat_nub, 0), yy, lat_z])
        rotate([0, 90, 0]) color("#e07b39") tecla_lateral();
}

module fantasma_placa() {
    difference() {
        color("#2e7d32") union() {
            translate([pp_x0, pp_y0, pp_z]) cube([pp_x1 - pp_x0, pp_y1 - pp_y0, placa_e]);
            // faixa de baixo, entre os pilares dos cantos (passam trilhas por baixo da fileira D23)
            translate([pilar + 0.5, pp_faixa_y0, pp_z]) cube([in_L - 2 * pilar - 1, pp_y0 - pp_faixa_y0 + 0.01, placa_e]);
        }
        for (f = furos_placa()) translate([f[0], f[1], pp_z - 1]) cylinder(d = 2.4, h = placa_e + 2);
    }
    zt = pp_z + placa_e;
    // barras fêmea do ESP32 e do microSD
    color("#111") {
        for (yy = dk_fila_y) translate([dk_pino_x(dk_pinos_n - 1) - 1.27, yy - 1.27, zt])
            cube([(dk_pinos_n - 1) * 2.54 + 2.54, 2.54, barra_femea_h]);
        translate([sd_x0 + sd_c - 2.54, sd_y0 + (sd_l - 9 * 2.54) / 2, zt]) cube([2.54, 9 * 2.54, barra_femea_h]);
    }
    // conectores dos cabos e peças pequenas (posições planejadas)
    for (c = conectores_placa()) color(c[4]) translate([c[1], c[2], zt]) cube([c[3][0], c[3][1], c[3][2]]);
}

// [nome, x, y, [tamanho x, y, z], cor] na placa principal: conectores e peças pequenas.
// J1 (fios da tela) fica logo acima da fileira EN do ESP32, entre o DevKit e o microSD;
// o anel (J2), os botões laterais (J3), a bateria e o divisor ficam depois da antena; as peças
// da tela (Q1, R3, R4, JP1), C1 e os fios do TPS63020 ficam no meio.
// Mesmas posições do docs/hardware/pcb/gerar_placa.py: mudou lá, mude aqui.
function conectores_placa() = [
    ["J1 fios", 9.87, 35.73, [17.78, 2.54, 1], "#c0392b"],
    ["R3", 27.65, 38.23, [2.54, 5.08, 3], "#888888"],
    ["Q1", 25.11, 45.23, [7.62, 2.54, 5], "#888888"],
    ["R4", 27.65, 49.73, [5.08, 2.54, 3], "#888888"],
    ["JP1", 25.11, 49.73, [2.54, 5.08, 6], "#ffd84a"],
    ["C1", 34.1, 48.85, [6.3, 6.3, 11], "#333333"],
    ["U4 fios", 26.73, 60.73, [7.62, 2.54, 1], "#c0392b"],
    ["JP2", 35.73, 60.73, [5.08, 2.54, 6], "#ffd84a"],
    ["J2", 58.23, 10.73, [17.78, 2.54, 6], "#eeeeee"],
    ["J3", 58.23, 18.73, [10.16, 2.54, 6], "#eeeeee"],
    ["R7", 58.23, 24.23, [2.54, 5.08, 3], "#d2b48c"],
    ["R6", 63.31, 24.23, [2.54, 5.08, 3], "#d2b48c"],
    ["R2", 78.73, 18.19, [2.54, 5.08, 3], "#d2b48c"],
    ["R1", 81.23, 23.73, [2.54, 10.54, 2.5], "#d2b48c"],
    ["J4", 73.81, 29.23, [5.08, 2.54, 6], "#eeeeee"],
    ["U3 fios", 68.73, 34.73, [10.16, 2.54, 1], "#c0392b"]];

// planta da placa principal vista de cima, com nomes (para desenhar a placa no KiCad)
module planta_placa() {
    t = 2.2;
    color("#2e7d32") difference() {
        union() {
            translate([pp_x0, pp_y0]) square([pp_x1 - pp_x0, pp_y1 - pp_y0]);
            translate([pilar + 0.5, pp_faixa_y0]) square([in_L - 2 * pilar - 1, pp_y0 - pp_faixa_y0 + 0.01]);
        }
        for (f = furos_placa()) translate(f) circle(d = 2.4);
    }
    // área sem cobre embaixo da antena do ESP32
    color("#f2a541") translate([dk_x0 + dk_c - 7, (dk_y0 + dk_y1) / 2 - 11]) square([12, 22]);
    color("#1d4fa0") {
        translate([dk_x0, dk_y0]) difference() { square([dk_c, dk_l]); translate([0.4, 0.4]) square([dk_c - 0.8, dk_l - 0.8]); }
        translate([sd_x0, sd_y0]) difference() { square([sd_c, sd_l]); translate([0.4, 0.4]) square([sd_c - 0.8, sd_l - 0.8]); }
        translate([tp_x0, tp_y0]) difference() { square([tp_c, tp_l]); translate([0.4, 0.4]) square([tp_c - 0.8, tp_l - 0.8]); }
        translate([tps_x0, tps_y0]) difference() { square([tps_c, tps_l]); translate([0.4, 0.4]) square([tps_c - 0.8, tps_l - 0.8]); }
    }
    color("#111") {
        for (yy = dk_fila_y, i = [0 : dk_pinos_n - 1]) translate([dk_pino_x(i), yy]) circle(d = 1.6, $fn = 16);
        for (i = [0 : 8]) translate([sd_x0 + sd_c - 1.27, sd_y0 + (sd_l - 9 * 2.54) / 2 + 1.27 + i * 2.54]) circle(d = 1.6, $fn = 16);
        for (c = conectores_placa()) translate([c[1], c[2]]) square([c[3][0], c[3][1]]);
    }
    color("#000") {
        translate([dk_x0 + 14, (dk_y0 + dk_y1) / 2 + 1]) text("U1 ESP32 DevKit (30 pinos)", size = t);
        translate([dk_x0 + 14, (dk_y0 + dk_y1) / 2 - 3]) text("USB <- parede esquerda", size = t * 0.8);
        translate([dk_pino_x(0) - 1, dk_fila_y[1] + 2]) text("EN", size = t * 0.7);
        translate([dk_pino_x(0) - 1, dk_fila_y[0] - 3.2]) text("D23", size = t * 0.7);
        translate([sd_x0 + 2, sd_y0 + sd_l / 2]) text("U2 microSD", size = t);
        translate([sd_x0 + 2, sd_y0 + sd_l / 2 - 4]) text("cartao <- parede", size = t * 0.8);
        translate([tps_x0 + 1, tps_y0 + tps_l / 2]) text("U4 TPS", size = t * 0.9);
        translate([tps_x0 + 1, tps_y0 + tps_l / 2 - 3.5]) text("63020", size = t * 0.9);
        translate([tp_x0 + 3, tp_y0 + tp_l / 2]) text("U3 TP4056", size = t);
        translate([tp_x0 + 3, tp_y0 + tp_l / 2 - 4]) text("USB-C -> parede direita", size = t * 0.8);
        for (c = conectores_placa()) translate([c[1], c[2] + c[3][1] + 0.6]) text(c[0], size = t * 0.6);
        legenda = ["Laranja: sem cobre (embaixo da antena do ESP32)",
                   "J1 tela (7 vias) · J2 anel: 4 botões + EC11 (7 vias) · J3 botões laterais (4 vias) · J4 bateria (JST-PH, 2 vias)",
                   "JP1 tela direto no 3V3 (fechado até a Parte 6) · JP2 bateria no 3V3 (ABERTO até a Parte 6)",
                   "C1 220 µF no 3V3 · R: R1 e R2 (divisor da bateria, 100k), R6 e R7 (volume, 10k)",
                   "TPS63020 colado embaixo do microSD · trilhas e passagens: pcb/impressao (rotear.py)"];
        for (i = [0 : len(legenda) - 1]) translate([pp_x0, pp_y0 - 4.5 - i * 3.2]) text(legenda[i], size = t * 0.65);
        translate([pp_x0, pp_y1 + 2]) text(str("Placa principal ", pp_x1 - pp_x0, " x ", pp_y1 - pp_y0,
            " mm · furos de 2,4 mm para parafusos M2 · vista de cima (lado dos componentes)"), size = t * 0.8);
    }
}

module fantasma_controles() {
    zs = z_topo - sup_prof;
    translate([tela_x, tela_y, zs]) {
        for (p = posicoes_botoes()) translate([p[0], p[1], 0]) {
            color("#222") translate([-bt_corpo / 2, -bt_corpo / 2, 0]) cube([bt_corpo, bt_corpo, bt_h - 1.5]);
            color("#555") cylinder(d = 3.5, h = bt_h);
        }
        translate([gx, gy, 0]) {
            color("#888") translate([-enc_corpo / 2, -enc_corpo / 2, 0]) cube([enc_corpo, enc_corpo, enc_corpo_h]);
            color("#bbb") translate([0, 0, enc_corpo_h]) cylinder(d = enc_bucha_d, h = enc_bucha_h);
            color("#ccc") translate([0, 0, enc_corpo_h]) cylinder(d = enc_eixo_d, h = eixo_max);
        }
    }
}

// ------------------------------------------------------------------
// Montagem
// ------------------------------------------------------------------

module pecas_moveis(sobe_anel = 0) {
    translate([tela_x, tela_y, 0]) {
        translate([0, 0, z_tampa + anel_b0 + sobe_anel]) color("#f2a541") anel();
        // gira o pinhão meio dente para encaixar nos dentes do anel
        translate([gx, gy, z_tampa + 0.3 + sobe_anel])
            rotate([0, 0, lado_giratorio + 180 - lado_giratorio * z_anel / z_pinhao + 180 / z_pinhao])
                color("#e07b39") pinhao();
        for (p = posicoes_botoes())
            translate([p[0], p[1], z_topo - pino_aba_e - pino_baixo + sobe_anel * 0.3]) color("#e07b39") pino();
    }
}

module montagem(sobe = 0) {
    // sobe > 0 afasta as camadas (vista explodida)
    color("#e8e4da") base();
    fantasma_devkit();
    fantasma_sd();
    if (bateria) fantasma_bateria();
    if (placa_principal) fantasma_placa();
    if (laterais) lat_tf() translate([sobe * 0.5, 0, 0]) teclas_laterais_montadas();
    translate([0, 0, sobe * 0.45]) {
        fantasma_tela();
        fantasma_controles();
        translate([tela_x, tela_y, z_topo - sup_prof]) color("#8fb3d9") suporte_botoes();
        translate([tela_x, tela_y, z_topo - tela_vidro_e - tela_pcb_e])
            rotate([180, 0, 0]) color("#8fb3d9") presilha_tela();
    }
    translate([0, 0, sobe]) {
        color("#d8d0c0") tampa();
        if (laterais) lat_tf() fantasma_laterais();
        pecas_moveis(sobe * 0.8);
        translate([0, 0, sobe * 2.2]) color("#cfc6b4") moldura();
    }
}

// tampa e moldura prontas para imprimir: face de fora na mesa
module tampa_para_imprimir() { translate([0, 0, z_tampa]) rotate([180, 0, 0]) tampa(); }
module moldura_para_imprimir() { translate([0, 0, z_tampa + moldura_h]) rotate([180, 0, 0]) moldura(); }

// ------------------------------------------------------------------
// Seleção
// ------------------------------------------------------------------

if (peca == "montagem") montagem(0);
else if (peca == "explodida") montagem(35);
else if (peca == "corte") difference() {
    montagem(0);
    translate([tela_x, -50, -1]) cube([200, 300, 200]);
}
else if (peca == "engrenagens") {   // anel e pinhão engrenados, vistos de cima
    color("#d8d0c0") tampa();
    pecas_moveis(0);
}
else if (peca == "planta_placa") planta_placa();
else if (peca == "base") base();
else if (peca == "tampa") tampa_para_imprimir();
else if (peca == "moldura") moldura_para_imprimir();
else if (peca == "anel") anel();
else if (peca == "pinhao") pinhao();
else if (peca == "pinhao_folgado") pinhao(pinhao_folga_extra);
else if (peca == "tecla_lateral") tecla_lateral();
else if (peca == "suporte_botoes") translate([0, 0, suporte_e]) suporte_botoes();
else if (peca == "pino") pino();
else if (peca == "presilha_tela") presilha_tela();
else if (peca == "placa_impressao") {
    // mostra todas as peças lado a lado (cada uma vira um STL separado)
    base();
    translate([ext_L + 6, in_W, 0]) tampa_para_imprimir();
    translate([2 * ext_L + 12, in_W, 0]) moldura_para_imprimir();
    translate([pegada_d / 2, -anel_ra - 8, 0]) anel();
    translate([pegada_d + pin_ra + 10, -pin_ra - 8, 0]) pinhao();
    for (i = [0 : 3]) translate([pegada_d + pin_ra + 10 + (i - 1.5) * 10, -2 * pin_ra - 16, 0]) pino();
    translate([pegada_d + 2 * pin_ra + 20 + sup_rout, -sup_rout - 5, suporte_e]) suporte_botoes();
    translate([2 * ext_L + 12 + ext_L / 2, -12, 0]) presilha_tela();
    if (laterais) for (i = [0 : 2]) translate([2 * ext_L + 12 + ext_L / 2 + (i - 1) * 12, -26, 0]) tecla_lateral();
}
