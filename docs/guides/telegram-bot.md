# Telegram bot

> Set up the Telegram channel from scratch. Protocol and command details are in
> [`docs/design/transports.md`](../design/transports.md).

## 1. What you need

- Telegram on a phone or desktop.
- The board provisioned and reachable on the LAN.
- Its API key.

The bot is the remote control. The board polls Telegram over HTTPS, so it needs
outbound Internet access and a valid clock (SNTP). Use one bot per board: long
polling allows a single consumer.

## 2. Create the bot

1. Open Telegram and search for `@BotFather`.
2. Send `/newbot`.
3. Choose a display name, for example `Wolbox home`.
4. Choose a username that ends in `bot`, for example `wolbox_home_bot`.
5. Copy the token that BotFather returns. It looks like
   `123456789:AA...` and is shown only once.

Treat the token as a password: anyone with it controls the bot. Do not reuse a
bot that another program already polls; two consumers cause a `409` conflict.

## 3. Get the chat ID

1. Open the new bot and send `/start`.
2. Ask `@userinfobot` for your numeric ID, or open
   `https://api.telegram.org/bot<TOKEN>/getUpdates` and read
   `result[].message.chat.id`.
3. Save that number. It is the allowlist: only this chat can run commands.

For a private chat the user ID and the chat ID are the same. The browser method
puts the token in the URL and history; prefer `@userinfobot` or the helper below.

## 4. Save it in Wolbox

### From the dashboard

1. Open `http://<board-ip>/`.
2. Go to **Channels → Telegram**.
3. Paste the token and the chat ID, then **Save**.
4. The board calls `getMe`. The card shows the bot username and `online`.
5. Send `/status` or `/wol <name>` from the authorized chat.

### From the command line

The helper reads the token from the environment, finds the chat ID in the last
update and posts the configuration. It never prints the token.

```bash
TELEGRAM_BOT_TOKEN='123456789:AA...' \
  ./tools/telegram_setup.py --board http://<board-ip>
```

It reads the API key from `~/.wolbox/api_key` by default, from
`WOLBOX_API_KEY`, or prompts for it with hidden input. A prompted key is not
saved.

## 5. Test

| Command | Expected result |
| :--- | :--- |
| `/status` | Heap, WiFi, channels and last wake |
| `/devices` | Saved machines |
| `/wol pc` | Wake confirmation for `pc` |
| `/help` | Command list |

The full command table is in
[`docs/design/transports.md`](../design/transports.md#31-commands).

## 6. Security and revocation

- The token is write-only: the API never returns it and the logs never include
  it. It is stored sealed in NVS.
- Revoke it in `@BotFather` with `/revoke`, choose the bot, then save the new
  token in the dashboard.
- The board detects a `401` and asks for the token again.
- Rotation steps: [`docs/runbooks/rotate-secrets.md`](../runbooks/rotate-secrets.md).

## 7. Troubleshooting

| Symptom | Likely cause | Fix |
| :--- | :--- | :--- |
| `400 INVALID_ARGUMENT` | Bad token or `getMe` failed | Copy the token again from BotFather |
| `409` conflict | Another program polls the same bot | Stop it or create a dedicated bot |
| Card stays `offline` | No Internet, DNS or SNTP | Check WiFi, gateway and clock |
| Bot ignores the chat | The `chat_id` is not the allowlist | Send `/start` and save the right ID |
| Bot replies but wake fails | Unknown device name | Use `/devices` and the saved name |
