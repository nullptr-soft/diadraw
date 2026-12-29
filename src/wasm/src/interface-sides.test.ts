import { describe, expect, it } from 'vitest';
import { joiningConnects } from './index.js';

// The web canvas's copy of editor::joining_connects answers as the core does.
describe('joiningConnects', () => {
  const ball = { provided: true, required: false };
  const socket = { provided: false, required: true };
  const both = { provided: true, required: true };

  it('joins a provider to a requirer, and anything to a ball in a socket', () => {
    expect(joiningConnects(ball, socket)).toBe(true);
    expect(joiningConnects(socket, ball)).toBe(true);
    expect(joiningConnects(ball, both)).toBe(true);
    expect(joiningConnects(both, ball)).toBe(true);
    expect(joiningConnects(both, both)).toBe(true);
  });

  it('does not join two balls or two sockets', () => {
    expect(joiningConnects(ball, ball)).toBe(false);
    expect(joiningConnects(socket, socket)).toBe(false);
  });
});
