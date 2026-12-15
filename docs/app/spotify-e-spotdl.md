# Spotify e spotDL: o que foi conferido em 07/12/2026

> Levantamento feito antes de programar o app ([ADR-014](../13-decisoes-de-arquitetura.md#adr-014--protótipo-áudio-baixado-com-o-spotdl-atrás-de-um-provedor-trocável)). Essas regras mudam com frequência: confira de novo antes de cada apresentação.

## spotDL

| Item | Situação em 07/12/2026 |
|---|---|
| Versão | **4.6.0**, de 26/10/2026 (PyPI e GitHub). Antes: 4.5.2 e 4.5.1 (jul/2026), 4.5.0 (mai/2026) |
| Python | 3.11 a 3.15 (a 4.6.0 tirou o 3.10) |
| Como acha o áudio | Lê a faixa no Spotify e baixa o áudio correspondente do **YouTube Music** com o yt-dlp; converte com o **ffmpeg** |
| Acesso ao Spotify | Desde a 4.5.0, usa por padrão o **SpotipyFree** (sem chave da API, com menos recursos). A API oficial é opcional: `--use-official-api --client-id ... --client-secret ...` (o dono da conta precisa ser Premium) |
| Atalhos da biblioteca (`saved`, `all-user-playlists`) | Só com a API oficial e `--user-auth`. **O protótipo não usa:** o app lê a biblioteca com o login do próprio usuário e manda ao servidor um link de faixa por vez |
| Qualidade | No máximo 128 kbps do YouTube (256 kbps só com YouTube Music Premium e cookies) |
| Dependências extras | ffmpeg (`spotdl --download-ffmpeg` instala na pasta do spotDL). O Deno (`spotdl --download-deno`) é recomendado: sem ele, alguns downloads do yt-dlp falham |
| Problemas recentes | A 4.6.0 exclui as versões 1.12.2 e 1.12.3 do `ytmusicapi`, que faziam todos os downloads falharem. A 4.5.0 passou a ler o formato novo das respostas do Spotify (`track` → `item`). A biblioteca Python ficou assíncrona na 4.5.1, por isso o servidor chama o spotDL pela linha de comando |

Conferido nesta sessão: o `spotdl==4.6.0` instala no Python 3.13 e aceita todas as opções que o servidor usa. O download em si não pôde ser testado aqui, porque a rede da sessão bloqueia o YouTube. Esse teste fica para o computador da equipe.

## API do Spotify (modo de desenvolvimento)

| Item | Situação |
|---|---|
| Dono do app | Precisa de **Premium ativo**. Se o Premium acabar, o app para de funcionar |
| Usuários | **Até 5**, cadastrados em *User Management* no painel. Quem não está na lista recebe `403` |
| Client IDs | Até 25 por conta (desde 23/07/2026), mas a **cota de requisições é dividida** entre todos os apps da conta |
| `429` | Agora traz um `reason`: `QUOTA_EXCEEDED` (cota do dia) ou limite de frequência |
| Busca | No máximo **10 resultados** por chamada (`limit=10`) |
| Itens de playlist | `GET /playlists/{id}/items` (antes `/tracks`), com a faixa em `item` (antes `track`). No objeto da playlist, o contador também passou de `tracks` para `items` |
| Playlists de outros donos | Relatos de `403` ou de itens vazios para playlists que o usuário segue mas não é dono nem colaborador. **Esperado: só as playlists do próprio usuário (ou colaborativas) liberam as faixas** |
| Biblioteca | Salvar e remover agora usam `/me/library` com URIs. Para ler as curtidas, o app usa `GET /me/tracks` |
| Produção (cota estendida) | Só para organizações com serviço lançado e ≥ 250 mil usuários ativos por mês |
| Redirect URI | HTTPS, ou um esquema próprio do app (`soundwatch://spotify-auth`). `localhost` não é aceito; para endereço local, só `127.0.0.1` |

Não deu para abrir as páginas do `developer.spotify.com` nesta sessão (a rede bloqueia). Os dados acima vêm de buscas que citam o guia de migração de fev/2026 e o anúncio de 23/07/2026, além de relatos de projetos abertos. **Antes de apresentar, confira o [guia de migração](https://developer.spotify.com/documentation/web-api/tutorials/february-2026-migration-guide) e o [anúncio de jul/2026](https://developer.spotify.com/blog/2026-07-23-web-api-quota-updates).**

O app trata as diferenças assim (`app/src/spotify/api.ts`):

- lê a faixa em `item` ou em `track`, e o contador da playlist em `items` ou em `tracks`;
- pede `/items` e, se vier `404`, tenta `/tracks`;
- busca com `limit=10` e um botão "Mais resultados";
- transforma `403` e `429` em mensagens que explicam a lista de usuários e a cota.

## Fontes

- [spotDL: releases](https://github.com/spotDL/spotify-downloader/releases) e [PyPI](https://pypi.org/project/spotdl/)
- [Spotify: atualização de cotas do modo de desenvolvimento (jul/2026)](https://developer.spotify.com/blog/2026-07-23-web-api-quota-updates)
- [Spotify: guia de migração de fev/2026](https://developer.spotify.com/documentation/web-api/tutorials/february-2026-migration-guide)
- Relatos de migração: [lowspot #2](https://github.com/cfiorelli/lowspot/issues/2), [spogo #93](https://github.com/openclaw/spogo/issues/93), [alfred-spotify-mini-player #660](https://github.com/vdesabou/alfred-spotify-mini-player/issues/660), [Melodify PR #3](https://github.com/AnassEREKYSY/Melodify/pull/3)
