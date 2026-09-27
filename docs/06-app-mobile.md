# 06 — App mobile

> **Status:** proposta para discussão · **Última revisão:** set/2026
>
> Com a decisão de passar todo o áudio por Bluetooth, o app deixa de ser só um controle remoto: ele é a **ponte** entre a nuvem e o dispositivo ([ADR-003](13-decisoes-de-arquitetura.md#adr-003--tudo-por-bluetooth-o-celular-é-a-ponte)).

## 1. Responsabilidades

- **Ponte de sincronização:** consultar a nuvem em nome do dispositivo, **pré-baixar** o conteúdo num cache do celular, **transferir por Bluetooth** e devolver à nuvem os relatórios e eventos assinados pelo dispositivo.
- **Onboarding:** conta, consentimentos, quiz de gosto, conexão de fontes.
- **Configuração do dispositivo:** pareamento BLE, *claim*, fones, janela de sincronização.
- **Painel de controle:** status em tempo real, controles de reprodução, "sincronizar agora".
- **Biblioteca:** o que está no dispositivo, no celular esperando transferência e na próxima sincronização; armazenamento.
- **Ações sobre itens:** baixar, remover, fixar e bloquear, **com ou sem internet** (via BLE).
- **Conteúdo:** busca no catálogo, podcasts, envio de arquivos próprios.
- **Firmware:** baixar e transferir atualizações.
- **Privacidade:** consentimentos, exportação e exclusão de dados.

## 2. Tecnologia sugerida

| Critério | Flutter (recomendado) | React Native |
|---|---|---|
| Linguagem | Dart | TypeScript |
| BLE (GATT) | `flutter_blue_plus` | `react-native-ble-plx` |
| BLE (L2CAP CoC, mais rápido) | Plugin nativo pequeno: Android `createL2capChannel` (API 29+), iOS `openL2CAPChannel` (iOS 11+) | Módulo nativo equivalente |
| Tarefas em segundo plano | WorkManager + serviço em primeiro plano (Android); `URLSession` em segundo plano + Core Bluetooth em segundo plano (iOS) | Idem, via módulos nativos |
| Banco local | Drift (SQLite tipado) | expo-sqlite ou WatermelonDB |
| Conversão de áudio | libopus empacotada (licença BSD) para converter arquivos que o dispositivo não toca | Idem |
| Push | `firebase_messaging` (FCM + APNs) | `@react-native-firebase/messaging` |
| Quando escolher | Equipe sem preferência forte | Equipe já domina JS/TS |

> **Decisão:** Flutter por padrão. Troque para React Native se a equipe já trabalha com TypeScript. Nos dois casos, a parte de **Bluetooth em segundo plano e L2CAP** exige um pouco de código nativo (Kotlin e Swift).

## 3. Mapa de navegação

```mermaid
flowchart TD
  start(["Abrir app"]) --> auth{"Logado?"}
  auth -->|"não"| onb["Onboarding<br/>conta e consentimentos"]
  onb --> quiz["Quiz de gosto"]
  quiz --> src["Conectar fontes<br/>opcional"]
  src --> pair["Parear dispositivo<br/>BLE e fone"]
  pair --> first["Primeira carga<br/>em etapas"]
  first --> home
  auth -->|"sim"| home["Início<br/>status do dispositivo"]
  home --> lib["Biblioteca<br/>no dispositivo, no celular, próxima sincronização"]
  home --> xfer["Transferências<br/>fila, progresso, tempo estimado"]
  home --> search["Buscar<br/>catálogo e podcasts"]
  home --> asst["Assistente<br/>v2"]
  home --> set["Configurações"]
  lib --> item["Detalhes do item<br/>por quê, fixar, remover, bloquear"]
  lib --> stor["Armazenamento<br/>cartão e cache do celular"]
  lib --> local["Enviar arquivos próprios"]
  search --> item
  search --> podsub["Podcast<br/>assinar e configurar"]
  set --> devset["Dispositivo<br/>fones, janela de sincronização, firmware"]
  set --> taste["Gosto<br/>fontes, descoberta, bloqueios"]
  set --> priv["Privacidade<br/>consentimentos, exportar, excluir"]
```

## 4. Telas principais

| Tela | Conteúdo | Ações | Requisitos |
|---|---|---|---|
| **Início** | Bateria, armazenamento, faixa tocando, status BLE, **próxima sincronização** (ex.: "48 itens, ~140 MB, ~40 min") | Play/pause, próxima, "sincronizar agora" | RF-15, RF-21, RF-43 |
| **Primeira carga** | Progresso da biblioteca inicial ao longo das noites | Pausar, priorizar playlists | RF-47 |
| **Biblioteca** | Abas: *No dispositivo*, *No celular* (pré-baixado, aguardando), *Próxima sincronização* (prévia da IA). Filtros por origem, playlist e artista | Remover (lote), fixar, abrir detalhes | RF-30, RF-33, RF-34, RF-53 |
| **Transferências** | Fila, item atual, vazão medida, tempo restante, motivo de pausa ("tocando", "celular longe", "bateria") | Pausar, retomar, reordenar | RF-12, RF-44, RF-47 |
| **Detalhes do item** | Capa, título, artista, duração, tamanho, origem, **licença e atribuição**, **"por que está aqui"** | Fixar, remover, "não recomendar mais", bloquear artista | RF-36, RF-39, RF-52 |
| **Armazenamento** | Uso do cartão por origem (IA, manual, próprios, podcasts, livre) e uso do cache no celular | Ajustar a cota da IA (%), limite do cache, limpar podcasts ouvidos | RF-31, RF-35, RF-45 |
| **Buscar** | Resultados de música, artistas e podcasts, com indicação de "já no dispositivo" | Enviar ao dispositivo, fixar, assinar podcast | RF-32, RF-60 |
| **Enviar arquivos próprios** | Seletor do sistema, conversão (se necessária), fila e progresso | Iniciar e cancelar | RF-37 |
| **Assistente** (v2) | Campo de texto ou voz, prévia com explicação e tempo estimado de transferência | Confirmar, ajustar, cancelar | RF-55 |
| **Dispositivo** | Nome, firmware, fones pareados, janela de sincronização, "só com o dispositivo carregando", limite de MB por noite, "baixar só no Wi-Fi do celular" | Parear fone, atualizar firmware, desvincular | RF-13, RF-14, RF-40, RF-70 |
| **Gosto** | Fontes conectadas e status, nível de descoberta, filtro de explícito, bloqueios | Conectar ou desconectar fontes, importar arquivo, refazer o quiz | RF-03 a RF-06, RF-36 |
| **Privacidade** | Consentimentos por finalidade, histórico de pedidos | Exportar dados, excluir conta, revogar consentimentos | RF-80 a RF-82 |

## 5. Arquitetura interna

```mermaid
flowchart TB
  ui["Telas e widgets"] --> st["Estado da aplicação<br/>ex.: Riverpod ou Bloc"]
  st --> repo["Repositórios<br/>biblioteca, dispositivo, catálogo, conta"]
  repo --> api["Cliente da API REST"]
  repo --> db[("SQLite local<br/>cache, fila, outbox")]
  repo --> blec["Cliente BLE<br/>comandos"]
  bridge["Ponte de sincronização<br/>serviço em segundo plano"] --> api
  bridge --> dl["Downloader<br/>CDN e podcasts"]
  dl --> files[("Cache de mídia<br/>no celular")]
  bridge --> xf["Transferidor BLE<br/>L2CAP ou GATT"]
  files --> xf
  bridge --> db
  ob["Sincronizador da outbox"] --> db
  ob --> api
```

- **Repositórios** escondem de onde vem o dado (cache, API ou BLE). As telas não sabem se o celular está online.
- **Atualização otimista:** a ação aparece na hora na interface, vai para a outbox e é confirmada (ou desfeita, com aviso) quando a nuvem ou o dispositivo responde.
- **Ponte de sincronização:** um componente independente das telas, que roda em segundo plano (§6).

## 6. Ponte de sincronização

| Etapa | Quando | Detalhes |
|---|---|---|
| 1. Consultar o manifesto | Ao abrir o app, a cada poucas horas em segundo plano e ao receber um push silencioso | `POST /v1/devices/{id}/sync` com o último relatório assinado do dispositivo |
| 2. Pré-baixar | Assim que houver manifesto novo, **por padrão só no Wi-Fi do celular** | Na ordem de prioridade do manifesto, até o limite do cache (padrão: 2 GB). Downloads que continuam com o app fechado (WorkManager no Android, `URLSession` em segundo plano no iOS) |
| 3. Transferir | Quando o dispositivo estiver conectado, **carregando e sem tocar** (padrão), ou quando o usuário pedir | Manifesto assinado primeiro; depois os arquivos em blocos; retomada a partir do último bloco confirmado |
| 4. Coletar e repassar | Ao fim da sessão (ou a cada N itens) | Relatório e eventos **assinados pelo dispositivo** vão para a nuvem como estão |
| 5. Limpar | Após a nuvem confirmar | Remove do cache os arquivos já transferidos |

**Segundo plano por plataforma:**

- **Android:** serviço em primeiro plano do tipo `connectedDevice` durante a transferência (obrigatório no Android 14+, com notificação visível) e o **Companion Device Manager** para ser acordado quando o dispositivo estiver por perto.
- **iOS:** modo de fundo "comunicação via Core Bluetooth" + **restauração de estado**. O app deixa um pedido de conexão pendente; quando o dispositivo aparece, o sistema conecta e acorda o app para transferir. **Limitação:** se o usuário forçar o fechamento do app, o iOS não o acorda mais até ele ser aberto de novo. O app deve explicar isso ao usuário.
- **Recomendação ao usuário:** "deixe o celular e o PISH carregando lado a lado à noite". A tela Início mostra quando foi a última sincronização e avisa se passar de 3 dias.

## 7. Comunicação com o dispositivo (BLE)

| Aspecto | Decisão |
|---|---|
| Conexão | Reconecta automaticamente ao dispositivo vinculado (*bond*); conexão pendente no iOS para reconectar em segundo plano |
| Canal de controle | GATT: característica de comandos (escrita com resposta) e de eventos (notificação) |
| Canal de dados | **L2CAP CoC** (PSM informado pelo dispositivo) quando os dois lados suportam; senão, GATT com escrita sem resposta e confirmações por notificação; **SPP opcional no Android** se o chip tiver Bluetooth Clássico |
| Parâmetros durante a transferência | Pedir LE 2M PHY, DLE (251 bytes), MTU máximo e prioridade de conexão alta (Android); no iOS o intervalo mínimo é 15 ms. Depois, voltar a parâmetros econômicos |
| Fila de comandos | Um comando em voo por vez, com número de sequência, *timeout* de 2 s e até 2 novas tentativas |
| Listagens grandes | Paginadas e guardadas no cache local |
| Permissões Android 12+ | `BLUETOOTH_SCAN` (com `neverForLocation`), `BLUETOOTH_CONNECT`, `FOREGROUND_SERVICE_CONNECTED_DEVICE` |
| Permissões iOS | `NSBluetoothAlwaysUsageDescription` + modo de fundo `bluetooth-central` |

O protocolo completo (serviços, comandos e transferência em blocos) está em [10 §3](10-interfaces-e-protocolos.md#3-protocolo-ble-app--dispositivo).

## 8. Funcionamento offline e outbox

```mermaid
sequenceDiagram
  autonumber
  participant T as Tela
  participant R as Repositório
  participant O as Outbox (SQLite)
  participant B as Dispositivo (BLE)
  participant N as Nuvem
  T->>R: Fixar item X
  R->>O: Grava mudança com change_id
  R-->>T: Atualiza a interface na hora
  opt BLE conectado
    R->>B: SET_PIN com change_id
    B-->>R: OK
  end
  loop Enquanto houver pendências e internet
    O->>N: Envia mudança com change_id
    N-->>O: Aplicada ou já aplicada antes
    O->>O: Remove da outbox
  end
```

- Toda mudança leva um **`change_id` (UUID)**. A nuvem e o dispositivo ignoram IDs repetidos (idempotência).
- Se a nuvem rejeitar uma mudança (ex.: sem espaço), o app desfaz a atualização otimista e explica o motivo.

## 9. Notificações

| Evento | Mensagem de exemplo | Canal |
|---|---|---|
| Sincronização concluída | "+18 músicas e 2 episódios novos no seu PISH" | Push local ou remoto |
| Conteúdo pronto no celular | "Conteúdo novo pronto: deixe o PISH perto do celular (~40 min de transferência)" | Push local |
| Muito tempo sem sincronizar | "Seu PISH não sincroniza há 3 dias. Deixe os dois carregando lado a lado à noite" | Push local |
| Episódio novo | "Novo episódio de *Podcast X* vai para o PISH na próxima sincronização" | Push (agrupado) |
| Firmware disponível | "Atualização disponível. Será instalada na próxima carga" | Push |
| Importação de gosto concluída | "Seu histórico foi importado: seu perfil está pronto" | Push |

## 10. Diretrizes de UX

- **Explicar a IA:** toda escolha automática tem um "por quê" de uma linha.
- **Transparência sobre a transferência:** mostrar o tempo estimado ("~40 min") e o motivo de qualquer pausa.
- **Controle visível:** a cota da IA, o limite de MB por noite e o nível de descoberta ficam a um toque de distância.
- **Desfazer:** remoções podem ser desfeitas por alguns segundos (e a lápide também pode ser revertida).
- **Estados claros:** "no dispositivo", "no celular, aguardando", "vai baixar", "falhou: sem espaço".
- **Acessibilidade:** WCAG 2.1 AA, rótulos para leitores de tela, alvos de toque de pelo menos 48 dp.
