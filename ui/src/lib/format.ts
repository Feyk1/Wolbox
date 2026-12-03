export function fill(
  template: string,
  values: Record<string, string | number>,
): string {
  return template.replace(/\{(\w+)\}/g, (match, key: string) => {
    const value = values[key];
    return value === undefined ? match : String(value);
  });
}

export function formatUptime(seconds: number): string {
  const total = Math.max(0, Math.floor(seconds));
  if (total < 60) {
    return `${total} s`;
  }
  if (total < 3600) {
    return `${Math.floor(total / 60)} min`;
  }
  if (total < 86400) {
    const hours = Math.floor(total / 3600);
    const minutes = Math.floor((total % 3600) / 60);
    return `${hours} h ${minutes} min`;
  }
  const days = Math.floor(total / 86400);
  const hours = Math.floor((total % 86400) / 3600);
  return `${days} d ${hours} h`;
}

export function formatBytes(bytes: number): string {
  if (!Number.isFinite(bytes) || bytes < 0) {
    return "—";
  }
  if (bytes < 1024) {
    return `${bytes} B`;
  }
  if (bytes < 1024 * 1024) {
    return `${(bytes / 1024).toFixed(1)} KB`;
  }
  return `${(bytes / (1024 * 1024)).toFixed(1)} MB`;
}

export function formatRssi(rssi: number): string {
  return Number.isFinite(rssi) && rssi !== 0 ? `${rssi} dBm` : "—";
}

export function isValidMac(value: string): boolean {
  const text = value.trim();
  return (
    /^([0-9a-fA-F]{2}[:-]){5}[0-9a-fA-F]{2}$/.test(text) ||
    /^[0-9a-fA-F]{12}$/.test(text)
  );
}

export function normalizeMac(value: string): string {
  const hex = value.replace(/[^0-9a-fA-F]/g, "").toUpperCase();
  if (hex.length !== 12) {
    return value.trim().toUpperCase();
  }
  return hex.match(/.{2}/g)?.join(":") ?? value.trim().toUpperCase();
}

export function defaultDeviceName(
  vendor: string | undefined,
  ip: string,
  fallback = "device",
  noIp = "new",
): string {
  const lastOctet = ip.split(".").pop() ?? noIp;
  const prefix = vendor?.trim().split(/\s+/)[0] ?? fallback;
  const clean = prefix.replace(/[^0-9a-zA-Z_-]/g, "").slice(0, 20);
  return `${clean || fallback}-${lastOctet}`.slice(0, 31);
}

export function stateLabel(
  state: string,
  labels: Record<string, string>,
): string {
  return labels[state] ?? state;
}
