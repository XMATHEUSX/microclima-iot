# Mosquitto

## Criar usuários

```bash
docker run --rm -it -v "$PWD/config:/cfg" eclipse-mosquitto:2 \
  sh -c "mosquitto_passwd -c /cfg/passwd esp32 && mosquitto_passwd /cfg/passwd telegraf"
```

O arquivo `config/passwd` está no `.gitignore`.

## Certificados TLS

Opção simples para o MVP: CA própria.

```bash
mkdir -p certs && cd certs
# CA
openssl req -new -x509 -days 3650 -nodes -subj "/CN=microclima-ca" -keyout ca.key -out ca.crt
# Servidor (use o IP ou domínio da VPS no CN)
openssl req -new -nodes -subj "/CN=SEU_DOMINIO_OU_IP" -keyout server.key -out server.csr
openssl x509 -req -in server.csr -CA ca.crt -CAkey ca.key -CAcreateserial -days 3650 -out server.crt
chmod 644 server.key   # o container roda como usuário mosquitto
```

Copie o conteúdo de `ca.crt` para `firmware/esp32-irrigacao/include/secrets.h` (constante `MQTT_CA_CERT`), para que o ESP32 valide o servidor.

Se tiver um domínio, prefira Let's Encrypt via Caddy e aponte `certfile`/`keyfile` para os arquivos gerados.

## Testar

```bash
mosquitto_sub -h SEU_DOMINIO_OU_IP -p 8883 --cafile certs/ca.crt \
  -u telegraf -P 'senha' -t 'microclima/irrigacao/#' -v
```
