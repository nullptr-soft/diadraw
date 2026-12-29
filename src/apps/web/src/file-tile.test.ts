import { describe, expect, it } from 'vitest';
import { deviceKind, deviceLabel } from './file-tile';

const nav = (userAgent: string, maxTouchPoints = 0, mobile?: boolean) => ({
  userAgent,
  maxTouchPoints,
  ...(mobile === undefined ? {} : { userAgentData: { mobile } }),
});

describe('deviceKind', () => {
  it('names computers', () => {
    expect(deviceKind(nav('Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) Safari/605.1.15'))).toBe(
      'computer',
    );
    expect(
      deviceKind(nav('Mozilla/5.0 (Windows NT 10.0; Win64; x64) Chrome/131.0', 0, false)),
    ).toBe('computer');
    expect(deviceKind(nav('Mozilla/5.0 (X11; Linux x86_64) Firefox/133.0'))).toBe('computer');
  });

  it('names tablets, including iPads that report a Mac', () => {
    expect(deviceKind(nav('Mozilla/5.0 (iPad; CPU OS 17_0 like Mac OS X) Mobile/15E148'))).toBe(
      'tablet',
    );
    expect(
      deviceKind(nav('Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) Safari/605.1.15', 5)),
    ).toBe('tablet');
    expect(
      deviceKind(nav('Mozilla/5.0 (Linux; Android 14; SM-X710) Chrome/131.0 Safari/537.36')),
    ).toBe('tablet');
  });

  it('names phones', () => {
    expect(
      deviceKind(nav('Mozilla/5.0 (iPhone; CPU iPhone OS 17_0 like Mac OS X) Mobile/15E148')),
    ).toBe('phone');
    expect(
      deviceKind(nav('Mozilla/5.0 (Linux; Android 14; Pixel 8) Chrome/131.0 Mobile Safari/537.36')),
    ).toBe('phone');
    expect(deviceKind(nav('Mozilla/5.0 (Linux; Android 10; K) Chrome/131.0', 5, true))).toBe(
      'phone',
    );
  });
});

describe('deviceLabel', () => {
  it('names the tile for the kind of device', () => {
    expect(deviceLabel('computer')).toBe('This computer');
    expect(deviceLabel('tablet')).toBe('This tablet');
    expect(deviceLabel('phone')).toBe('This phone');
  });
});
