import { get } from "svelte/store";

import { messages } from "./i18n";

export type DeviceMode = "auto" | "broadcast" | "unicast";

export interface Device {
  id: string;
  name: string;
  mac: string;
  mode: DeviceMode;
  last_ip?: string;
}

export interface ScanHost {
  ip: string;
  mac: string;
  vendor?: string;
}

export interface Status {
  device_id: string;
  version: string;
  uptime_s: number;
  wifi: {
    connected: boolean;
    ssid: string;
    ip: string;
    rssi: number;
  };
  heap_free: number;
  channels: Record<string, string>;
  last_wake: { name: string; at_s: number; ok: boolean } | null;
}

export interface Caps {
  target: string;
  flash_mb: number;
  psram: boolean;
  wol: boolean;
  features: string[];
  led: { type: number; pin: number };
}

export interface Transport {
  id: string;
  enabled: boolean;
  state: string;
  detail?: string;
}

export interface WakeSent {
  target: string;
  mac?: string;
  sent?: string[];
  failed?: string[];
  error?: { code?: string; message?: string };
}

export interface WakeResponse {
  ok: boolean;
  results?: WakeSent[];
  target?: string;
  mac?: string;
  sent?: string[];
  failed?: string[];
}

export class ApiError extends Error {
  readonly status: number;
  readonly code: string;

  constructor(status: number, code: string, message: string) {
    super(message);
    this.name = "ApiError";
    this.status = status;
    this.code = code;
  }
}

const TOKEN_KEY = "wolbox.api_key";

export const RELAY_MODE =
  (globalThis as { __WOLBOX_RELAY__?: boolean }).__WOLBOX_RELAY__ === true;

export function getToken(): string | null {
  return sessionStorage.getItem(TOKEN_KEY);
}

export function setToken(token: string): void {
  sessionStorage.setItem(TOKEN_KEY, token.trim());
}

export function clearToken(): void {
  sessionStorage.removeItem(TOKEN_KEY);
}

export const apiSession = () =>
  request<{ authenticated: boolean; device: string }>("/api/session");

export const apiLogin = (password: string) =>
  request<{ ok: boolean; device: string }>("/api/session", {
    method: "POST",
    ...json({ password }),
  });

export const apiLogout = () =>
  request<{ ok: boolean }>("/api/session", { method: "DELETE" });

async function request<T>(path: string, init: RequestInit = {}): Promise<T> {
  const headers = new Headers(init.headers);
  const token = RELAY_MODE ? null : getToken();
  if (token) {
    headers.set("Authorization", `Bearer ${token}`);
  }
  if (init.body !== undefined && !headers.has("Content-Type")) {
    headers.set("Content-Type", "application/json");
  }

  let response: Response;
  try {
    response = await fetch(path, {
      ...init,
      headers,
      credentials: RELAY_MODE ? "same-origin" : "same-origin",
    });
  } catch {
    throw new ApiError(0, "NETWORK", get(messages).common.networkError);
  }
  if (!response.ok) {
    let code = "HTTP_ERROR";
    let message = `HTTP ${response.status}`;
    try {
      const body = (await response.json()) as {
        error?: { code?: string; message?: string };
      };
      code = body.error?.code ?? code;
      message = body.error?.message ?? message;
    } catch {
      // A non-JSON error (for example a static 404) keeps the HTTP status.
    }
    throw new ApiError(response.status, code, message);
  }
  if (response.status === 204) {
    return undefined as T;
  }
  return (await response.json()) as T;
}

function json(body: unknown): RequestInit {
  return { body: JSON.stringify(body) };
}

export const apiStatus = () => request<Status>("/api/v1/status");
export const apiCaps = () => request<Caps>("/api/v1/caps");
export const apiDevices = () =>
  request<{ devices: Device[] }>("/api/v1/devices");
export const apiTransports = () =>
  request<{ transports: Transport[] }>("/api/v1/transports");

export const apiAddDevice = (device: {
  name: string;
  mac: string;
  mode: DeviceMode;
}) =>
  request<{ ok: boolean; device: Device }>(
    "/api/v1/devices",
    { method: "POST", ...json(device) },
  );

export const apiUpdateDevice = (
  name: string,
  patch: { mac?: string; mode?: DeviceMode },
) =>
  request<{ ok: boolean; device: Device }>(
    `/api/v1/devices/${encodeURIComponent(name)}`,
    { method: "PUT", ...json(patch) },
  );

export const apiDeleteDevice = (name: string) =>
  request<{ ok: boolean }>(`/api/v1/devices/${encodeURIComponent(name)}`, {
    method: "DELETE",
  });

export const apiScan = (timeoutMs: number) =>
  request<{ hosts: ScanHost[]; duration_ms: number }>(
    "/api/v1/scan",
    { method: "POST", ...json({ timeout_ms: timeoutMs }) },
  );

export const apiWake = (targets: string[] | "all") =>
  request<WakeResponse>(
    "/api/v1/wol",
    {
      method: "POST",
      ...json(targets === "all" ? { all: true } : { targets }),
    },
  );

export const apiTelegramConfig = (token: string, chatId: string) =>
  request<{ ok: boolean; bot: { username: string; name: string } }>(
    "/api/v1/secrets/telegram",
    { method: "POST", ...json({ token, chat_id: chatId }) },
  );

export const apiTransportUpdate = (
  id: string,
  patch: { enabled?: boolean; chat_id?: string; url?: string; token?: string },
) =>
  request<{ ok: boolean; transport: Transport }>(
    `/api/v1/transports/${encodeURIComponent(id)}`,
    { method: "PUT", ...json(patch) },
  );

export const apiWorkerConfig = (url: string, token: string) =>
  request<{ ok: boolean; url: string }>("/api/v1/secrets/worker", {
    method: "POST",
    ...json({ url, token }),
  });

export const apiPairing = () =>
  request<{ ok: boolean }>("/api/v1/pairing", { method: "POST" });

export const apiReboot = () =>
  request<{ ok: boolean }>("/api/v1/reboot", { method: "POST" });

export function errorMessage(error: unknown): string {
  const text = get(messages);
  if (error instanceof ApiError) {
    if (error.status === 401) {
      return text.auth.invalid;
    }
    if (error.status === 0) {
      return error.message;
    }
    return error.message;
  }
  if (error instanceof Error) {
    return error.message;
  }
  return text.common.unexpected;
}
