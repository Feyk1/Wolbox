import { describe, expect, it } from "vitest";

import { en, es } from "./i18n";

describe("i18n", () => {
  it("exposes both languages with the same structure", () => {
    expect(Object.keys(es.nav)).toHaveLength(6);
    expect(Object.keys(en.nav)).toEqual(Object.keys(es.nav));
    expect(es.nav.status).toBe("Estado");
    expect(en.nav.status).toBe("Status");
  });
});
