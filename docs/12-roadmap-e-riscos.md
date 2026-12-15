# 12 — Roadmap, riscos e decisões em aberto

> **Status:** proposta para discussão · **Última revisão:** set/2026
>
> As durações pressupõem uma equipe de 3 a 4 pessoas em meio período. As datas são **ilustrativas**; ajuste à realidade da equipe.

## 1. Fases

| Fase | Objetivo | Entregas principais | Critério de saída |
|---|---|---|---|
| **0. Descoberta e validação** | Reduzir os maiores riscos antes de construir | Entrevistas com 5–10 pessoas do público; decisão das fontes de conteúdo; leitura dos termos atuais; **prova de conceito de áudio** (MP3 do microSD para o fone); **medição de consumo**; **medição da vazão de envio** (HTTP → microSD) | Posicionamento validado; A2DP funcionando por 1 h; autonomia estimada com dados reais; vazão de envio medida |
| **1. Protótipo do dispositivo** | Player autônomo | Botões, índice SQLite, playlists, eventos locais, aleatório inteligente | Uso de um dia inteiro sem celular |
| **2. App, BLE e modo de download** | Controlar e abastecer o dispositivo | Pareamento seguro, *claim* (com servidor simulado), chave da rede local, Wi-Fi, lista, remover, fixar, status em tempo real; **modo de download** (descoberta mDNS, sessão, envio retomável) com arquivos próprios | Comandos em ≤ 300 ms; remoção offline funcionando; 100 arquivos enviados sem corrupção em Android e iOS |
| **3. Nuvem MVP** | Abastecimento com curadoria | Contas, dispositivos, catálogo aberto + podcasts, processamento de mídia, sincronização por manifesto mediada pelo app, pré-carregamento, telemetria repassada, push | Remessa de 100 itens aplicada sem corrupção; retomada, sessão sem internet e idempotência testadas |
| **4. IA v1** | Curadoria automática | Quiz, importações, perfil de gosto, embeddings, ranqueamento, seleção por armazenamento, explicações | Métricas offline aceitáveis; prévia coerente para 5 perfis de teste |
| **5. Piloto** | Aprender com uso real | 5–20 usuários por 4 semanas, painel de métricas, ciclo de ajustes | Taxa de acerto da sincronização ≥ 50%; nenhum incidente de dados |
| **6. v2** | Diferenciais | Playlists por contexto, modo treino, assistente em linguagem natural, controle parental, placa própria | Definido após o piloto |

```mermaid
gantt
  title Roadmap sugerido - datas ilustrativas
  dateFormat YYYY-MM-DD
  axisFormat %d/%m
  todayMarker off
  section Descoberta
    Fase 0 - validação e prova de conceito :f0, 2026-10-05, 21d
  section Dispositivo
    Fase 1 - protótipo do dispositivo      :f1, after f0, 35d
  section App
    Fase 2 - app, BLE e modo de download   :f2, after f0, 35d
  section Nuvem
    Fase 3 - nuvem MVP                     :f3, after f2, 49d
  section IA
    Fase 4 - IA v1                         :f4, after f3, 35d
  section Piloto
    Fase 5 - piloto com usuários           :f5, after f4, 28d
  section Evolução
    Fase 6 - v2                            :f6, after f5, 56d
```

## 2. Estrutura sugerida do repositório

```text
PISH/
  docs/       documentação (esta pasta)
  firmware/   ESP-IDF (C), com PlatformIO/Arduino só na prova de conceito
  app/        Flutter
  backend/    FastAPI + workers (Python), migrações
  infra/      Terraform/OpenTofu
  tools/      utilitários (ex.: simulador da API local do dispositivo, servidor de manifesto de teste)
```

Um **simulador do dispositivo** (script em Python que implementa a API local do modo de download e se anuncia como `_pish._tcp` na rede) permite desenvolver o app e a nuvem sem depender do hardware.

## 3. Matriz de riscos

| ID | Risco | Prob. | Impacto | Mitigação |
|---|---|:---:|:---:|---|
| R-01 | O catálogo aberto não agrada quem ouve principalmente grandes sucessos | Alta | Alto | Posicionamento "sua coleção + podcasts + descoberta"; validar na Fase 0; Caminho B se houver demanda ([02 §4](02-analise-e-melhorias.md#4-três-caminhos-estratégicos-para-o-conteúdo)) |
| R-02 | Termos de terceiros mudam (Spotify, Jamendo, Last.fm) | Média | Alto | Fontes plugáveis; nada crítico depende de um único terceiro; revisão trimestral dos termos |
| R-03 | Autonomia insuficiente no formato relógio | Média | Alto | Medir na Fase 0; formato clip no MVP; otimizações de energia |
| R-04 | Falhas de áudio por coexistência Wi-Fi/Bluetooth | Média | Médio | Modo de download na carga; pausar os envios durante a reprodução |
| R-05 | BLE instável entre modelos de celular | Alta | Médio | Matriz de testes com aparelhos Android e iOS; reconexão robusta; comandos idempotentes |
| R-06 | Corrupção do cartão | Baixa | Alto | Gravação atômica, hash, índice reconstruível |
| R-07 | Recomendações fracas no início | Média | Médio | Quiz + importações; exploração controlada; métricas desde o piloto |
| R-08 | Custos de nuvem (tráfego, LLM) | Baixa | Médio | Armazenamento sem custo de saída; limites de uso; medição por usuário |
| R-09 | Incidente de segurança ou vazamento | Baixa | Alto | Controles do [doc 11](11-seguranca-privacidade-legal.md); plano de resposta a incidentes |
| R-10 | Atrasos em homologação e certificações | Média | Médio | Módulo já homologado; planejar cedo (só importa para a venda) |
| R-11 | Escopo grande demais para a equipe | Alta | Alto | MVP enxuto (MoSCoW); tudo que é v2 fica fora do piloto |
| R-12 | Incompatibilidade com alguns fones (AVRCP, volume) | Média | Médio | Testar várias marcas; SBC como codec universal |
| R-13 | Dependência do ESP32 clássico, um chip mais antigo | Baixa | Médio | Camada de abstração de hardware no firmware; plano de evolução para LE Audio |
| R-14 | A rede do usuário bloqueia a conversa entre aparelhos (isolamento de clientes, rede de convidados, bandas separadas) | Média | Médio | Diagnóstico no app (o PISH aparece no BLE, mas não responde no IP); hotspot do celular; rede própria do PISH (v2) |
| R-15 | Limites de segundo plano do celular, principalmente no iOS, interrompem envios longos | Alta | Médio | Pré-carregamento; retomada pelo *offset*; remessas pequenas e frequentes; tela de envio com o app aberto; serviço em primeiro plano no Android |
| R-16 | Vazão do ESP32 (HTTP → microSD) abaixo da meta | Média | Médio | SDMMC de 4 bits e buffers maiores; medir na Fase 0; bitrate menor; carga inicial pelo cartão |
| R-17 | A porta aberta na rede local vira porta de entrada para ataques | Baixa | Alto | [ADR-013](13-decisoes-de-arquitetura.md#adr-013--segurança-da-api-local-do-modo-de-download): sessão autenticada, porta só no modo, firmware verificado pelo dispositivo, HTTPS com certificado fixado |
| R-18 | Protótipo com o spotDL ([ADR-014](13-decisoes-de-arquitetura.md#adr-014--protótipo-áudio-baixado-com-o-spotdl-atrás-de-um-provedor-trocável)): direitos autorais, termos do Spotify e do YouTube, bloqueio da chave da API, e o spotDL quebrar | Alta | Médio | Risco aceito pela equipe só no protótipo; uso restrito aos testadores; provedor de áudio trocável (Jamendo se for vendido); provedor `fake` para testar sem baixar nada |

```mermaid
quadrantChart
  title Riscos - probabilidade x impacto
  x-axis Baixa probabilidade --> Alta probabilidade
  y-axis Baixo impacto --> Alto impacto
  quadrant-1 Tratar primeiro
  quadrant-2 Monitorar de perto
  quadrant-3 Aceitar
  quadrant-4 Mitigar
  R-01 catálogo: [0.85, 0.88]
  R-11 escopo: [0.78, 0.80]
  R-03 autonomia: [0.55, 0.85]
  R-02 termos: [0.50, 0.75]
  R-05 BLE: [0.80, 0.55]
  R-07 recomendação: [0.55, 0.58]
  R-04 coexistência: [0.58, 0.42]
  R-12 fones: [0.62, 0.35]
  R-10 Anatel: [0.45, 0.30]
  R-06 cartão: [0.22, 0.78]
  R-09 incidente: [0.15, 0.92]
  R-08 custos: [0.28, 0.45]
  R-13 chip: [0.20, 0.30]
  R-14 rede: [0.40, 0.55]
  R-15 segundo plano: [0.84, 0.70]
  R-16 vazão: [0.64, 0.66]
  R-17 porta: [0.33, 0.66]
```

## 4. Perguntas em aberto

Decisões que cabem à equipe e mudam as prioridades:

1. **O PISH é um projeto acadêmico (protótipo) ou pretende virar produto comercial?** Isso muda licenças (Jamendo e Last.fm comerciais), obrigações legais e investimento.
2. **Formato do MVP: relógio ou clip?** Depende da autonomia medida na Fase 0 ([05 §5](05-dispositivo.md#5-orçamento-de-energia)).
3. **Com tela ou sem tela?** Sem tela: mais barato e mais autonomia. Com tela: navegação e pareamento mais fáceis.
4. **Quais fontes de conteúdo entram no MVP?** Sugestão: arquivos próprios + Jamendo + podcasts.
5. **Público principal:** corredores, estudantes ou crianças? Cada um puxa funcionalidades diferentes (modo treino, podcasts, controle parental).
6. **Flutter ou React Native?** Depende da experiência da equipe ([06 §2](06-app-mobile.md#2-tecnologia-sugerida)).
7. **Qual nuvem?** A stack enxuta é recomendada; créditos acadêmicos ou de startup podem favorecer AWS, Google Cloud ou Azure.
8. **Orçamento de hardware do protótipo** e acesso a ferramentas (medidor de corrente, impressora 3D, fabricação de PCB).
9. **Modelo de negócio futuro:** venda do hardware, assinatura ou ambos? Isso afeta o custo aceitável por usuário.
10. **Modo de download automático já no MVP?** Abrir o modo sozinho quando o PISH carrega numa rede conhecida é cômodo, mas no iOS o envio ainda depende de o usuário abrir o app. A alternativa é só o modo manual (app ou botão) no MVP.
11. **Qual saída para redes que isolam aparelhos?** Hotspot do celular (MVP, sem código novo no dispositivo) ou rede própria do PISH (v2).
12. **O dispositivo deve, no futuro, também baixar sozinho da nuvem?** Seria um segundo caminho de abastecimento, sem o celular, com mais firmware e mais cuidados de segurança ([ADR-003](13-decisoes-de-arquitetura.md#adr-003--modo-de-download-o-app-envia-as-músicas-pela-rede-wi-fi-local)).

## 5. Próximos passos (próximas 2 semanas)

- [ ] Responder às perguntas 1 a 4 e 10 acima
- [ ] Comprar: placa de desenvolvimento **ESP32-WROVER** (não S3!), módulo microSD, bateria LiPo com proteção, módulo medidor de corrente (ex.: INA219), um fone Bluetooth barato para testes
- [ ] Prova de conceito: tocar MP3 do microSD no fone (bibliotecas ESP32-A2DP + arduino-audio-tools) e medir a corrente
- [ ] Medir a vazão de envio HTTP → microSD no ESP32 (SPI × SDMMC, buffers de 4 a 32 KB) com um script `curl`
- [ ] Testar a descoberta por mDNS e a permissão de rede local num iPhone e num Android, inclusive numa rede de convidados
- [ ] Entrevistar 5–10 pessoas do público-alvo sobre o posicionamento (coleção + descoberta + podcasts)
- [ ] Criar contas de desenvolvedor no Jamendo e no Podcast Index e testar as APIs
- [ ] Ler os termos atuais de cada provedor ([02 §7](02-analise-e-melhorias.md#7-fontes-consultadas))
- [ ] Criar a estrutura do repositório (§2) e as convenções de contribuição
