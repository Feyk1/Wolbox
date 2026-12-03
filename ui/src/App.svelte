<script lang="ts">
  import { onMount } from "svelte";

  import Channels from "./pages/Channels.svelte";
  import Devices from "./pages/Devices.svelte";
  import Scan from "./pages/Scan.svelte";
  import Status from "./pages/Status.svelte";
  import System from "./pages/System.svelte";
  import TokenGate from "./lib/TokenGate.svelte";
  import {
    apiCaps,
    apiLogin,
    apiLogout,
    apiSession,
    clearToken,
    errorMessage,
    getToken,
    RELAY_MODE,
    setToken,
  } from "./lib/api";
  import type { Caps } from "./lib/api";
  import { locale, messages, setLocale, type Locale } from "./lib/i18n";

  type Page = "status" | "devices" | "scan" | "channels" | "system";
  type PageKey = "status" | "devices" | "scan" | "channels" | "system";

  let page = $state<Page>("status");
  let caps = $state<Caps | null>(null);
  let token = $state(getToken());
  let authError = $state("");
  let checking = $state(true);

  const es = $derived($messages);

  $effect(() => {
    document.documentElement.lang = $locale;
  });

  const pages: { id: Page; key: PageKey }[] = [
    { id: "status", key: "status" },
    { id: "devices", key: "devices" },
    ...(RELAY_MODE ? [] : [{ id: "scan" as Page, key: "scan" as PageKey }]),
    { id: "channels", key: "channels" },
    { id: "system", key: "system" },
  ];

  async function checkToken(): Promise<void> {
    checking = true;
    authError = "";
    try {
      caps = await apiCaps();
    } catch (error) {
      caps = null;
      if (getToken() !== null) {
        authError = errorMessage(error);
      }
    } finally {
      checking = false;
    }
  }

  async function checkRelay(): Promise<void> {
    checking = true;
    authError = "";
    try {
      const session = await apiSession();
      if (session.authenticated) {
        caps = await apiCaps();
      } else {
        caps = null;
      }
    } catch (error) {
      caps = null;
      authError = errorMessage(error);
    } finally {
      checking = false;
    }
  }

  async function submitToken(value: string): Promise<void> {
    if (RELAY_MODE) {
      checking = true;
      authError = "";
      try {
        await apiLogin(value);
        caps = await apiCaps();
      } catch (error) {
        caps = null;
        authError = errorMessage(error);
      } finally {
        checking = false;
      }
      return;
    }
    setToken(value);
    token = getToken();
    await checkToken();
  }

  function logout(): void {
    if (RELAY_MODE) {
      void apiLogout();
    }
    clearToken();
    token = null;
    caps = null;
    authError = "";
  }

  onMount(() => {
    if (RELAY_MODE) {
      void checkRelay();
    } else if (token !== null) {
      void checkToken();
    } else {
      checking = false;
    }
  });
</script>

<svelte:head>
  <title>{es.app.title}</title>
</svelte:head>

<div class="shell">
  <header class="topbar">
    <div>
      <h1>{es.app.title}</h1>
      <p class="muted">{es.app.subtitle}</p>
    </div>
    <div class="topbar-actions">
      <select
        class="language"
        value={$locale}
        aria-label={es.app.language}
        onchange={(event) => setLocale(event.currentTarget.value as Locale)}
      >
        <option value="en">English</option>
        <option value="es">Español</option>
      </select>
      <span class="badge">{RELAY_MODE ? es.app.remoteBadge : caps ? caps.target : es.app.badge}</span>
    </div>
  </header>

  {#if checking}
    <p class="loading" aria-live="polite">{es.app.loading}</p>
  {:else if caps === null}
    <TokenGate onsubmit={submitToken} error={authError} busy={checking} relay={RELAY_MODE} />
  {:else}
    <nav class="tabs" aria-label={es.nav.label}>
      {#each pages as item}
        <button
          type="button"
          class:active={page === item.id}
          aria-pressed={page === item.id}
          onclick={() => (page = item.id)}
        >
          {es.nav[item.key]}
        </button>
      {/each}
    </nav>

    <main class="content">
      {#if page === "status"}
        <Status />
      {:else if page === "devices"}
        <Devices wolEnabled={caps.wol} />
      {:else if page === "scan"}
        <Scan />
      {:else if page === "channels"}
        <Channels />
      {:else}
        <System caps={caps} onlogout={logout} />
      {/if}
    </main>
  {/if}

  <footer class="muted">
    Wolbox · {RELAY_MODE ? es.app.workerFooter : es.app.lanFooter} ·
    <span>{es.app.version}</span>
  </footer>
</div>
