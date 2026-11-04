# Firmware da SoundWatch

Projeto ESP-IDF da pulseira. Antes de desenvolver qualquer coisa, leia a [documentação oficial do hardware](../docs/hardware/README.md): o plano por partes, os pinos, os requisitos e as decisões estão lá.

## Estrutura

```text
firmware/
  CMakeLists.txt          projeto
  sdkconfig.defaults      configuração base: Bluetooth Clássico com A2DP, partição de app grande e console
  main/main.c             app_main: inicia a NVS, o Bluetooth e o console de testes
  components/
    dev_console/          console de testes no terminal (Parte 0)
    bt_audio/             busca, conexão A2DP e envio do áudio ao fone (Parte 1)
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
- Depois de mudar o `sdkconfig.defaults`, rode **ESP-IDF: Full Clean** e compile de novo.

## Comandos do console

| Comando | O que faz |
|---|---|
| `help` | Lista os comandos |
| `info` | Mostra o chip, os rádios, a flash, o MAC do Bluetooth e as versões do firmware e do ESP-IDF |
| `mem` | Mostra a memória livre |
| `restart` | Reinicia a placa |
| `bt_scan [all]` | Busca os fones por uns 10 s e lista nome, endereço e sinal. Com `all`, mostra todos os dispositivos, não só os de áudio |
| `bt_connect <n>` | Pareia e conecta ao fone número `n` da lista do `bt_scan`. Também aceita o endereço (`aa:bb:cc:dd:ee:ff`) |
| `bt_status` | Mostra a conexão, o fone salvo e se o tom está ligado |
| `bt_tone [on\|off]` | Liga ou desliga o tom de teste de 441 Hz no fone |
| `bt_disconnect` | Desconecta e pausa a reconexão automática até o próximo `bt_connect` ou até reiniciar |
| `bt_forget` | Esquece o fone salvo e o pareamento |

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

- [ ] 1.1 O `bt_scan` lista o fone com nome, endereço e sinal.
- [ ] 1.2 O `bt_connect` pareia e conecta.
- [ ] 1.3 O tom toca no fone.
- [ ] 1.4 A conexão volta sozinha depois do `restart` e depois de desligar e ligar o fone.
