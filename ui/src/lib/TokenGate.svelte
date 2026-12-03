<script lang="ts">
  import { onMount } from "svelte";

  import { messages } from "./i18n";

  const es = $derived($messages);

  let {
    onsubmit,
    error,
    busy,
    relay = false,
  }: {
    onsubmit: (token: string) => void;
    error: string;
    busy: boolean;
    relay?: boolean;
  } = $props();

  let token = $state("");
  let showPassword = $state(false);
  let input = $state<HTMLInputElement | null>(null);

  onMount(() => {
    if (window.matchMedia("(pointer: fine)").matches) {
      input?.focus();
    }
  });
</script>

<section class="gate" aria-labelledby="gate-title">
  <h2 id="gate-title">{relay ? es.auth.relayTitle : es.auth.title}</h2>
  <p class="muted">{relay ? es.auth.relayHelp : es.auth.help}</p>
  <form
    class="gate-form"
    onsubmit={(event) => {
      event.preventDefault();
      if (token.trim().length > 0 && !busy) {
        onsubmit(token);
      }
    }}
  >
    <label for="api-key">{relay ? es.auth.relayPlaceholder : es.auth.placeholder}</label>
    <div class="secret">
      <input
        id="api-key"
        bind:this={input}
        type={showPassword ? "text" : "password"}
        bind:value={token}
        autocomplete="current-password"
        spellcheck="false"
        aria-label={relay ? es.auth.relayPlaceholder : es.auth.placeholder}
        disabled={busy}
      />
      <button
        type="button"
        class="eye"
        aria-label={showPassword ? es.auth.hidePassword : es.auth.showPassword}
        onclick={() => (showPassword = !showPassword)}
      >
        <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" aria-hidden="true">
          <path d="M2 12s3.5-7 10-7 10 7 10 7-3.5 7-10 7S2 12 2 12Z" />
          <circle cx="12" cy="12" r="3" />
        </svg>
      </button>
    </div>
    {#if error}
      <p class="notice error" role="alert">{error}</p>
    {/if}
    <button class="primary" type="submit" disabled={busy || token.trim().length === 0}>
      {busy ? es.auth.checking : es.auth.submit}
    </button>
  </form>
</section>
