# Firmware da SoundWatch

Projeto ESP-IDF da pulseira. Antes de desenvolver qualquer coisa, leia a [documentação oficial do hardware](../docs/hardware/README.md): o plano por partes, os pinos, os requisitos e as decisões estão lá.

## Estrutura

```text
firmware/
  CMakeLists.txt          projeto
  sdkconfig.defaults      configuração base: Bluetooth Clássico com A2DP, partição de app grande e console
  main/main.c             app_main: inicia a NVS e o console de testes
  components/
    dev_console/          console de testes no terminal (Parte 0)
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

## Validar a Parte 0

- [ ] Compila sem erros.
- [ ] Grava no DevKit.
- [ ] O `info` mostra "ESP32", Bluetooth Clássico "sim" e Flash 4 MB.
- [ ] O `info` mostra a versão do ESP-IDF. Anote na pendência P-04 da documentação oficial.
