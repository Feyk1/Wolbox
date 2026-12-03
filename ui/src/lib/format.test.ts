import { describe, expect, it } from "vitest";

import {
  defaultDeviceName,
  fill,
  formatBytes,
  formatRssi,
  formatUptime,
  isValidMac,
  normalizeMac,
  stateLabel,
} from "./format";

describe("format", () => {
  it("fills placeholders and keeps unknown ones", () => {
    expect(fill("Hola {name}, {count}", { name: "PC", count: 2 })).toBe(
      "Hola PC, 2",
    );
    expect(fill("{missing}", {})).toBe("{missing}");
  });

  it("formats uptime at each boundary", () => {
    expect(formatUptime(42)).toBe("42 s");
    expect(formatUptime(120)).toBe("2 min");
    expect(formatUptime(3 * 3600 + 5 * 60)).toBe("3 h 5 min");
    expect(formatUptime(2 * 86400 + 4 * 3600)).toBe("2 d 4 h");
  });

  it("formats bytes and RSSI", () => {
    expect(formatBytes(512)).toBe("512 B");
    expect(formatBytes(2048)).toBe("2.0 KB");
    expect(formatBytes(2 * 1024 * 1024)).toBe("2.0 MB");
    expect(formatRssi(-61)).toBe("-61 dBm");
    expect(formatRssi(0)).toBe("—");
  });

  it("validates and normalizes MACs", () => {
    expect(isValidMac("AA:BB:CC:DD:EE:FF")).toBe(true);
    expect(isValidMac("aa-bb-cc-dd-ee-ff")).toBe(true);
    expect(isValidMac("AABBCCDDEEFF")).toBe(true);
    expect(isValidMac("AA:BB")).toBe(false);
    expect(normalizeMac("aabbccddeeff")).toBe("AA:BB:CC:DD:EE:FF");
  });

  it("builds a readable default device name", () => {
    expect(defaultDeviceName("Raspberry Pi", "192.168.1.50")).toBe(
      "Raspberry-50",
    );
    expect(defaultDeviceName(undefined, "192.168.1.51")).toBe("device-51");
    expect(defaultDeviceName(undefined, "192.168.1.51", "equipo", "nuevo")).toBe("equipo-51");
  });

  it("translates known transport states", () => {
    const labels = { online: "En línea", disabled: "Desactivado" };
    expect(stateLabel("online", labels)).toBe("En línea");
    expect(stateLabel("weird", labels)).toBe("weird");
  });
});
