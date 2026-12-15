# 06 — App mobile

> **Status:** proposta para discussão · **Última revisão:** set/2026
>
> **O app nunca é necessário para tocar.** O dispositivo guarda e toca sozinho, a qualquer distância do celular (decisão da equipe).
>
> **É o app que abastece o dispositivo:** no **modo de download**, com os dois na mesma rede Wi-Fi, ele envia as músicas pela rede local ([ADR-003](13-decisoes-de-arquitetura.md#adr-003--modo-de-download-o-app-envia-as-músicas-pela-rede-wi-fi-local)). Também é o controle remoto: de perto, por BLE (a ação vale na hora); de longe, a ação fica na fila e vale no próximo modo de download.

> **Protótipo em desenvolvimento (07/12/2026):** o app está em [`app/`](../app/README.md), em **React Native com Expo** ([ADR-015](13-decisoes-de-arquitetura.md#adr-015--app-em-react-native-com-expo)), e não em Flutter como sugere o §2. Ele faz login com o Spotify, mostra curtidas, playlists e busca, baixa o áudio pelo servidor do spotDL ([ADR-014](13-decisoes-de-arquitetura.md#adr-014--protótipo-áudio-baixado-com-o-spotdl-atrás-de-um-provedor-trocável)) e gerencia as músicas da pulseira pela API local (testada com o [dispositivo simulado](../tools/device-sim/README.md)). Este documento continua sendo o desenho do produto.

## 1. Responsabilidades

- **Onboarding:** conta, consentimentos, quiz de gosto, conexão de fontes.
- **Configuração do dispositivo:** pareamento BLE, *claim*, chave da rede local, Wi-Fi (inclusive o hotspot do celular), fones.
- **Abastecer o dispositivo (motor de transferência):** pré-carregar a próxima remessa no celular (nuvem e podcasts), enviá-la ao dispositivo no modo de download e relatar o resultado.
- **Ponte com a nuvem:** levar o estado real, as mudanças locais e os eventos de uso do dispositivo; trazer o manifesto e o firmware.
- **Painel de controle:** status em tempo real, controles de reprodução, "Enviar agora".
- **Biblioteca:** o que está no dispositivo, o que está na fila, sugestões da IA, armazenamento.
- **Ações sobre itens:** baixar, remover, fixar e bloquear, **de perto ou de longe**: de perto, pelo BLE ou pela API local, com efeito imediato (inclusive sem internet no celular); de longe, pela nuvem, com efeito no próximo modo de download.
- **Conteúdo:** busca no catálogo, podcasts, envio de arquivos próprios.
- **Privacidade:** consentimentos, exportação e exclusão de dados.

## 2. Tecnologia sugerida

| Critério | Flutter (recomendado) | React Native |
|---|---|---|
| Linguagem | Dart | TypeScript |
| BLE | `flutter_blue_plus` (maduro, Android e iOS) | `react-native-ble-plx` |
| Banco local | Drift (SQLite tipado) | expo-sqlite ou WatermelonDB |
| Push | `firebase_messaging` (FCM + APNs) | `@react-native-firebase/messaging` |
| Descoberta na rede (mDNS) | `nsd` (usa o NsdManager do Android e o Bonjour do iOS) | `react-native-zeroconf` |
| Downloads em segundo plano | `background_downloader` (URLSession no iOS, WorkManager no Android) | Módulos nativos equivalentes |
| Cliente HTTP local | `HttpClient` do `dart:io`, que permite fixar o certificado do dispositivo | `fetch` + módulo nativo para fixar o certificado |
| Quando escolher | Equipe sem preferência forte; UI consistente nas duas plataformas | Equipe já domina JS/TS |

> **Decisão:** ~~Flutter por padrão. Troque para React Native se a equipe já trabalha com TypeScript.~~ A equipe escolheu **React Native com Expo** em 07/12/2026 ([ADR-015](13-decisoes-de-arquitetura.md#adr-015--app-em-react-native-com-expo)). A arquitetura abaixo vale para os dois.

## 3. Mapa de navegação

```mermaid
flowchart TD
  start(["Abrir app"]) --> auth{"Logado?"}
  auth -->|"não"| onb["Onboarding<br/>conta e consentimentos"]
  onb --> quiz["Quiz de gosto"]
  quiz --> src["Conectar fontes<br/>opcional"]
  src --> pair["Parear dispositivo<br/>BLE, chave da rede local, Wi-Fi e fone"]
  pair --> home
  auth -->|"sim"| home["Início<br/>status do dispositivo e da próxima remessa"]
  home --> send["Enviar ao PISH<br/>modo de download"]
  send --> alt["Rede alternativa<br/>hotspot ou rede do PISH"]
  home --> lib["Biblioteca<br/>no dispositivo, na fila, sugestões"]
  home --> search["Buscar<br/>catálogo e podcasts"]
  home --> asst["Assistente<br/>v2"]
  home --> set["Configurações"]
  lib --> item["Detalhes do item<br/>por quê, fixar, remover, bloquear"]
  lib --> stor["Armazenamento<br/>cartão, cota da IA e cache do celular"]
  lib --> local["Enviar arquivos próprios"]
  search --> item
  search --> podsub["Podcast<br/>assinar e configurar"]
  set --> devset["Dispositivo<br/>redes, modo automático, fones, firmware"]
  set --> taste["Gosto<br/>fontes, descoberta, bloqueios"]
  set --> priv["Privacidade<br/>consentimentos, exportar, excluir"]
```

## 4. Telas principais

| Tela | Conteúdo | Ações | Requisitos |
|---|---|---|---|
| **Início** | Onde está o PISH (perto, na mesma rede ou longe), bateria, armazenamento (barra por origem), último envio, **próxima remessa** (itens e MB, quanto já está no celular), faixa tocando | Play/pause, próxima, "Enviar agora" | RF-15, RF-21, RF-43 |
| **Enviar ao PISH** (modo de download) | Rede em uso, itens e MB enviados, velocidade, tempo restante, remoções aplicadas, aviso "mantenha o app aberto" no iOS | Iniciar, pausar, encerrar; trocar para o hotspot ou a rede do PISH; manter a tela ligada | RF-40, RF-43, RF-47, RF-48 |
| **Biblioteca** | Abas: *No dispositivo*, *Na fila* (próxima remessa: já no celular, a baixar ou com falha), *Sugestões* (prévia da IA). Filtros por origem, playlist e artista | Remover (lote), fixar, abrir detalhes | RF-30, RF-33, RF-34, RF-53 |
| **Detalhes do item** | Capa, título, artista, duração, tamanho, origem, **licença e atribuição**, **"por que está aqui"** | Fixar, remover, "não recomendar mais", bloquear artista | RF-36, RF-39, RF-52 |
| **Armazenamento** | Uso do cartão (IA, manual, arquivos próprios, podcasts, livre) e do **cache no celular** | Ajustar a cota da IA (%), o limite do cache e o uso de dados móveis; limpar podcasts ouvidos | RF-31, RF-35, RF-46 |
| **Buscar** | Resultados de música, artistas e podcasts, com indicação de "já no dispositivo" | Enviar ao dispositivo, fixar, assinar podcast | RF-32, RF-60 |
| **Enviar arquivos próprios** | Seletor do sistema, fila de envio, progresso | Iniciar e cancelar o envio | RF-37 |
| **Assistente** (v2) | Campo de texto ou voz, prévia da seleção com explicação | Confirmar, ajustar, cancelar | RF-55 |
| **Dispositivo** | Nome, firmware, redes Wi-Fi (inclusive o hotspot do celular), fones pareados, **modo automático** (carregando, janela), inatividade, celulares pareados | Adicionar rede, parear fone, parear outro celular, atualizar firmware, desvincular | RF-12 a RF-14, RF-40, RF-70 |
| **Gosto** | Fontes conectadas e status, nível de descoberta, filtro de explícito, bloqueios | Conectar ou desconectar fontes, importar arquivo, refazer o quiz | RF-03 a RF-06, RF-36 |
| **Privacidade** | Consentimentos por finalidade, histórico de pedidos | Exportar dados, excluir conta, revogar consentimentos | RF-80 a RF-82 |

## 5. Arquitetura interna

```mermaid
flowchart TB
  ui["Telas e widgets"] --> st["Estado da aplicação<br/>ex.: Riverpod ou Bloc"]
  st --> repo["Repositórios<br/>biblioteca, dispositivo, catálogo, conta"]
  repo --> api["Cliente da API REST"]
  repo --> blec["Cliente BLE<br/>fila de comandos"]
  repo --> db[("SQLite local<br/>cache, outbox e filas")]
  repo --> te["Motor de transferência"]
  te --> disc["Descoberta mDNS"]
  te --> lan["Cliente HTTP local<br/>sessão e envio em blocos"]
  te --> dlr["Downloads em segundo plano<br/>CDN e podcasts"]
  te --> mc[("Cache de mídia<br/>no celular")]
  ob["Sincronizador da outbox"] --> db
  ob --> api
  ob --> blec
  ob --> lan
```

- **Repositórios** escondem de onde vem o dado (cache, API, BLE ou API local). As telas não sabem se o celular está online.
- **Atualização otimista:** a ação aparece na hora na interface, vai para a outbox e é confirmada (ou desfeita, com aviso) quando a nuvem ou o dispositivo responde.
- **Motor de transferência:** fila persistente (SQLite) do que enviar, cache de mídia, envio por prioridade com retomada pelo *offset*. No Android, roda como serviço em primeiro plano durante o envio.

## 6. Comunicação com o dispositivo (BLE)

| Aspecto | Decisão |
|---|---|
| Conexão | Conecta quando o app está em primeiro plano; reconecta ao dispositivo vinculado (*bond*) automaticamente |
| MTU | Pedir 247–517 bytes no Android (no iOS a negociação é automática) |
| Fila de comandos | Um comando em voo por vez; cada um com número de sequência, *timeout* de 2 s e até 2 novas tentativas; respostas associadas pelo número de sequência |
| Listagens grandes | Paginadas por notificação e guardadas no cache local |
| Provisionamento de Wi-Fi | Protocolo de provisionamento da Espressif (há bibliotecas oficiais para Android e iOS) ou característica própria criptografada |
| Modo de download | `DOWNLOAD_MODE_START` inicia o modo; a resposta traz IP e porta, o que dispensa o mDNS |
| Permissões Android 12+ | `BLUETOOTH_SCAN` (com `neverForLocation`) e `BLUETOOTH_CONNECT`. Android ≤ 11: localização para escanear |
| Permissões iOS | `NSBluetoothAlwaysUsageDescription`. O iOS restringe BLE em segundo plano, então o app só garante tempo real em primeiro plano |

O protocolo completo (serviços, características e comandos) está em [10 §3](10-interfaces-e-protocolos.md#3-protocolo-ble-app--dispositivo).

## 7. Modo de download no app

### 7.1 Passo a passo

1. **Pré-carregar** (antes, quando possível): o app consulta a próxima remessa (`GET /v1/devices/{id}/next-batch`) e baixa os arquivos para o cache, de preferência no Wi-Fi e em segundo plano.
2. **Encontrar o dispositivo:** pelo BLE (`DOWNLOAD_MODE_START` devolve IP e porta), por mDNS (`_pish._tcp`) ou pelo último endereço que funcionou.
3. **Abrir a sessão:** desafio-resposta com a chave de pareamento; o app confere a prova do dispositivo antes de enviar qualquer coisa.
4. **Ler e guardar** os eventos e o estado real, e confirmar o recebimento ao dispositivo.
5. **Pedir o manifesto** à nuvem. Sem internet, usar a remessa pré-carregada e as ações da outbox.
6. **Aplicar:** remover, enviar por prioridade (em blocos, com retomada), atualizar playlists e gravar a versão aplicada.
7. **Fechar:** relatar à nuvem, encerrar a sessão (o dispositivo desliga o Wi-Fi) e mostrar o resumo.

Contratos em [10 §5](10-interfaces-e-protocolos.md#5-api-local-do-dispositivo-modo-de-download).

### 7.2 Permissões

| Plataforma | O que declarar | Observação |
|---|---|---|
| iOS 14+ | `NSLocalNetworkUsageDescription` (texto do pedido de permissão) e `NSBonjourServices` com `_pish._tcp` | O sistema pede a permissão no primeiro acesso à rede local. Explicar antes e, se o usuário negar, mostrar como reativar nos Ajustes |
| Android 17+ (API 37) | `ACCESS_LOCAL_NETWORK`, permissão em tempo de execução do grupo "Dispositivos por perto" | Quem já concedeu a permissão de Bluetooth, do mesmo grupo, não é perguntado de novo |
| Android (todas as versões) | `INTERNET`, `ACCESS_NETWORK_STATE`, `FOREGROUND_SERVICE` + `FOREGROUND_SERVICE_DATA_SYNC`, `POST_NOTIFICATIONS`; `CHANGE_WIFI_MULTICAST_STATE` se usar mDNS próprio em vez do NsdManager | O envio longo roda como serviço em primeiro plano do tipo `dataSync`, com notificação de progresso |
| HTTP simples (só no protótipo) | iOS: exceção `NSAllowsLocalNetworking` do ATS, se o cliente usar o URLSession. Android: *Network Security Config* liberando texto claro | Deixa de ser necessário com o HTTPS com certificado fixado (piloto) |

### 7.3 Primeiro e segundo plano

| Situação | Android | iOS |
|---|---|---|
| App aberto na tela "Enviar ao PISH" | ✅ | ✅ O app mantém a tela ligada durante o envio |
| Tela apagada ou app em segundo plano | ✅ Serviço em primeiro plano `dataSync`, com notificação. No Android 15+, até 6 h a cada 24 h | ⚠️ Poucos segundos para fechar o bloco atual; depois pausa e continua quando o app volta |
| Pré-carregar da nuvem em segundo plano | ✅ WorkManager, só no Wi-Fi | ✅ Downloads em segundo plano do URLSession (o sistema escolhe o momento) |
| Modo automático (PISH carregando em casa) | Melhor esforço: uma tarefa periódica procura o PISH na rede e inicia o envio | Notificação local "Seu PISH está pronto para receber músicas" quando o app percebe o PISH pelo BLE; o usuário abre o app |

> **Recomendação:** no iOS, a **primeira carga grande** é feita com o celular carregando ao lado do PISH e o app aberto na tela de envio. As remessas seguintes são pequenas (minutos), porque o pré-carregamento já deixou tudo no celular.

### 7.4 Cache e uso de dados

- Pré-carregar **só no Wi-Fi** por padrão; dados móveis só com permissão explícita (persona Lucas).
- Limite do cache: 2 GB por padrão, ajustável, e nunca mais que 20% do espaço livre do celular.
- Cada arquivo sai do cache quando o dispositivo confirma o hash. Arquivos próprios são lidos de onde estão, sem cópia.

### 7.5 Quando a rede não ajuda

| Problema | Como o app percebe | O que oferece |
|---|---|---|
| Isolamento de clientes (rede de convidados, faculdade, hotel) | O PISH informa o IP pelo BLE, mas a conexão HTTP não abre em 10 s | Usar o hotspot do celular (cadastrado como rede do PISH) ou, na v2, a rede própria do PISH |
| Celular em outra rede (ex.: 5 GHz isolado, 4G) | O IP do PISH está fora da sub-rede do celular | Pedir para entrar na mesma rede ou usar o hotspot |
| mDNS bloqueado | A descoberta não encontra o serviço | Usar o IP recebido pelo BLE ou o último endereço |
| Permissão de rede local negada | Falha imediata de conexão | Tela com o caminho para reativar |

- **Hotspot do celular:** o PISH entra na rede do hotspot como em qualquer rede conhecida. No Android, o app ajuda a cadastrá-lo; no iOS, o usuário liga o Acesso Pessoal. O que não estiver pré-carregado vai pelos dados móveis, e o app avisa antes.
- **Rede própria do PISH (v2):** o dispositivo cria a rede `PISH-7F3A`, com senha aleatória entregue pelo BLE, e o app pede ao sistema para conectar (Android: `WifiNetworkSpecifier`; iOS: `NEHotspotConfiguration`). Enquanto isso, o celular fica sem internet pelo Wi-Fi, então só envia o que já está no cache.

## 8. Funcionamento offline e outbox

```mermaid
sequenceDiagram
  autonumber
  participant T as Tela
  participant R as Repositório
  participant O as Outbox (SQLite)
  participant B as Dispositivo (BLE ou API local)
  participant N as Nuvem
  T->>R: Fixar item X
  R->>O: Grava mudança com change_id
  R-->>T: Atualiza a interface na hora
  opt Dispositivo perto ou modo de download ativo
    R->>B: SET_PIN ou PATCH /api/v1/items/X com change_id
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
- O que chega do dispositivo (eventos de uso, mudanças locais, relatórios de sessão) segue o caminho inverso: fica numa **fila de repasse** no SQLite do app até a nuvem confirmar.

## 9. Notificações

| Evento | Mensagem de exemplo | Canal |
|---|---|---|
| Remessa pronta no celular | "18 músicas novas já estão no celular. Deixe o PISH carregando perto de você" | Local, após o pré-carregamento |
| PISH pronto para receber | "Seu PISH está carregando e pronto para receber músicas" | Local, quando o app percebe o PISH (BLE ou mDNS) |
| Envio concluído | "+18 músicas e 2 episódios no seu PISH" | Local |
| Muito tempo sem abastecer | "Seu PISH não recebe músicas novas há 7 dias" | Push (FCM/APNs) |
| Episódio novo | "Novo episódio de *Podcast X* vai no próximo envio" | Push (agrupado) |
| Firmware disponível | "Atualização disponível. Será instalada no próximo modo de download, com o PISH carregando" | Push |
| Importação de gosto concluída | "Seu histórico foi importado: seu perfil está pronto" | Push |

## 10. Diretrizes de UX

- **Explicar a IA:** toda escolha automática tem um "por quê" de uma linha.
- **Controle visível:** a cota da IA e o nível de descoberta ficam a um toque de distância.
- **Desfazer:** remoções podem ser desfeitas por alguns segundos (e a lápide também pode ser revertida).
- **Estados claros:** "no dispositivo", "no celular, vai no próximo envio", "falhou: sem espaço"; e onde está o PISH: "perto", "na mesma rede", "longe".
- **Tempo honesto:** mostrar a estimativa do envio ("~12 min para 18 músicas") com base na velocidade medida nas sessões anteriores.
- **Acessibilidade:** WCAG 2.1 AA, rótulos para leitores de tela, alvos de toque de pelo menos 48 dp.
