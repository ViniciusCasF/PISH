# 11 — Segurança, privacidade e aspectos legais

> **Status:** proposta para discussão · **Última revisão:** set/2026
>
> **Aviso:** este documento organiza obrigações e boas práticas para orientar o projeto. **Não é parecer jurídico.** Antes de um lançamento público, valide com assessoria especializada em proteção de dados e propriedade intelectual.

## 1. Modelo de ameaças (resumo STRIDE)

| Ameaça | Exemplo no PISH | Controle principal |
|---|---|---|
| **Falsificação** | Um aparelho na mesma rede finge ser o PISH, ou finge ser o app, na API local do modo de download | Chave de pareamento por celular; sessão por desafio-resposta **mútuo**; *claim* com prova de posse (chave de fábrica) |
| **Adulteração** | Firmware modificado; arquivo alterado na rede local | *Secure Boot V2* + imagem assinada verificada pelo próprio dispositivo; SHA-256 de ponta a ponta (nuvem → app → dispositivo); TLS na internet e HTTPS com certificado fixado na rede local (a partir do piloto) |
| **Repúdio** | "Não fui eu que apaguei minha conta" | `ops.audit_log` com ator, ação e horário |
| **Vazamento de informação** | Cartão lido num computador; tráfego da rede local observado; tokens de terceiros vazados | Log de eventos criptografado; nenhum segredo no cartão; HTTPS na API local; anúncio mDNS sem dados pessoais; tokens criptografados com KMS |
| **Negação de serviço** | Abuso da API, de URLs assinadas ou da porta local | Limites de taxa; URLs com expiração; WAF; na porta local, um cliente por vez, espera progressiva após falhas e tempo de inatividade |
| **Elevação de privilégio** | Acessar o dispositivo de outra pessoa (IDOR) | Autorização por posse em **toda** rota `/devices/{id}`; nenhuma rota da API local sem sessão; testes automatizados de autorização |

## 2. Controles por camada

| Camada | Controles |
|---|---|
| **Dispositivo** | *Secure Boot V2*, criptografia da flash, NVS criptografado, JTAG desligado em produção, firmware assinado com rollback e proteção contra *downgrade*, Wi-Fi e porta local só no modo de download ([05 §9](05-dispositivo.md#9-segurança-do-dispositivo)) |
| **BLE** | LE Secure Connections com proteção contra intermediário, pareamento só em modo de pareamento, características criptografadas, comandos sensíveis com confirmação física ([10 §3.5](10-interfaces-e-protocolos.md#35-segurança-do-ble)) |
| **Rede local (modo de download)** | Sessão por desafio-resposta mútuo com a chave de pareamento; token vinculado ao IP; um cliente por vez; só IPv4 privado; limites de tamanho e formato; HTTPS com certificado fixado a partir do piloto ([ADR-013](13-decisoes-de-arquitetura.md#adr-013--segurança-da-api-local-do-modo-de-download)) |
| **App** | Tokens e chaves de pareamento no armazenamento seguro do sistema (Keychain/Keystore); certificado da API local fixado; *certificate pinning* opcional na API da nuvem; cache de mídia apagado após o envio; sem dados sensíveis em logs; ofuscação no build de produção |
| **API** | TLS 1.2+, JWT validado na borda, autorização por recurso, validação de entrada, limites de taxa, cabeçalhos de segurança, OWASP ASVS nível 1 |
| **Dados** | Criptografia em repouso, colunas sensíveis com envelope KMS, privilégio mínimo por módulo, backups criptografados, retenção aplicada por job |
| **Cadeia de suprimentos** | Dependências fixadas e escaneadas (Dependabot), imagens mínimas, chave de assinatura de firmware fora do CI comum, revisão de código obrigatória |
| **Operação** | Segredos em cofre, MFA para acesso administrativo, trilha de auditoria, plano de resposta a incidentes |

## 3. LGPD — privacidade

### 3.1 Papéis e bases legais

- **Controlador:** a organização responsável pelo PISH (a equipe ou a empresa, se constituída).
- **Operadores:** provedores de nuvem, identidade, push, observabilidade e LLM, com contratos que tratem de proteção de dados.

| Finalidade | Dados | Base legal sugerida (art. 7º) |
|---|---|---|
| Conta, dispositivo, sincronização, catálogo | Identificação, dispositivo, biblioteca | Execução de contrato (V) |
| Personalização pela IA | Eventos de uso, feedback, perfil de gosto | **Consentimento** (I): granular e revogável, o mais simples de demonstrar |
| Importar dados de terceiros (arquivo de dados, Last.fm, ListenBrainz) | Histórico de escuta importado | Consentimento (I) |
| Segurança, prevenção de fraude, métricas agregadas | Logs técnicos | Legítimo interesse (IX), com teste de balanceamento documentado |
| Registros de acesso a aplicações | IP, data e hora de acesso | Obrigação legal (II): Marco Civil da Internet, art. 15, guarda por 6 meses (quando o PISH for explorado por pessoa jurídica com fins econômicos) |
| Marketing | E-mail, preferências | Consentimento (I) |

### 3.2 Dados sensíveis e crianças

- **Inferências sensíveis:** o histórico de escuta pode sugerir convicção religiosa ou opinião política, que são dados sensíveis (art. 5º, II). O PISH **não cria nem exibe** esses rótulos e não usa essas inferências para nada além de tocar música ([09 §17](09-ia-e-recomendacao.md#17-conformidade-e-privacidade)).
- **Saúde:** frequência cardíaca é dado de saúde, portanto sensível. A cadência do modo treino fica **no dispositivo**. Se um dia houver sensor cardíaco com envio à nuvem, será necessário consentimento específico e destacado (art. 11, I).
- **Crianças e adolescentes (art. 14):** contas infantis vinculadas a um responsável (`guardian_user_id`), com consentimento específico de pelo menos um dos pais ou responsável, filtro de explícito obrigatório, coleta mínima e nenhum marketing.

### 3.3 Mapa de dados pessoais

| Dado | Onde fica | Finalidade | Retenção |
|---|---|---|---|
| E-mail, nome | `identity.users` + provedor de identidade | Conta | Enquanto a conta existir |
| Consentimentos | `identity.consents` | Prova de consentimento | Enquanto a conta existir + prazo de defesa |
| Credenciais de Wi-Fi | **Só no dispositivo** (NVS criptografada) | Conectar à rede | Até o usuário apagar |
| Fones pareados | **Só no dispositivo** | Reconectar | Até o usuário apagar |
| Chaves de pareamento da rede local | **Só no dispositivo** (NVS criptografada) e no celular (Keychain/Keystore) | Autenticar o app na API local | Até desparear o celular |
| Biblioteca do dispositivo | `library.*` (relatada pelo app) | Sincronização | Enquanto o dispositivo estiver vinculado |
| Eventos de reprodução | No dispositivo até o app confirmar o recebimento; depois, `telemetry.playback_events` | Personalização, métricas | 13 meses na nuvem |
| Perfil de gosto | `taste.profiles`, `taste.item_stats` | Personalização | Enquanto a conta existir |
| Histórico importado | `taste.signals` | Personalização | Até desconectar a fonte ou 24 meses |
| Tokens de terceiros | `taste.linked_accounts` (criptografados) | Importação | Até desconectar |
| Pedidos ao assistente | `taste.assistant_requests` | Atender o pedido, melhorar o assistente | 90 dias |
| Arquivos próprios | **Só no celular e no dispositivo** (MVP) | Tocar | Até o usuário apagar |
| Metadados de arquivos próprios | `catalog.media_items` (privados) | Personalização | Só com consentimento, enquanto a conta existir |

### 3.4 Direitos do titular (art. 18) e como atendê-los

| Direito | Implementação |
|---|---|
| Confirmação e acesso | Tela "Meus dados" + exportação |
| Correção | Edição de perfil no app |
| Anonimização, bloqueio ou eliminação de dados desnecessários | Retenção automática + pedido via suporte |
| Portabilidade | Exportação em JSON/CSV (`POST /v1/me/exports`) |
| Eliminação dos dados tratados com consentimento | Revogar o consentimento apaga os dados daquela finalidade; exclusão da conta apaga tudo (≤ 15 dias) |
| Informação sobre compartilhamento | Política de privacidade lista os operadores |
| Revogação do consentimento | Tela de consentimentos (`PUT /v1/me/consents`) |

### 3.5 Transferência internacional, incidentes e governança

- **Transferência internacional (art. 33):** provedores fora do Brasil (ex.: LLM, observabilidade) exigem mecanismo válido, como as **cláusulas-padrão contratuais** da ANPD (Resolução CD/ANPD nº 19/2024). Preferir região Brasil quando o serviço oferecer e minimizar o que é enviado (o assistente não recebe histórico pessoal).
- **Incidentes (art. 48):** plano de resposta com comunicação à ANPD e aos titulares afetados no prazo regulamentar (**3 dias úteis**, pela Resolução CD/ANPD nº 15/2024), além de registro interno de todos os incidentes.
- **Encarregado (art. 41):** indicar um encarregado. Se o PISH for enquadrado como agente de tratamento de pequeno porte, ao menos um canal de comunicação com os titulares (Resolução CD/ANPD nº 2/2022).
- **Documentos a produzir:** Política de Privacidade em linguagem simples, Termos de Uso, Registro das Operações de Tratamento (art. 37), **Relatório de Impacto (RIPD)** por causa das inferências de gosto e das contas infantis, e contratos com os operadores.

## 4. Termos de terceiros e licenças

| Terceiro | Restrições relevantes | Como a arquitetura respeita |
|---|---|---|
| **Spotify** | Não ripar nem capturar conteúdo; não usar dados da plataforma para treinar ou alimentar modelos de ML/IA; modo de desenvolvimento limitado a 5 usuários (apps novos) e ao dono com Premium | Nenhum áudio do Spotify; a API só exibe sugestões no protótipo, sem persistir nada; o gosto vem de outras fontes ([02 §3.1–3.3](02-analise-e-melhorias.md#31-o-spotify-não-permite-baixar-músicas)) |
| **Jamendo** | API gratuita só para uso **não comercial**; uso comercial exige licença; cada faixa tem sua licença CC e exige atribuição | Licença e atribuição por item (`media_sources`); exibição no app; flag `allows_commercial` bloqueia o uso comercial indevido |
| **Last.fm** | Gratuita para uso não comercial; uso comercial exige acordo; limites de armazenamento de dados | Importação incremental, sem guardar além do necessário; revisar o acordo antes de monetizar |
| **ListenBrainz / MusicBrainz** | Dados abertos; limite de ~1 req/s na API do MusicBrainz | Cache local; *dumps* para volume; `User-Agent` identificável |
| **Podcasts (RSS)** | Conteúdo protegido pelos publicadores; o RSS existe para consumo pessoal | Download direto do publicador, feito pelo app, sem re-hospedar nem redistribuir |
| **LibriVox** | Domínio público **nos EUA** | Conferir, obra por obra, o domínio público no Brasil (vida do autor + 70 anos) antes de incluir |
| **Provedor de LLM** | Políticas de uso e de retenção de dados | Enviar só o texto do pedido; transferência internacional documentada |

## 5. Direitos autorais: princípios

1. **Nada de baixar conteúdo de serviços de streaming** (Spotify, YouTube etc.) fora dos meios oficiais.
2. **Creative Commons:** respeitar a licença de cada faixa (atribuição sempre; NC impede uso comercial; SA exige a mesma licença em obras derivadas). Converter o formato é uma modificação técnica permitida pelas licenças CC 4.0.
3. **Arquivos próprios:** o usuário é responsável pela origem legítima. No MVP, os arquivos vão direto do celular ao dispositivo, e o PISH não os armazena nem redistribui.
4. **Catálogo licenciado (futuro):** contrato com DRM, relatórios de execução e pagamento de direitos. É um projeto à parte, com custos próprios.

## 6. Regulatório de hardware

| Tema | O que observar |
|---|---|
| **Anatel** | Produtos com Wi-Fi/Bluetooth exigem homologação para serem vendidos no Brasil (Resolução nº 715/2019). Usar módulo já homologado permite reaproveitar a homologação dele, respeitando os requisitos de integração e antena |
| **Baterias de lítio** | Circuito de proteção, controle de temperatura na carga, normas de segurança (ex.: IEC 62133) e de transporte (UN 38.3) |
| **Descarte** | Política Nacional de Resíduos Sólidos (Lei nº 12.305/2010): logística reversa de eletroeletrônicos e baterias |
| **Protótipos acadêmicos** | Não são vendidos, mas convém seguir desde já as práticas de segurança elétrica e de bateria |

## 7. Checklist antes do piloto com usuários

- [ ] Política de Privacidade e Termos publicados e aceitos no onboarding
- [ ] Consentimentos granulares funcionando (conceder, negar, revogar)
- [ ] Exportação e exclusão de conta testadas de ponta a ponta
- [ ] Nenhum segredo no repositório (varredura automática ativa)
- [ ] Tokens de terceiros criptografados; chaves em cofre
- [ ] Autorização por posse testada em todas as rotas de dispositivo
- [ ] Pareamento BLE seguro e modo de pareamento funcionando
- [ ] Firmware assinado com rollback e proteção contra *downgrade* testado, inclusive com imagem adulterada enviada pela API local
- [ ] API local com HTTPS e certificado fixado, porta só no modo de download e teste básico de invasão na rede local (varredura de portas, requisição sem sessão, arquivo adulterado, sessão vinda de outro IP)
- [ ] Permissão de rede local (iOS e Android 17+) explicada no onboarding
- [ ] Licença e atribuição exibidas para cada item Creative Commons
- [ ] RIPD rascunhado e plano de resposta a incidentes definido
