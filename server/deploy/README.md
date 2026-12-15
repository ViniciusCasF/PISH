# Servidor de áudio numa VM do Google Cloud

Com o servidor na nuvem, o app baixa as músicas por qualquer internet (Wi-Fi ou dados móveis), sem o computador da equipe. Só o envio à pulseira continua exigindo o celular e a pulseira na mesma rede (o hotspot do celular serve).

> Conferido em 14/12/2026 numa **e2-micro** (Debian 12, `us-central1`): o YouTube não bloqueou o IP da VM, e uma música levou uns 50 s para baixar. O YouTube pode começar a bloquear IPs de nuvem a qualquer momento; se isso acontecer, o erro aparece no app como falha do spotDL ("Sign in to confirm you're not a bot").

## 1. Criar a VM

No [Console do Google Cloud](https://console.cloud.google.com) > **Compute Engine > Instâncias de VM > Criar instância**:

| Campo | Valor |
|---|---|
| Região | `us-central1`, `us-east1` ou `us-west1` (nível gratuito) |
| Máquina | Série **E2**, **e2-micro** |
| Disco | **Debian 12 (bookworm), x86/64**, **disco permanente padrão**, 30 GB |
| Firewall | Deixe HTTP e HTTPS desmarcados |

A estimativa do painel mostra uns US$ 6 por mês porque não desconta o nível gratuito. O desconto aparece no faturamento. O IP externo pode custar alguns dólares por mês.

## 2. Mandar o código para a VM

O repositório é privado, então a VM não clona sozinha. No computador, gere um pacote só com o servidor:

```powershell
cd C:\app_pish\PISH\server
tar -czf "$env:USERPROFILE\Desktop\soundwatch-server.tar.gz" soundwatch_server requirements.txt deploy
```

Na VM, abra o **SSH** (botão na página da instância). Na janela do SSH, toque na engrenagem ou em **Fazer upload do arquivo** (Upload file) e escolha o `soundwatch-server.tar.gz` da Área de Trabalho. Ele vai para a pasta pessoal da VM.

## 3. Instalar

Na janela do SSH:

```bash
rm -rf soundwatch-server && mkdir soundwatch-server && tar -xzf soundwatch-server.tar.gz -C soundwatch-server
cd soundwatch-server
sudo bash deploy/install-vm.sh
```

O script:

- instala Python, ffmpeg e uma swap de 1 GB;
- cria o usuário `soundwatch`, o ambiente Python em `/opt/soundwatch` e o Deno do spotDL;
- gera um **token** em `/etc/soundwatch.env` (as rotas, menos `/health`, exigem o token);
- cria o serviço `soundwatch`, que sobe sozinho quando a VM liga e volta se cair.

No fim, ele mostra o **endereço** e o **token** para pôr no app.

Para atualizar o código depois: gere o pacote de novo, faça o upload e repita o passo 3. O token e as músicas baixadas continuam.

## 4. Liberar a porta 8700 no firewall

No Console: **Rede VPC > Firewall > Criar regra de firewall**:

| Campo | Valor |
|---|---|
| Nome | `soundwatch-8700` |
| Direção | Entrada |
| Ação | Permitir |
| Destinos | Todas as instâncias da rede |
| Intervalos de IPv4 de origem | `0.0.0.0/0` |
| Protocolos e portas | TCP, porta `8700` |

Confira no navegador do celular: `http://<IP-externo>:8700/api/v1/health` deve responder `"status":"ok"`.

## 5. No app

**Ajustes > Servidor de áudio:** endereço `http://<IP-externo>:8700` e o token. Toque em **Salvar e testar**: deve aparecer `fonte: spotdl`.

## Comandos úteis na VM

```bash
sudo systemctl status soundwatch          # está rodando?
sudo journalctl -u soundwatch -f          # log ao vivo (Ctrl+C para sair)
sudo systemctl restart soundwatch         # reiniciar
sudo grep TOKEN /etc/soundwatch.env       # ver o token
du -sh /var/lib/soundwatch/tracks         # espaço usado pelas músicas
sudo -u soundwatch /opt/soundwatch/venv/bin/pip install -U spotdl yt-dlp && sudo systemctl restart soundwatch   # se o YouTube mudar e o spotDL quebrar
```

## Cuidados

- **Token sem HTTPS:** a conexão é HTTP simples, então o token passa sem criptografia. Serve para o protótipo; para algo além disso, ponha HTTPS (Caddy com um domínio, ou um túnel da Cloudflare).
- **IP externo:** se a VM for parada e ligada de novo, o IP pode mudar. Para fixar, reserve um IP estático (**Rede VPC > Endereços IP**); ele custa alguns dólares por mês.
- **Uso restrito** aos testadores da equipe ([ADR-014](../../docs/13-decisoes-de-arquitetura.md#adr-014--protótipo-áudio-baixado-com-o-spotdl-atrás-de-um-provedor-trocável)). Não divulgue o endereço nem o token.
- **Créditos:** os créditos de avaliação do Google expiram (normalmente em 90 dias). Se não for usar a VM, pare a instância.
