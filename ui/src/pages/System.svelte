<script lang="ts">
  import { onMount } from "svelte";

  import { apiPairing, apiReboot, apiStatus, errorMessage, RELAY_MODE } from "../lib/api";
  import type { Caps, Status } from "../lib/api";
  import { messages } from "../lib/i18n";

  const es = $derived($messages);

  let {
    caps,
    onlogout,
  }: {
    caps: Caps;
    onlogout: () => void;
  } = $props();

  let status = $state<Status | null>(null);
  let loading = $state(true);
  let error = $state("");
  let message = $state("");
  let rebooting = $state(false);
  let pairingBusy = $state(false);

  async function load(): Promise<void> {
    try {
      status = await apiStatus();
      error = "";
    } catch (reason) {
      error = errorMessage(reason);
    } finally {
      loading = false;
    }
  }

  async function reboot(): Promise<void> {
    if (!window.confirm(es.system.rebootConfirm)) {
      return;
    }
    rebooting = true;
    error = "";
    message = es.system.rebooting;
    try {
      await apiReboot();
      for (let attempt = 0; attempt < 30; attempt += 1) {
        await new Promise((resolve) => setTimeout(resolve, 2000));
        try {
          await apiStatus();
          message = es.system.rebootSent;
          rebooting = false;
          await load();
          return;
        } catch {
          // Still booting; keep polling.
        }
      }
      error = es.system.rebootTimeout;
    } catch (reason) {
      error = errorMessage(reason);
    } finally {
      rebooting = false;
    }
  }

  async function pairing(): Promise<void> {
    if (!window.confirm(es.system.pairingConfirm)) {
      return;
    }
    pairingBusy = true;
    error = "";
    message = "";
    try {
      await apiPairing();
      message = es.system.pairingStarted;
    } catch (reason) {
      error = errorMessage(reason);
    } finally {
      pairingBusy = false;
    }
  }

  onMount(() => {
    void load();
  });
</script>

<section>
  <div class="section-head">
    <div>
      <h2>{es.system.title}</h2>
      <p class="muted">{es.system.help}</p>
    </div>
    <button type="button" onclick={() => void load()} disabled={loading}>
      {es.app.refresh}
    </button>
  </div>

  {#if error}
    <p class="notice error" role="alert">{error}</p>
  {/if}
  {#if message}
    <p class="notice info" role="status">{message}</p>
  {/if}

  <div class="grid">
    <article class="card">
      <h3>{es.system.device}</h3>
      {#if loading}
        <p class="loading">{es.common.loading}</p>
      {:else if status}
        <dl>
          <dt>{es.status.deviceId}</dt>
          <dd class="mono">{status.device_id}</dd>
          <dt>{es.status.version}</dt>
          <dd>{status.version}</dd>
          {#if !RELAY_MODE}
            <dt>{es.status.target}</dt>
            <dd>{caps.target}</dd>
            <dt>{es.status.flash}</dt>
            <dd>{caps.flash_mb} MB</dd>
          {/if}
        </dl>
      {/if}
    </article>

    <article class="card">
      <h3>{es.system.reboot}</h3>
      <p class="muted">{es.system.rebootHelp}</p>
      <button type="button" class="danger" onclick={() => void reboot()} disabled={rebooting}>
        {rebooting ? es.system.rebooting : es.system.reboot}
      </button>
    </article>

    {#if !RELAY_MODE}
      <article class="card">
        <h3>{es.system.pairing}</h3>
        <p class="muted">{es.system.pairingHelp}</p>
        <details class="channel-help">
          <summary>{es.system.pairingHowTo}</summary>
          <ol>
            {#each es.system.pairingSteps as step}
              <li>{step}</li>
            {/each}
          </ol>
        </details>
        <button type="button" disabled={pairingBusy} onclick={() => void pairing()}>
          {es.system.pairing}
        </button>
      </article>
    {/if}

    <article class="card">
      <h3>{RELAY_MODE ? es.system.session : es.system.apiKey}</h3>
      <p class="muted">{RELAY_MODE ? es.system.sessionHelp : es.system.apiKeyHelp}</p>
      <button type="button" onclick={onlogout}>
        {RELAY_MODE ? es.system.signOut : es.system.changeKey}
      </button>
    </article>
  </div>
</section>
