import { defineConfig } from 'astro/config';
import bloodLang from './src/lib/blood.tmLanguage.json' with { type: 'json' };

export default defineConfig({
  site: 'https://jonathanperis.dev',
  base: '/fletch',
  trailingSlash: 'always',
  markdown: {
    shikiConfig: {
      theme: 'github-dark-default',
      langs: [bloodLang],
    },
  },
});
