// The playground uses the benchmark examples. The checkout walkthrough also
// demonstrates a second view, so it has its own source in the web app.
import checkout from './checkout.draw?raw';

const files = import.meta.glob<string>('../../../../corpus/*.draw', {
  query: '?raw',
  import: 'default',
  eager: true,
});

export const examples: { name: string; source: string }[] = Object.entries(files)
  .map(([path, source]) => ({
    name: path
      .split('/')
      .pop()!
      .replace(/\.draw$/, ''),
    source: path.endsWith('/c4-01-shop-checkout.draw') ? checkout : source,
  }))
  .sort((a, b) => a.name.localeCompare(b.name));
