// @vitest-environment happy-dom
import { afterEach, expect, it, vi } from 'vitest';
import { drawSvg } from './files';

afterEach(() => vi.restoreAllMocks());

it('draws an SVG at whole pixels, at least one', async () => {
  vi.spyOn(HTMLImageElement.prototype, 'decode').mockResolvedValue();
  const drawImage = vi.fn();
  const context = vi
    .spyOn(HTMLCanvasElement.prototype, 'getContext')
    .mockReturnValue({ drawImage } as unknown as CanvasRenderingContext2D);
  const { canvas } = await drawSvg('<svg/>', 100, 0.1, 3);
  expect([canvas.width, canvas.height]).toEqual([300, 1]);
  expect(drawImage).toHaveBeenCalledWith(expect.any(HTMLImageElement), 0, 0, 300, 1);
  context.mockReturnValue(null);
  await expect(drawSvg('<svg/>', 1, 1, 1)).rejects.toThrow('could not draw');
});
