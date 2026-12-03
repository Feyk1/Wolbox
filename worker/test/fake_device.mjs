import WebSocket from "ws";

const url = process.env.WOLBOX_TEST_URL ?? "ws://127.0.0.1:8789";
const device = process.env.WOLBOX_TEST_DEVICE ?? "wolbox-test";
const token = process.env.WOLBOX_TEST_TOKEN ?? "test-device-token";

const socket = new WebSocket(
  `${url}/ws/device?device=${encodeURIComponent(device)}`,
  { headers: { Authorization: `Bearer ${token}` } },
);

socket.on("open", () => {
  console.log("device connected");
  socket.send(
    JSON.stringify({
      v: 1,
      type: "hello",
      payload: { device_id: device, version: "fake-b11" },
    }),
  );
});

socket.on("message", (data) => {
  let message;
  try {
    message = JSON.parse(String(data));
  } catch {
    return;
  }
  console.log("device got", message.type, message.id ?? "");
  if (message.type === "ping") {
    socket.send(JSON.stringify({ v: 1, type: "pong", id: message.id }));
    return;
  }
  if (message.type === "status" || message.type === "wake" ||
      message.type === "devices" || message.type === "reboot") {
    let payload;
    if (message.type === "status") {
      payload = {
        device_id: device,
        version: "fake-b11",
        uptime_s: 42,
        wifi: { connected: true, ssid: "test", ip: "192.168.1.50", rssi: -61 },
        heap_free: 123456,
        channels: { telegram: "disabled", worker: "online", tailscale: "disabled" },
        last_wake: null,
      };
    } else if (message.type === "wake") {
      payload = { ok: true, sent: ["limited_broadcast"], failed: [] };
    } else if (message.type === "devices") {
      payload = {
        devices: [
          { id: "pc", name: "pc", mac: "AA:BB:CC:DD:EE:01", mode: "auto" },
        ],
      };
    } else {
      payload = { ok: true };
    }
    socket.send(
      JSON.stringify({ v: 1, type: "ack", id: message.id, payload }),
    );
  }
});

socket.on("error", (error) => {
  console.error("device error", error.message);
  process.exitCode = 1;
});

process.on("SIGTERM", () => socket.close());
