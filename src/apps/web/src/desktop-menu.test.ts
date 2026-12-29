import { describe, expect, it } from 'vitest';
import { accelerator } from './desktop-menu';

describe('the desktop menu bar', () => {
  it('binds the shortcuts with Ctrl, as Cmd on macOS, and leaves the rest to the page', () => {
    expect(accelerator('Ctrl+N')).toBe('CmdOrCtrl+N');
    expect(accelerator('Ctrl+Shift+Z')).toBe('CmdOrCtrl+Shift+Z');
    expect(accelerator('Ctrl+Alt+=')).toBe('CmdOrCtrl+Alt+Equal');
    expect(accelerator('Ctrl+-')).toBe('CmdOrCtrl+Minus');
    expect(accelerator("Ctrl+'")).toBe('CmdOrCtrl+Quote');
    expect(accelerator('Ctrl+.')).toBe('CmdOrCtrl+Period');
    expect(accelerator('Alt+Shift+F')).toBeUndefined();
    expect(accelerator('F1')).toBe('F1');
    expect(accelerator('Shift+A')).toBeUndefined();
    expect(accelerator('Delete')).toBeUndefined();
    expect(accelerator('Ctrl+Space')).toBeUndefined();
    expect(accelerator('')).toBeUndefined();
    expect(accelerator(undefined)).toBeUndefined();
  });
});
