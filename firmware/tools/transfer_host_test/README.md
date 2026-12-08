# Testes da Parte 4 no computador

Rodam o código do componente `transfer` sem a placa, em Linux ou no WSL (precisa de `gcc` e Python 3):

```bash
./run.sh
```

1. **`test_lib.c`**: SHA-256 e HMAC (vetores conhecidos e o exemplo do docs/10 §5.8), leitura de JSON, sessão (desafio, 401, 423, 429 e prazo de 15 min), índice do cartão, envio com queda no meio e retomada, nomes no FAT32, remoções e limite de envios guardados.
2. **`e2e.py`**: o `api.c` de verdade, num servidor HTTP de imitação (`httpd_shim.c`, com as mesmas funções do `esp_http_server`), testado pelo `tools/device-sim/pish_client.py`. Cobre sessão, envio, queda no meio do bloco, offset errado (409), hash errado (422), formato errado (415), listas, paginação, remoção e fim da sessão.
3. Se o FastAPI estiver instalado, o mesmo `e2e.py` roda contra o simulador do app (`tools/device-sim/device_sim.py`), para conferir que o firmware e o simulador seguem o mesmo contrato.

O que **não** é testado aqui: o Wi-Fi, o servidor HTTP real do ESP-IDF, a memória e a velocidade do cartão. Isso só na placa (roteiro "Testar a Parte 4" no `firmware/README.md`).
