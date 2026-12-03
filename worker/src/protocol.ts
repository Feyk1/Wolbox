/**
 * Wire protocol shared by the Worker and the device.
 *
 * Keep messages small: the ESP32 rejects frames above its buffer size.
 */
export const PROTOCOL_VERSION = 1 as const;

export type DeviceMessageType =
  | "hello"
  | "wake"
  | "ack"
  | "nack"
  | "status"
  | "ping"
  | "pong";

export interface DeviceMessage {
  v: typeof PROTOCOL_VERSION;
  type: DeviceMessageType;
  id?: string;
  payload?: Record<string, unknown>;
}

export function isDeviceMessage(value: unknown): value is DeviceMessage {
  if (typeof value !== "object" || value === null) {
    return false;
  }
  const candidate = value as Partial<DeviceMessage>;
  if (candidate.v !== PROTOCOL_VERSION) {
    return false;
  }
  if (typeof candidate.type !== "string") {
    return false;
  }
  return [
    "hello",
    "wake",
    "ack",
    "nack",
    "status",
    "ping",
    "pong",
  ].includes(candidate.type);
}
