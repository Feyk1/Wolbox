<script lang="ts">
  import { onMount } from "svelte";

  import {
    apiTelegramConfig,
    apiTransportUpdate,
    apiTransports,
    apiWorkerConfig,
    errorMessage,
    RELAY_MODE,
  } from "../lib/api";
  import type { Transport } from "../lib/api";
  import { fill, stateLabel } from "../lib/format";
  import { messages } from "../lib/i18n";

  const es = $derived($messages);

  let transports = $state<Transport[]>([]);
  let loading = $state(true);
  let busy = $state(false);
  let error = $state("");
  let message = $state("");
  let token = $state("");
  let chatId = $state("");
  let workerUrl = $state("");
  let workerToken = $state("");

  const descriptions = $derived<Record<string, { title: string; help: string }>>({
    telegram: { title: es.channels.telegram, help: es.channels.telegramHelp },
    worker: { title: es.channels.worker, help: es.channels.workerHelp },
  });

  async function load(): Promise<void> {
    try {
      const response = await apiTransports();
      transports = response.transports.filter(
        (transport) => transport.id !== "tailscale",
      );
      error = "";
    } catch (reason) {
      error = errorMessage(reason);
    } finally {
      loading = false;
    }
  }

  async function saveTelegram(): Promise<void> {
    busy = true;
    error = "";
    message = "";
    try {
      await apiTelegramConfig(token.trim(), chatId.trim());
      token = "";
      message = es.channels.telegramSaved;
      await load();
    } catch (reason) {
      error = errorMessage(reason);
    } finally {
      busy = false;
    }
  }

  async function toggle(transport: Transport): Promise<void> {
    if (transport.enabled) {
      if (transports.filter((item) => item.enabled).length <= 1) {
        error = es.channels.lastChannel;
        return;
      }
      const name = descriptions[transport.id]?.title ?? transport.id;
      if (!window.confirm(fill(es.channels.disableConfirm, { name }))) {
        return;
      }
    }
    busy = true;
    error = "";
    message = "";
    try {
      await apiTransportUpdate(transport.id, { enabled: !transport.enabled });
      await load();
    } catch (reason) {
      error = errorMessage(reason);
    } finally {
      busy = false;
    }
  }

  async function saveWorker(): Promise<void> {
    busy = true;
    error = "";
    message = "";
    try {
      await apiWorkerConfig(workerUrl.trim(), workerToken.trim());
      workerToken = "";
      message = es.channels.workerSaved;
      await load();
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
      <h2>{es.channels.title}</h2>
      <p class="muted">{RELAY_MODE ? es.channels.helpRelay : es.channels.help}</p>
    </div>
    <button type="button" onclick={() => void load()} disabled={loading}>
      {es.app.refresh}
    </button>
  </div>

  {#if error}
    <p class="notice error" role="alert">{error}</p>
  {/if}
  {#if message}
    <p class="notice ok" role="status">{message}</p>
  {/if}

  {#if loading}
    <p class="loading" aria-live="polite">{es.common.loading}</p>
  {:else}
    <div class="grid">
      {#each transports as transport (transport.id)}
        <article class="card">
          <div class="card-head">
            <h3>{descriptions[transport.id]?.title ?? transport.id}</h3>
            <span class="badge">
              {stateLabel(transport.state, es.common.states)}
            </span>
          </div>
          <p class="muted">{descriptions[transport.id]?.help ?? ""}</p>
          {#if transport.detail}
            <p>
              {transport.id === "telegram" ? es.channels.telegramBot : es.channels.workerUrl}:
              <strong>{transport.detail}</strong>
            </p>
          {/if}

          {#if transport.id === "telegram"}
            <details class="channel-help" hidden={RELAY_MODE}>
              <summary>{es.channels.telegramHowTo}</summary>
              <ol>
                {#each es.channels.telegramSteps as step}
                  <li>{step}</li>
                {/each}
              </ol>
            </details>
            <form
              class="form-grid"
              hidden={RELAY_MODE}
              onsubmit={(event) => {
                event.preventDefault();
                void saveTelegram();
              }}
            >
              <label>
                {es.channels.telegramToken}
                <input
                  type="password"
                  bind:value={token}
                  placeholder={es.channels.telegramTokenPlaceholder}
                  autocomplete="off"
                  spellcheck="false"
                  aria-label={es.channels.telegramToken}
                  required
                />
              </label>
              <label>
                {es.channels.telegramChat}
                <input
                  bind:value={chatId}
                  inputmode="numeric"
                  placeholder={es.channels.telegramChatPlaceholder}
                  aria-label={es.channels.telegramChat}
                  required
                />
              </label>
              <button class="primary form-submit" type="submit" disabled={busy}>
                {busy ? es.common.saving : es.common.save}
              </button>
            </form>
            <button type="button" hidden={RELAY_MODE} disabled={busy} onclick={() => void toggle(transport)}>
              {transport.enabled
                ? es.channels.telegramDisable
                : es.channels.telegramEnable}
            </button>
          {:else if transport.id === "worker"}
            <details class="channel-help" hidden={RELAY_MODE}>
              <summary>{es.channels.workerHowTo}</summary>
              <ol>
                {#each es.channels.workerSteps as step}
                  <li>{step}</li>
                {/each}
              </ol>
            </details>
            <form
              class="form-grid"
              hidden={RELAY_MODE}
              onsubmit={(event) => {
                event.preventDefault();
                void saveWorker();
              }}
            >
              <label>
                {es.channels.workerUrl}
                <input
                  type="url"
                  bind:value={workerUrl}
                  placeholder={es.channels.workerUrlPlaceholder}
                  spellcheck="false"
                  aria-label={es.channels.workerUrl}
                  required
                />
              </label>
              <label>
                {es.channels.workerToken}
                <input
                  type="password"
                  bind:value={workerToken}
                  placeholder={es.channels.workerTokenPlaceholder}
                  autocomplete="off"
                  spellcheck="false"
                  aria-label={es.channels.workerToken}
                  required
                />
              </label>
              <button class="primary form-submit" type="submit" disabled={busy}>
                {busy ? es.common.saving : es.common.save}
              </button>
            </form>
            <button type="button" hidden={RELAY_MODE} disabled={busy} onclick={() => void toggle(transport)}>
              {transport.enabled
                ? es.channels.workerDisable
                : es.channels.workerEnable}
            </button>
          {:else}
            <p class="muted small">{es.channels.pending}</p>
          {/if}
        </article>
      {/each}
    </div>
  {/if}
</section>
