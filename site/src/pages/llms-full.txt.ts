import type { APIRoute } from 'astro';
import { getCollection } from 'astro:content';
import { BACKEND_TARGETS, PROVED_KERNELS, SITE_META, WASM_METRICS } from '../data/fletch';

export const GET: APIRoute = async () => {
  const docs = (await getCollection('docs')).sort((a, b) => a.data.order - b.data.order);
  const header = `# Fletch — Complete Documentation Reference

> Native 2D/3D game and graphics engine written in Blood ${SITE_META.bloodVersion}. Pure core (caps: []), Source-inspired embedded collision, zero-import Wasm32 WebGPU/WebGL2, 7 hardware targets, ${SITE_META.proofCount} statically proved zero-bounds-check kernels.

Release: ${SITE_META.version} (${SITE_META.releasesUrl})
Site: ${SITE_META.siteUrl}
Repository: ${SITE_META.repoUrl}
Author: ${SITE_META.authorName} (${SITE_META.authorUrl})
Pinned toolchain: Blood ${SITE_META.bloodVersion}
Snapshot: ${SITE_META.testCount}/${SITE_META.testCount} tests, ${SITE_META.propertyCount}/${SITE_META.propertyCount} std.Tape properties, ${SITE_META.proofCount}/${SITE_META.proofCount} strict --prove kernels, 8/8 macOS ASan suites, 0 Wasm32 imports.

## Wasm32 Artifacts (--release --opt z, ThinLTO)

- terra_bot_web.wasm: ${WASM_METRICS.terraBytes.toLocaleString('en-US')} B (0 imports)
- nebula_drift_web.wasm: ${WASM_METRICS.nebulaBytes.toLocaleString('en-US')} B (0 imports)
- fletch_web.wasm: ${WASM_METRICS.m15Bytes.toLocaleString('en-US')} B (0 imports)

## Hardware Backends

${BACKEND_TARGETS.map((t) => `- ${t.pkg} (${t.platform}): ${t.gpu} | ${t.audio} | ${t.input} | CI: ${t.ci}`).join('\n')}

## All ${PROVED_KERNELS.length} Statically Proved Kernels (0 checked)

${PROVED_KERNELS.map((k) => `- ${k.fn} (${k.module}): ${k.proved}/0 — ${k.note}`).join('\n')}
`;

  const body = docs
    .map((entry) => {
      const slug = entry.id === 'getting-started' ? 'docs/' : `docs/${entry.id}/`;
      return `\n---\n\n# ${entry.data.title}\n\nURL: ${SITE_META.siteUrl}${slug}\nSection: ${entry.data.section}\n\n${entry.body?.trim() ?? ''}\n`;
    })
    .join('\n');

  return new Response(`${header}${body}`, {
    headers: { 'Content-Type': 'text/plain; charset=utf-8' },
  });
};
