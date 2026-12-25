import type { APIRoute } from 'astro';
import { getCollection } from 'astro:content';
import { SITE_META } from '../data/fletch';

const lastmod = '2026-12-25';

export const GET: APIRoute = async () => {
  const docs = (await getCollection('docs')).sort((a, b) => a.data.order - b.data.order);
  const urls: { loc: string; priority: string; changefreq: string }[] = [
    { loc: SITE_META.siteUrl, priority: '1.0', changefreq: 'weekly' },
    { loc: `${SITE_META.siteUrl}demos/`, priority: '0.9', changefreq: 'weekly' },
    ...docs.map((entry) => {
      const path = entry.id === 'getting-started' ? 'docs/' : `docs/${entry.id}/`;
      return { loc: `${SITE_META.siteUrl}${path}`, priority: '0.8', changefreq: 'weekly' };
    }),
  ];

  const xml = `<?xml version="1.0" encoding="UTF-8"?>
<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">
${urls
  .map(
    (u) => `  <url>
    <loc>${u.loc}</loc>
    <lastmod>${lastmod}</lastmod>
    <changefreq>${u.changefreq}</changefreq>
    <priority>${u.priority}</priority>
  </url>`,
  )
  .join('\n')}
</urlset>
`;
  return new Response(xml, {
    headers: { 'Content-Type': 'application/xml; charset=utf-8' },
  });
};
