import { collectExamples } from './example-catalog';
// The playground uses the benchmark examples. The checkout walkthrough also
// demonstrates a second view, so it has its own source in the web app.
import checkout from './checkout.draw?raw';

const files = import.meta.glob<string>('../../../../corpus/*.draw', {
  query: '?raw',
  import: 'default',
  eager: true,
});

export const examples = collectExamples(files, checkout);
