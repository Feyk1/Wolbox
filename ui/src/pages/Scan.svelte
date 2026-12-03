<script lang="ts">
  import {
    ApiError,
    apiAddDevice,
    apiDevices,
    apiScan,
    errorMessage,
  } from "../lib/api";
  import type { ScanHost } from "../lib/api";
  import { defaultDeviceName, fill, isValidMac, normalizeMac } from "../lib/format";
  import { messages } from "../lib/i18n";

  const es = $derived($messages);

  let timeoutMs = $state(3000);
  let hosts = $state<ScanHost[]>([]);
  let names = $state<Record<string, string>>({});
  let selected = $state<string[]>([]);
  let scanning = $state(false);
  let saving = $state(false);
  let error = $state("");
  let message = $state("");
  let scanned = $state(false);
  let duration = $state(0);

  async function scan(): Promise<void> {
    scanning = true;
    error = "";
    message = "";
    try {
      const response = await apiScan(timeoutMs);
      hosts = response.hosts;
      duration = response.duration_ms;
      scanned = true;
      selected = [];
      names = Object.fromEntries(
        response.hosts.map((host) => [
          host.ip,
          defaultDeviceName(host.vendor, host.ip, es.devices.defaultName, es.devices.newName),
        ]),
      );
    } catch (reason) {
      error = errorMessage(reason);
    } finally {
      scanning = false;
    }
  }

  function toggle(ip: string): void {
    selected = selected.includes(ip)
      ? selected.filter((item) => item !== ip)
      : [...selected, ip];
  }

  async function save(list: ScanHost[]): Promise<void> {
    if (list.length === 0) {
      return;
    }
    saving = true;
    error = "";
    message = "";
    let saved = 0;
    let existing = 0;
    let failed = 0;
    try {
      const known = await apiDevices();
      for (const host of list) {
        const name = (names[host.ip] ?? "").trim();
        if (name.length === 0 || name.length > 31 || !isValidMac(host.mac)) {
          failed += 1;
          continue;
        }
        const already = known.devices.some(
          (device) => device.mac.toUpperCase() === normalizeMac(host.mac),
        );
        if (already) {
          existing += 1;
          continue;
        }
        try {
          await apiAddDevice({ name, mac: normalizeMac(host.mac), mode: "auto" });
          saved += 1;
        } catch (reason) {
          if (reason instanceof ApiError && reason.code === "DEVICE_EXISTS") {
            existing += 1;
          } else {
            failed += 1;
          }
        }
      }
      message = fill(es.scan.saveSummary, { saved, existing, failed });
    } catch (reason) {
      error = errorMessage(reason);
    } finally {
      saving = false;
    }
  }
</script>

<section>
  <div class="section-head">
    <div>
      <h2>{es.scan.title}</h2>
      <p class="muted">{es.scan.help}</p>
    </div>
  </div>

  <div class="toolbar">
    <label>
      {es.scan.timeout}
      <select bind:value={timeoutMs} disabled={scanning} aria-label={es.scan.timeout}>
        <option value={3000}>{es.scan.timeout3}</option>
        <option value={5000}>{es.scan.timeout5}</option>
        <option value={10000}>{es.scan.timeout10}</option>
      </select>
    </label>
    <button class="primary" type="button" onclick={() => void scan()} disabled={scanning}>
      {scanning ? es.scan.scanning : es.scan.start}
    </button>
  </div>

  {#if error}
    <p class="notice error" role="alert">{error}</p>
  {/if}
  {#if message}
    <p class="notice ok" role="status">{message}</p>
  {/if}

  {#if scanned}
    <h3>{es.scan.results}</h3>
    {#if hosts.length === 0}
      <p class="muted">{es.scan.empty}</p>
    {:else}
      <p class="muted small">
        {fill(hosts.length === 1 ? es.scan.foundOne : es.scan.found, {
          count: hosts.length,
          duration: (duration / 1000).toFixed(1),
        })}
      </p>
      <div class="list-panel">
        <div class="selection-bar">
          <label class="check">
            <input
              type="checkbox"
              checked={selected.length === hosts.length}
              aria-label={es.devices.selectAll}
              onchange={() =>
                (selected =
                  selected.length === hosts.length ? [] : hosts.map((host) => host.ip))}
            />
            {es.devices.selectAll}
          </label>
          <div class="selection-actions">
            <span class="selection-count">
              {fill(selected.length === 1 ? es.devices.selectedCountOne : es.devices.selectedCount, { count: selected.length })}
            </span>
            <button
              type="button"
              disabled={saving || selected.length === 0}
              onclick={() => void save(hosts.filter((host) => selected.includes(host.ip)))}
            >
              {es.scan.saveSelected}
            </button>
            <button type="button" disabled={saving} onclick={() => void save(hosts)}>
              {es.scan.saveAll}
            </button>
          </div>
        </div>

        <ul class="device-list">
          {#each hosts as host (host.ip)}
            <li>
              <label class="check">
                <input
                  type="checkbox"
                  checked={selected.includes(host.ip)}
                  onchange={() => toggle(host.ip)}
                  aria-label={fill(es.scan.select, { ip: host.ip })}
                />
              </label>
              <div class="device-main">
                <strong>{host.ip}</strong>
                <span class="mono">{host.mac}</span>
                <span class="muted small">{host.vendor ?? es.scan.vendorUnknown}</span>
              </div>
              <label class="scan-name">
                <span class="small muted">{es.common.name}</span>
                <input
                  bind:value={names[host.ip]}
                  maxlength="31"
                  aria-label={fill(es.scan.nameFor, { ip: host.ip })}
                />
              </label>
            </li>
            {/each}
        </ul>
      </div>
      <p class="muted small">{es.scan.manualHint}</p>
    {/if}
  {/if}
</section>
