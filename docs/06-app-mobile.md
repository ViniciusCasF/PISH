# 06 — App mobile

> **Status:** proposta para discussão · **Última revisão:** set/2026
>
> **O app nunca é necessário para tocar.** O dispositivo baixa, guarda e toca sozinho, a qualquer distância do celular (decisão da equipe). O app é o **controle remoto**: de perto, por BLE (a ação vale na hora); de longe, pela nuvem (a ação vale na próxima conexão Wi-Fi do dispositivo).

## 1. Responsabilidades

- **Onboarding:** conta, consentimentos, quiz de gosto, conexão de fontes.
- **Configuração do dispositivo:** pareamento BLE, *claim*, Wi-Fi, fones.
- **Painel de controle:** status em tempo real, controles de reprodução, "sincronizar agora".
- **Biblioteca:** o que está no dispositivo, o que está pendente, sugestões da IA, armazenamento.
- **Ações sobre itens:** baixar, remover, fixar e bloquear, **de perto ou de longe**: pela nuvem, com o dispositivo em qualquer lugar, ou via BLE, com o dispositivo por perto (inclusive sem internet no celular).
- **Conteúdo:** busca no catálogo, podcasts, envio de arquivos próprios.
- **Privacidade:** consentimentos, exportação e exclusão de dados.

## 2. Tecnologia sugerida

| Critério | Flutter (recomendado) | React Native |
|---|---|---|
| Linguagem | Dart | TypeScript |
| BLE | `flutter_blue_plus` (maduro, Android e iOS) | `react-native-ble-plx` |
| Banco local | Drift (SQLite tipado) | expo-sqlite ou WatermelonDB |
| Push | `firebase_messaging` (FCM + APNs) | `@react-native-firebase/messaging` |
| Quando escolher | Equipe sem preferência forte; UI consistente nas duas plataformas | Equipe já domina JS/TS |

> **Decisão:** Flutter por padrão. Troque para React Native se a equipe já trabalha com TypeScript. A arquitetura abaixo vale para os dois.

## 3. Mapa de navegação

```mermaid
flowchart TD
  start(["Abrir app"]) --> auth{"Logado?"}
  auth -->|"não"| onb["Onboarding<br/>conta e consentimentos"]
  onb --> quiz["Quiz de gosto"]
  quiz --> src["Conectar fontes<br/>opcional"]
  src --> pair["Parear dispositivo<br/>BLE, Wi-Fi e fone"]
  pair --> home
  auth -->|"sim"| home["Início<br/>status do dispositivo"]
  home --> lib["Biblioteca<br/>no dispositivo, pendentes, sugestões"]
  home --> search["Buscar<br/>catálogo e podcasts"]
  home --> asst["Assistente<br/>v2"]
  home --> set["Configurações"]
  lib --> item["Detalhes do item<br/>por quê, fixar, remover, bloquear"]
  lib --> stor["Armazenamento<br/>uso por origem e cota da IA"]
  lib --> local["Enviar arquivos próprios"]
  search --> item
  search --> podsub["Podcast<br/>assinar e configurar"]
  set --> devset["Dispositivo<br/>Wi-Fi, fones, sincronização, firmware"]
  set --> taste["Gosto<br/>fontes, descoberta, bloqueios"]
  set --> priv["Privacidade<br/>consentimentos, exportar, excluir"]
```

## 4. Telas principais

| Tela | Conteúdo | Ações | Requisitos |
|---|---|---|---|
| **Início** | Bateria, armazenamento (barra por origem), última sincronização, faixa tocando, status BLE | Play/pause, próxima, "sincronizar agora" | RF-15, RF-21, RF-43 |
| **Biblioteca** | Abas: *No dispositivo*, *Pendentes* (vão baixar ou falharam), *Próxima sincronização* (prévia da IA). Filtros por origem, playlist e artista | Remover (lote), fixar, abrir detalhes | RF-30, RF-33, RF-34, RF-53 |
| **Detalhes do item** | Capa, título, artista, duração, tamanho, origem, **licença e atribuição**, **"por que está aqui"** | Fixar, remover, "não recomendar mais", bloquear artista | RF-36, RF-39, RF-52 |
| **Armazenamento** | Gráfico de uso: IA, manual, arquivos próprios, podcasts, livre | Ajustar a cota da IA (%), limpar podcasts ouvidos | RF-31, RF-35 |
| **Buscar** | Resultados de música, artistas e podcasts, com indicação de "já no dispositivo" | Enviar ao dispositivo, fixar, assinar podcast | RF-32, RF-60 |
| **Enviar arquivos próprios** | Seletor do sistema, fila de envio, progresso | Iniciar e cancelar transferência | RF-37 |
| **Assistente** (v2) | Campo de texto ou voz, prévia da seleção com explicação | Confirmar, ajustar, cancelar | RF-55 |
| **Dispositivo** | Nome, firmware, redes Wi-Fi, fones pareados, janela de sincronização, "sincronizar só carregando" | Adicionar rede, parear fone, atualizar firmware, desvincular | RF-12 a RF-14, RF-40, RF-70 |
| **Gosto** | Fontes conectadas e status, nível de descoberta, filtro de explícito, bloqueios | Conectar ou desconectar fontes, importar arquivo, refazer o quiz | RF-03 a RF-06, RF-36 |
| **Privacidade** | Consentimentos por finalidade, histórico de pedidos | Exportar dados, excluir conta, revogar consentimentos | RF-80 a RF-82 |

## 5. Arquitetura interna

```mermaid
flowchart TB
  ui["Telas e widgets"] --> st["Estado da aplicação<br/>ex.: Riverpod ou Bloc"]
  st --> repo["Repositórios<br/>biblioteca, dispositivo, catálogo, conta"]
  repo --> api["Cliente da API REST"]
  repo --> blec["Cliente BLE<br/>fila de comandos"]
  repo --> db[("SQLite local<br/>cache + outbox")]
  repo --> lan["Cliente HTTP local<br/>arquivos próprios"]
  ob["Sincronizador da outbox"] --> db
  ob --> api
  ob --> blec
```

- **Repositórios** escondem de onde vem o dado (cache, API ou BLE). As telas não sabem se o celular está online.
- **Atualização otimista:** a ação aparece na hora na interface, vai para a outbox e é confirmada (ou desfeita, com aviso) quando a nuvem ou o dispositivo responde.

## 6. Comunicação com o dispositivo (BLE)

| Aspecto | Decisão |
|---|---|
| Conexão | Conecta quando o app está em primeiro plano; reconecta ao dispositivo vinculado (*bond*) automaticamente |
| MTU | Pedir 247–517 bytes no Android (no iOS a negociação é automática) |
| Fila de comandos | Um comando em voo por vez; cada um com número de sequência, *timeout* de 2 s e até 2 novas tentativas; respostas associadas pelo número de sequência |
| Listagens grandes | Paginadas por notificação e guardadas no cache local |
| Provisionamento de Wi-Fi | Protocolo de provisionamento da Espressif (há bibliotecas oficiais para Android e iOS) ou característica própria criptografada |
| Permissões Android 12+ | `BLUETOOTH_SCAN` (com `neverForLocation`) e `BLUETOOTH_CONNECT`. Android ≤ 11: localização para escanear |
| Permissões iOS | `NSBluetoothAlwaysUsageDescription`. O iOS restringe BLE em segundo plano, então o app só garante tempo real em primeiro plano |

O protocolo completo (serviços, características e comandos) está em [10 §3](10-interfaces-e-protocolos.md#3-protocolo-ble-app--dispositivo).

## 7. Funcionamento offline e outbox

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

## 8. Notificações

| Evento | Mensagem de exemplo | Canal |
|---|---|---|
| Sincronização concluída | "+18 músicas e 2 episódios novos no seu PISH" | Push (FCM/APNs) |
| Sincronização com falha repetida | "Seu PISH não sincroniza há 3 dias. Verifique o Wi-Fi" | Push |
| Episódio novo | "Novo episódio de *Podcast X* vai entrar na próxima sincronização" | Push (agrupado) |
| Firmware disponível | "Atualização disponível. Será instalada na próxima carga" | Push |
| Importação de gosto concluída | "Seu histórico foi importado: seu perfil está pronto" | Push |

## 9. Diretrizes de UX

- **Explicar a IA:** toda escolha automática tem um "por quê" de uma linha.
- **Controle visível:** a cota da IA e o nível de descoberta ficam a um toque de distância.
- **Desfazer:** remoções podem ser desfeitas por alguns segundos (e a lápide também pode ser revertida).
- **Estados claros:** "no dispositivo", "vai baixar na próxima carga", "falhou: sem espaço".
- **Acessibilidade:** WCAG 2.1 AA, rótulos para leitores de tela, alvos de toque de pelo menos 48 dp.
