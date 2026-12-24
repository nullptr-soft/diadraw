// A dedicated reader for the URL the user entered in File › Open. The editor
// keeps its restrictive network policy and sends only the address to this worker.
self.onmessage = async (e: MessageEvent<string>) => {
  try {
    const url = new URL(e.data);
    if (!['http:', 'https:'].includes(url.protocol)) {
      throw new Error('Use an HTTP or HTTPS address');
    }
    const response = await fetch(url, {
      credentials: 'omit',
      referrerPolicy: 'no-referrer',
      signal: AbortSignal.timeout(30000),
    });
    if (!response.ok) {
      throw new Error(response.statusText || String(response.status));
    }
    if (response.headers.get('content-type')?.includes('text/html')) {
      throw new Error('Expected a diagram file');
    }
    self.postMessage({ text: await response.text() });
  } catch (error) {
    self.postMessage({ error: String(error) });
  }
};

export {};
