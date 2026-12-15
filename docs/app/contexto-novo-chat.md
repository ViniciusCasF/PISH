# Contexto para um novo chat · app mobile

> Resumo para começar o desenvolvimento do app do SoundWatch (PISH) num chat novo, em 07/12/2026. Os documentos completos estão em `docs/`. O `docs/06-app-mobile.md` e o `docs/10-interfaces-e-protocolos.md` são a base. Onde este resumo muda uma decisão antiga, ele diz isso.

> **Atualização de 07/12/2026:** a equipe trocou o Flutter por **React Native com Expo** ([ADR-015](../13-decisoes-de-arquitetura.md#adr-015--app-em-react-native-com-expo)). O app está em [`app/`](../../app/README.md), o servidor do spotDL em [`server/`](../../server/README.md) e o dispositivo simulado em [`tools/device-sim/`](../../tools/device-sim/README.md). A decisão do spotDL virou a [ADR-014](../13-decisoes-de-arquitetura.md#adr-014--protótipo-áudio-baixado-com-o-spotdl-atrás-de-um-provedor-trocável), e o que foi conferido sobre o spotDL e a API do Spotify está em [spotify-e-spotdl.md](spotify-e-spotdl.md).

## O projeto

**SoundWatch (PISH):** pulseira que guarda MP3 num cartão microSD e toca num fone Bluetooth, sem o celular. Equipe: Rammid Andrew, Vinicius Castro e Vitor Augusto.

- **Repositório e branch:** `ViniciusCasF/PISH`, branch **`DOC`**. O `main` não tem as mudanças recentes.
- **Regras do CLAUDE.md:** textos em pt-BR; identificadores em inglês; decisões novas registradas com o motivo.
- **Máquina da equipe:** Windows.
  - Já tem Flutter 3.32.8 (em `E:\flutter_windows_3.32.8-stable`), Android platform-tools, Node, Python 3.11/3.13 e o VS Code.
  - O app é testado num celular Android.

## O que o app precisa fazer (pedido da equipe em 07/12/2026)

1. **Login com o Spotify**, para ler as músicas curtidas e as playlists do usuário e deixar ele escolher as preferidas.
2. **Aba de busca:** encontrar músicas e playlists no catálogo do Spotify.
3. **Baixar as músicas com o spotDL** (decisão da equipe para o protótipo, ver abaixo).
4. **Gerenciar as músicas no dispositivo:** ver o que está na pulseira, enviar músicas novas e remover.

## Decisão sobre o spotDL (muda o ADR-001)

O `docs/02-analise-e-melhorias.md` (§3.1) e o ADR-001 do `docs/13-decisoes-de-arquitetura.md` dizem que o Spotify nunca é fonte de áudio. Em 07/12/2026, a equipe decidiu outra coisa para o **protótipo**:

- **A decisão:** o áudio vem do spotDL. Ele pega os dados da música no Spotify e baixa o áudio correspondente do YouTube.
- **Se o dispositivo for vendido:** a fonte troca para o Jamendo (ou outra com licença para uso offline).
- **Riscos que a equipe aceitou:**
  - direitos autorais;
  - termos do Spotify e do YouTube;
  - a chave da API do Spotify pode ser bloqueada.
- **O que fazer no código:**
  - Registrar essa decisão num ADR novo, que substitui o ADR-001 no protótipo.
  - Isolar o download num **provedor de áudio trocável** (ADR-002). O resto do app não pode depender do spotDL.
  - O uso fica restrito aos testadores da equipe.

## Pontos técnicos para conferir antes de programar

- **O spotDL não roda dentro do app.** Ele é um programa de linha de comando em Python que usa yt-dlp e ffmpeg. O caminho mais simples é um **servidor pequeno em Python** (por exemplo FastAPI) rodando no computador da equipe, na mesma rede Wi-Fi:
  - o app manda o link da música ou da playlist;
  - o servidor roda o spotDL;
  - o app baixa o MP3 do servidor e depois envia à pulseira.
- **Conferir o estado atual do spotDL:** a versão, como ele usa a API do Spotify e se está funcionando hoje (ele já teve problemas com limites da API).
- **API do Spotify em 2026:** o modo de desenvolvimento ficou restrito. A conta dona do app no Spotify Developer precisa ser Premium e há poucos usuários de teste (ver `docs/02-analise-e-melhorias.md` §3.2). Conferir os limites atuais na documentação oficial.
  - O login no app usa OAuth com PKCE, sem segredo guardado no app.
  - A equipe precisa criar o app no Spotify Developer e cadastrar o redirect URI.
- **A pulseira ainda não recebe músicas.** A Parte 4 do firmware (Wi-Fi, servidor HTTP e envio de arquivos) não começou.
  - O app deve falar com a pulseira pela API local descrita no `docs/10-interfaces-e-protocolos.md` §5 (modo de download).
  - Até o firmware ficar pronto, o app usa um **dispositivo simulado** (um servidor falso que imita essa API).
  - O BLE (§3 do mesmo documento) pode vir depois.

## Como a pulseira organiza as músicas hoje (firmware já pronto)

- Os MP3 ficam no cartão. **Cada pasta é uma playlist**, e a pulseira também mostra "Todas as músicas".
- Formatos que tocam: MP3, de preferência 44,1 kHz estéreo. Outras taxas e arquivos mono são convertidos.
- Nomes longos com acento funcionam (FAT32, UTF-8).
- Então o app deve gravar as músicas em pastas com o nome da playlist e arquivos `.mp3`.

## Tecnologia

- **App:** Flutter (decisão do `docs/06-app-mobile.md`), com o código em `app/` na raiz do repositório.
- **Servidor do spotDL:** em `server/` (ou outro nome que o chat decidir e documentar).
- **Telas mínimas:**
  - login;
  - biblioteca do Spotify (curtidas e playlists, com seleção das preferidas);
  - busca;
  - downloads (fila e progresso);
  - dispositivo (músicas e playlists na pulseira, enviar e remover).

## Onde parou o resto do projeto

- **Firmware:** Partes 0 a 3 concluídas. A Parte 5 (interface com playlists e tela de Bluetooth) tem o código pronto. Parte 4 (Wi-Fi) e Parte 6 (bateria) não começaram. Detalhes em `docs/hardware/README.md`.
- **Caixa 3D:** está em andamento em outro chat, em `docs/hardware/caixa-3d/`.
