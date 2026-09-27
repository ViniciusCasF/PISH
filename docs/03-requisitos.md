# 03 — Requisitos

> **Status:** proposta para discussão · **Última revisão:** set/2026
>
> **Prioridade (MoSCoW) para o MVP:** **M** = obrigatório · **S** = deveria ter · **C** = poderia ter · **W** = fora do MVP.
> Os casos de uso (UC-xx) estão definidos na [visão geral](01-visao-geral.md#5-principais-casos-de-uso).

## 1. Requisitos funcionais

### A. Conta e onboarding

| ID | Requisito | Prioridade | UC |
|---|---|:---:|---|
| RF-01 | Criar conta e autenticar (e-mail/senha e login social) por meio de um provedor de identidade | M | UC-01 |
| RF-02 | Aceitar termos e registrar consentimentos **por finalidade** (personalização, telemetria, importação de terceiros, marketing) | M | UC-01, UC-13 |
| RF-03 | Quiz de gosto no onboarding (gêneros, artistas, humores, nível de descoberta) | M | UC-02 |
| RF-04 | Importar histórico pelo arquivo "Baixar seus dados" do Spotify (upload do .zip/.json) | S | UC-02 |
| RF-05 | Conectar Last.fm e/ou ListenBrainz para importação contínua | S | UC-02 |
| RF-06 | Conectar o Spotify via API **somente em protótipo** (até 5 testadores), sem usar os dados em modelos de IA | C | UC-02 |

### B. Dispositivo e pareamento

| ID | Requisito | Prioridade | UC |
|---|---|:---:|---|
| RF-10 | Descobrir e parear o dispositivo via BLE com confirmação no próprio dispositivo (código na tela ou botão) | M | UC-01 |
| RF-11 | Vincular o dispositivo à conta (*claim*) com prova criptográfica de posse | M | UC-01 |
| RF-12 | Configurar redes Wi-Fi no dispositivo pelo app (até 5 redes) | M | UC-01 |
| RF-13 | Buscar e parear fones Bluetooth (pelo app ou pelo dispositivo) e reconectar automaticamente ao último fone | M | UC-01 |
| RF-14 | Renomear, desvincular e restaurar o dispositivo para o padrão de fábrica | S | — |
| RF-15 | Ver o estado do dispositivo em tempo real quando conectado via BLE (bateria, faixa atual, armazenamento, progresso da sincronização) | S | UC-06 |

### C. Reprodução

| ID | Requisito | Prioridade | UC |
|---|---|:---:|---|
| RF-20 | Tocar áudio do microSD via Bluetooth A2DP (codec SBC) | M | UC-09 |
| RF-21 | Controlar play/pause, próxima, anterior e volume pelos botões físicos, pelos botões do fone (AVRCP) e pelo app (BLE) | M | UC-09 |
| RF-22 | Navegar por playlists, artistas e "todas" (versão com tela) ou por modos predefinidos (versão sem tela) | M | UC-09 |
| RF-23 | Modo aleatório inteligente, que usa as pontuações enviadas no manifesto | M | UC-09 |
| RF-24 | Registrar localmente os eventos de reprodução (início, fim, pulo, curtida) para envio posterior | M | UC-09 |
| RF-25 | Retomar podcasts e audiolivros de onde parou | S | UC-11 |
| RF-26 | Modo treino: escolher faixas com BPM compatível com a cadência | W (v2) | — |
| RF-27 | **Tocar sem o celular, a qualquer distância dele.** O celular não participa de baixar, guardar nem tocar (decisão da equipe) | M | UC-09 |
| RF-28 | O áudio vai para o fone **sempre por Bluetooth** (A2DP), com qualquer fone Bluetooth comum (decisão da equipe, inegociável) | M | UC-09 |

### D. Biblioteca e armazenamento (app)

| ID | Requisito | Prioridade | UC |
|---|---|:---:|---|
| RF-30 | Listar os itens do dispositivo com origem (IA, manual, podcast, arquivo próprio), tamanho e status (presente, pendente, falhou) | M | UC-06 |
| RF-31 | Mostrar o uso do armazenamento por origem e o espaço livre | M | UC-06 |
| RF-32 | Buscar no catálogo e adicionar itens ao dispositivo (download manual) | M | UC-04 |
| RF-33 | Remover itens do dispositivo, tanto online (via nuvem) quanto offline (via BLE) | M | UC-07 |
| RF-34 | Fixar e desafixar itens e playlists | M | UC-08 |
| RF-35 | Definir a cota da IA (% do cartão) e o nível de descoberta | M | UC-03 |
| RF-36 | Bloquear item ou artista ("não recomendar mais") | S | UC-07 |
| RF-37 | Transferir arquivos próprios do celular para o dispositivo via Wi-Fi local | M | UC-05 |
| RF-38 | Criar e editar playlists próprias e sincronizá-las | S | — |
| RF-39 | Exibir a atribuição e a licença dos itens Creative Commons | M | — |

### E. Sincronização

| ID | Requisito | Prioridade | UC |
|---|---|:---:|---|
| RF-40 | Sincronizar automaticamente quando o dispositivo estiver carregando e em Wi-Fi conhecido (configurável para sincronizar também fora da carga) | M | UC-03 |
| RF-41 | Sincronização incremental por manifesto versionado, com retomada de downloads e verificação por hash | M | UC-03 |
| RF-42 | Relatar à nuvem o estado real e as mudanças locais (remoções, fixações, feedback) | M | UC-03, UC-07 |
| RF-43 | "Sincronizar agora" pelo app (via BLE) ou pelo dispositivo | S | UC-03 |
| RF-44 | Pausar ou limitar downloads durante a reprodução | M | UC-03 |
| RF-45 | Comandos feitos no app com o dispositivo longe (baixar, remover, fixar) ficam guardados na nuvem e são aplicados na próxima conexão Wi-Fi do dispositivo | M | UC-04, UC-07, UC-14 |

### F. IA e recomendação

| ID | Requisito | Prioridade | UC |
|---|---|:---:|---|
| RF-50 | Manter um perfil de gosto por usuário, atualizado com sinais de uso e importações | M | UC-02, UC-09 |
| RF-51 | Selecionar itens para a cota automática respeitando espaço, regras (fixados, lápides, bloqueios, filtro de explícito) e o limite de rotação | M | UC-03 |
| RF-52 | Registrar o motivo de cada escolha e exibir a explicação no app | M | UC-06 |
| RF-53 | Pré-visualizar no app o que entra e o que sai na próxima sincronização | S | UC-03 |
| RF-54 | Playlists automáticas por contexto (treino, foco, relaxar, descobertas) | W (v2) | — |
| RF-55 | Pedidos em linguagem natural (assistente) com confirmação antes de aplicar | W (v2) | UC-10 |

### G. Podcasts e audiolivros

| ID | Requisito | Prioridade | UC |
|---|---|:---:|---|
| RF-60 | Buscar e assinar podcasts e baixar episódios novos automaticamente (limite por podcast) | M | UC-11 |
| RF-61 | Remover episódios concluídos após N dias | S | UC-11 |
| RF-62 | Audiolivros de domínio público | W (v2) | — |

### H. Firmware

| ID | Requisito | Prioridade | UC |
|---|---|:---:|---|
| RF-70 | Atualização OTA via Wi-Fi com imagem assinada e rollback automático | M | UC-12 |
| RF-71 | Liberação gradual por percentual de dispositivos e por canal (estável, beta) | S | UC-12 |

### I. Privacidade

| ID | Requisito | Prioridade | UC |
|---|---|:---:|---|
| RF-80 | Exportar os dados pessoais em formato legível por máquina | M | UC-13 |
| RF-81 | Excluir a conta e os dados; desconectar uma fonte apaga os dados importados dela | M | UC-13 |
| RF-82 | Revogar consentimentos a qualquer momento | M | UC-13 |
| RF-83 | Controle parental: perfil infantil com filtro de conteúdo explícito e consentimento do responsável | W (v2) | — |

### J. Notificações

| ID | Requisito | Prioridade | UC |
|---|---|:---:|---|
| RF-90 | Notificações push: sincronização concluída ou com falha, novos episódios, firmware disponível | S | UC-03, UC-11 |

## 2. Requisitos não funcionais

| ID | Categoria | Requisito (meta) |
|---|---|---|
| RNF-01 | Autonomia | ≥ 5 h de reprodução contínua (mínimo aceitável no protótipo: 3 h); ≥ 7 dias em espera. **Validar medindo** |
| RNF-02 | Sincronização | Sincronizar 100 itens (~600 MB) em ≤ 30 min em Wi-Fi doméstico |
| RNF-03 | Responsividade | Comando via BLE aplicado em ≤ 300 ms (p95) com conexão ativa |
| RNF-04 | Integridade | Nenhum arquivo entra no índice sem verificação de hash; tolerância a queda de energia durante a gravação |
| RNF-05 | Disponibilidade | Nuvem com 99,5% de disponibilidade mensal. O dispositivo **não depende** da nuvem para tocar |
| RNF-06 | Desempenho | API: p95 < 300 ms em leituras. Manifesto gerado em < 2 s |
| RNF-07 | Escalabilidade | 10 mil dispositivos sem mudança estrutural; 100 mil com escala horizontal |
| RNF-08 | Segurança | TLS 1.2+ em tudo; BLE com LE Secure Connections; firmware assinado com *secure boot*; segredos em cofre; API seguindo o OWASP ASVS nível 1 |
| RNF-09 | Privacidade | LGPD: minimização, retenção definida por tipo de dado, exclusão concluída em até 15 dias |
| RNF-10 | Custo | Custo de nuvem ≤ US$ 0,35 por usuário ativo/mês a partir de 1.000 usuários, sem contar o LLM ([estimativa](08-servicos-de-nuvem.md#8-estimativa-de-custos)) |
| RNF-11 | Compatibilidade | Android 10+ e iOS 16+; fones A2DP/SBC; microSD de até 32 GB em FAT32 no MVP (cartões maiores com exFAT a validar) |
| RNF-12 | Manutenibilidade | Módulos com fronteiras claras; testes automatizados cobrindo ≥ 70% do núcleo de sincronização; migrações de banco versionadas |
| RNF-13 | Observabilidade | Logs estruturados, métricas e rastreamento distribuído; alertas para a taxa de sucesso das sincronizações |
| RNF-14 | Acessibilidade | App segue a WCAG 2.1 AA (contraste, leitores de tela); dispositivo com feedback tátil |
| RNF-15 | Idioma | pt-BR primeiro, com textos externalizados (i18n) |
| RNF-16 | Inicialização | ≤ 5 s do botão de ligar até tocar |
| RNF-17 | Qualidade de áudio | Nenhuma falha audível durante a reprodução sem sincronização em segundo plano |
| RNF-18 | Autonomia em relação ao celular | Nenhuma função de reprodução depende do celular estar por perto ou ligado |

## 3. Restrições

- **Legais:** não usar áudio do Spotify nem dados da API do Spotify em modelos de IA ([02 §3.1–3.3](02-analise-e-melhorias.md#31-o-spotify-não-permite-baixar-músicas)); respeitar a licença de cada item; LGPD.
- **Técnicas:** o áudio para o fone é só por Bluetooth (decisão da equipe), e o A2DP exige Bluetooth Clássico (ESP32 clássico no protótipo); para baixar sem o celular, o dispositivo precisa de Wi-Fi; rádio 2,4 GHz compartilhado; bateria pequena.
- **De projeto:** equipe pequena e orçamento de protótipo (premissa P-03 da [visão geral](01-visao-geral.md#8-premissas-e-restrições)).

## 4. Regras de negócio

| ID | Regra |
|---|---|
| RN-01 | Itens **fixados** nunca são removidos automaticamente, nem pela IA nem pela rotação |
| RN-02 | Um item removido pelo usuário gera uma **lápide**: a IA não volta a adicioná-lo naquele dispositivo até o usuário desfazer a remoção |
| RN-03 | A IA só ocupa a **cota automática**. Downloads manuais e arquivos próprios usam o espaço restante |
| RN-04 | Se faltar espaço para um download manual, o app avisa e sugere remoções. A IA só cede espaço da própria cota se o usuário permitir |
| RN-05 | Downloads automáticos só em Wi-Fi e, por padrão, só durante a carga |
| RN-06 | Só entra no catálogo conteúdo cuja licença permita o uso pretendido (offline e, quando for o caso, comercial). A licença fica registrada por item |
| RN-07 | Com o filtro de conteúdo explícito ativo, itens explícitos não são sincronizados nem exibidos |
| RN-08 | Desconectar uma fonte de gosto apaga os sinais importados dela em até 24 h |
| RN-09 | Episódios de podcast concluídos são removidos após N dias (padrão: 7), exceto se fixados |
| RN-10 | No MVP, os arquivos próprios do usuário **não** vão para a nuvem. Só metadados mínimos são enviados para a IA, e somente com consentimento |
| RN-11 | A rotação diária da IA troca no máximo 20% da cota automática (configurável) |
| RN-12 | Entre ações conflitantes do próprio usuário, vale a mais recente (carimbo de tempo + número de sequência do dispositivo) |
| RN-13 | Com o dispositivo longe, as ações do app entram no estado desejado e valem na próxima sincronização; com o dispositivo perto (BLE), valem na hora |

## 5. Histórias de usuário com critérios de aceite

**US-01 — Remover uma música estando sem internet**
> Como usuário, quero remover uma música do dispositivo pelo app mesmo sem internet, para liberar espaço na hora.

- **Dado** que o app está conectado ao dispositivo via BLE e o celular está sem internet,
- **quando** eu toco em "Remover" numa música,
- **então** o dispositivo apaga o arquivo em até 2 s e o app mostra a música como removida,
- **e**, quando o celular voltar a ter internet, a remoção é registrada na nuvem **uma única vez** (idempotência),
- **e** a música não volta a ser baixada automaticamente (RN-02).

**US-02 — Acordar com músicas novas**
> Como usuário, quero que o dispositivo se atualize sozinho à noite, para ter conteúdo novo sem fazer nada.

- **Dado** que o dispositivo está carregando, conectado a um Wi-Fi conhecido e com a sincronização automática ativa,
- **quando** chega a janela de sincronização,
- **então** o dispositivo baixa os itens novos do manifesto, remove os itens que saíram e relata o resultado,
- **e** nenhum item fixado é removido (RN-01),
- **e** o app mostra um resumo ("+18 músicas, −12, 2 episódios novos").

**US-03 — Pouco espaço num download manual**
> Como usuário, quero ser avisado quando não houver espaço para uma música que escolhi.

- **Dado** que o espaço livre fora da cota da IA é menor que o tamanho do item,
- **quando** eu peço para baixar o item,
- **então** o app mostra quanto falta e oferece: remover itens sugeridos, ceder espaço da cota da IA ou cancelar (RN-04).

**US-04 — Download interrompido**
> Como usuário, não quero arquivos corrompidos se o Wi-Fi cair.

- **Dado** que um download está em andamento,
- **quando** a conexão cai ou a bateria acaba,
- **então** o arquivo parcial não aparece na biblioteca,
- **e** na próxima sincronização o download continua do ponto em que parou (HTTP Range),
- **e** o arquivo só entra no índice depois de o hash ser conferido (RNF-04).

**US-05 — Entender a escolha da IA**
> Como usuário, quero saber por que uma música foi baixada, para confiar na IA.

- **Dado** um item de origem "IA",
- **quando** eu abro os detalhes dele,
- **então** vejo uma explicação curta (ex.: "Parecida com *Artista X*, que você ouviu 12 vezes esta semana")
- **e** as opções "Fixar", "Remover" e "Não recomendar mais".
