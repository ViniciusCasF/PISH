# PISH

Player de música **vestível** (formato relógio ou clip) que toca **sem o celular**:

- guarda músicas, podcasts e audiolivros num **cartão microSD** e toca em **fones Bluetooth**, mesmo muito longe do celular;
- recebe músicas novas no **modo de download**: com o PISH e o celular na mesma rede Wi-Fi, ele abre uma porta na rede e o app envia o conteúdo escolhido por uma **IA que aprende o seu gosto**;
- é controlado por um **app mobile**: baixar e remover itens, fixar favoritos e ver o que está no dispositivo, inclusive sem internet.

> **Status:** desenvolvimento do hardware. Esta branch contém a documentação de arquitetura e o começo do [firmware](firmware/README.md), feito por partes conforme a [documentação oficial do hardware](docs/hardware/README.md).

## Documentação

Comece pelo [índice da documentação](docs/README.md). Destaques:

- [Análise crítica e melhorias](docs/02-analise-e-melhorias.md): o que precisa mudar na ideia original (ex.: o Spotify não pode ser a fonte do áudio) e por quê.
- [Arquitetura do sistema](docs/04-arquitetura.md): diagramas de contexto, containers e fluxos.
- [Banco de dados](docs/07-banco-de-dados.md) e [schema de referência](docs/banco-de-dados/schema.sql).
- [Serviços de nuvem](docs/08-servicos-de-nuvem.md): módulos, implantação e custos.
- [Roadmap, riscos e perguntas em aberto](docs/12-roadmap-e-riscos.md).

## Estrutura planejada do repositório

```text
docs/       documentação
firmware/   dispositivo (ESP-IDF)
app/        app mobile (React Native com Expo)
server/     servidor de áudio do protótipo (Python, spotDL)
backend/    API e workers (Python)
infra/      infraestrutura como código
tools/      utilitários e simuladores (tools/device-sim: pulseira simulada)
```

**App do protótipo:** veja [app/README.md](app/README.md) para rodar o app, o [servidor de áudio](server/README.md) e a [pulseira simulada](tools/device-sim/README.md).
