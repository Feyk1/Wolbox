# Guides

Practical guides for the device and the services it can use. Start with the
setup portal, continue with the dashboard, then configure the channels.

| Guide | When |
| :--- | :--- |
| [Setup portal](setup-portal.md) | Configure WiFi and the API key from the `Wolbox-XXXX` AP. |
| [Dashboard](dashboard.md) | Learn every screen and control, with screenshots. |
| [Telegram bot](telegram-bot.md) | Wake machines from a Telegram chat. |
| [Cloudflare Worker](worker.md) | Use the relay and the remote UI. |
| [Windows wake setup](windows-wol.md) | Prepare a Windows PC: UEFI/BIOS, adapter and power states. |
| [Wake test](wol-test.md) | Send a magic packet from a computer to isolate the PC/NIC. |

Before the Telegram or Worker guide:

1. Flash the board and complete the configuration AP.
2. Open the local UI at `http://<board-ip>/` and check that the board is online.
3. Keep the API key if you will use the command-line helpers or the one-command
   deploy. The dashboard asks for it when you sign in. It authenticates against
   the board only and is not a Cloudflare credential. The tools read it from
   `~/.wolbox/api_key`, from `WOLBOX_API_KEY`, or prompt for it with hidden
   input. A prompted key is not saved.
4. The setup portal shows the generated API key once. Copy or download it before
   closing the page; it cannot be recovered. If it is lost, open the recovery AP
   again and set a new one.
5. After the AP closes, connect to the same WiFi and open `http://<board-ip>/` to
   configure Telegram and Worker in **Channels**.
6. Do not put the key in a command-line argument: it would remain in the shell
   history and process list.

The design details are in [`docs/design/transports.md`](../design/transports.md).
