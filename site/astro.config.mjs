import { defineConfig } from 'astro/config';

export default defineConfig({
  site: 'https://jonathanperis.github.io',
  base: '/fletch',
  trailingSlash: 'always',
  markdown: {
    shikiConfig: {
      theme: 'github-dark-default',
    },
  },
});
