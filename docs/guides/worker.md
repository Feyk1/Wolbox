# Cloudflare Worker

> Set up the Worker relay from scratch. Protocol details are in
> [`docs/design/transports.md`](../design/transports.md); operations, rollback
> and rotation are in [`docs/runbooks/deploy-worker.md`](../runbooks/deploy-worker.md).

## 1. What runs where

| Piece | Runs on | Role |
| :--- | :--- | :--- |
| Board | ESP32 | Local UI, wake and configuration; opens an outbound WebSocket |
| Worker | Cloudflare | Remote UI and relay; keeps the WebSocket to the board |
| `wrangler` | Your computer | Deploys the Worker; it is not installed on the board |

The board **does not upload the Worker or its page**. The Worker serves its own
copy of the UI, deployed from this repository with `wrangler`. The board only
stores the Worker URL and the device token, then connects outbound. The local UI
in LittleFS is a separate copy served by the ESP32.

The Free plan is enough for personal use. Nothing is deployed without explicit
confirmation.

## 2. Credentials

| Name | Created by | Stored in | Used for |
| :--- | :--- | :--- | :--- |
| Cloudflare API token | You, or `wrangler login` | Your computer | Deploying only |
| `DEVICE_TOKEN` | The deploy script, or you | Worker secret and board | WebSocket handshake |
| `DEVICE_ID` | The board | Worker secret | Matching the socket to the board |
| `RELAY_PASSWORD` | You | Worker secret | Remote UI login |
| `SESSION_SECRET` | The deploy script, or you | Worker secret | Signing the session cookie |
| API key | Board provisioning | Browser, `WOLBOX_API_KEY`, or `~/.wolbox/api_key` | Board LAN API only |

The API key is **not** a Worker secret and is never sent to Cloudflare. The
one-command script uses it to read `device_id` from the board and save the Worker
URL and token on the board. If you configure from the dashboard, you use the API
key to log in, but the Worker never sees it.

`DEVICE_TOKEN` is the token the board and the Worker share. It is generated when
you deploy, not typed on the board first.

## 3. What you need

- A Cloudflare account.
- Node.js 22 and `npm` **on the computer that deploys**. The board does not need
  Node.
- The board on the LAN and reachable.
- The board API key, for the one-command script or the dashboard login.
- A relay password of at least 12 characters.

## 4. Create the Worker

1. Sign in at `dash.cloudflare.com`.
2. Open **Workers & Pages**. Register a `workers.dev` subdomain if Cloudflare
   asks for one; it is required for the first deploy.
3. Install dependencies:

    ```bash
    cd worker
    npm ci
    ```

4. Authenticate `wrangler`:

    ```bash
    npx wrangler login
    ```

    On a headless machine, create an API token with **Workers Scripts:Edit** and
    **Durable Objects:Edit**, then export `CLOUDFLARE_API_TOKEN` and
    `CLOUDFLARE_ACCOUNT_ID`.

5. Build the relay UI and copy it to the Worker:

    ```bash
    ./scripts/build-worker-ui.sh
    ```

    This copies `ui/dist` to `worker/public`. It is the page the Worker will
    serve after the deploy; the ESP32 does not send it.

## 5. Deploy and connect the board

### One command

If you already ran `npx wrangler login`:

```bash
./scripts/deploy-worker.sh
```

The script prompts for the relay password and the board API key when they are
not in the environment. For automation:

```bash
CLOUDFLARE_API_TOKEN=... RELAY_PASSWORD='...' ./scripts/deploy-worker.sh
```

If `WOLBOX_API_KEY` is not set, the script reads `WOLBOX_API_KEY_FILE`
(`~/.wolbox/api_key`) or prompts for the key with hidden input. A prompted key
is kept in memory and is not written to disk. It does not accept the key as a
command-line argument, because that would leave it in the shell history and
process list.

The script:

1. Reads `device_id` from the board with its API key.
2. Generates `DEVICE_TOKEN` and `SESSION_SECRET`.
3. Deploys the Worker and installs `DEVICE_TOKEN`, `DEVICE_ID`,
   `RELAY_PASSWORD` and `SESSION_SECRET` as secrets.
4. Saves the Worker URL and device token on the board and enables the channel.
5. Prints the `https://<worker>.workers.dev` URL.

Environment overrides:

| Variable | Default | Purpose |
| :--- | :--- | :--- |
| `WOLBOX_BOARD` | `http://wolbox.local` | Board base URL; use the IP if mDNS is not available |
| `WOLBOX_API_KEY` | — | Board API key; not written to disk |
| `WOLBOX_API_KEY_FILE` | `~/.wolbox/api_key` | API key file |
| `CLOUDFLARE_API_TOKEN` | — | Deploy token; optional with `wrangler login` |
| `RELAY_PASSWORD` | — | Remote UI password; prompted if unset |
| `CLOUDFLARE_ACCOUNT_ID` | Detected with `wrangler whoami` | Account with several |

### Manual setup

```bash
cd worker
npx wrangler deploy
npx wrangler secret put DEVICE_TOKEN      # openssl rand -hex 32
npx wrangler secret put DEVICE_ID         # same as /api/v1/status
npx wrangler secret put RELAY_PASSWORD    # remote UI password
npx wrangler secret put SESSION_SECRET    # openssl rand -hex 32
```

The Worker is not usable until those four secrets exist. Then open the local
dashboard, go to **Channels → Cloudflare Worker**, paste the
`https://<worker>.workers.dev` URL and the same `DEVICE_TOKEN`, and save. The
board converts the URL to `wss://` and connects to `/ws/device`.

`DEVICE_ID` must match the board's `device_id` exactly.

## 6. Verify

1. Open `https://<worker>.workers.dev/health`; it must return `200`.
2. Open `https://<worker>.workers.dev/` and sign in with `RELAY_PASSWORD`.
3. Check status, devices and one wake.
4. In the local dashboard, the Worker channel must be `online`.
5. Watch `npx wrangler tail` for errors; no secrets should appear.

## 7. Cost and limits

| Resource | Free plan | Note |
| :--- | :--- | :--- |
| Requests | 100,000 per day | Personal use is far below |
| Duration | 13,000 GB-s per day | DO hibernates without traffic |
| Durable Objects | Included | Stores the socket, not machines |

The Worker does not store machines, MACs or LAN secrets. If a limit is exceeded,
it returns `429` and the board retries with backoff.

## 8. Security and rollback

- Secrets live in Wrangler, never in `wrangler.jsonc` or the repository.
- Rotate them with [`docs/runbooks/rotate-secrets.md`](../runbooks/rotate-secrets.md).
- Roll back with `npx wrangler rollback` or the Cloudflare panel.
- If the protocol changes, return to the previous deployment and review the
  contract before deploying again.
- Do not open CORS to unexpected origins or put tokens in the query string.

## 9. Troubleshooting

| Symptom | Likely cause | Fix |
| :--- | :--- | :--- |
| Deploy asks for an account | Token cannot see several accounts | Export `CLOUDFLARE_ACCOUNT_ID` |
| `workers.dev` URL missing | Subdomain not registered | Register it in the Cloudflare panel |
| Channel stays `offline` | URL, token or `DEVICE_ID` mismatch | Save the same values on both sides |
| `/health` works but UI fails | Assets not built | Run `./scripts/build-worker-ui.sh` |
| Wake returns `nack` | Unknown device | Save the device on the board first |
