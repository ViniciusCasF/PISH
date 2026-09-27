# PISH

Player de música **vestível** (formato relógio ou clip) que funciona **sem o celular**:

- guarda músicas, podcasts e audiolivros num **cartão microSD** e toca em **fones Bluetooth**;
- **se abastece sozinho**: à noite, o app do celular transfere **por Bluetooth** o conteúdo escolhido por uma **IA que aprende o seu gosto** (o dispositivo não tem Wi-Fi);
- é controlado por um **app mobile**: baixar e remover itens, fixar favoritos e ver o que está no dispositivo, inclusive sem internet.

> **Status:** fase de concepção. Esta branch contém a documentação de arquitetura; ainda não há código.

## Documentação

Comece pelo [índice da documentação](docs/README.md). Destaques:

- [Análise crítica e melhorias](docs/02-analise-e-melhorias.md): o que precisa mudar na ideia original (ex.: o Spotify não pode ser a fonte do áudio) e por quê.
- [Arquitetura do sistema](docs/04-arquitetura.md): diagramas de contexto, containers e fluxos, com o celular como ponte.
- [Dispositivo](docs/05-dispositivo.md): escolha do microcontrolador para transferir tudo por Bluetooth.
- [Banco de dados](docs/07-banco-de-dados.md) e [schema de referência](docs/banco-de-dados/schema.sql).
- [Serviços de nuvem](docs/08-servicos-de-nuvem.md): módulos, implantação e custos.
- [Roadmap, riscos e perguntas em aberto](docs/12-roadmap-e-riscos.md).

## Estrutura planejada do repositório

```text
docs/       documentação
firmware/   dispositivo (SDK do chip escolhido)
app/        app mobile (Flutter)
backend/    API e workers (Python)
infra/      infraestrutura como código
tools/      utilitários e simuladores
```
