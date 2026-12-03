import { describe, expect, it } from "vitest";

import { isDeviceMessage, PROTOCOL_VERSION } from "../src/protocol";

describe("protocol", () => {
  it("accepts a wake message", () => {
    expect(
      isDeviceMessage({
        v: PROTOCOL_VERSION,
        type: "wake",
        id: "c-1",
        payload: { target: "pc" },
      }),
    ).toBe(true);
  });

  it("rejects an unknown type", () => {
    expect(isDeviceMessage({ v: PROTOCOL_VERSION, type: "unknown" })).toBe(
      false,
    );
  });

  it("rejects a different version", () => {
    expect(isDeviceMessage({ v: 2, type: "wake" })).toBe(false);
  });
});
