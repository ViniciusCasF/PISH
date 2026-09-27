# Documentação do PISH

> Player de música vestível que funciona sem o celular, recebe tudo **por Bluetooth** (o app do celular faz a ponte com a nuvem) e usa IA para escolher o que levar no cartão.
>
> **Status:** proposta de arquitetura para discussão (set/2026). Nada foi implementado ainda.

## Resumo executivo

- **O que muda em relação à ideia original:** o Spotify **não** pode ser a fonte das músicas. Ele não fornece áudio a terceiros e os termos proíbem capturar o conteúdo e alimentar IA com dados da plataforma. O PISH passa a separar **fonte de gosto** (uso no dispositivo, quiz, arquivo de dados do usuário, Last.fm/ListenBrainz) de **fonte de áudio** (arquivos próprios, catálogo Creative Commons, podcasts, audiolivros e, no futuro, catálogo licenciado). Ver [02](02-analise-e-melhorias.md).
- **Tudo por Bluetooth (decisão da equipe, inegociável):** o dispositivo não tem Wi-Fi. O **app é a ponte**: pré-baixa o conteúdo no celular e o transfere por BLE à noite, com o dispositivo carregando. Bluetooth Clássico leva o áudio ao fone. Ver [ADR-003](13-decisoes-de-arquitetura.md#adr-003--tudo-por-bluetooth-o-celular-é-a-ponte).
- **Dispositivo:** chip **Bluetooth dual-mode 5.x com LE 2M PHY** (favorito: Infineon CYW20721), escolhido por **medição** contra o ESP32 clássico; microSD, botões, bateria. Arquivos em **Opus** para transferir mais rápido.
- **Sincronização declarativa:** a nuvem mantém o *estado desejado* de cada dispositivo, o dispositivo relata o *estado real*, e um manifesto delta reconcilia os dois. Manifestos e relatórios são **assinados ponta a ponta**, então o celular só transporta. Itens fixados nunca saem; o que o usuário remove não volta.
- **IA:** perfil de gosto construído principalmente com **dados de primeira mão**, características de áudio calculadas por nós (embeddings, BPM, energia), seleção sob restrição de espaço e explicação de cada escolha. O LLM entra na v2 apenas como interface de pedidos em linguagem natural.
- **Nuvem:** monólito modular (Python/FastAPI) + workers + PostgreSQL com pgvector + armazenamento de áudio sem custo de saída. Custa dezenas de dólares por mês no piloto.
- **Confiança:** LGPD desde o início (consentimento por finalidade, exportação e exclusão, contas infantis), licenças registradas por item e homologação Anatel planejada.

## Mapa dos documentos

| Documento | Conteúdo |
|---|---|
| [01 — Visão geral](01-visao-geral.md) | Ideia refinada, público, casos de uso, escopo MVP × futuro, concorrentes |
| [02 — Análise crítica e melhorias](02-analise-e-melhorias.md) | **O que precisa mudar e por quê**; novas funcionalidades; priorização |
| [03 — Requisitos](03-requisitos.md) | Requisitos funcionais e não funcionais, regras de negócio, histórias com critérios de aceite |
| [04 — Arquitetura do sistema](04-arquitetura.md) | Diagramas de contexto e containers, fluxos (sequência), modelo de sincronização, falhas |
| [05 — Dispositivo](05-dispositivo.md) | Escolha do microcontrolador, hardware, energia, organização do cartão, firmware, estados, OTA, prototipagem |
| [06 — App mobile](06-app-mobile.md) | Telas, **ponte de sincronização** (cache, transferência em segundo plano), BLE, funcionamento offline |
| [07 — Banco de dados](07-banco-de-dados.md) | Modelo ER, tabelas, consultas, bancos locais, retenção, volumetria + [`schema.sql`](banco-de-dados/schema.sql) |
| [08 — Serviços de nuvem](08-servicos-de-nuvem.md) | Módulos, eventos, jobs, mapeamento AWS/GCP/Azure, implantação, **custos** |
| [09 — IA e recomendação](09-ia-e-recomendacao.md) | Sinais, perfil de gosto, ranqueamento, seleção por espaço, assistente, métricas |
| [10 — Interfaces e protocolos](10-interfaces-e-protocolos.md) | API REST, protocolo BLE com transferência em blocos, sincronização assinada, telemetria |
| [11 — Segurança, privacidade e legal](11-seguranca-privacidade-legal.md) | Ameaças, LGPD, termos de terceiros, direitos autorais, Anatel |
| [12 — Roadmap e riscos](12-roadmap-e-riscos.md) | Fases, riscos, **perguntas em aberto**, próximos passos |
| [13 — Decisões de arquitetura](13-decisoes-de-arquitetura.md) | ADRs: o que foi decidido e por quê |

## Ordem de leitura sugerida

- **Todos:** 01 → 02 → 12 (perguntas em aberto).
- **Hardware/firmware:** 05 → 04 §5–6 → 10 §3–4.
- **App:** 06 → 04 §5 → 10 §2–3.
- **Backend/nuvem:** 08 → 07 → 04 §6 → 10.
- **IA:** 09 → 07 §3.5 → 08 §8.

## Convenções

- **Idioma:** textos em português do Brasil; **identificadores** (tabelas, colunas, endpoints, enums) em inglês, como é comum em código.
- **IDs de rastreabilidade:** `UC-xx` (casos de uso), `RF-xx`/`RNF-xx` (requisitos), `RN-xx` (regras de negócio), `R-xx` (riscos), `ADR-xxx` (decisões).
- **Prioridade:** MoSCoW (M, S, C, W).
- **Status dos documentos:** "proposta" até a equipe aprovar.

## Diagramas

Os diagramas são escritos em **[Mermaid](https://mermaid.js.org/)** dentro dos próprios arquivos `.md`: o GitHub os exibe automaticamente e eles são versionados junto com o texto. Todos foram validados com o `mermaid-cli`.

Para exportar como imagem (slides, relatórios):

- **Online:** cole o bloco no [Mermaid Live Editor](https://mermaid.live) e exporte em PNG ou SVG.
- **Linha de comando:** `npx -p @mermaid-js/mermaid-cli mmdc -i diagrama.mmd -o diagrama.png`
- **VS Code:** extensões de pré-visualização de Markdown com suporte a Mermaid.

## Glossário

| Termo | Significado |
|---|---|
| **A2DP** | Perfil Bluetooth para transmitir áudio estéreo (usado por todos os fones comuns). Exige Bluetooth Clássico |
| **AVRCP** | Perfil Bluetooth de controle remoto: botões do fone (play, próxima, volume) |
| **Bluetooth Clássico (BR/EDR)** | A versão "tradicional" do Bluetooth, usada para áudio |
| **BLE** | Bluetooth Low Energy: baixo consumo; aqui transporta comandos **e** os arquivos, entre o celular e o dispositivo |
| **LE 2M PHY / DLE** | Recursos do BLE 5 que dobram a taxa de símbolos e permitem pacotes de até 251 bytes: essenciais para a vazão |
| **L2CAP CoC** | Canal BLE orientado a conexão, sem o custo do GATT: o caminho mais rápido para transferir arquivos (iOS 11+, Android 10+) |
| **SPP** | Perfil serial do Bluetooth Clássico; rápido, mas só disponível para apps comuns no Android |
| **GATT** | Estrutura de serviços e características usada pelo BLE |
| **SBC** | Codec obrigatório do A2DP, suportado por qualquer fone |
| **LE Audio / LC3** | Nova geração de áudio Bluetooth sobre BLE; mais eficiente, mas ainda não suportada por todos os fones |
| **ESP32 / ESP-IDF** | Microcontrolador da Espressif (o clássico tem Bluetooth Clássico + BLE 4.2) / kit oficial de desenvolvimento |
| **CYW20721 / ModusToolbox** | SoC Bluetooth dual-mode 5.x da Infineon, feito para áudio / ambiente oficial de desenvolvimento da Infineon |
| **PSRAM** | RAM externa do módulo, usada para buffers de áudio e TLS |
| **NVS** | Área de chave-valor na flash do ESP32 (configurações e credenciais, criptografada) |
| **OTA** | Atualização de firmware sem cabo (aqui, pelo celular, via Bluetooth) |
| **Opus** | Codec de áudio aberto e livre de royalties; ótima qualidade em ~96 kbps |
| **Ponte (app)** | Papel do app: conversar com a nuvem e transferir o conteúdo para o dispositivo |
| **Orçamento de transferência** | Quantos MB cabem numa sincronização noturna (vazão medida × tempo de conexão) |
| **COSE_Sign1** | Formato padrão (RFC 9052) para mensagens CBOR assinadas; usado nos manifestos e relatórios |
| **Secure Boot** | Mecanismo que só permite executar firmware assinado pelo fabricante |
| **Estado desejado / estado real** | O que a nuvem quer no dispositivo × o que ele realmente tem |
| **Manifesto** | Resposta da sincronização com o que adicionar, remover e atualizar |
| **Lápide** | Registro de que o usuário removeu um item, para a IA não trazê-lo de volta |
| **Cota automática** | Porcentagem do cartão que a IA pode gerenciar |
| **Fixar (pin)** | Marcar um item para nunca ser removido automaticamente |
| **Embedding** | Vetor numérico que representa o "som" de uma faixa; faixas parecidas têm vetores próximos |
| **CLAP / Essentia** | Modelo aberto que relaciona áudio e texto / biblioteca aberta de análise de áudio |
| **pgvector / HNSW** | Extensão do PostgreSQL para vetores / índice para busca rápida por similaridade |
| **MMR** | Técnica para equilibrar relevância e diversidade numa lista |
| **Partida a frio** | Recomendar para quem ainda não tem histórico |
| **CDN** | Rede de servidores que entrega arquivos perto do usuário |
| **Egress** | Tráfego de saída da nuvem, normalmente cobrado por GB |
| **URL assinada** | Link temporário que dá acesso a um arquivo privado |
| **Outbox** | Padrão que grava o evento na mesma transação da mudança, para publicá-lo depois com segurança |
| **Idempotência** | Repetir uma operação não muda o resultado (ex.: remover duas vezes = remover uma vez) |
| **JWT / OAuth / PKCE** | Token de acesso assinado / protocolo de autorização / proteção do fluxo OAuth em apps |
| **CBOR** | Formato binário compacto, parecido com JSON |
| **LGPD / ANPD / RIPD** | Lei Geral de Proteção de Dados / autoridade nacional / Relatório de Impacto à Proteção de Dados |
| **Creative Commons (CC)** | Licenças abertas: BY (atribuição), SA (compartilha igual), NC (não comercial), ND (sem derivações) |
| **ISRC / MBID** | Código internacional de gravações / identificador do MusicBrainz |
| **MoSCoW** | Priorização: *Must*, *Should*, *Could*, *Won't* |
| **ADR** | *Architecture Decision Record*: registro de uma decisão de arquitetura |
