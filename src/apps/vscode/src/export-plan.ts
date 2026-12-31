/** Shared by the preview and extension host. Only the host chooses actual output paths. */
export const formats = { svg: 'SVG', png: 'PNG', pdf: 'PDF', drawio: 'draw.io', bpmn: 'BPMN' };

/** A file format the preview can export. */
export type Format = keyof typeof formats;

/** Whether a value from the webview names an export format. */
export function isFormat(value: unknown): value is Format {
  return typeof value === 'string' && Object.hasOwn(formats, value);
}

/**
 * A name for a file: characters that file systems may refuse become `_`, and dots and spaces at the
 * end go. An empty result is `diagram`.
 */
function safeName(name: string): string {
  return name.replace(/[^\p{L}\p{N}_. -]/gu, '_').replace(/[. ]+$/, '') || 'diagram';
}

/**
 * The files an export of `views` writes. SVG and PNG hold one view each, so several views make
 * several files; the other formats put them all in one. `separate` says which it is.
 */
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
