import { isDeviceMessage, PROTOCOL_VERSION } from "./protocol";

const COMMAND_TIMEOUT_MS = 10_000;
const RATE_LIMIT = 30;
const RATE_WINDOW_MS = 60_000;

interface Pending {
  resolve: (payload: Record<string, unknown>) => void;
  reject: (error: Error) => void;
  timer: ReturnType<typeof setTimeout>;
}

/**
 * One Durable Object per device id. It owns the hibernatable device WebSocket
 * and forwards browser commands over it.
 */
export class DeviceDurableObject implements DurableObject {
  private readonly pending = new Map<string, Pending>();
  private readonly commands: number[] = [];

  constructor(private readonly state: DurableObjectState) {}

  async fetch(request: Request): Promise<Response> {
    const url = new URL(request.url);
    if (request.headers.get("Upgrade")?.toLowerCase() === "websocket") {
      return this.acceptDevice();
    }
    if (url.pathname === "/command" && request.method === "POST") {
      return this.command(request);
    }
    return new Response("not found", { status: 404 });
  }

  private acceptDevice(): Response {
    const pair = new WebSocketPair();
    const [client, server] = Object.values(pair);
    this.state.acceptWebSocket(server);
    return new Response(null, { status: 101, webSocket: client });
  }

  private async command(request: Request): Promise<Response> {
    if (!this.allowCommand()) {
      return Response.json(
        { error: { code: "RATE_LIMITED", message: "too many commands" } },
        { status: 429 },
      );
    }
    const sockets = this.state.getWebSockets();
    if (sockets.length === 0) {
      return Response.json(
        { error: { code: "NO_DEVICE", message: "device is not connected" } },
        { status: 503 },
      );
    }
    const body = (await request.json()) as {
      type?: unknown;
      payload?: unknown;
    };
    if (typeof body.type !== "string") {
      return Response.json(
        { error: { code: "INVALID_ARGUMENT", message: "missing type" } },
        { status: 400 },
      );
    }
    const id = crypto.randomUUID();
    const message = JSON.stringify({
      v: PROTOCOL_VERSION,
      type: body.type,
      id,
      payload: body.payload ?? {},
    });
    let failure = "";
    const result = await new Promise<Record<string, unknown>>((resolve, reject) => {
      const timer = setTimeout(() => {
        this.pending.delete(id);
        reject(new Error("timeout"));
      }, COMMAND_TIMEOUT_MS);
      this.pending.set(id, { resolve, reject, timer });
      sockets[0].send(message);
    }).catch((error: Error) => {
      failure = error.message;
      return null;
    });
    if (result === null) {
      const timeout = failure === "timeout";
      return Response.json(
        {
          error: {
            code: timeout ? "TIMEOUT" : "DEVICE_REJECTED",
            message: timeout ? "device did not answer" : "device rejected command",
          },
        },
        { status: timeout ? 504 : 502 },
      );
    }
    return Response.json({ ok: true, result });
  }

  private allowCommand(): boolean {
    const now = Date.now();
    while (this.commands.length > 0 && now - this.commands[0] > RATE_WINDOW_MS) {
      this.commands.shift();
    }
    if (this.commands.length >= RATE_LIMIT) {
      return false;
    }
    this.commands.push(now);
    return true;
  }

  async webSocketMessage(
    ws: WebSocket,
    message: string | ArrayBuffer,
  ): Promise<void> {
    if (typeof message !== "string") {
      ws.send(
        JSON.stringify({
          v: PROTOCOL_VERSION,
          type: "nack",
          payload: { code: "INVALID_ARGUMENT" },
        }),
      );
      return;
    }
    let parsed: unknown;
    try {
      parsed = JSON.parse(message);
    } catch {
      ws.send(
        JSON.stringify({
          v: PROTOCOL_VERSION,
          type: "nack",
          payload: { code: "INVALID_ARGUMENT" },
        }),
      );
      return;
    }
    if (!isDeviceMessage(parsed)) {
      ws.send(
        JSON.stringify({
          v: PROTOCOL_VERSION,
          type: "nack",
          payload: { code: "NOT_SUPPORTED" },
        }),
      );
      return;
    }
    if (parsed.type === "ping") {
      ws.send(
        JSON.stringify({
          v: PROTOCOL_VERSION,
          type: "pong",
          id: parsed.id,
        }),
      );
      return;
    }
    if ((parsed.type === "ack" || parsed.type === "nack") && parsed.id) {
      const pending = this.pending.get(parsed.id);
      if (pending) {
        clearTimeout(pending.timer);
        this.pending.delete(parsed.id);
        if (parsed.type === "ack") {
          pending.resolve(parsed.payload ?? {});
        } else {
          pending.reject(new Error("device nack"));
        }
      }
    }
  }

  async webSocketClose(
    ws: WebSocket,
    code: number,
    reason: string,
  ): Promise<void> {
    for (const [id, pending] of this.pending) {
      clearTimeout(pending.timer);
      pending.reject(new Error("device disconnected"));
      this.pending.delete(id);
    }
    ws.close(code, reason);
  }
}
