<script lang="ts">
  import { onMount } from "svelte";

  import {
    apiAddDevice,
    apiDeleteDevice,
    apiDevices,
    apiUpdateDevice,
    apiWake,
    errorMessage,
    RELAY_MODE,
  } from "../lib/api";
  import type { Device, DeviceMode, WakeSent } from "../lib/api";
  import { fill, isValidMac, normalizeMac } from "../lib/format";
  import { messages } from "../lib/i18n";

  const es = $derived($messages);

  let { wolEnabled = false }: { wolEnabled?: boolean } = $props();

  let devices = $state<Device[]>([]);
  let selected = $state<string[]>([]);
  let loading = $state(true);
  let busy = $state(false);
  let busyName = $state("");
  let error = $state("");
  let message = $state("");
  let form = $state({ name: "", mac: "", mode: "auto" as DeviceMode });

  let allSelected = $derived(
    devices.length > 0 && selected.length === devices.length,
  );
  let selectedDevices = $derived(
    devices.filter((device) => selected.includes(device.name)),
  );

  function modeLabel(mode: DeviceMode): string {
    if (mode === "broadcast") {
      return es.devices.modeBroadcast;
    }
    if (mode === "unicast") {
      return es.devices.modeUnicast;
    }
    return es.devices.modeAuto;
  }

  async function load(): Promise<void> {
    try {
      const response = await apiDevices();
      devices = response.devices;
      selected = selected.filter((name) =>
        devices.some((device) => device.name === name),
      );
      error = "";
    } catch (reason) {
      error = errorMessage(reason);
    } finally {
      loading = false;
    }
  }

  function toggle(name: string): void {
    selected = selected.includes(name)
      ? selected.filter((item) => item !== name)
      : [...selected, name];
  }

  function toggleAll(): void {
    selected = allSelected ? [] : devices.map((device) => device.name);
  }

  async function add(): Promise<void> {
    message = "";
    error = "";
    const name = form.name.trim();
    if (name.length === 0 || name.length > 31) {
      error = es.devices.invalidName;
      return;
    }
    if (!isValidMac(form.mac)) {
      error = es.devices.invalidMac;
      return;
    }
    busy = true;
    try {
      await apiAddDevice({
        name,
        mac: normalizeMac(form.mac),
        mode: form.mode,
      });
      form = { name: "", mac: "", mode: "auto" };
      message = es.devices.addSuccess;
      await load();
    } catch (reason) {
      error = reason instanceof Error ? reason.message : es.devices.saveError;
    } finally {
      busy = false;
    }
  }

  async function updateMode(device: Device, mode: DeviceMode): Promise<void> {
    busyName = device.name;
    error = "";
    try {
      await apiUpdateDevice(device.name, { mode });
      message = es.devices.updateSuccess;
      await load();
    } catch (reason) {
      error = errorMessage(reason);
      await load();
    } finally {
      busyName = "";
    }
  }

  async function remove(device: Device): Promise<void> {
    if (!window.confirm(fill(es.devices.deleteConfirm, { name: device.name }))) {
      return;
    }
    busyName = device.name;
    error = "";
    try {
      await apiDeleteDevice(device.name);
      message = es.devices.deleteSuccess;
      await load();
    } catch (reason) {
      error = errorMessage(reason);
    } finally {
      busyName = "";
    }
  }

  function describeWake(results: WakeSent[]): string {
    return results
      .map((result) => {
        if (result.error) {
          return `${result.target}: ${result.error.message ?? result.error.code}`;
        }
        return `${result.target}: ${
          result.sent && result.sent.length > 0
            ? es.devices.wakeSent
            : es.devices.wakeFailed
        }`;
      })
      .join(" · ");
  }

  async function wake(targets: string[] | "all"): Promise<void> {
    if (!wolEnabled) {
      return;
    }
    if (
      targets === "all" &&
      !window.confirm(es.devices.wakeAllConfirm)
    ) {
      return;
    }
    busy = true;
    error = "";
    message = "";
    try {
      const response = await apiWake(targets);
      const results = response.results ?? [
        {
          target: response.target ?? "",
          sent: response.sent,
          failed: response.failed,
        },
      ];
      message = `${es.devices.wakeResult}: ${describeWake(results)}`;
    } catch (reason) {
      error = errorMessage(reason);
    } finally {
      busy = false;
    }
  }

  onMount(() => {
    void load();
  });
</script>

<section>
  <div class="section-head">
    <div>
      <h2>{es.devices.title}</h2>
      <p class="muted">{RELAY_MODE ? es.devices.relayReadOnly : es.devices.help}</p>
    </div>
    <button type="button" onclick={() => void load()} disabled={loading}>
      {es.app.refresh}
    </button>
  </div>

  {#if !wolEnabled}
    <p class="notice info">{es.devices.wakePending}</p>
  {/if}
  {#if error}
    <p class="notice error" role="alert">{error}</p>
  {/if}
  {#if message}
    <p class="notice ok" role="status">{message}</p>
  {/if}

  <form
    class="card form-grid"
    onsubmit={(event) => {
      event.preventDefault();
      void add();
    }}
    hidden={RELAY_MODE}
  >
    <h3>{es.devices.addTitle}</h3>
    <label>
      {es.common.name}
      <input bind:value={form.name} maxlength="31" placeholder={es.devices.namePlaceholder} aria-label={es.common.name} />
    </label>
    <label>
      {es.common.mac}
      <input bind:value={form.mac} placeholder={es.devices.macPlaceholder} spellcheck="false" aria-label={es.common.mac} />
    </label>
    <label>
      {es.common.mode}
      <select bind:value={form.mode} aria-label={es.common.mode}>
        <option value="auto">{es.devices.modeAuto}</option>
        <option value="broadcast">{es.devices.modeBroadcast}</option>
        <option value="unicast">{es.devices.modeUnicast}</option>
      </select>
    </label>
    <button class="primary" type="submit" disabled={busy}>
      {busy ? es.common.saving : es.common.add}
    </button>
    <p class="muted small form-note">{es.devices.modeHelp}</p>
  </form>

  {#if loading}
    <p class="loading" aria-live="polite">{es.common.loading}</p>
  {:else if devices.length === 0}
    <div class="empty-state">
      <strong>{es.devices.emptyTitle}</strong>
      <p class="muted">{es.devices.empty}</p>
    </div>
  {:else}
    <div class="list-panel">
      <div class="selection-bar">
        <label class="check">
          <input type="checkbox" checked={allSelected} onchange={toggleAll} aria-label={es.devices.selectAll} />
          {es.devices.selectAll}
        </label>
        <div class="selection-actions">
          <span class="selection-count">
            {fill(selected.length === 1 ? es.devices.selectedCountOne : es.devices.selectedCount, { count: selected.length })}
          </span>
          <button
            type="button"
            disabled={!wolEnabled || busy || selected.length === 0}
            onclick={() => void wake(selectedDevices.map((device) => device.name))}
          >
            {es.devices.wakeSelected}
          </button>
          <button
            type="button"
            disabled={!wolEnabled || busy || devices.length === 0}
            onclick={() => void wake("all")}
          >
            {es.devices.wakeAll}
          </button>
        </div>
      </div>

      <ul class="device-list">
        {#each devices as device (device.name)}
          <li>
            <label class="check">
              <input
                type="checkbox"
                checked={selected.includes(device.name)}
                onchange={() => toggle(device.name)}
                aria-label={fill(es.devices.selectOne, { name: device.name })}
              />
            </label>
            <div class="device-main">
              <strong>{device.name}</strong>
              <span class="mono">{device.mac}</span>
              <span class="muted small">
                {device.last_ip ? `${es.devices.lastIp}: ${device.last_ip}` : es.devices.lastIpNone}
              </span>
            </div>
            {#if !RELAY_MODE}
              <label class="device-mode">
                <span class="small muted">{es.common.mode}</span>
                <select
                  value={device.mode}
                  disabled={busyName === device.name}
                  aria-label={`${es.common.mode}: ${device.name}`}
                  onchange={(event) =>
                    void updateMode(
                      device,
                      (event.currentTarget as HTMLSelectElement).value as DeviceMode,
                    )}
                >
                  <option value="auto">{modeLabel("auto")}</option>
                  <option value="broadcast">{modeLabel("broadcast")}</option>
                  <option value="unicast">{modeLabel("unicast")}</option>
                </select>
              </label>
              <button
                type="button"
                class="danger"
                disabled={busyName === device.name}
                onclick={() => void remove(device)}
              >
                {es.common.delete}
              </button>
            {/if}
          </li>
          {/each}
      </ul>
    </div>
  {/if}
</section>
