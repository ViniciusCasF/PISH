// SoundWatch · caixa de demonstração (protótipo impresso em 3D)
// Versão 1 · 06/12/2026 · OpenSCAD 2021.01 ou mais novo
//
// Caixa com as peças que a equipe tem hoje (ESP32 DevKit, tela GC9A01 1,28",
// breakout microSD, 4 botões em cruz e o encoder EC11 no meio).
// Energia só pelo USB-C (a bateria entra na Parte 6).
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
// montagem e explodida são só para ver; o resto vira STL
peca = "montagem"; // [montagem, explodida, base, tampa, tecla, botao_giratorio, presilha_tela, placa_impressao]

/* [Impressão FDM] */
folga = 0.3;          // folga de encaixe entre peças impressas e as placas
parede = 2.0;         // espessura das paredes da base
fundo = 2.0;          // espessura do fundo da base
tampa_e = 2.0;        // espessura da tampa. Até ~3 mm a porca do EC11 ainda pega na rosca
raio_canto = 3.0;     // arredondamento dos cantos de fora
aba_e = 1.2;          // aba de encaixe por baixo da tampa (espessura)
aba_h = 3.0;          // aba de encaixe por baixo da tampa (altura)
pilar = 7.0;          // lado dos pilares dos cantos (parafusos da tampa)
pilar_furo = 2.5;     // furo-piloto para parafuso M3 auto-atarraxante em PLA
parafuso_furo = 3.4;  // furo do parafuso na tampa
parafuso_cabeca = 6.2;// escareado da cabeça do parafuso (cabeça chata M3)
alcas = true;         // abas com rasgo no fundo para passar uma tira de velcro de 20 mm
alca_rasgo = 22;      // largura do rasgo da alça (tira de 20 mm + folga)

/* [ESP32 DevKit (USB-C, CH340C, ESP32-WROOM-32)] */
dk_c = 55.0;          // MEDIR COM PAQUÍMETRO · comprimento total da placa (incluindo o módulo, se passar da borda)
dk_l = 28.5;          // MEDIR COM PAQUÍMETRO · largura da placa
dk_pcb = 1.6;         // MEDIR COM PAQUÍMETRO · espessura da placa
dk_topo_h = 3.5;      // MEDIR COM PAQUÍMETRO · peça mais alta em cima da placa (módulo ou USB-C)
dk_pinos_h = 11.0;    // MEDIR COM PAQUÍMETRO · espaço embaixo da placa: pinos do header + fios soldados
dk_apoio = 1.5;       // MEDIR COM PAQUÍMETRO · borda livre de pinos em cada ponta (a placa apoia aí)
usb_z = 1.6;          // MEDIR COM PAQUÍMETRO · altura do centro do USB-C acima da face de cima da placa
usb_desvio = 0.0;     // MEDIR COM PAQUÍMETRO · desvio do USB-C em relação ao centro da largura
usb_abert_l = 13.0;   // MEDIR COM PAQUÍMETRO · largura do plugue do cabo USB-C (a capa de borracha)
usb_abert_h = 7.5;    // MEDIR COM PAQUÍMETRO · altura do plugue do cabo USB-C
modulo_l = 18.0;      // módulo ESP32-WROOM-32 (só para a prévia)
modulo_c = 25.5;
antena_c = 6.5;       // ponta do módulo com a antena (sem cobre), só para a prévia

/* [Tela redonda GC9A01 1,28"] */
tela_vidro_d = 36.0;  // MEDIR COM PAQUÍMETRO · diâmetro do painel (vidro)
tela_vidro_e = 2.0;   // MEDIR COM PAQUÍMETRO · espessura do painel (vidro + luz de fundo)
tela_ativa_d = 32.4;  // área que acende (datasheet do painel 1,28")
tela_janela_d = 33.4; // abertura na tampa: área ativa + 1 mm
tela_pcb_d = 39.0;    // MEDIR COM PAQUÍMETRO · diâmetro da placa do módulo
tela_pcb_e = 1.6;     // MEDIR COM PAQUÍMETRO · espessura da placa do módulo
tela_aba = 6.0;       // MEDIR COM PAQUÍMETRO · quanto a parte dos 7 pinos passa do círculo da placa
tela_traseira_h = 10.0; // MEDIR COM PAQUÍMETRO · altura atrás da placa (pinos do header + fios)
presilha_x = 23.0;    // distância do centro da tela até os pinos da presilha (fica fora da placa)

/* [Breakout microSD (Adafruit 4682 ou compatível)] */
sd_c = 23.0;          // MEDIR COM PAQUÍMETRO · comprimento, na direção em que o cartão entra
sd_l = 19.0;          // MEDIR COM PAQUÍMETRO · largura
sd_pcb = 1.6;         // MEDIR COM PAQUÍMETRO · espessura da placa
sd_soquete_h = 1.9;   // MEDIR COM PAQUÍMETRO · altura do soquete do cartão acima da placa
sd_soquete_l = 14.0;  // largura do soquete (só para a prévia)
sd_traseira_h = 6.0;  // MEDIR COM PAQUÍMETRO · fios soldados por cima da placa
sd_apoio_h = 3.0;     // altura dos trilhos embaixo da placa (solda dos pinos)
sd_cartao_sai = 2.5;  // MEDIR COM PAQUÍMETRO · quanto o cartão encaixado passa da borda da placa
sd_abert_l = 14.0;    // abertura do cartão na parede (cartão tem 11 mm)
sd_abert_h = 4.0;

/* [Encoder EC11 e botões] */
enc_corpo = 12.5;     // MEDIR COM PAQUÍMETRO · lado do corpo do EC11
enc_corpo_h = 6.5;    // MEDIR COM PAQUÍMETRO · da placa até a face de montagem (onde começa a rosca)
enc_bucha_d = 7.0;    // rosca M7 do EC11
enc_bucha_h = 5.0;    // MEDIR COM PAQUÍMETRO · comprimento da rosca
enc_porca_h = 2.0;    // MEDIR COM PAQUÍMETRO · espessura da porca
enc_eixo_d = 6.0;     // diâmetro do eixo
enc_eixo_chato = 4.5; // MEDIR COM PAQUÍMETRO · espessura do eixo no lado chato (eixo em D)
enc_eixo_c = 15.0;    // MEDIR COM PAQUÍMETRO · comprimento do eixo a partir da face de montagem
eixo_tipo = "D";      // [D, estriado] eixo com lado chato ou serrilhado
bt_corpo = 6.0;       // MEDIR COM PAQUÍMETRO · lado do corpo do push button
bt_h = 5.0;           // MEDIR COM PAQUÍMETRO · altura do botão, da placa até o topo da parte que afunda
cruz_r = 15.24;       // centro do giratório até cada botão (6 furos de 2,54 mm na placa perfurada)
placa_bt = 40.0;      // placa perfurada dos botões (quadrada)
placa_bt_e = 1.6;     // MEDIR COM PAQUÍMETRO · espessura da placa perfurada
placa_bt_furo = 2.54; // distância do furo de fixação até a borda da placa
placa_bt_traseira_h = 4.0; // solda e fios embaixo da placa dos botões
tecla_d = 7.0;        // diâmetro da tecla impressa (parte que aparece)
tecla_aba_d = 11.0;   // aba da tecla, que segura por dentro da tampa
tecla_aba_e = 1.2;
tecla_sobra = 2.0;    // quanto a tecla sai acima da tampa
giratorio_d = 16.0;   // diâmetro do botão giratório impresso

$fn = 64;

// ------------------------------------------------------------------
// Contas (não precisa mexer daqui para baixo)
// ------------------------------------------------------------------

gap_bt = enc_corpo_h; // a face de montagem do EC11 encosta na tampa

// Planta: x = comprimento (USB-C e cartão na parede x = 0, antena em x = in_L)
//         y = largura (tela perto de y = 0, cruz de botões perto de y = in_W)
in_L = max(dk_c + 1.0, placa_bt + 2 * pilar + 2, tela_pcb_d + 2, 2 * presilha_x + 8);
tela_x = in_L / 2;
margem_aba = aba_e + folga + 0.5;  // afasta as peças da aba de encaixe da tampa
tela_y = margem_aba + tela_aba + tela_pcb_d / 2;
cruz_x = in_L / 2;
cruz_y = tela_y + tela_pcb_d / 2 + 3 + placa_bt / 2;
in_W = cruz_y + max(placa_bt / 2 + 1, cruz_r + tecla_aba_d / 2 + margem_aba + 0.5);

// ESP32 embaixo da cruz, sem bater no pilar do canto
dk_x0 = 0.5;
dk_y1 = min(cruz_y + dk_l / 2, in_W - pilar - 0.5);
dk_y0 = dk_y1 - dk_l;
dk_z = fundo + dk_pinos_h;      // face de baixo da placa
// microSD embaixo da tela, com o cartão virado para a parede x = 0
sd_x0 = 0.5;
sd_y0 = tela_y - sd_l / 2;
sd_z = fundo + sd_apoio_h;

pilha_cruz = gap_bt + placa_bt_e + placa_bt_traseira_h;
pilha_dk = dk_pinos_h + dk_pcb + dk_topo_h;
pilha_tela = tela_vidro_e + tela_pcb_e + tela_traseira_h;
pilha_sd = sd_apoio_h + sd_pcb + max(sd_soquete_h, sd_traseira_h);
in_H = max(pilha_cruz + pilha_dk, pilha_tela + pilha_sd) + 1.5;
z_topo = fundo + in_H;          // topo da parede = face de baixo da tampa

ext_L = in_L + 2 * parede;
ext_W = in_W + 2 * parede;
ext_H = fundo + in_H + tampa_e;

usb_zc = dk_z + dk_pcb + usb_z;
usb_yc = (dk_y0 + dk_y1) / 2 + usb_desvio;
sd_zc = sd_z + sd_pcb + sd_soquete_h / 2;

tecla_pino = (gap_bt - bt_h) - tecla_aba_e - 0.1; // pino embaixo da aba até encostar no botão

giratorio_base = max(enc_bucha_h - tampa_e, enc_porca_h) + 0.8; // altura da base do giratório acima da tampa
giratorio_furo = (enc_eixo_c - tampa_e) - giratorio_base - 0.5;
giratorio_h = giratorio_furo + 2.0;

echo(str("SoundWatch · caixa externa: ", ext_L, " x ", ext_W, " x ", ext_H, " mm (comprimento x largura x altura)"));
echo(str("Interno: ", in_L, " x ", in_W, " x ", in_H, " mm"));
echo(str("Tecla: pino de ", tecla_pino, " mm · giratório: ", giratorio_h, " mm de altura"));
if (tecla_pino < 0)
    echo("AVISO: o push button é mais alto que o corpo do EC11. Diminua tecla_aba_e, use botões mais baixos ou calce a placa do giratório.");
if (giratorio_furo < 5)
    echo("AVISO: sobra pouco eixo acima da tampa para o giratório. Confira enc_eixo_c.");
if (usb_zc - usb_abert_h / 2 < fundo + 1)
    echo("AVISO: a abertura do USB-C invade o fundo da caixa.");
if (enc_bucha_h - tampa_e < enc_porca_h * 0.6)
    echo("AVISO: a tampa está grossa demais para a porca do EC11 pegar na rosca.");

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

function posicoes_teclas() = [[cruz_r, 0], [-cruz_r, 0], [0, cruz_r], [0, -cruz_r]];

function furos_placa_bt() = [for (i = [-1, 1], j = [-1, 1])
    [i * (placa_bt / 2 - placa_bt_furo), j * (placa_bt / 2 - placa_bt_furo)]];

// ------------------------------------------------------------------
// Base
// ------------------------------------------------------------------

module base() {
    difference() {
        union() {
            // casca
            difference() {
                translate([-parede, -parede, 0])
                    caixa_arred(ext_L, ext_W, z_topo, raio_canto);
                translate([0, 0, fundo])
                    caixa_arred(in_L, in_W, in_H + 1, max(raio_canto - parede, 0.5));
            }
            // pilares dos cantos
            cantos_pilares() cube([pilar, pilar, z_topo]);
            // apoios do ESP32 nas duas pontas (a placa apoia só na borda sem pinos)
            for (xa = [[0, dk_x0 + dk_apoio], [dk_x0 + dk_c - dk_apoio, in_L]]) {
                translate([xa[0], dk_y0 - folga - 1.2, fundo - 0.01])
                    cube([xa[1] - xa[0], dk_l + 2 * folga + 2.4, dk_pinos_h + 0.01]);
                // guias laterais
                for (yg = [dk_y0 - folga - 1.2, dk_y1 + folga])
                    translate([xa[0], yg, fundo]) cube([xa[1] - xa[0], 1.2, dk_pinos_h + dk_pcb + 1.0]);
            }
            // trilhos do microSD
            for (yr = [sd_y0, sd_y0 + sd_l - 1.5])
                translate([0, yr, fundo - 0.01]) cube([sd_x0 + sd_c, 1.5, sd_apoio_h + 0.01]);
            for (yg = [sd_y0 - folga - 1.2, sd_y0 + sd_l + folga])
                translate([0, yg, fundo]) cube([sd_x0 + sd_c * 0.6, 1.2, sd_apoio_h + sd_pcb + 0.8]);
            // alças para a tira de velcro
            if (alcas) for (lado = [0, 1]) alca(lado);
        }
        // furos-piloto dos parafusos da tampa
        for (c = centros_pilares())
            translate([c[0], c[1], z_topo - 12]) cylinder(d = pilar_furo, h = 13);
        // abertura do USB-C
        translate([-parede - 1, usb_yc, usb_zc])
            rotate([0, 90, 0]) rotate([0, 0, 90])
                abertura_arred(usb_abert_l, usb_abert_h, parede + 1 + dk_x0 + 0.01 + 1);
        // abertura do cartão microSD + rebaixo para a unha
        translate([-parede - 1, sd_y0 + sd_l / 2, sd_zc])
            rotate([0, 90, 0]) rotate([0, 0, 90])
                abertura_arred(sd_abert_l, sd_abert_h, parede + 2);
        translate([-parede - 0.01, sd_y0 + sd_l / 2, sd_zc])
            rotate([0, 90, 0]) rotate([0, 0, 90])
                abertura_arred(sd_abert_l + 6, sd_abert_h + 5, 1.0);
    }
}

// retângulo de cantos arredondados, extrudado no eixo z (centrado em x e y)
module abertura_arred(l, h, prof) {
    r = min(h / 2 - 0.01, 2);
    translate([-l / 2, -h / 2, 0]) caixa_arred(l, h, prof, r);
}

module alca(lado) {
    comp = alca_rasgo + 8;
    sai = 8;
    e = fundo + 1;
    x0 = lado == 0 ? -parede - sai : in_L + parede - raio_canto;
    difference() {
        translate([x0, in_W / 2 - comp / 2, 0])
            caixa_arred(sai + raio_canto, comp, e, 2);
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
            // anel que centraliza o vidro da tela
            translate([tela_x, tela_y, z_topo - tela_vidro_e])
                difference() {
                    cylinder(d = tela_vidro_d + folga * 2 + 2.4, h = tela_vidro_e + 0.01);
                    translate([0, 0, -1]) cylinder(d = tela_vidro_d + folga * 2, h = tela_vidro_e + 2);
                }
            // pinos da presilha da tela
            for (s = [-1, 1])
                translate([tela_x + s * presilha_x, tela_y, z_topo - tela_vidro_e - tela_pcb_e])
                    cylinder(d = 6, h = tela_vidro_e + tela_pcb_e + 0.01);
            // pinos da placa dos botões
            for (f = furos_placa_bt())
                translate([cruz_x + f[0], cruz_y + f[1], z_topo - gap_bt])
                    cylinder(d = 5, h = gap_bt + 0.01);
        }
        // janela da tela, com chanfro por fora
        translate([tela_x, tela_y, z_topo - 1]) cylinder(d = tela_janela_d, h = tampa_e + 2);
        translate([tela_x, tela_y, z_topo + tampa_e - 1.0])
            cylinder(d1 = tela_janela_d, d2 = tela_janela_d + 2.4, h = 1.01);
        // furo do EC11
        translate([cruz_x, cruz_y, z_topo - 1]) cylinder(d = enc_bucha_d + 0.4, h = tampa_e + 2);
        // furos das teclas
        for (p = posicoes_teclas())
            translate([cruz_x + p[0], cruz_y + p[1], z_topo - 1])
                cylinder(d = tecla_d + 2 * folga, h = tampa_e + 2);
        // furos dos parafusos, escareados por fora
        for (c = centros_pilares()) {
            translate([c[0], c[1], z_topo - aba_h - 1]) cylinder(d = parafuso_furo, h = tampa_e + aba_h + 2);
            translate([c[0], c[1], z_topo + tampa_e - (parafuso_cabeca - parafuso_furo) / 2])
                cylinder(d1 = parafuso_furo, d2 = parafuso_cabeca, h = (parafuso_cabeca - parafuso_furo) / 2 + 0.01);
        }
        // furos-piloto M2 da presilha e da placa dos botões
        for (s = [-1, 1])
            translate([tela_x + s * presilha_x, tela_y, z_topo - 10]) cylinder(d = 1.6, h = 10 + tampa_e - 0.6);
        for (f = furos_placa_bt())
            translate([cruz_x + f[0], cruz_y + f[1], z_topo - gap_bt - 1]) cylinder(d = 1.6, h = gap_bt + tampa_e - 0.6);
    }
}

// ------------------------------------------------------------------
// Peças pequenas
// ------------------------------------------------------------------

module tecla() {
    // impressa em pé, com a aba na mesa
    union() {
        if (tecla_pino > 0.05) cylinder(d = 3.5, h = tecla_pino);
        translate([0, 0, max(tecla_pino, 0)]) {
            cylinder(d = tecla_aba_d, h = tecla_aba_e);
            translate([0, 0, tecla_aba_e - 0.01]) {
                cylinder(d = tecla_d, h = tampa_e + tecla_sobra - 0.6 + 0.01);
                translate([0, 0, tampa_e + tecla_sobra - 0.6])
                    cylinder(d1 = tecla_d, d2 = tecla_d - 1.2, h = 0.6);
            }
        }
    }
}

module botao_giratorio() {
    // impresso de cabeça para baixo: o topo fica na mesa
    difference() {
        union() {
            cylinder(d = giratorio_d - 1.2, h = 0.6);
            translate([0, 0, 0.6]) cylinder(d = giratorio_d, h = giratorio_h - 0.6);
        }
        // serrilhado para o dedo
        for (a = [0 : 360 / 24 : 359])
            rotate([0, 0, a]) translate([giratorio_d / 2 + 0.3, 0, 1.5]) cylinder(d = 1.6, h = giratorio_h, $fn = 12);
        // marca de posição no topo
        translate([0, giratorio_d / 2 - 3, -0.01]) cylinder(d = 1.6, h = 0.6, $fn = 16);
        // furo do eixo
        translate([0, 0, giratorio_h - giratorio_furo])
            if (eixo_tipo == "D")
                intersection() {
                    cylinder(d = enc_eixo_d + 0.2, h = giratorio_furo + 0.01);
                    translate([-(enc_eixo_d + 1) / 2, -(enc_eixo_d + 0.2) / 2 + 0.0, 0])
                        cube([enc_eixo_d + 1, enc_eixo_chato + 0.2, giratorio_furo + 0.01]);
                }
            else
                cylinder(d = enc_eixo_d - 0.1, h = giratorio_furo + 0.01);
    }
}

module presilha_tela() {
    // barra que segura a placa da tela contra a tampa; impressa deitada
    comp = 2 * presilha_x + 7;
    l = 7;
    e = 2.4;
    rebaixo = tela_pcb_d - 6; // só as pontas encostam na placa (o meio tem peças)
    difference() {
        translate([-comp / 2, -l / 2, 0]) caixa_arred(comp, l, e, 2);
        for (s = [-1, 1]) translate([s * presilha_x, 0, -1]) cylinder(d = 2.4, h = e + 2);
        translate([-rebaixo / 2, -l / 2 - 1, e - 1.0]) cube([rebaixo, l + 2, 2]);
    }
}

// ------------------------------------------------------------------
// Peças compradas, só para a prévia
// ------------------------------------------------------------------

module fantasma_devkit() {
    translate([dk_x0, dk_y0, dk_z]) {
        color("#1d4fa0") cube([dk_c, dk_l, dk_pcb]);
        // módulo WROOM, com a antena na ponta x = dk_c
        translate([dk_c - modulo_c, (dk_l - modulo_l) / 2, dk_pcb]) {
            color("silver") cube([modulo_c - antena_c, modulo_l, 3.1]);
            color("#2b2b2b") translate([modulo_c - antena_c, 0, 0]) cube([antena_c, modulo_l, 0.8]);
        }
        // USB-C
        color("silver") translate([-0.5, dk_l / 2 + usb_desvio - 4.5, dk_pcb]) cube([7.5, 9, 3.2]);
        // pinos
        color("#222") for (yy = [1.27, dk_l - 1.27 - 2.54])
            translate([dk_c / 2 - 24, yy, -8.5]) cube([48, 2.54, 8.5]);
    }
    // zona da antena: sem metal em volta
    color([0.2, 0.9, 0.3, 0.25])
        translate([dk_x0 + dk_c - antena_c, dk_y0 + (dk_l - modulo_l) / 2 - 3, dk_z - 3])
            cube([antena_c + dk_x0 + 0.4, modulo_l + 6, 9]);
}

module fantasma_tela() {
    translate([tela_x, tela_y, z_topo - tela_vidro_e]) {
        color("#111") cylinder(d = tela_vidro_d, h = tela_vidro_e);
        color("#3b2a8a") translate([0, 0, tela_vidro_e - 0.01]) cylinder(d = tela_ativa_d, h = 0.05);
        translate([0, 0, -tela_pcb_e]) color("#1d4fa0") hull() {
            cylinder(d = tela_pcb_d, h = tela_pcb_e);
            translate([-10, -tela_pcb_d / 2 - tela_aba, 0]) cube([20, 2, tela_pcb_e]);
        }
        color("#222") translate([-8.9, -tela_pcb_d / 2 - tela_aba + 1, -tela_pcb_e - 8.5]) cube([17.8, 2.54, 8.5]);
    }
}

module fantasma_sd() {
    translate([sd_x0, sd_y0, sd_z]) {
        color("#1d4fa0") cube([sd_c, sd_l, sd_pcb]);
        color("silver") translate([0, (sd_l - sd_soquete_l) / 2, sd_pcb]) cube([15, sd_soquete_l, sd_soquete_h]);
        color("#333") translate([-sd_cartao_sai, (sd_l - 11) / 2, sd_pcb + 0.5]) cube([15, 11, 0.8]);
    }
}

module fantasma_cruz() {
    zp = z_topo - gap_bt - placa_bt_e;
    translate([cruz_x, cruz_y, 0]) {
        color("#2e7d32") translate([-placa_bt / 2, -placa_bt / 2, zp]) cube([placa_bt, placa_bt, placa_bt_e]);
        // EC11
        translate([0, 0, zp + placa_bt_e]) {
            color("#888") translate([-enc_corpo / 2, -enc_corpo / 2, 0]) cube([enc_corpo, enc_corpo, gap_bt]);
            color("#bbb") translate([0, 0, gap_bt]) cylinder(d = enc_bucha_d, h = enc_bucha_h);
            color("#ccc") translate([0, 0, gap_bt]) cylinder(d = enc_eixo_d, h = enc_eixo_c);
            color("#999") translate([0, 0, gap_bt + tampa_e]) cylinder(d = 10, h = enc_porca_h, $fn = 6);
        }
        // push buttons
        for (p = posicoes_teclas())
            translate([p[0], p[1], zp + placa_bt_e]) {
                color("#222") translate([-bt_corpo / 2, -bt_corpo / 2, 0]) cube([bt_corpo, bt_corpo, bt_h - 1.5]);
                color("#555") cylinder(d = 3.5, h = bt_h);
            }
    }
}

module montagem(sobe = 0) {
    // sobe > 0 afasta as camadas (vista explodida)
    color("#e8e4da") base();
    fantasma_devkit();
    fantasma_sd();
    translate([0, 0, sobe * 0.5]) {
        fantasma_tela();
        fantasma_cruz();
        translate([tela_x, tela_y, z_topo - tela_vidro_e - tela_pcb_e])
            rotate([180, 0, 0]) color("#f2a541") presilha_tela();
    }
    translate([0, 0, sobe]) {
        color("#d8d0c0") tampa();
        for (p = posicoes_teclas())
            translate([cruz_x + p[0], cruz_y + p[1], z_topo - tecla_aba_e - max(tecla_pino, 0) + sobe * 0.3])
                color("#f2a541") tecla();
        translate([cruz_x, cruz_y, z_topo + tampa_e + giratorio_base + giratorio_h + sobe * 0.6])
            rotate([180, 0, 0]) color("#f2a541") botao_giratorio();
    }
}

// tampa pronta para imprimir: face de fora na mesa
module tampa_para_imprimir() {
    translate([0, 0, z_topo + tampa_e]) rotate([180, 0, 0]) tampa();
}

// ------------------------------------------------------------------
// Seleção
// ------------------------------------------------------------------

if (peca == "montagem") montagem(0);
else if (peca == "explodida") montagem(40);
else if (peca == "base") base();
else if (peca == "tampa") tampa_para_imprimir();
else if (peca == "tecla") tecla();
else if (peca == "botao_giratorio") botao_giratorio();
else if (peca == "presilha_tela") presilha_tela();
else if (peca == "placa_impressao") {
    base();
    translate([ext_L + 8 + parede, 0, 0]) translate([0, in_W, 0]) tampa_para_imprimir();
    for (i = [0 : 3]) translate([-parede + 8 + i * 14, -parede - 12, 0]) tecla();
    translate([-parede + 66, -parede - 12, 0]) botao_giratorio();
    translate([ext_L + 8 + parede + ext_L / 2, ext_W + 12, 0]) presilha_tela();
}
