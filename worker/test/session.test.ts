import { describe, expect, it } from "vitest";

import {
  constantTimeEqual,
  createSession,
  parseCookie,
  passwordMatches,
  sessionCookie,
  SESSION_COOKIE,
  verifySession,
} from "../src/session";

const SECRET = "test-session-secret";

describe("session", () => {
  it("creates and verifies a signed session", async () => {
    const token = await createSession("wolbox-test", SECRET, 1000);
    const session = await verifySession(token, SECRET, 1001);
    expect(session?.device).toBe("wolbox-test");
  });

  it("rejects tampered and expired sessions", async () => {
    const token = await createSession("wolbox-test", SECRET, 1000);
    expect(await verifySession(`${token}x`, SECRET, 1001)).toBeNull();
    expect(await verifySession(token, SECRET, 1000 + 8 * 24 * 3600)).toBeNull();
    expect(await verifySession(token, "other-secret", 1001)).toBeNull();
  });

  it("parses cookies", () => {
    expect(parseCookie(`a=1; ${SESSION_COOKIE}=abc.def; b=2`, SESSION_COOKIE)).toBe(
      "abc.def",
    );
    expect(parseCookie(null, SESSION_COOKIE)).toBeNull();
  });

  it("compares passwords and strings in constant time", async () => {
    expect(await passwordMatches("secret", "secret")).toBe(true);
    expect(await passwordMatches("secret", "Secret")).toBe(false);
    expect(constantTimeEqual("abc", "abc")).toBe(true);
    expect(constantTimeEqual("abc", "abd")).toBe(false);
    expect(constantTimeEqual("abc", "ab")).toBe(false);
  });

  it("marks the cookie HttpOnly and adds Secure only on https", () => {
    const http = new Request("http://localhost/api/session");
    const https = new Request("https://example.com/api/session");
    expect(sessionCookie(http, "value")).toContain("HttpOnly");
    expect(sessionCookie(http, "value")).not.toContain("Secure");
    expect(sessionCookie(https, "value")).toContain("Secure");
  });
});
