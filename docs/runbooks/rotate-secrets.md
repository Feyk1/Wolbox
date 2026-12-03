# Runbook — rotate secrets

> Never paste a secret into chat, an issue or a document. Use the secret manager or
> the private form.

## 1. Telegram token

1. Open `@BotFather` → `/revoke` → choose the bot.
2. Copy the new token.
3. Go to the UI → Channels → Telegram.
4. Paste the token and the `chat_id`; save.
5. The device calls `getMe`; if it fails, it does not save.
6. Send `/status` from the authorized chat and confirm the response.

If the token was leaked:

- revoke it immediately;
- review the Worker/Telegram logs;
- change the `chat_id` if you suspect the chat.

## 2. Device API key

1. Go to the UI → System → API.
2. Generate a new key (32 random bytes).
3. Store it in the user's secret manager.
4. The previous key stops working.
5. Update the clients that use it.

The previous key cannot be recovered: only its hash is stored.

## 3. Worker secret

1. Generate a new token in Cloudflare (`wrangler secret put DEVICE_TOKEN`).
2. Update the device through the UI (write-only).
3. Deploy the Worker.
4. Check `/health` and the WebSocket.
5. Revoke the previous token.

## 4. After rotating

- The affected channel returns to `online`.
- `/api/v1/status` does not show secrets.
- The logs do not contain the secret.
- The old secret no longer works.
- The rotation was recorded without the value.
