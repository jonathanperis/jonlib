/**
 * Joins Astro's configured BASE_URL (`/fletch`) cleanly with an internal path.
 */
export function withBase(path: string): string {
  const base = (import.meta.env.BASE_URL || '/').replace(/\/+$/, '');
  const clean = path.startsWith('/') ? path : `/${path}`;
  if (clean === '/') return `${base}/`;
  return `${base}${clean}`;
}
