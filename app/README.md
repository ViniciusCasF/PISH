# App do SoundWatch (protótipo)

App em **React Native com Expo** (SDK 58, TypeScript) para Android ([ADR-015](../docs/13-decisoes-de-arquitetura.md#adr-015--app-em-react-native-com-expo)). Ele:

- faz **login com o Spotify** (OAuth com PKCE, sem segredo no app) e mostra as **músicas curtidas** e as **playlists**, com a estrela ☆ para marcar as **preferidas**;
- tem uma aba de **busca** no catálogo do Spotify;
- **baixa as músicas** pelo [servidor de áudio](../server/README.md) do computador da equipe (spotDL, [ADR-014](../docs/13-decisoes-de-arquitetura.md#adr-014--protótipo-áudio-baixado-com-o-spotdl-atrás-de-um-provedor-trocável));
- **gerencia a pulseira:** mostra o que está no cartão, envia e remove músicas e playlists. Cada playlist é uma pasta do cartão.

## Como as peças se falam

```text
 Celular (app)                 Computador da equipe                      Pulseira
 ─────────────                 ────────────────────                      ────────
 Spotify (login, biblioteca,
 busca) ◄──── internet

 "baixar faixa X" ──────────►  servidor de áudio (server/, porta 8700)
                               └─ spotDL → YouTube Music → MP3
 MP3 ◄──────────────────────── GET /files/X

 envio em blocos ───────────────────────────────────────────────────────► API local (porta 8080)
                               (até a Parte 4: tools/device-sim/ faz      docs/10 §5 e §5.8
                                o papel da pulseira, no mesmo computador)
```

Tudo na mesma rede Wi-Fi. O app só conhece a interface `AudioProvider` (`src/audio/provider.ts`): trocar o spotDL pelo Jamendo é mudar o servidor (ou escrever outro provedor), sem mexer nas telas.

## O que a equipe precisa fazer fora do código

### 1. Criar o app no Spotify Developer

1. Entre em <https://developer.spotify.com/dashboard> com a conta que vai ser a **dona do app**. Ela precisa ter **Spotify Premium ativo** (regra de 2026; se o Premium acabar, o app para de funcionar).
2. **Create app:**
   - *App name:* SoundWatch (protótipo); *App description:* qualquer texto.
   - *Redirect URIs:* adicione `soundwatch://spotify-auth` (build de desenvolvimento). Se for usar o Expo Go, adicione também o URI que o app mostra em **Ajustes** (algo como `exp://192.168.0.10:8081/--/spotify-auth`; ele muda quando o IP do computador muda).
   - *Which API/SDKs:* marque **Web API**.
   - Aceite os termos e salve.
3. Em **Settings**, copie o **Client ID**. O *Client secret* **não** vai no app.
4. Em **User Management**, cadastre cada testador (nome e e-mail da conta Spotify). O limite é **5 usuários**; quem não estiver na lista recebe "acesso negado".

Detalhes e limites atuais: [docs/app/spotify-e-spotdl.md](../docs/app/spotify-e-spotdl.md).

### 2. Instalar o servidor de áudio no computador

Python, spotDL, ffmpeg e Deno: passo a passo em [server/README.md](../server/README.md#instalar-windows-uma-vez).

### 3. Preparar o celular Android

- Ative as **opções do desenvolvedor** e a **depuração USB** (para a build de desenvolvimento), ou instale o **Expo Go** pela Play Store (para o teste rápido).
- Celular e computador **na mesma rede Wi-Fi** (rede de convidados costuma isolar os aparelhos; prefira a de casa ou o hotspot do celular).

## Rodar o app

Pré-requisito: **Node.js 20 ou mais novo** (a equipe já tem o Node).

```powershell
cd app
npm install
copy .env.example .env
```

Edite o `.env` com o Client ID e os endereços (o servidor de áudio e o simulador mostram o endereço ao iniciar). Tudo isso também dá para mudar depois no app, em **Ajustes** (⚙).

### Opção A: Expo Go (mais rápido, sem compilar)

```powershell
npx expo start
```

Abra o Expo Go no celular e leia o QR code. O login do Spotify funciona se o redirect URI `exp://...` mostrado em **Ajustes** estiver cadastrado no painel do Spotify. Bom para mexer nas telas.

### Opção B: build de desenvolvimento (recomendada para o login)

Usa o redirect fixo `soundwatch://spotify-auth`. Precisa do **Android Studio** (com o Android SDK e o JDK 17 que vêm com ele) e do celular ligado no USB:

```powershell
npx expo run:android
```

A primeira compilação demora (uns 10 minutos). Depois, `npx expo start` basta enquanto só o código TypeScript mudar.

### Opção C: APK instalado no celular (sem o computador para abrir o app)

O APK é o app de verdade: abre sem o Expo Go e sem o `npx expo start`. O login usa o redirect fixo `soundwatch://spotify-auth`, que não muda com o IP. O computador continua necessário só para o **servidor de áudio** (spotDL).

O build é feito na nuvem do Expo (EAS), sem o Android Studio. O plano grátis tem uma fila e um limite de builds por mês, que dá folga para o protótipo.

1. Crie uma conta grátis em <https://expo.dev/signup>.
2. No PowerShell:

   ```powershell
   cd C:\app_pish\PISH\app
   npx eas-cli@latest login
   npx eas-cli@latest build --platform android --profile preview
   ```

   - **"Would you like to automatically create an EAS project?"** → `Y`. Isso grava o `projectId` no `app.json`; pode enviar essa mudança ao GitHub.
   - **"Generate a new Android Keystore?"** → `Y`. O Expo guarda a chave que assina o app; use sempre a mesma conta para gerar as próximas versões.
   - O build leva de 10 a 30 minutos (a maior parte é espera na fila). No fim, aparecem um link e um QR code.
3. No celular, abra o link, baixe o `.apk` e instale. O Android pede para permitir a instalação de "fontes desconhecidas" pelo navegador: permita.
4. Abra o app **SoundWatch** e, em **Ajustes**, preencha o Client ID do Spotify, o servidor de áudio e a pulseira. O `.env` do computador **não** vai para o build na nuvem.
5. Confira se `soundwatch://spotify-auth` está cadastrado no app do Spotify Developer (em Redirect URIs) e toque em **Entrar com o Spotify**.

Para uma versão nova do app: aumente o `versionCode` em `app.json` (1, 2, 3...) e rode o `build` de novo. O APK novo instala por cima do antigo, mantendo os ajustes e o login.

### Fluxo para testar tudo no computador da equipe

Em três terminais:

```powershell
# 1. servidor de áudio (ou com $env:AUDIO_PROVIDER="fake" para testar sem baixar)
cd server; .venv\Scripts\activate; python -m soundwatch_server

# 2. pulseira simulada (até a Parte 4 do firmware)
cd tools\device-sim; ..\..\server\.venv\Scripts\activate; python device_sim.py --card cartao --pairing-code 123456

# 3. app
cd app; npx expo start
```

No app:

1. **Ajustes:** confira o Client ID, o endereço do servidor (toque em "Salvar e testar") e o da pulseira, com o código `123456`.
2. **Entrar com o Spotify.**
3. **Biblioteca** ou **Busca:** toque em ⤓ numa música (ou "Enviar a playlist inteira") e escolha a pasta.
4. **Pulseira:** "Conectar". Com a pulseira conectada, o que chega ao celular vai direto para ela (dá para desligar em Ajustes).
5. **Downloads:** acompanhe cada música: na fila → no servidor → baixando para o celular → enviando → na pulseira.
6. Abra a pasta `tools/device-sim/cartao` no computador: cada playlist vira uma pasta com os MP3.

## Estrutura

```text
app/
├── app.json                 nome, esquema soundwatch://, pacote br.pish.soundwatch, HTTP liberado na rede local
├── .env.example             Client ID e endereços padrão
├── src/
│   ├── app/                 telas (Expo Router: cada arquivo é uma rota)
│   │   ├── (tabs)/          Biblioteca, Busca, Downloads, Pulseira
│   │   ├── playlist/[id].tsx
│   │   ├── login.tsx, ajustes.tsx, spotify-auth.tsx
│   ├── spotify/             login (PKCE) e cliente da Web API, com as regras de 2026
│   ├── audio/               provedor de áudio trocável (interface + servidor de áudio)
│   ├── device/              cliente da API local da pulseira (sessão HMAC, envio retomável)
│   ├── transfers/           fila: servidor → celular → pulseira
│   ├── favorites/           preferidas (só no celular)
│   ├── settings/            ajustes (segredos no SecureStore)
│   └── ui/                  componentes e tema
└── tests/                   testes em Node (sem o Expo)
```

Os módulos `src/device/client.ts`, `src/device/protocol.ts`, `src/spotify/api.ts` e `src/audio/serverProvider.ts` não dependem do Expo e são testados no Node.

## Testes

```powershell
npm run typecheck
npm test
```

O `npm test` roda os testes do cliente do Spotify (com respostas falsas) e um teste de ponta a ponta que **sobe o servidor de áudio (provedor `fake`) e a pulseira simulada** e faz o caminho completo: pedir a música, baixar o MP3, abrir a sessão com HMAC, enviar com quedas simuladas, listar e remover. Ele precisa do Python com `server/requirements-dev.txt` instalado. Se o Python não for o padrão do sistema, aponte com `$env:SOUNDWATCH_PYTHON = "..\server\.venv\Scripts\python.exe"`.

## Limites do protótipo

- **Spotify:** só as contas da lista de usuários (até 5); busca com 10 resultados por vez; faixas de playlists de outros donos podem não vir.
- **Pulseira:** HTTP simples, sem TLS; o endereço e o código são digitados (o BLE e o mDNS vêm depois, [docs/06 §6](../docs/06-app-mobile.md#6-comunicação-com-o-dispositivo-ble)).
- **Envio:** com o app aberto. O serviço em primeiro plano do Android ([docs/06 §7.3](../docs/06-app-mobile.md#73-primeiro-e-segundo-plano)) fica para depois.
- **Testado em 14/12/2026** num Android (APK do EAS): login com o Spotify, curtidas, busca, download pelo servidor na VM do Google Cloud e envio à pulseira de verdade pelo hotspot do celular, com a música tocando no fone depois. Pendências conhecidas: o espaço "usados" da pulseira só se atualiza ao tocar em Atualizar, e o código de pareamento muda a cada modo de download (até existir o pareamento por BLE).
