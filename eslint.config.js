import js from '@eslint/js';
import globals from 'globals';
import tseslint from 'typescript-eslint';

export default tseslint.config(
  {
    ignores: [
      '**/dist/**',
      '**/dist-e2e/**',
      '**/node_modules/**',
      '**/.turbo/**',
      '**/coverage/**',
      // Build output: the C++ build, the core as WebAssembly, Tauri's target folder.
      'src/build/**',
      'src/wasm/src/core/diadraw.mjs',
      'src/apps/desktop/src-tauri/target/**',
      'src/apps/confluence/dist-dev/**',
      // The website's Astro types.
      'site/.astro/**',
    ],
  },
  js.configs.recommended,
  ...tseslint.configs.recommended,
  {
    languageOptions: {
      globals: { ...globals.node },
    },
    rules: {
      '@typescript-eslint/consistent-type-imports': 'error',
      '@typescript-eslint/no-unused-vars': [
        'error',
        { argsIgnorePattern: '^_', varsIgnorePattern: '^_', ignoreRestSiblings: true },
      ],
    },
  },
  {
    files: [
      'src/apps/web/**/*.{ts,tsx}',
      'src/markdown/src/{browser,embed}.ts',
      'src/markdown/examples/**',
      'src/apps/confluence/src/**/*.ts',
      'src/apps/confluence/static/**',
    ],
    languageOptions: {
      globals: { ...globals.browser },
    },
  },
);
