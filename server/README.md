# Servidor de áudio do SoundWatch (protótipo)

Programa em Python que roda **no computador da equipe**, na mesma rede Wi-Fi do celular. O app pede uma música, o servidor baixa com o **spotDL**, e o app pega o MP3 e envia à pulseira.

- Decisão e riscos: [ADR-014](../docs/13-decisoes-de-arquitetura.md#adr-014--protótipo-áudio-baixado-com-o-spotdl-atrás-de-um-provedor-trocável). **Uso só pelos testadores da equipe.**
- Contrato da API: [docs/10 §9](../docs/10-interfaces-e-protocolos.md#9-servidor-de-áudio-do-protótipo).
- O download fica atrás de um **provedor trocável** (`soundwatch_server/providers/`): `spotdl` no protótipo e `fake` para testes. Se o produto for vendido, entra um provedor `jamendo`, e o app não muda.

> **Na nuvem:** para rodar numa VM do Google Cloud, sem o computador da equipe, veja [deploy/README.md](deploy/README.md).

## Instalar (Windows, uma vez)

1. **Python 3.11 ou mais novo** (a equipe já tem o 3.11 e o 3.13). Confira com `py --version`.
2. Na pasta `server` do repositório, crie o ambiente e instale:

   ```powershell
   cd server
   py -3.13 -m venv .venv
   .venv\Scripts\activate
   pip install -r requirements.txt
   ```

3. **ffmpeg:** o jeito mais simples é deixar o spotDL baixar o dele:

   ```powershell
   spotdl --download-ffmpeg
   ```

   Outra opção: `winget install Gyan.FFmpeg` (depois feche e abra o terminal).
4. **Deno** (recomendado pelo spotDL; sem ele, alguns downloads falham): `spotdl --download-deno`.
5. Teste o spotDL sozinho, fora do servidor:

   ```powershell
   spotdl download "https://open.spotify.com/track/4uLU6hMCjMI75M1A2tKUQC"
   ```

   Se sair um MP3 na pasta, está tudo certo. Apague o arquivo depois.

## Rodar

```powershell
cd server
.venv\Scripts\activate
python -m soundwatch_server
```

O terminal mostra o endereço para pôr no app, por exemplo `http://192.168.0.10:8700`. Na primeira vez, o Windows pergunta se o Python pode usar a rede: permita em **redes privadas**.

Para conferir no navegador do computador: `http://localhost:8700/api/v1/health` e a documentação automática em `http://localhost:8700/docs`.

### Sem spotDL (para testar o app)

```powershell
$env:AUDIO_PROVIDER = "fake"
python -m soundwatch_server
```

O provedor `fake` gera um MP3 de silêncio de 3 a 8 segundos para cada música, sem internet.

## Variáveis de ambiente

| Variável | Padrão | Para que serve |
|---|---|---|
| `AUDIO_PROVIDER` | `spotdl` | `spotdl` ou `fake` |
| `SOUNDWATCH_DATA_DIR` | `data` | Onde ficam os MP3 (`data/tracks/`) |
| `SOUNDWATCH_TOKEN` | (vazio) | Se definido, o app precisa mandar esse token (campo "Token" em Ajustes). Recomendado em redes que não são de casa |
| `SPOTDL_BITRATE` | `128k` | Taxa do MP3 (o YouTube não passa de 128 kbps) |
| `SPOTDL_TIMEOUT_S` | `600` | Tempo máximo por música |
| `SPOTDL_AUDIO` | (padrão do spotDL) | Fontes do áudio, em ordem, separadas por espaço (ex.: `youtube-music youtube`) |
| `SPOTIFY_CLIENT_ID` e `SPOTIFY_CLIENT_SECRET` | (vazio) | Se definidos, o spotDL usa a API oficial do Spotify em vez do SpotipyFree. Use quando o SpotipyFree falhar. O segredo fica **só no computador**, nunca no app |
| `FAKE_DELAY_S` | `1.0` | Atraso do provedor `fake`, para ver o progresso no app |

No PowerShell: `$env:SOUNDWATCH_TOKEN = "uma-senha-qualquer"` antes de `python -m soundwatch_server`.

## Testes

```powershell
pip install -r requirements-dev.txt
python -m pytest
```

Os testes usam o provedor `fake` e não precisam de internet.

## Problemas comuns

| Sintoma | O que fazer |
|---|---|
| O app diz "servidor fora do ar" | Celular e computador na mesma rede Wi-Fi? O firewall do Windows liberou o Python em redes privadas? A rede é de convidados (isola os aparelhos)? |
| `ffmpeg NÃO encontrado` no teste do app | Rode `spotdl --download-ffmpeg` com o ambiente ativado |
| Falha com "no results" ou `LookupError` | O spotDL não achou a música no YouTube Music. Tente `SPOTDL_AUDIO="youtube-music youtube"` |
| Todas as músicas falham de repente | O spotDL ou o yt-dlp quebrou com alguma mudança do YouTube ou do Spotify: `pip install -U spotdl yt-dlp` e veja os [problemas abertos do spotDL](https://github.com/spotDL/spotify-downloader/issues) |
| Erro de cota ou `429` do Spotify | Espere e tente mais tarde, ou defina `SPOTIFY_CLIENT_ID` e `SPOTIFY_CLIENT_SECRET` |
