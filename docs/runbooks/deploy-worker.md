# Runbook — deploy the Worker

> The Worker belongs to the user. Nothing is deployed without explicit
> confirmation. First deployment from zero: see the
> [Cloudflare Worker guide](../guides/worker.md).

## 1. Prerequisites

- Cloudflare account.
- Node 22 and `npm` on the computer that deploys; the board does not run Node.
- `wrangler` installed in `worker/` (`npm ci`).
- A device token for the ESP32; the one-command script generates it.
- The board API key if the script will configure the board; the script prompts
  for it when it is not in `WOLBOX_API_KEY` or `~/.wolbox/api_key`.
- A relay password for the remote UI.

## 2. Local configuration

```bash
cd worker
npm ci
npm run dev
```

- `wrangler dev` brings up the Worker and the DO locally.
- `/health` must respond.
- The WebSocket is tested with a fake device (`tools/fake_device.py`).

## 3. Secrets

The `scripts/deploy-worker.sh` script generates `DEVICE_TOKEN` and
`SESSION_SECRET`, installs the four secrets and points the board at the WSS.
With an active `wrangler login` it only needs the relay password and the board
API key, and prompts for both if they are missing:

```bash
./scripts/deploy-worker.sh
```

For automation:

```bash
CLOUDFLARE_API_TOKEN=... RELAY_PASSWORD='...' scripts/deploy-worker.sh
```

They can also be set by hand:

```bash
npx wrangler secret put DEVICE_TOKEN
npx wrangler secret put DEVICE_ID
npx wrangler secret put RELAY_PASSWORD
npx wrangler secret put SESSION_SECRET
```

- Never in `wrangler.jsonc` or in the repo.
- The device token is generated randomly and is also stored on the ESP32
  (write-only).
- Rotation: see `docs/runbooks/rotate-secrets.md`.

## 4. Durable Object migrations

```bash
npx wrangler deploy
```

- The first time, the migration creates the `DeviceDurableObject` class.
- If the class is renamed, a new migration is added; the previous one is not
  edited.
- Check the status in the Cloudflare panel.

## 5. Deployment

```bash
npx wrangler deploy
```

- Verify the URL `https://<worker>.workers.dev/`.
- Open `/health` and the UI.
- Connect a real or fake device and check the WSS.
- Check `wrangler tail` for errors; no secrets in the logs.

The `workers.dev` subdomain must exist before the first deploy; if not,
Cloudflare asks you to register it in the Workers panel.

## 6. Verification

- `/health` responds 200.
- The UI loads from the Worker.
- The WebSocket accepts the correct token and rejects the wrong one.
- A `wake` reaches the fake device and returns `ack`.
- The DO hibernates without traffic (if applicable).
- The Free plan limits are within expectations.

## 7. Rollback

- Cloudflare lets you return to a previous deployment from the panel or with
  `wrangler rollback`.
- If the change breaks the protocol, return to the previous version and review the
  contract.
- If the DO changed schema, document the migration and the rollback plan.

## 8. Cost and limits

- Free plan: 100,000 requests/day and 13,000 GB-s/day.
- DO with WebSocket Hibernation: idle clock time is not billed.
- If the limit is exceeded, the Worker returns 429; the device retries with
  backoff.
- No machines or MACs are stored in the Worker.

## 9. What not to do

- Do not deploy without confirmation.
- Do not put secrets in public variables.
- Do not use the query string for tokens.
- Do not open the Worker to unexpected origins (CORS).
- Do not promise availability: it is the user's relay.
