# Wolbox Worker

Relay HTTPS del usuario: Durable Object + WebSocket saliente + UI estática.

## Comandos

```bash
npm ci
npm run dev
npm test
npm run typecheck
npm run deploy
```

## Configuración

`wrangler.jsonc` define el DO `DeviceDurableObject`, la migración SQLite y el
binding de assets `ASSETS`.

Secretos (nunca en el repo):

```bash
wrangler secret put DEVICE_TOKEN      # token del ESP32 en el handshake
wrangler secret put DEVICE_ID         # p. ej. wolbox-885721c24868
wrangler secret put RELAY_PASSWORD    # contraseña de la UI remota
wrangler secret put SESSION_SECRET    # firma de la cookie de sesión
```

Para desarrollo local, `wrangler dev --var ...` o un `.dev.vars` ignorado.

## Rutas

| Método | Ruta | Auth | Descripción |
| :--- | :--- | :--- | :--- |
| GET | `/health` | — | Estado del Worker |
| POST | `/api/session` | contraseña | Crea cookie firmada HttpOnly |
| GET | `/api/session` | cookie | Estado de la sesión |
| DELETE | `/api/session` | cookie | Cierra la sesión |
| GET | `/ws/device` | `Bearer DEVICE_TOKEN` | WebSocket del ESP32 |
| GET | `/api/v1/status` | cookie | Pide `status` al dispositivo |
| GET | `/api/v1/devices` | cookie | Pide la lista al dispositivo |
| POST | `/api/v1/wol` | cookie | Pide `wake` al dispositivo |
| POST | `/api/v1/reboot` | cookie | Pide `reboot` al dispositivo |
| GET | `/api/v1/caps` | cookie | Capacidades mínimas del relay |
| GET | `/api/v1/transports` | cookie | Canales vistos por el relay |

`/ws/device` exige `?device=<DEVICE_ID>` y el token en la cabecera
`Authorization`; nunca en la query. El DO guarda el socket, aplica un rate limit
de 30 comandos/min y correlaciona `ack`/`nack` por `id` con timeout de 10 s.

## Pruebas locales

```bash
# terminal 1
npx wrangler dev --port 8789 \
  --var DEVICE_TOKEN:test-device-token \
  --var DEVICE_ID:wolbox-test \
  --var RELAY_PASSWORD:test-password \
  --var SESSION_SECRET:test-session-secret

# terminal 2
node test/fake_device.mjs

# terminal 3
curl -c /tmp/cookies -X POST http://127.0.0.1:8789/api/session \
  -H 'Content-Type: application/json' -d '{"password":"test-password"}'
curl -b /tmp/cookies http://127.0.0.1:8789/api/v1/status
curl -b /tmp/cookies -X POST http://127.0.0.1:8789/api/v1/wol \
  -H 'Content-Type: application/json' -d '{"name":"pc"}'
```

## Estado

Desplegado en `https://wolbox-relay.example.workers.dev`: relay, sesión, auth de
dispositivo, DO con correlación, cliente WebSocket del ESP32 y UI remota. Los
secretos se instalan con `scripts/deploy-worker.sh`; rotación en
`docs/runbooks/rotate-secrets.md`.

## No hacer

- No poner tokens en la query string.
- No guardar equipos ni MACs en el Worker.
- No desplegar sin confirmación.
