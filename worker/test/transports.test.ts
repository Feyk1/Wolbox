import { describe, expect, it } from "vitest";

import { transportsFromChannels } from "../src/transports";

describe("transportsFromChannels", () => {
  it("reports the state the device sent", () => {
    expect(
      transportsFromChannels({
        telegram: "online",
        worker: "online",
        tailscale: "disabled",
      }),
    ).toEqual([
      { id: "telegram", enabled: true, state: "online" },
      { id: "worker", enabled: true, state: "online" },
      { id: "tailscale", enabled: false, state: "disabled" },
    ]);
  });

  it("treats a missing channel as disabled", () => {
    expect(transportsFromChannels(undefined)).toEqual([
      { id: "telegram", enabled: false, state: "disabled" },
      { id: "worker", enabled: false, state: "disabled" },
      { id: "tailscale", enabled: false, state: "disabled" },
    ]);
  });

  it("keeps an offline channel enabled", () => {
    expect(
      transportsFromChannels({ telegram: "backoff", worker: "online" })[0],
    ).toEqual({ id: "telegram", enabled: true, state: "backoff" });
  });
});
