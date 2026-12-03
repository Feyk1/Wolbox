<script lang="ts">
  import { onMount } from "svelte";

  import { apiStatus, errorMessage } from "../lib/api";
  import type { Status } from "../lib/api";
  import { fill, formatBytes, formatRssi, formatUptime, stateLabel } from "../lib/format";
  import { locale, messages } from "../lib/i18n";

  const es = $derived($messages);

  const channelNames = $derived<Record<string, string>>({
    telegram: es.channels.telegram,
    worker: es.channels.worker,
  });

  let status = $state<Status | null>(null);
  let error = $state("");
  let loading = $state(true);
  let refreshedAt = $state("");

  async function load(): Promise<void> {
    try {
      status = await apiStatus();
      error = "";
      refreshedAt = new Date().toLocaleTimeString($locale === "es" ? "es-ES" : "en-US", {
        hour: "2-digit",
        minute: "2-digit",
        second: "2-digit",
      });
    } catch (reason) {
      error = errorMessage(reason);
    } finally {
      loading = false;
    }
  }

  onMount(() => {
    void load();
    const timer = setInterval(() => void load(), 10000);
    return () => clearInterval(timer);
  });
</script>

<section>
  <div class="section-head">
    <div>
      <h2>{es.status.title}</h2>
      <p class="muted">{es.status.help}</p>
    </div>
    <button type="button" onclick={() => void load()} disabled={loading}>
      {es.app.refresh}
    </button>
  </div>

  {#if loading}
    <p class="loading" aria-live="polite">{es.common.loading}</p>
  {:else if error}
    <p class="notice error" role="alert">{error}</p>
    <button type="button" onclick={() => void load()}>{es.app.retry}</button>
  {:else if status}
    <div class="grid">
      <article class="card">
        <h3>{es.status.wifi}</h3>
        <p>
          <span class:ok={status.wifi.connected} class:bad={!status.wifi.connected} class="badge">
            {status.wifi.connected ? es.status.connected : es.status.disconnected}
          </span>
        </p>
        <dl>
          <dt>{es.status.ssid}</dt>
          <dd>{status.wifi.ssid || "—"}</dd>
          <dt>{es.common.ip}</dt>
          <dd>{status.wifi.ip || "—"}</dd>
          {#if Number.isFinite(status.wifi.rssi) && status.wifi.rssi !== 0}
            <dt>{es.status.rssi}</dt>
            <dd>{formatRssi(status.wifi.rssi)}</dd>
          {/if}
        </dl>
      </article>

      <article class="card">
        <h3>{es.status.device}</h3>
        <dl>
          <dt>{es.status.deviceId}</dt>
          <dd class="mono">{status.device_id}</dd>
          <dt>{es.status.version}</dt>
          <dd>{status.version}</dd>
          <dt>{es.status.uptime}</dt>
          <dd>{formatUptime(status.uptime_s)}</dd>
          <dt>{es.status.heap}</dt>
          <dd>{formatBytes(status.heap_free)}</dd>
        </dl>
      </article>

      <article class="card">
        <h3>{es.status.channels}</h3>
        <ul class="plain">
          {#each Object.entries(status.channels).filter(([channel]) => channel !== "tailscale") as [channel, state]}
            <li>
              <span>{channelNames[channel] ?? channel}</span>
              <span class="badge">{stateLabel(state, es.common.states)}</span>
            </li>
          {/each}
        </ul>
      </article>

      <article class="card">
        <h3>{es.status.lastWake}</h3>
        {#if status.last_wake}
          <p>{status.last_wake.name}</p>
          <p class="muted">
            {fill(status.last_wake.ok ? es.status.wokenAgo : es.status.wakeFailedAgo, {
              time: formatUptime(status.last_wake.at_s),
            })}
          </p>
        {:else}
          <p class="muted">{es.status.lastWakeNone}</p>
        {/if}
      </article>
    </div>
    {#if refreshedAt}
      <p class="muted small updated">{es.status.refreshed} {refreshedAt}</p>
    {/if}
  {/if}
</section>
