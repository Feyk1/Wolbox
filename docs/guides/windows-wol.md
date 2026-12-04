# Wake a Windows PC

> Wolbox sends the magic packet; the PC decides whether to wake. This guide
> prepares Windows 10 and 11: UEFI/BIOS, the network adapter and the power
> states. Apply it before blaming the board, the Worker or the packet.

These steps assume a wired Ethernet connection. Wi-Fi wake (WoWLAN) is more
limited; see [WoL design](../design/wol.md) for the difference.

## 1. Check what the PC supports

Open an elevated Command Prompt and run:

```bat
powercfg /a
```

Read the list of available and unavailable sleep states:

| State | What it means | What to do |
| :--- | :--- | :--- |
| Standby (S3) | Classic sleep: RAM stays powered. | The easiest case; wake from S3 usually works once the NIC is armed. |
| Standby (S0 Low Power Idle) | Modern Standby. | WoL depends on the firmware, the NIC and the driver. Some systems cannot wake from it; test S3/S4/S5 or check the vendor. |
| Hibernate (S4) | Suspend to disk. | Works if the NIC stays armed. Enable it with `powercfg /hibernate on` if it is missing. |
| Fast Startup | Hybrid shutdown. | Disable it: with Fast Startup, "Shut down" is not a full S5. |
| Not available | The firmware does not expose that state. | Modern Standby systems often hide S3. Use the states that are listed. |

If S3 is unavailable and only S0 Low Power Idle appears, the PC uses Modern
Standby. Many Wi-Fi cards and some Ethernet drivers cannot wake from it, even
when WoL is enabled. In that case, test hibernate and shutdown, or check the
vendor documentation for the exact model.

Next, confirm that Windows has the adapter armed:

```bat
powercfg /devicequery wake_armed
powercfg /lastwake
```

- `wake_armed` lists the devices allowed to wake the PC. The Ethernet adapter
  must be there.
- `lastwake` shows what woke the PC last. After a successful magic packet it
  should name the adapter; if it says power button, the wake was manual.
- If the adapter is missing, list the programmable devices and enable it by its
  exact name:

```bat
powercfg /devicequery wake_programmable
powercfg /deviceenablewake "Realtek PCIe GbE Family Controller"
```

Use the name exactly as Windows prints it. `powercfg /devicedisablewake "<name>"`
undoes it.

PowerShell shows the same state and the driver capabilities:

```powershell
Get-NetAdapter | Format-Table Name, InterfaceDescription, Status
Get-NetAdapterPowerManagement -Name "Ethernet" |
    Format-List WakeOnMagicPacket, WakeOnPattern
```

Use the `Name` value from the first command; adapters are often called
`Ethernet`, `Ethernet 2` or `Wi-Fi`. `WakeOnMagicPacket` should be `Enabled`,
not `Unsupported`. If it is `Unsupported`, the driver or the firmware does not
expose WoL.

### Find the MAC

Wolbox needs the Ethernet adapter's MAC, not the Wi-Fi one:

```bat
getmac /v
ipconfig /all
```

Use the **Physical Address** of the adapter that has the link. A USB dock adapter
has its own MAC; if you change docks, update the device in Wolbox.

## 2. UEFI/BIOS

The names vary by vendor and model. Look for these options:

| Setting (usual names) | Value | Why |
| :--- | :--- | :--- |
| Wake on LAN, Power On by PCI-E, Resume by LAN | Enabled | Arms the NIC for S3, S4 and S5. |
| ErP Ready, EuP Ready | Disabled | Keeps +5VSB standby power on the NIC. |
| Deep Sleep, Deep S5 | Disabled | Some boards cut power to the NIC in S5. |
| Wake on WLAN, WoWLAN | Enabled | Only if you wake over Wi-Fi. |

Steps:

1. Enter UEFI/BIOS (usually `Del`, `F2` or `F10` at boot).
2. Enable the WoL option and disable ErP/EuP and deep sleep.
3. Save and exit.
4. Shut down, unplug the PSU for about 30 seconds (or switch it off), plug it
   back in and boot. Some boards only apply the change after a cold power cycle.
5. Shut down again and check the NIC or switch link LED. If it is off, the NIC
   has no standby power; revisit ErP and deep sleep. Some NICs turn the LED off
   while still listening, so treat it as a hint, not proof.

Do not confuse the UEFI **Fast Boot** option with Windows **Fast Startup**; they
are different settings. After a BIOS update or a CMOS clear, the WoL options
return to their defaults and must be set again.

Some boards only support wake from S3/S4. If the NIC has no standby power in S5,
no packet can wake the PC from shutdown; use sleep or hibernate instead.

## 3. Windows power settings

### Disable Fast Startup

With Fast Startup, "Shut down" writes a hibernation image and may not arm the NIC
for a real S5 wake.

1. Open **Control Panel** → **Hardware and Sound** → **Power Options**.
2. Click **Choose what the power buttons do**.
3. Click **Change settings that are currently unavailable**.
4. Uncheck **Turn on fast startup (recommended)** and save.

To confirm the setting, query the registry:

```bat
reg query "HKLM\SYSTEM\CurrentControlSet\Control\Session Manager\Power" /v HiberbootEnabled
```

`HiberbootEnabled` should be `0x0`. If it is `0x1`, Fast Startup is still on.

If you also want S4, keep hibernation enabled:

```bat
powercfg /hibernate on
```

`powercfg /a` should now list Hibernate. Disabling hibernation also disables Fast
Startup, but then S4 is no longer available; choose one.

### Confirm the wake device

The adapter must be armed, not only enabled in the driver:

```bat
powercfg /devicequery wake_armed
```

If it is missing, use `powercfg /deviceenablewake` as shown in section 1. Some
drivers only expose the setting after the vendor driver is installed.

## 4. Network adapter

Open **Device Manager** (`devmgmt.msc`) → **Network adapters** → right-click the
Ethernet adapter → **Properties**.

### Advanced tab

| Property (names vary) | Value |
| :--- | :--- |
| Wake on Magic Packet | Enabled |
| Wake on Pattern Match | Disabled |
| Shutdown Wake-On-Lan, Wake on LAN after shutdown | Enabled |
| Energy Efficient Ethernet, EEE | Disabled |
| Green Ethernet, Power Saving Mode | Disabled |
| Selective Suspend | Disabled |

`Shutdown Wake-On-Lan` is the option that covers S5 on many Realtek NICs. If it is
missing, the driver does not support wake from shutdown.

### Power Management tab

- Check **Allow this device to wake the computer**.
- Check **Only allow a magic packet to wake the computer**.

Keep **Allow the computer to turn off this device to save power** checked. On
several drivers, unchecking it disables the wake options in the same tab.

If the **Power Management** tab or the wake properties are missing, install the
vendor driver (Intel, Realtek, Broadcom) instead of relying on the generic
Windows driver.

PowerShell can list the driver properties and their current values:

```powershell
Get-NetAdapterAdvancedProperty -Name "Ethernet" |
    Where-Object DisplayName -match 'Wake|Energy|Green|Shutdown' |
    Format-Table DisplayName, DisplayValue
```

The display names depend on the driver. Set them in the GUI; scripting with
`Set-NetAdapterAdvancedProperty` only works when the driver exposes the exact
name and value.

## 5. Test each power state

Test in this order. Each state proves a different part of the chain.

1. **Sleep (S3):** Start → Power → Sleep. Send a magic packet.
2. **Hibernate (S4):** run `shutdown /h`. Send another packet.
3. **Shut down (S5):** Start → Shut down, with Fast Startup disabled. Send again.

Send the packet from the dashboard or from a host on the same LAN:

```bash
python3 tools/wol_probe.py --mac 02:00:00:00:00:01 --target 192.168.1.50
```

The host-side [Wake test](wol-test.md) separates the PC from the board: if the
packet from a computer does not wake the PC, Wolbox is not the problem.

| Works from | Fails from | Likely cause |
| :--- | :--- | :--- |
| S3 | S4 | Hibernation not armed, or the NIC driver cannot wake from S4. |
| S3, S4 | S5 | ErP/EuP, deep sleep, Fast Startup or the shutdown WoL option. |
| Nothing | — | Adapter not armed, vendor driver missing, BIOS WoL off, wrong MAC or port. |
| Ethernet | Wi-Fi | WoWLAN limitation; use Ethernet for reliable wake. |

Two things that look like failures but are not:

- **Windows Firewall:** it does not block magic packets; the NIC or firmware
  handles them before Windows is awake.
- **BitLocker:** after the wake, the PC may wait at the pre-boot PIN or password
  screen. It is awake but does not answer ping until it is unlocked.

## 6. Troubleshooting

| Symptom | Check |
| :--- | :--- |
| The adapter has no wake options | Install the vendor driver; check that UEFI WoL is enabled; run `Get-NetAdapterPowerManagement`. |
| Wakes from S3 but not S5 | Disable Fast Startup, ErP/EuP and deep sleep; enable `Shutdown Wake-On-Lan`. |
| Wakes at random | Disable **Wake on Pattern Match**; keep **Only allow a magic packet**. |
| Another PC wakes it, Wolbox does not | Same VLAN and broadcast domain, client isolation, directed broadcast or unicast, and the board's `last_ip`. |
| No link LED when the PC is off | No standby power: ErP/EuP, deep sleep, PSU switch, or a NIC that hides the LED. |
| Wake stopped after a Windows or driver update | Updates can reset the adapter settings; recheck the Advanced and Power Management tabs. |
| A USB or dock Ethernet adapter does not wake it | Many USB NICs and docks have no standby power; use the built-in NIC. |
| `wake_armed` does not list the adapter | `powercfg /deviceenablewake "<exact name>"`, then update the driver. |

## 7. Final checklist

1. Review `powercfg /a` and note which of S3, S4 and S5 exists.
2. In UEFI/BIOS, enable WoL and disable ErP/EuP and deep sleep; then do a cold
   power cycle.
3. Disable Windows Fast Startup and confirm `HiberbootEnabled` is `0x0`.
4. In the adapter, enable **Wake on Magic Packet** and **Shutdown Wake-On-Lan**;
   disable pattern match, EEE and Green Ethernet.
5. In **Power Management**, allow the device to wake the computer and allow only
   a magic packet.
6. Confirm that `powercfg /devicequery wake_armed` lists the adapter.
7. Wake from S3, then from S4, then from S5.
8. Only then test from Wolbox.

## Related

- [Wake test](wol-test.md)
- [WoL design](../design/wol.md)
- [Dashboard: wake modes](dashboard.md#wake-modes)
