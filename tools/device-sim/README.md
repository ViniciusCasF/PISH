# Pulseira simulada (dispositivo simulado)

Servidor falso que imita a **API local do modo de download** da pulseira ([docs/10 §5](../../docs/10-interfaces-e-protocolos.md#5-api-local-do-dispositivo-modo-de-download), com as regras do protótipo no §5.8). Serve para testar o app enquanto a Parte 4 do firmware (Wi-Fi) não existe.

O "cartão" é uma pasta do computador: cada subpasta é uma playlist, com arquivos `.mp3`, como na pulseira. Dá para abrir a pasta e ver as músicas chegando.

## O que ele faz

- Sessão por desafio-resposta (HMAC-SHA256) com o código de pareamento, um celular por vez e espera progressiva depois de 3 códigos errados.
- Envio retomável em blocos (`POST`, `PATCH` e `HEAD` em `/uploads`), com o SHA-256 conferido no fim e o formato conferido pelos primeiros bytes.
- Lista de músicas e playlists, remoção de música e de playlist inteira, espaço livre do cartão.
- MP3 copiados para a pasta pelo computador também aparecem (como na pulseira, RH-02).
- `--fail-every N` simula uma queda a cada N blocos, para testar a retomada.

## Rodar (Windows)

Use o mesmo ambiente Python do servidor de áudio (ou instale `requirements.txt` desta pasta):

```powershell
cd tools\device-sim
..\..\server\.venv\Scripts\activate
python device_sim.py --card cartao --pairing-code 123456
```

Ele mostra:

```text
SoundWatch simulado
  cartão: E:\...\tools\device-sim\cartao  (0 músicas)
  endereço para o app: 192.168.0.10:8080
  código de pareamento: 123456
```

No app, em **Ajustes > Pulseira**, ponha o endereço e o código. Sem `--pairing-code`, ele sorteia um código a cada vez.

| Opção | Padrão | Para que serve |
|---|---|---|
| `--card` | `cartao` | Pasta que faz o papel do microSD |
| `--port` | `8080` | Porta (a mesma da pulseira) |
| `--pairing-code` | sorteado | Código de pareamento (6 dígitos) |
| `--capacity-mb` | `15000` | Tamanho do cartão simulado |
| `--fail-every` | `0` | Simula uma queda a cada N blocos |
| `--chunk-delay-ms` | `0` | Atraso por bloco, para ver a barra de progresso |

### Erro "[Errno 13] error while attempting to bind on address ('0.0.0.0', 8080)"

No Windows, a porta 8080 está em uso por outro programa ou foi reservada pelo sistema (acontece com Hyper-V, WSL e Docker). Use outra porta, por exemplo `--port 8090`, e ponha o mesmo número no endereço do app (`192.168.0.x:8090`). Para ver a causa: `netstat -ano | findstr :8080` (programa usando a porta) e `netsh interface ipv4 show excludedportrange protocol=tcp` (portas reservadas). A pulseira de verdade continua na 8080.

## Script de teste (`pish_client.py`)

Faz pelo terminal o mesmo que o app. Serve para o simulador agora e para a **pulseira de verdade** na subparte 4.7 do firmware. O `send` aceita `*.mp3` (o script expande, também no Windows) e mostra o tempo e os KB/s de cada arquivo e o total: com a pulseira, é a medida real de quanto demora uma playlist.

```powershell
python pish_client.py --host 127.0.0.1:8080 --code 123456 info
python pish_client.py --host 127.0.0.1:8080 --code 123456 send "C:\Musicas\Banda - Som.mp3" --playlist Treino
python pish_client.py --host 127.0.0.1:8080 --code 123456 send "C:\Musicas\Treino\*.mp3" --playlist Treino
python pish_client.py --host 127.0.0.1:8080 --code 123456 list
python pish_client.py --host 127.0.0.1:8080 --code 123456 rm <item_id>
python pish_client.py --host 127.0.0.1:8080 --code 123456 rmplaylist Treino
```

## Testes

```powershell
pip install -r ..\..\server\requirements-dev.txt
python -m pytest
```

O app também tem testes que sobem este simulador (ver [app/README.md](../../app/README.md#testes)).
