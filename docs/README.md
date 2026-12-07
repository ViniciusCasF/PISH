# Documentação do PISH

> Player de música vestível **autônomo**: guarda as músicas no cartão e toca no fone **por Bluetooth**, sem o celular por perto. Para receber músicas novas, entra no **modo de download**: com o celular na mesma rede Wi-Fi, o app envia o que uma IA escolheu.
>
> **Status:** proposta de arquitetura para discussão (set/2026). Nada foi implementado ainda.

## Resumo executivo

- **O que muda em relação à ideia original:** o Spotify **não** pode ser a fonte das músicas. Ele não fornece áudio a terceiros e os termos proíbem capturar o conteúdo e alimentar IA com dados da plataforma. O PISH passa a separar **fonte de gosto** (uso no dispositivo, quiz, arquivo de dados do usuário, Last.fm/ListenBrainz) de **fonte de áudio** (arquivos próprios, catálogo Creative Commons, podcasts, audiolivros e, no futuro, catálogo licenciado). Ver [02](02-analise-e-melhorias.md).
- **Decisões da equipe:** o áudio para o fone é **só por Bluetooth** (inegociável); o dispositivo é **autônomo para guardar e tocar**, mesmo muito longe do celular ([ADR-012](13-decisoes-de-arquitetura.md#adr-012--dispositivo-autônomo-áudio-para-o-fone-só-por-bluetooth)); e as músicas chegam pelo **modo de download**: o dispositivo abre uma porta na rede Wi-Fi e o app, na mesma rede, as envia por requisições HTTP ([ADR-003](13-decisoes-de-arquitetura.md#adr-003--modo-de-download-o-app-envia-as-músicas-pela-rede-wi-fi-local)).
- **Dispositivo:** ESP32 **clássico** (tem o Bluetooth Clássico exigido pelos fones comuns, mais Wi-Fi), microSD, botões, bateria. Três rádios, três papéis: **Bluetooth Clássico** leva o áudio ao fone; **Wi-Fi** recebe as músicas do app no modo de download (e fica desligado fora dele); **BLE** é o canal de controle do app quando ele está perto. O dispositivo **não acessa a internet**.
- **Sincronização declarativa:** a nuvem mantém o *estado desejado* de cada dispositivo; no modo de download, o app lê o *estado real* do dispositivo, leva-o à nuvem e aplica o manifesto delta. Itens fixados nunca saem; o que o usuário remove não volta.
- **Modo de download sólido:** descoberta por mDNS (ou IP pelo BLE), sessão autenticada com a chave de pareamento, envio em blocos retomável com SHA-256, pré-carregamento da próxima remessa no celular, modo automático na carga, hotspot do celular como alternativa e HTTPS com certificado fixado antes do piloto ([02 §3.16](02-analise-e-melhorias.md#316-modo-de-download-como-deixar-sólido)).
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
| [05 — Dispositivo](05-dispositivo.md) | Hardware, energia, organização do cartão, firmware, estados, OTA, prototipagem (proposta inicial) |
| [Hardware e firmware — documentação oficial](hardware/README.md) | **Peças compradas, pinos, plano de desenvolvimento por partes, requisitos e decisões.** Vale sobre o 05 em caso de conflito |
| [06 — App mobile](06-app-mobile.md) | Telas, navegação, BLE, funcionamento offline. O protótipo está em [`app/`](../app/README.md), com o [estado do Spotify e do spotDL](app/spotify-e-spotdl.md) |
| [07 — Banco de dados](07-banco-de-dados.md) | Modelo ER, tabelas, consultas, bancos locais, retenção, volumetria + [`schema.sql`](banco-de-dados/schema.sql) e a [versão MySQL](banco-de-dados/schema-mysql.sql) com [diagrama](banco-de-dados/diagrama-mysql-principal.png) |
| [08 — Serviços de nuvem](08-servicos-de-nuvem.md) | Módulos, eventos, jobs, mapeamento AWS/GCP/Azure, implantação, **custos** |
| [09 — IA e recomendação](09-ia-e-recomendacao.md) | Sinais, perfil de gosto, ranqueamento, seleção por espaço, assistente, métricas |
| [10 — Interfaces e protocolos](10-interfaces-e-protocolos.md) | API REST, protocolo BLE, sincronização, **API local do modo de download**, telemetria |
| [11 — Segurança, privacidade e legal](11-seguranca-privacidade-legal.md) | Ameaças, LGPD, termos de terceiros, direitos autorais, Anatel |
| [12 — Roadmap e riscos](12-roadmap-e-riscos.md) | Fases, riscos, **perguntas em aberto**, próximos passos |
| [13 — Decisões de arquitetura](13-decisoes-de-arquitetura.md) | ADRs: o que foi decidido e por quê |

## Ordem de leitura sugerida

- **Todos:** 01 → 02 → 12 (perguntas em aberto).
- **Hardware/firmware:** [documentação oficial](hardware/README.md) primeiro; depois 05 → 04 §5–6 → 10 §3 e §5 como contexto.
- **App:** 06 → 04 §5 → 10 §2–5.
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
| **BLE** | Bluetooth Low Energy: baixo consumo, usado para o app controlar o dispositivo (comandos e status). **Não é o que leva o áudio ao fone**, que usa o Bluetooth Clássico |
| **GATT** | Estrutura de serviços e características usada pelo BLE |
| **SBC** | Codec obrigatório do A2DP, suportado por qualquer fone |
| **LE Audio / LC3** | Nova geração de áudio Bluetooth sobre BLE; mais eficiente, mas ainda não suportada por todos os fones |
| **ESP32 / ESP-IDF** | Microcontrolador da Espressif com Wi-Fi e Bluetooth / kit oficial de desenvolvimento |
| **PSRAM** | RAM externa do módulo, usada para buffers de áudio e TLS |
| **NVS** | Área de chave-valor na flash do ESP32 (configurações e credenciais, criptografada) |
| **OTA** | Atualização de firmware sem cabo. No PISH, o app envia a imagem no modo de download e o dispositivo confere a assinatura |
| **Secure Boot** | Mecanismo que só permite executar firmware assinado pelo fabricante |
| **Estado desejado / estado real** | O que a nuvem quer no dispositivo × o que ele realmente tem |
| **Manifesto** | Resposta da sincronização com o que adicionar, remover e atualizar; o app o executa no modo de download |
| **Modo de download** | Estado em que o dispositivo liga o Wi-Fi, abre uma porta (servidor HTTP) e recebe os arquivos que o app, na mesma rede, envia |
| **Remessa** | O conjunto de itens enviados numa sessão do modo de download |
| **Pré-carregamento** | O app baixa a próxima remessa para o celular antes de encontrar o dispositivo |
| **mDNS / DNS-SD** | Descoberta de serviços na rede local sem servidor central; o PISH se anuncia como `_pish._tcp` |
| **Envio retomável** | Envio em blocos com *offset*: depois de uma queda, continua de onde parou |
| **Isolamento de clientes** | Configuração de redes (de convidados, de faculdade, de hotel) que impede aparelhos da mesma rede de conversarem entre si |
| **Hotspot / SoftAP** | Rede Wi-Fi criada pelo celular (hotspot) ou pelo próprio dispositivo (SoftAP) |
| **Fixação de certificado (*pinning*)** | O app só aceita o certificado que conheceu no pareamento, o que impede que outro aparelho se passe pelo PISH |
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
| **URL assinada** | Link temporário que dá acesso a um arquivo privado (usado pelo app para baixar da CDN) |
| **Outbox** | Padrão que grava o evento na mesma transação da mudança, para publicá-lo depois com segurança |
| **Idempotência** | Repetir uma operação não muda o resultado (ex.: remover duas vezes = remover uma vez) |
| **JWT / OAuth / PKCE** | Token de acesso assinado / protocolo de autorização / proteção do fluxo OAuth em apps |
| **CBOR** | Formato binário compacto, parecido com JSON |
| **LGPD / ANPD / RIPD** | Lei Geral de Proteção de Dados / autoridade nacional / Relatório de Impacto à Proteção de Dados |
| **Creative Commons (CC)** | Licenças abertas: BY (atribuição), SA (compartilha igual), NC (não comercial), ND (sem derivações) |
| **ISRC / MBID** | Código internacional de gravações / identificador do MusicBrainz |
| **MoSCoW** | Priorização: *Must*, *Should*, *Could*, *Won't* |
| **ADR** | *Architecture Decision Record*: registro de uma decisão de arquitetura |
