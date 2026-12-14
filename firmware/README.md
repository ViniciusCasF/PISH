# Firmware da SoundWatch

Projeto ESP-IDF da pulseira. Antes de desenvolver qualquer coisa, leia a [documentação oficial do hardware](../docs/hardware/README.md): o plano por partes, os pinos, os requisitos e as decisões estão lá.

## Estrutura

```text
firmware/
  CMakeLists.txt          projeto
  sdkconfig.defaults      configuração base: Bluetooth Clássico com A2DP, Wi-Fi, partições e console
  partitions.csv          tabela de partições: app de 3 MB (Bluetooth + Wi-Fi não cabem em 1,5 MB)
  main/main.c             app_main: inicia a NVS, o Bluetooth e o console de testes
  components/
    dev_console/          console de testes no terminal (Parte 0)
    bt_audio/             busca, conexão A2DP e envio do áudio ao fone (Parte 1)
    storage/              cartão microSD por SPI e lista de músicas (Parte 2)
    player/               decodificação do MP3, buffer e controles (Parte 2)
      minimp3/            decodificador de MP3 de terceiros (domínio público), sem alterações
    display/              tela redonda GC9A01: texto com acentos, retângulos, círculos e anéis (Parte 3)
    hw_check/             teste da montagem: fios dos botões, do giratório e da tela (Parte 3)
    input/                botões e giro do giratório: clique, segurar e giro (Parte 3)
    transfer/             modo de download: Wi-Fi, API local na porta 8080 e envio de músicas (Parte 4)
    ui/                   interface: tela "Tocando", volume e os botões controlando a música (Partes 3 e 5)
  tools/make_fonts.py     gera as fontes da tela a partir da DejaVu Sans (precisa do Pillow)
  tools/transfer_host_test/  roda a API da Parte 4 no computador, contra o pish_client.py
```

Cada parte do plano vira um componente em `components/`, com o próprio cabeçalho em `include/`.

## Compilar e gravar no Windows (extensão ESP-IDF do VS Code)

Use o **ESP-IDF v6.1.0**, a versão fixada para a equipe.

> **O caminho da pasta não pode ter acento nem espaço.** O ESP-IDF no Windows não aceita esses caracteres: com o repositório em `C:\Repositórios\PISH`, a compilação falha logo na configuração, com erros como "Permission denied" e "kconfigs.in not found". Clone o repositório numa pasta como `C:\dev\PISH`.

1. Ligue o DevKit no USB com um cabo de dados. No Gerenciador de Dispositivos, ele aparece em "Portas (COM e LPT)" como **USB-SERIAL CH340 (COMx)**. Se não aparecer, instale o driver CH340.
2. No VS Code, abra a pasta `firmware` (Arquivo → Abrir Pasta), não a raiz do repositório.
3. Pela paleta de comandos (Ctrl+Shift+P):
   - **ESP-IDF: Set Espressif Device Target** → `esp32`;
   - **ESP-IDF: Select Port to Use** → a porta COM do CH340.
4. Rode **ESP-IDF: Build, Flash and Monitor** (ou o ícone de chama na barra de baixo). A primeira compilação demora alguns minutos. Quando a extensão perguntar o método de gravação ("Select flash method"), escolha **UART**: o DevKit grava pelo chip USB-serial CH340.
5. No monitor, aparece `soundwatch>`. Digite `help`, `info` e `mem`.

- Se a gravação mostrar "Failed to connect", segure o botão **BOOT** da placa enquanto aparecer "Connecting...".
- Se o monitor avisar que o terminal não aceita sequências de escape, os comandos funcionam do mesmo jeito.
- Para sair do monitor, use Ctrl+].
- Depois de mudar o `sdkconfig.defaults`, apague o arquivo `firmware\sdkconfig` e compile de novo. O **Full Clean** sozinho não basta: ele não apaga esse arquivo, e as opções novas não entram.

## Comandos do console

| Comando | O que faz |
|---|---|
| `help` | Lista os comandos |
| `info` | Mostra o chip, os rádios, a flash, o MAC do Bluetooth e as versões do firmware e do ESP-IDF |
| `mem` | Mostra a memória livre |
| `restart` | Reinicia a placa |
| `bt_scan [all]` | Busca os fones por uns 10 s e lista nome, endereço e sinal. Com `all`, mostra todos os dispositivos, não só os de áudio |
| `bt_connect <n>` | Pareia e conecta ao fone número `n` da lista do `bt_scan`. Também aceita o endereço (`aa:bb:cc:dd:ee:ff`) |
| `bt_status` | Mostra a conexão, o fone salvo, o tom, o modo do link, a potência, os pacotes que o link aceitou, a fila de envio, as pausas por fila cheia e a memória livre |
| `bt_tone [on\|off]` | Liga ou desliga o tom de teste de 441 Hz no fone |
| `bt_link [auto\|3m\|2m\|1m]` | Mostra ou muda a velocidade do link com o fone. `3m`: só funciona se o fone aceitar 3 Mbps (o Baseus Bowie MA10 não aceita; com ele, `auto` e `2m` dão no mesmo); `1m`: mais alcance, mas ocupa mais o rádio. Padrão: `2m` |
| `bt_power [max\|auto\|baixa]` | Mostra ou muda a potência de transmissão. `max`: fixa em +9 dBm (padrão); `auto`: de +3 a +9 dBm, o fone regula; `baixa`: 0 dBm, para testar de perto. Pode valer só na próxima conexão |
| `bt_signal [segundos]` | Mede a força do sinal do fone uma vez por segundo (padrão: 10 s). 0 dB = forte; quanto mais negativo, mais fraco |
| `bt_disconnect` | Desconecta e pausa a reconexão automática até o próximo `bt_connect` ou até reiniciar |
| `bt_forget` | Esquece o fone salvo e o pareamento |
| `sd_mount` / `sd_unmount` | Monta o cartão / desmonta antes de tirá-lo |
| `sd_info` | Mostra o modelo, o tamanho e o espaço livre do cartão |
| `sd_ls [pasta]` | Lista os arquivos do cartão |
| `sd_speed <arquivo>` | Lê um arquivo inteiro e mede a velocidade do cartão |
| `tracks` | Lista as músicas (`.mp3`) do cartão, numeradas |
| `playlists` | Lista as playlists: "Todas as músicas" e uma por pasta do cartão |
| `pl <n> [aleatorio]` | Toca a playlist `n`, em ordem ou aleatória |
| `rescan` | Monta o cartão, se preciso, e atualiza a lista de músicas |
| `play [n]` | Toca a música `n`. Sem número, continua a pausada ou retoma a última de onde parou |
| `pause` / `stop` | Pausa / para (o próximo `play` começa a música do início) |
| `next` / `prev` | Próxima / anterior (depois de 3 s, o `prev` volta ao começo da música atual) |
| `vol [0-100]` | Mostra ou muda o volume (fica salvo) |
| `radio [on\|off]` | Modo rádio (padrão: `on`): se o sinal cai por mais de 300 ms, a música segue o relógio e o trecho que o fone não recebeu é pulado. Com o sinal bom, nada é pulado. Com `off`, a música espera o sinal voltar |
| `status` | Mostra a música, o tempo, o formato, o buffer, os engasgos, o modo rádio (e quanto foi pulado sem sinal) e a pilha livre do player |
| `diag [segundos]` | Com a música (ou o `bt_tone`) tocando, mostra a cada segundo o áudio enviado, a fila do Bluetooth, o sinal, o buffer e os engasgos, e diz onde o áudio trava (padrão: 10 s) |
| `mp3_info <n> [full]` | Mostra o formato da música `n` e mede a velocidade de decodificação (com `full`, o arquivo inteiro). Só com a música parada |
| `input_test [segundos]` | Mostra os eventos dos botões (clique e segurar) e do giro do giratório, e no fim um resumo (padrão: 30 s) |
| `lcd_demo` | Desenha um exemplo da tela "Tocando": textos com acento, nome comprido cortado com "…", barra de tempo, círculos e anel |
| `ui [on\|off]` | Liga ou desliga a interface (botões controlando a música e tela "Tocando"). Desligada, os botões e a tela ficam livres para os testes |
| `lcd_girar` | Gira a imagem da tela 180°, para os pinos da tela para cima ou para baixo. Fica salvo |
| `hw_check` | Procura fios dos botões, do giratório, da tela e do cartão no GND, no 3V3 ou encostados uns nos outros. A tela e o cartão só entram se não estiverem funcionando. Não encoste em nada durante o teste |
| `pins [segundos]` | Mostra ao vivo cada botão (inclusive os laterais de volume, GPIO 34 e 36) e o giratório, e no fim diz quais responderam (padrão: 30 s) |
| `wifi_set <rede> [senha]` | Salva o Wi-Fi do modo de download (fica na NVS). Use aspas se o nome tiver espaço: `wifi_set "Minha Casa" senha123` |
| `wifi_info` | Mostra a rede salva |
| `dl_start` / `dl_stop` | Liga / desliga o modo de download (o mesmo que "Receber músicas" na tela). Ao ligar, mostra o endereço e o código de pareamento |
| `dl_status` | Estado do modo de download, músicas recebidas, velocidade de gravação, sinal do Wi-Fi e memória livre (agora e a mínima) |
| `dl_bench [MB]` | Grava um arquivo de teste no cartão do mesmo jeito que o envio grava e mede a velocidade (padrão: 4 MB). É o limite do lado da pulseira |
| `lcd_test [lento]` | Mostra uma sequência de cores na tela para conferir a ligação. Com `lento`, usa o SPI a 1 MHz (normal: 20 MHz), para ver se fios longos estragam o sinal |

## Validar a Parte 0

- [x] Compila sem erros.
- [x] Grava no DevKit.
- [x] O `info` mostra "ESP32", Bluetooth Clássico "sim" e Flash 4 MB.
- [x] O `info` mostra a versão do ESP-IDF (v6.1, anotada na pendência P-04).

## Testar a Parte 1

Antes de começar:

- Desligue o Bluetooth do celular, para o fone não conectar nele.
- Coloque o fone no modo de pareamento. Na maioria dos fones, é segurar o botão de ligar até a luz piscar em duas cores.

Roteiro:

1. Grave o firmware e abra o monitor. No começo do log deve aparecer `Bluetooth ligado com o nome "SoundWatch"`.
2. `bt_scan`. A busca leva de 10 a 40 s, porque depois de achar os aparelhos ela ainda lê os nomes. O seu fone deve aparecer na lista. Se não aparecer, rode `bt_scan all` para ver tudo o que foi encontrado.
3. `bt_connect 1` (ou o número do seu fone na lista). Deve aparecer `Conectado` e `Fone salvo`.
4. `bt_tone on`. Em 1 ou 2 s, o fone toca um apito contínuo, perto da nota lá. Desligue com `bt_tone off`.
5. `restart`. Depois de uns 2 s, o log mostra `Conectando a ...` e `Conectado a ...`, sem digitar nada.
6. Com a placa ligada, desligue o fone. O log mostra que a conexão caiu. Ligue o fone de novo: a pulseira reconecta em até 10 s.
7. `bt_status` e `mem`. Anote a memória livre com o Bluetooth ligado.

Se der problema:

- **O fone não aparece:** confira se ele está no modo de pareamento, e não só ligado.
- **Não conecta:** o fone pode estar conectado ao celular. Desligue o Bluetooth do celular e tente de novo.
- **"O pareamento falhou":** o fone esqueceu a pulseira (por exemplo, depois de ser resetado). Rode `bt_forget`, coloque o fone no modo de pareamento e conecte de novo.
- **O tom falha ou picota:** aproxime o fone da placa e mande o log para a equipe.

Validação (marque também as caixas da Parte 1 na [documentação oficial](../docs/hardware/README.md#parte-1--conexão-com-o-fone)):

- [x] 1.1 O `bt_scan` lista o fone com nome, endereço e sinal.
- [x] 1.2 O `bt_connect` pareia e conecta.
- [x] 1.3 O tom toca no fone.
- [x] 1.4 A conexão volta sozinha depois do `restart` e depois de desligar e ligar o fone.

## Testar a montagem da Parte 3

Para conferir os fios antes do firmware dos botões e da tela. Não precisa apagar o `sdkconfig`.

1. Grave o firmware (**Build, Flash and Monitor**).
2. **`hw_check`**, sem encostar em nada. Ele procura fios no GND, no 3V3 ou encostados uns nos outros, e mostra se o cartão montou. Se aparecer algum problema, desligue o USB, corrija e rode de novo.
3. **`pins`**. Durante 30 s, aperte cada botão (direita, esquerda, cima e baixo), o clique do giratório, e gire o giratório para a direita e depois para a esquerda. Cada toque aparece na hora, e no fim o resumo diz o que respondeu e o que conferir.
4. **`lcd_test`**. A tela fica vermelha, verde, azul, branca e preta, e por fim dividida em quatro: branco em cima à esquerda, vermelho em cima à direita, verde embaixo à esquerda e azul embaixo à direita. Anote o que viu.
5. **Cartão:** `tracks` e `play 1`, para ver que continua tocando.
6. Me mande a saída do `hw_check`, o resumo do `pins` e o que a tela mostrou.

Se o `lcd_test` rodar antes do `hw_check`, os fios da tela ficam de fora do `hw_check`: rode `restart` e depois o `hw_check`.

## Testar a Parte 3

### 3.2 e 3.3 Botões e giratório

1. Rode `git pull origin DOC`, compile e grave (`idf.py -p COM7 build flash monitor` no terminal do ESP-IDF). No log do começo deve aparecer `Botões prontos.`
2. Rode `input_test`. Durante 30 s: em cada botão da frente, um clique e segure por 1 s; depois gire o giratório 5 cliques no sentido horário e 5 no anti-horário. Cada evento aparece na hora.
3. No resumo, os quatro botões e o giratório devem ter a marca `ok`, e o giratório deve mostrar 5 cliques em cada sentido.

- [x] 3.2 Os quatro botões da frente dão clique e segurar, sem eventos falsos (21/11/2026).
- [x] 3.3 Cada clique do giro conta 1, horário positivo e anti-horário negativo, sem perder cliques girando rápido.

### 3.4 Tela: texto e formas

1. Rode `git pull origin DOC` e `idf.py -p COM7 build flash monitor`.
2. Rode `lcd_demo`. A tela mostra, de cima para baixo: "Tocando · 3 de 12" pequeno e cinza; "Canção do Exílio" grande e branco; um nome comprido cortado com "…"; a barra de tempo laranja com uma bolinha, 1:23 e 3:20; um círculo laranja com o símbolo de pausa; e um anel fino na borda.
3. Confira os acentos (ç, ã, í, ú), se as letras estão nítidas e se os círculos estão redondos.
4. Se a imagem aparecer de cabeça para baixo na posição em que você olha a tela, rode `lcd_girar`. Ele gira 180° e guarda a posição.

- [x] 3.4 Textos com acento, corte com "…" e formas aparecem certos na tela (21/11/2026).

### 3.5 Os botões controlam a música

Com a interface ligada (ela liga sozinha ao iniciar), a tela mostra "Tocando" e os botões seguem o mapa de controles (RH-18):

| Botão | O que faz |
|---|---|
| Direita | Próxima música |
| Esquerda | Anterior (depois de 3 s, volta ao começo da atual) |
| Cima | Tocar / pausar |
| Baixo (segurar) | Abre o volume: gire para mudar (horário aumenta, de 5 em 5). Fecha com um toque no baixo |

1. Rode `git pull origin DOC` e `idf.py -p COM7 build flash monitor`. No log do começo deve aparecer `Interface pronta.`
2. Conecte o fone e aperte o **cima**: a música começa e a tela mostra o nome, o número, a barra andando e o ícone de pausa.
3. Teste cada botão da tabela, inclusive o volume para cima e para baixo.
4. **Pronto quando** (Parte 3): dá para tocar a lista só pelos botões, sem o terminal, com a tela mostrando a faixa.

Os testes da tela (`lcd_test`, `lcd_demo`) continuam funcionando: o desenho de teste fica até você apertar um botão. Como a interface liga a tela ao iniciar, o `hw_check` não testa mais os fios da tela; eles já foram conferidos.

- [x] 3.5 Os botões controlam a música e a tela mostra a faixa, sem o terminal (22/11/2026).

## Testar a Parte 5

1. Crie pastas no cartão, cada uma com algumas músicas (cada pasta vira uma playlist). Músicas soltas na raiz ficam só em "Todas as músicas".
2. Rode `git pull origin DOC` e `idf.py -p COM7 build flash monitor`. No log deve aparecer `N músicas no cartão, em M playlists`. Pelo terminal, `playlists` lista as playlists e `pl <número>` toca uma.
3. A tela começa na lista de **playlists**:

| Tela | Girar | Cima (toque) | Cima (segurar) | Baixo (toque) |
|---|---|---|---|---|
| Playlists | Move a seleção | Abre a playlist | Toca a playlist em ordem aleatória | Vai para "Tocando" |
| Músicas da playlist | Move a seleção | Toca a partir desta música | Começa por esta música, o resto aleatório | Volta às playlists |
| Tocando | — | Tocar / pausar | — | Volta à lista da playlist |

Em qualquer tela: as **laterais** são próxima e anterior; **segurar o baixo** abre o volume (fecha com um toque no baixo); **segurar o clique do giratório por 5 s** abre o Bluetooth. Sem mexer por 10 s, as listas voltam para "Tocando" se houver música tocando ou pausada.

4. **Bluetooth:** segure o clique do giratório 5 s. A tela busca os fones por uns 10 s e mostra quantos achou. Gire para ver cada fone (nome, sinal, e "conectado" no que estiver em uso), clique no giratório para conectar e use o baixo para voltar. Depois de conectar, a tela volta sozinha. Durante a busca, a música pode engasgar.

- [ ] 5.2 As playlists, as músicas, "Tocando" e o volume funcionam só pelos botões.
- [ ] 5.2a A tela do Bluetooth encontra e conecta o fone sem o computador.

## Testar a Parte 4

O app ainda usa o simulador; aqui o teste é pelo script `tools/device-sim/pish_client.py`, no computador, na mesma rede Wi-Fi da pulseira.

1. **Partições novas:** a Parte 4 trocou a tabela de partições (app de 3 MB). Apague o arquivo `firmware/sdkconfig` antes de compilar, para ele ser gerado de novo a partir do `sdkconfig.defaults`. Na primeira gravação, o `idf.py flash` grava a tabela nova; o fone, o volume e a posição salvos continuam (a NVS ficou no mesmo lugar). No fim do build, anote o tamanho do app (linha `... binary size ...`) e se a IRAM coube.
2. **Cartão:** `dl_bench` mede a gravação no cartão. Anote os KB/s: é o teto da velocidade do envio.
3. **Wi-Fi:** `wifi_set "nome da rede" senha`. Serve o Wi-Fi de casa ou o hotspot do celular (2,4 GHz).
4. **Modo de download:** na tela, gire até o último item da lista de playlists, **Receber músicas**, e confirme (ou use `dl_start`). A tela mostra "Conectando ao Wi-Fi..." e depois o **código** de 6 dígitos e o **endereço** (por exemplo `192.168.0.10:8080`). A música pausa enquanto o modo está ligado.
5. **Script:** no computador, na pasta `tools/device-sim`:

```powershell
python pish_client.py --host 192.168.0.10:8080 info
python pish_client.py --host 192.168.0.10:8080 --code 123456 send "C:\Musicas\Treino\*.mp3" --playlist Treino
python pish_client.py --host 192.168.0.10:8080 --code 123456 list
```

O `send` mostra o tempo e os KB/s de cada música e o total. Durante o envio, `dl_status` mostra a velocidade de gravação e a **memória mínima**: anote as duas.

6. **Queda no meio:** durante um `send` grande, desligue o Wi-Fi do computador por uns segundos, religue e rode o mesmo `send` de novo. As músicas que já chegaram respondem `already_present`, e a que caiu continua de onde parou.
7. **Sair:** o baixo na tela "Receber músicas" (ou `dl_stop`) desliga o Wi-Fi. As músicas novas aparecem nas playlists (a pasta é a playlist escolhida no `--playlist`).

- [ ] 4.1 Conecta ao Wi-Fi salvo pelo `wifi_set`.
- [ ] 4.3 `info` e `state` respondem; o `state` mostra o espaço livre.
- [ ] 4.4 10 músicas chegam, uma queda no meio é retomada e o SHA-256 confere.
- [ ] 4.5 `rm` e `rmplaylist` apagam, e a lista do cartão fica certa.
- [ ] 4.6 O modo fecha pelo baixo, pelo app e sozinho depois de 10 min sem pedidos.
- [ ] Todas as músicas recebidas tocam depois de sair do modo.

Se a memória mínima do `dl_status` ficar abaixo de uns 20 KB, ou a placa reiniciar no meio do envio, avise: há como liberar memória (ver a Parte 4 no `docs/hardware/README.md`).

## Testar a Parte 2

### Antes de começar

1. **Desligue o USB** e ligue o módulo microSD no ESP32. Os pinos do módulo podem ter os dois nomes, o de SPI e o de SDIO:

   | Módulo microSD | ESP32 |
   |---|---|
   | 3V | 3V3 (nunca no 5V) |
   | GND | GND |
   | CLK | GPIO 18 |
   | DO (ou DAT0, D0) | GPIO 5 (trocado com o CS em 12/12/2026) |
   | CMD (ou DI) | GPIO 23 |
   | D3 (ou DAT3, CS) | GPIO 19 |

   Use fios curtos (até uns 15 cm). Os outros pinos do módulo ficam soltos: D1 e D2 (DAT1 e DAT2) só servem no modo SDIO, e o DET (detecção do cartão) é opcional. Confira: cada um dos GPIO 18, 5, 23 e 19 recebe exatamente um fio. Se o módulo tiver um pino 5V ou VIN, deixe solto também.
2. **Prepare o cartão** no computador:
   - formatado em FAT32 (cartões acima de 32 GB vêm em exFAT e precisam ser formatados);
   - com o `1.mp3` e mais 2 ou 3 músicas em MP3, 44,1 kHz, estéreo. O cartão pode ter outros arquivos: o firmware só lê os `.mp3`, nunca apaga nem formata o cartão, e procura em até 3 níveis de pastas (até 200 músicas);
   - para a subparte 2.5: uma música em 48 kHz (dá para exportar no Audacity) e um arquivo estragado, por exemplo um `.txt` renomeado para `ruim.mp3`.
3. **Apague o arquivo `firmware\sdkconfig`** antes de compilar. Esta parte liga opções novas: CPU a 240 MHz e nomes longos com acento. Se esquecer, a compilação para com a mensagem "Apague o arquivo firmware/sdkconfig".
4. Compile e grave (**Build, Flash and Monitor**).

### Roteiro

1. No log do começo devem aparecer `Cartão montado em /sdcard` e `N músicas no cartão`.
2. **2.1:** `sd_info`, `sd_ls` e `sd_speed 1.mp3`. Anote a velocidade: precisa passar de 40 KB/s, e o normal é bem mais.
3. **2.2:** `tracks` e `mp3_info 1`. Confira a taxa, os canais e a duração. A linha "Decodificou" diz quantas vezes mais rápido que o tempo real o ESP32 decodifica: precisa passar de 2.
4. **2.3:** conecte o fone (o salvo na Parte 1 conecta sozinho) e rode `play 1`. A música toca no fone. Rode `status` algumas vezes: "Engasgos" deve ficar em 0.
5. **2.4:** teste `pause`, `play`, `next`, `prev`, `vol 40`, `vol 90` e `stop`.
6. **2.5:**
   - a música em 48 kHz toca na velocidade certa (nem lenta nem rápida);
   - o arquivo estragado é pulado, com o aviso `Pulando ruim.mp3`;
   - tire o cartão com a música tocando: o log mostra `O cartão parou de responder` e o player para. Recoloque e rode `rescan`.
7. **2.6:** toque uma música por mais de 15 s e rode `restart`. Depois de ligar, `play` continua perto de onde parou (até 10 s antes).
8. **Pronto quando:** `play 1` e deixe a lista inteira tocar. No fim, o `status` deve mostrar 0 engasgos.
9. Me mande o resultado de `sd_speed 1.mp3`, `mp3_info 1`, `status` (com a pilha livre) e `mem`.

### Se der problema

- **O cartão não montou ao ligar** ("Cartão não encontrado"): tire o USB por alguns segundos e ligue de novo (o reinício pelo monitor não desliga o cartão). Se não resolver, rode `sd_mount` e veja a mensagem: "não está em FAT32" é formatação; "Cartão não encontrado" é contato, então rode `hw_check` (com o cartão sem montar, ele testa os fios do cartão também) e confira o cartão encaixado e os fios 3V, GND, CLK (18), DO (19), CMD (23) e D3 (5) com o multímetro, de pino a pino. Depois que montar, `rescan` atualiza a lista.

- **"Cartão não encontrado":** confira os fios e se o módulo está no 3V3. Teste fios mais curtos ou outro cartão.
- **"não está em FAT32"** (no log, `failed to mount card (13)`): o cartão está em exFAT ou NTFS, que o ESP-IDF não lê. Copie para o computador o que quiser guardar, porque formatar apaga tudo, e formate em FAT32:
  - **até 32 GB:** no Explorador de Arquivos, clique com o botão direito no cartão, **Formatar**, sistema de arquivos **FAT32**, **Formatação rápida**;
  - **acima de 32 GB:** o Windows não oferece FAT32. Use um cartão de 16 a 32 GB ou um programa de formatação FAT32 de terceiros.
- **Avisos que podem ser ignorados:** `gpio: conflict found for GPIO[5]` (o pino do CS continua reservado depois de uma tentativa de montagem que falhou), `cmd=52` e `cmd=5 ... command not supported` (o driver testando se é um cartão SDIO) e `L2CAP ... unknown PSM: 23` (o fone tentando abrir o controle remoto AVRCP, que é a subparte opcional 1.5).
- **Mini travadas:** com a música tocando, rode `diag 20` e me mande a tabela. Ela separa as três causas: buffer do player zerado (cartão ou MP3), fila crescendo (rádio) ou tudo normal na placa (perda no ar ou no fone). Repita com `bt_tone on` no lugar da música: se o tom também travar, o cartão e o MP3 estão descartados.
- **Engasgos:** me mande o `status` e o `sd_speed`.
- **`l2cab is_cong_cback_context`:** o link com o fone congestionou (sinal fraco). O firmware segura o envio para a fila do Bluetooth não tomar a memória e, se ela não esvaziar em 3 s, reinicia o envio (no log, `Reiniciando o envio do áudio`). Ao voltar para perto, o som deve voltar sozinho. O `bt_status` mostra quantas vezes isso aconteceu.
- **`malloc failed ... btc_media_aa_prep_sbc_2_send`:** não deve mais aparecer. Se aparecer, me mande o log e o `bt_status`.
- **Alcance curto:** a antena do ESP32 é a ponta do módulo com a trilha em zigue-zague, do lado oposto ao conector USB. Deixe essa ponta livre: para fora da placa de suporte e da protoboard, longe dos fios, do módulo microSD, de metal e da mão. O firmware já transmite com +9 dBm, o máximo do ESP32. Para alcançar mais, teste `bt_link 1m`.
- **Comparar posições da antena:** deixe o fone sempre no mesmo lugar (por exemplo, a 2 m) e rode `bt_signal` em cada situação: na placa de suporte, fora dela, girando a placa, com `bt_link 1m`. Fica a que der a média mais perto de 0 dB.
- **A música toca lenta, rápida ou com chiado:** me mande o `mp3_info` dela.

### Validação

- [x] 2.1 O cartão monta, o `sd_ls` lista os arquivos e o `sd_speed` mede a velocidade.
- [x] 2.2 O `mp3_info` mostra a taxa, os canais e a duração do `1.mp3`.
- [x] 2.3 A música toca no fone sem engasgar.
- [x] 2.4 `play`, `pause`, `next`, `prev` e `vol` funcionam.
- [x] 2.5 A música em 48 kHz toca certa, o arquivo estragado é pulado e a retirada do cartão para o player sem travar.
- [x] 2.6 Depois do `restart`, o `play` continua de onde parou.
