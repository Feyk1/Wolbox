/**
 * The relay cannot read the device configuration directly, so it reports the
 * channel state from the status the device sends over its WebSocket.
 */
export interface RelayTransport {
  id: string;
  enabled: boolean;
  state: string;
}

const CHANNELS = ["telegram", "worker", "tailscale"] as const;

export function transportsFromChannels(
  channels: Record<string, string> | undefined,
): RelayTransport[] {
  return CHANNELS.map((id) => {
    const value = channels?.[id];
    const state =
      typeof value === "string" && value.length > 0 ? value : "disabled";
    return { id, enabled: state !== "disabled", state };
  });
}
