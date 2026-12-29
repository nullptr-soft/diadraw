/** Shared by the preview and extension host. Only the host chooses actual output paths. */
export const formats = { svg: 'SVG', png: 'PNG', pdf: 'PDF', drawio: 'draw.io', bpmn: 'BPMN' };

export type Format = keyof typeof formats;

export function isFormat(value: unknown): value is Format {
  return typeof value === 'string' && Object.hasOwn(formats, value);
}

function safeName(name: string): string {
  return name.replace(/[^\p{L}\p{N}_. -]/gu, '_').replace(/[. ]+$/, '') || 'diagram';
}

export function exportPlan(file: string, views: readonly string[], format: Format) {
  const base = safeName(file.replace(/\.draw$/i, ''));
  const separate = views.length > 1 && (format === 'svg' || format === 'png');
  const used = new Set<string>();
  const names = (separate ? views : [views.length === 1 ? views[0] : undefined]).map((id) => {
    const stem = id ? base + '-' + safeName(id) : base;
    let name = stem;
    // Keep distinct views distinct on case-insensitive filesystems, too.
    for (let i = 2; used.has(name.normalize().toLowerCase()); ++i) {
      name = stem + '-' + i;
    }
    used.add(name.normalize().toLowerCase());
    return name + '.' + format;
  });
  return { names, separate };
}
