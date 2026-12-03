import { DeviceDurableObject } from "./device_do";
import {
  constantTimeEqual,
  createSession,
  parseCookie,
  passwordMatches,
  SESSION_COOKIE,
  sessionCookie,
  verifySession,
} from "./session";
import { transportsFromChannels } from "./transports";

export { DeviceDurableObject };

export interface Env {
  DEVICE_DO: DurableObjectNamespace;
  ASSETS: Fetcher;
  DEVICE_TOKEN?: string;
  DEVICE_ID?: string;
  RELAY_PASSWORD?: string;
  SESSION_SECRET?: string;
}

const WORKER_CAPS = {
  target: "worker",
  flash_mb: 0,
  psram: false,
  wol: true,
  features: ["wol", "status"],
  led: { type: 0, pin: 0 },
};

function json(body: unknown, status = 200, headers: HeadersInit = {}): Response {
  return new Response(JSON.stringify(body), {
    status,
    headers: {
      "content-type": "application/json; charset=utf-8",
      ...Object.fromEntries(new Headers(headers)),
    },
  });
}

function error(code: string, message: string, status: number): Response {
  return json({ error: { code, message } }, status);
}

function configurationMissing(env: Env): Response | null {
  if (!env.DEVICE_TOKEN || !env.DEVICE_ID || !env.RELAY_PASSWORD || !env.SESSION_SECRET) {
    return error(
      "NOT_CONFIGURED",
      "Worker secrets are missing: DEVICE_TOKEN, DEVICE_ID, RELAY_PASSWORD, SESSION_SECRET",
      503,
    );
  }
  return null;
}

async function sessionOf(request: Request, env: Env) {
  const token = parseCookie(request.headers.get("Cookie"), SESSION_COOKIE);
  return verifySession(token, env.SESSION_SECRET ?? "");
}

function deviceStub(env: Env): DurableObjectStub {
  return env.DEVICE_DO.get(env.DEVICE_DO.idFromName(env.DEVICE_ID ?? "wolbox"));
}

async function command(
  env: Env,
  type: string,
  payload: Record<string, unknown> = {},
): Promise<Response> {
  return deviceStub(env).fetch("https://device/command", {
    method: "POST",
    headers: { "content-type": "application/json" },
    body: JSON.stringify({ type, payload }),
  });
}

async function relayJson(
  env: Env,
  type: string,
  payload: Record<string, unknown> = {},
): Promise<Response> {
  const response = await command(env, type, payload);
  const body = (await response.json()) as { result?: unknown };
  if (!response.ok) {
    return json(body, response.status);
  }
  return json(body.result ?? { ok: true });
}

async function readJson(request: Request): Promise<Record<string, unknown> | null> {
  try {
    return (await request.json()) as Record<string, unknown>;
  } catch {
    return null;
  }
}

export default {
  async fetch(request: Request, env: Env): Promise<Response> {
    const url = new URL(request.url);
    const missing = configurationMissing(env);

    if (url.pathname === "/health") {
      return json({ ok: true, service: "wolbox-worker" });
    }

    if (url.pathname === "/api/session") {
      if (missing) {
        return missing;
      }
      if (request.method === "GET") {
        const session = await sessionOf(request, env);
        return json({
          authenticated: session !== null,
          device: session?.device ?? env.DEVICE_ID,
        });
      }
      if (request.method === "POST") {
        const body = await readJson(request);
        const password = typeof body?.password === "string" ? body.password : "";
        if (!(await passwordMatches(password, env.RELAY_PASSWORD ?? ""))) {
          return error("UNAUTHORIZED", "invalid password", 401);
        }
        const token = await createSession(
          env.DEVICE_ID ?? "wolbox",
          env.SESSION_SECRET ?? "",
        );
        return json(
          { ok: true, device: env.DEVICE_ID },
          200,
          { "set-cookie": sessionCookie(request, token) },
        );
      }
      if (request.method === "DELETE") {
        return json(
          { ok: true },
          200,
          { "set-cookie": sessionCookie(request, "", 0) },
        );
      }
      return error("METHOD_NOT_ALLOWED", "unsupported method", 405);
    }

    if (url.pathname === "/ws/device") {
      if (missing) {
        return missing;
      }
      const provided = request.headers.get("Authorization") ?? "";
      if (!constantTimeEqual(provided, `Bearer ${env.DEVICE_TOKEN}`)) {
        return error("UNAUTHORIZED", "invalid device token", 401);
      }
      if (url.searchParams.get("device") !== env.DEVICE_ID) {
        return error("FORBIDDEN", "unknown device", 403);
      }
      return deviceStub(env).fetch(request);
    }

    if (url.pathname.startsWith("/api/v1/")) {
      if (missing) {
        return missing;
      }
      const session = await sessionOf(request, env);
      if (session === null) {
        return error("UNAUTHORIZED", "session required", 401);
      }
      if (url.pathname === "/api/v1/caps") {
        return json(WORKER_CAPS);
      }
      if (url.pathname === "/api/v1/transports" && request.method === "GET") {
        const response = await command(env, "status");
        const body = (await response.json()) as {
          result?: { channels?: Record<string, string> };
        };
        if (!response.ok) {
          return json(body, response.status);
        }
        return json({ transports: transportsFromChannels(body.result?.channels) });
      }
      if (url.pathname === "/api/v1/status" && request.method === "GET") {
        return relayJson(env, "status");
      }
      if (url.pathname === "/api/v1/devices" && request.method === "GET") {
        return relayJson(env, "devices");
      }
      if (url.pathname === "/api/v1/wol" && request.method === "POST") {
        const body = (await readJson(request)) ?? {};
        return relayJson(env, "wake", body);
      }
      if (url.pathname === "/api/v1/reboot" && request.method === "POST") {
        return relayJson(env, "reboot");
      }
      return error("NOT_IMPLEMENTED", "not available through the relay yet", 503);
    }

    if (url.pathname === "/ws/ui") {
      return error("NOT_IMPLEMENTED", "browser websocket is not used yet", 503);
    }

    return env.ASSETS.fetch(request);
  },
} satisfies ExportedHandler<Env>;
