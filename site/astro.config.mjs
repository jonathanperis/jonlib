import { defineConfig } from 'astro/config';

export default defineConfig({
  site: 'https://jonathanperis.dev',
  base: '/fletch',
  trailingSlash: 'always',
  markdown: {
    shikiConfig: {
      theme: 'github-dark-default',
    },
  },
});
