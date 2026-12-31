import { promisify } from 'node:util';
import { deflateRaw, inflateRaw } from 'node:zlib';
import { MAX_SHARED_SOURCE_BYTES, PREFIX, PUBLIC_EDITOR, readAtMost } from '@diadraw/web/share';

// Older VS Code extension hosts lack CompressionStream('deflate-raw').
const compress = promisify(deflateRaw);
const expand = promisify(inflateRaw);

/**
 * A link that opens this source in the web editor. The compressed source is after the `#`, so it is
 * not sent to the server. Throws when the source is over the share limit.
 */
export async function diagramLink(source: string) {
  if (Buffer.byteLength(source) > MAX_SHARED_SOURCE_BYTES) {
    throw new Error('The diagram exceeds the 8 MiB share limit. Share the .draw file instead.');
  }
  const packed = await compress(source);
  return PUBLIC_EDITOR + '#' + PREFIX + packed.toString('base64url');
}

/**
 * The URL the person typed, if it is HTTP or HTTPS with no user name or password. Otherwise throws
 * a message to show.
 */
export function diagramUrl(input: string) {
  let url: URL | undefined;
  try {
    url = new URL(input.trim());
  } catch {
    /* use the same validation message below */
  }
  if (!url || !['https:', 'http:'].includes(url.protocol) || url.username || url.password) {
    throw new Error('Enter an HTTP or HTTPS diagram URL without embedded credentials.');
  }
  return url;
}

/** Decode the fragment entirely locally, including links from self-hosted web editors. */
export async function readDiagramLink(url: URL, signal: AbortSignal) {
  if (url.hash.startsWith('#' + PREFIX)) {
    const encoded = url.hash.slice(PREFIX.length + 1);
    if (encoded.length <= MAX_SHARED_SOURCE_BYTES * 2 && /^[A-Za-z0-9_-]+$/.test(encoded)) {
      try {
        const result = await expand(Buffer.from(encoded, 'base64url'), {
          maxOutputLength: MAX_SHARED_SOURCE_BYTES,
        });
        return result.toString('utf8');
      } catch {
        // Report a single actionable error without exposing any of the pasted link.
      }
    }
    throw new Error('This DiaDraw link is invalid or exceeds the 8 MiB limit.');
  }
  if (url.hash || url.href === PUBLIC_EDITOR) {
    throw new Error('Expected a DiaDraw share link or a direct file URL.');
  }
  const response = await fetch(url, { credentials: 'omit', referrerPolicy: 'no-referrer', signal });
  if (
    !response.ok ||
    !response.body ||
    response.headers.get('content-type')?.toLowerCase().includes('text/html')
  ) {
    await response.body?.cancel();
    throw new Error(
      response.ok
        ? 'Expected a diagram file.'
        : `Could not open diagram (HTTP ${response.status}).`,
    );
  }
  const bytes = await readAtMost(response.body, MAX_SHARED_SOURCE_BYTES);
  return new TextDecoder().decode(bytes);
}
