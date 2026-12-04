# Dashboard guide

> The screenshots on this page use a demo device (`wolbox-demo`), a demo network
> (`HomeLab-2.4G`), synthetic MAC addresses and example URLs. They do not show a
> real installation.

Wolbox has two dashboard contexts:

- **LAN UI** — served by the ESP32 at `http://<device-ip>/` or
  `http://wolbox.local/`. Full control: devices, scan, channels, pairing and
  restart.
- **Worker UI** — served by the Cloudflare Worker at
  `https://<worker>.workers.dev/`. Remote, read-only for configuration; it can
  wake devices and restart the board.

Both use the same screens and the same design. The differences are called out in
each section.

## 1. Open the dashboard

### LAN

![LAN access gate](../assets/screenshots/lan-login.png)

*The LAN gate asks for the API key saved during provisioning.*

| Element | What it does |
| :--- | :--- |
| Language selector | Switches English and Spanish. English is the default. |
| `LAN` badge | Confirms that this is the local dashboard. |
| API key | The key shown once by the setup portal. It is kept in `sessionStorage`, so closing the tab forgets it. |
| Eye button | Shows or hides the key while typing. |
| Sign in | Enabled when the field is not empty. A wrong key keeps the gate and shows an error. |

Open `http://wolbox.local/` when the client supports mDNS; otherwise use the
device IP. Android browsers generally do not resolve `.local` names, so on a
phone use `http://<device-ip>/` or a local DNS entry on the router. The dashboard
is HTTP on the LAN; the Worker is HTTPS.

### Remote

![Worker access gate](../assets/screenshots/relay-login.png)

*The Worker gate asks for the relay password.*

| Element | What it does |
| :--- | :--- |
| `REMOTE` badge | Confirms that the UI is running from the Worker. |
| Worker password | The `RELAY_PASSWORD` secret set in the Worker. |
| Sign in | Creates a signed session cookie. It ends with **Sign out** in System or when the cookie expires. |

The Worker password is separate from the LAN API key. Do not reuse it.

## 2. Status

![Status screen](../assets/screenshots/status.png)

*Status is the landing screen. It refreshes every 10 seconds and on demand.*

| Card | What it shows | Notes |
| :--- | :--- | :--- |
| WiFi | Connection state, SSID, IP and signal | The Worker UI omits the signal because the relay does not receive it. |
| Device | Identifier, firmware version, uptime and free heap | Identifier and version come from the board in both contexts. |
| Channels | Telegram and Cloudflare Worker state | `Online`, `Retrying`, `Disabled`, etc. |
| Last wake | The last device and how long ago it was woken | The Worker UI shows “No machine has been woken yet” because the relay does not carry `last_wake`. |

![Status cards](../assets/screenshots/status-cards.png)

*The four cards: WiFi, device, channels and last wake.*

The **Refresh** button forces an immediate read. The footer shows the context
(`LAN UI` or `Worker UI`) and the version.

Use this screen to confirm that the board is online, the WiFi is healthy and
both channels are up before trying a wake.

## 3. Devices

![Devices screen](../assets/screenshots/devices.png)

*Devices holds the saved machines. The list and the add form are separate
blocks.*

### Add a device

![Add device form](../assets/screenshots/devices-add.png)

| Field | What it does |
| :--- | :--- |
| Name | A short name, 1–31 characters. Used by the API and Telegram (`/wol <name>`). |
| MAC | `AA:BB:CC:DD:EE:FF`, `AA-BB-CC-DD-EE-FF` or 12 hex characters. |
| Mode | `Automatic`, `Broadcast` or `Unicast`. See the table below. |
| Add | Saves the device in NVS and reloads the list. |

The note under the form explains the automatic mode. Duplicate MACs are
rejected.

### Selection bar

![Device list and selection bar](../assets/screenshots/devices-list.png)

The selection bar is the header of the list panel. It is not a separate block:

| Element | What it does |
| :--- | :--- |
| Select all | Selects or clears every saved device. It is aligned with the row checkboxes. |
| Selected count | Shows how many devices are selected. |
| Wake selected | Sends one magic packet to each selected device. Disabled when nothing is selected. |
| Wake all | Asks for confirmation and wakes every saved device. |

The response lists one result per target, with the modes that were sent or the
error. A failure on one device does not stop the others.

### Device rows

| Element | What it does |
| :--- | :--- |
| Checkbox | Adds the device to the selection. |
| Name and MAC | Identity of the saved machine. |
| Last IP | Last address seen by the ARP scan, or “No known IP”. |
| Mode | Changes the wake strategy for that device immediately. |
| Delete | Asks for confirmation and removes the device from NVS. |

### Wake modes

| Mode | What it sends | When to use it |
| :--- | :--- | :--- |
| Automatic | Limited broadcast, then directed broadcast, then unicast | Default. Covers most home networks. |
| Broadcast | The subnet broadcast address | When the router blocks limited broadcast or the target is on the same subnet. |
| Unicast | The last known IP address | When broadcasts are filtered; the device must have a recent IP. |

A sleeping machine does not answer ARP, so the scan cannot find it. Add it by
name and MAC instead.

`Automatic` tries broadcast and, when the device has a known last IP, unicast.
Some NICs ignore broadcast-only packets; if the PC does not wake, set **Unicast**
and make sure the last IP is known. The scan records it while the PC is awake.

### Remote

In the Worker UI the list is read-only: you can select and wake, but the add
form, mode selector and delete button are hidden. Edit devices on the LAN.

## 4. Scan

![Scan screen](../assets/screenshots/scan.png)

*Scan finds machines that are awake on the local network. Sleeping machines do
not appear.*

| Element | What it does |
| :--- | :--- |
| Timeout | How long the ARP sweep waits: 3, 5 or 10 seconds. |
| Scan | Starts the sweep and shows the number of hosts and the duration. |
| Results | IP, MAC and vendor for every host that answered. |
| Name | The name that will be saved for that host. It is prefilled from the vendor and IP. |
| Selection bar | Same pattern as Devices: select all, count, save selected, save all. |
| Save selected / Save all | Adds the hosts to Devices in automatic mode. Duplicates are skipped. |

![Scan results](../assets/screenshots/scan-results.png)

*The results panel: selection bar, host rows and editable names.*

The hint under the list points to manual add in Devices. Scan is available only
in the LAN UI; the Worker has no Scan tab.

## 5. Channels

![Channels screen](../assets/screenshots/channels.png)

*Channels configures the two outbound paths. The state badge is read from the
board.*

### Telegram

![Telegram card](../assets/screenshots/channels-telegram.png)

| Element | What it does |
| :--- | :--- |
| State badge | `Online`, `Retrying`, `Disabled`, etc. |
| Bot | The `@username` returned by Telegram after a successful connection. |
| How to create the bot | Collapsible steps: BotFather, token, `/start`, chat ID from `@userinfobot`. |
| Bot token | The token from BotFather. It is sent once and stored encrypted. |
| Authorized chat ID | The numeric chat ID allowed to send commands. It is required; the placeholder shows the format. |
| Save | Stores the token and chat ID and starts long polling. |
| Disable Telegram | Asks for confirmation. The last enabled channel cannot be disabled. |

Only the authorized chat can send commands. The token is never shown back.

### Cloudflare Worker

![Cloudflare Worker card](../assets/screenshots/channels-worker.png)

| Element | What it does |
| :--- | :--- |
| Worker URL | The deployed Worker, for example `https://wolbox-relay.example.workers.dev`. |
| Device token | The `DEVICE_TOKEN` secret configured in the Worker. |
| Save | Stores both values and opens the outbound WebSocket. |
| Disable Worker | Asks for confirmation; the last channel cannot be disabled. |
| How to deploy the Worker | Collapsible steps and the commands. |

The Worker card also shows the configured URL as a text line once it is saved.

### Remote

In the Worker UI the channel cards are read-only. The state still comes from the
device, so a channel that is retrying or disabled is shown correctly. Configure
tokens on the LAN.

## 6. System

![System screen](../assets/screenshots/system.png)

| Card | What it does |
| :--- | :--- |
| Device | Identifier, firmware version, board target and flash size. The Worker UI hides target and flash because the relay does not receive them. |
| Restart | Clean restart. It does not count toward the three dirty boots that open the recovery AP. |
| Open configuration AP | Opens the setup AP without erasing the configuration. The LAN API pauses while the portal is active. LAN only. |
| API key | **Change key** returns to the gate; the key is not stored on the server. In the Worker UI this card is **Worker session** with **Sign out**. |

A clean restart keeps WiFi, devices, channels and the API key.

## 7. Remote UI

![Remote status](../assets/screenshots/relay-status.png)

The Worker UI keeps Status, Devices, Channels and System. It removes Scan,
device editing, channel editing and the pairing card. The `REMOTE` badge and the
`Worker UI` footer make the context clear.

![Remote devices](../assets/screenshots/relay-devices.png)

*Remote Devices keeps selection and wake, but hides add, mode and delete.*

![Remote channels](../assets/screenshots/relay-channels.png)

*Remote Channels shows the state read from the board; editing is hidden.*

![Remote system](../assets/screenshots/relay-system.png)

*Remote System hides target, flash and the configuration AP; it shows the Worker
session instead of the API key.*

The relay forwards the channel state and the device list, including the last IP,
so wake and status work. It does not forward the WiFi signal, `last_wake`, target
or flash; those fields are omitted instead of showing the Worker's own values.

## 8. Setup portal

The `Wolbox-XXXX` AP and the setup portal have their own guide:
[Setup portal](setup-portal.md). It covers the pairing code, the network scan,
the WiFi credentials and the API key card.

## 9. Language and theme

![Header controls](../assets/screenshots/topbar.png)

*The language selector and the target chip share the same height and shape.*

- English is the default; Spanish is available from the selector in the header.
- The choice is stored in `localStorage` and survives reloads.
- The dashboard follows the system light or dark preference.
- The setup portal has its own language selector and also follows the system
  theme.

## 10. Troubleshooting

| Symptom | What to check |
| :--- | :--- |
| The LAN gate rejects the key | Use the key from the setup portal. If it is lost, open the configuration AP with three quick resets and set a new one. |
| The Worker gate rejects the password | It is `RELAY_PASSWORD`, not the device token or the API key. |
| No devices in the list | Add one by name and MAC, or run Scan while the target is awake. |
| Scan finds nothing | Increase the timeout and confirm the client is on the same subnet. |
| A channel shows `Retrying` | Check the token, the chat ID or the Worker URL and token. |
| Wake reports success but the PC stays off | Check BIOS/UEFI WoL, ErP/EuP, the NIC driver and the chosen mode. The magic packet can be correct while the NIC is not configured to wake on it. Follow [Windows wake setup](windows-wol.md) or test the PC directly with [Wake test](wol-test.md). |
| Wireshark shows the magic packet but the PC stays off | Enable **Wake on Magic Packet** and **Shutdown Wake-On-Lan** in the NIC advanced properties, disable EEE/Green Ethernet, check ErP/EuP, and try directed broadcast, unicast or UDP port 7. |
| The Worker UI shows fewer fields | Signal, last wake, target and flash are not relayed; this is expected. |
| `wolbox.local` does not open on Android | Android does not resolve `.local` in the browser. Use `http://<device-ip>/` or add a local DNS record on the router. |

## Related

- [Interface design](../design/ui.md)
- [Telegram bot](../guides/telegram-bot.md)
- [Cloudflare Worker](../guides/worker.md)
- [Recover the configuration AP](../runbooks/recover-ap.md)
