/**
 * A line diff in the unified format's spirit (`-` expected, `+` actual, two lines of context), as
 * `diff -u` shows a native shell's failing log in run.sh. The logs are short, so a plain longest
 * common subsequence is enough.
 */
export function lineDiff(expected: string, actual: string, context = 2): string {
  const a = expected.split('\n');
  const b = actual.split('\n');
  // lcs[i][j]: the longest common subsequence of a[i..] and b[j..].
  const lcs = Array.from({ length: a.length + 1 }, () => new Array<number>(b.length + 1).fill(0));
  for (let i = a.length - 1; i >= 0; i--) {
    for (let j = b.length - 1; j >= 0; j--) {
      lcs[i]![j] =
        a[i] === b[j] ? lcs[i + 1]![j + 1]! + 1 : Math.max(lcs[i + 1]![j]!, lcs[i]![j + 1]!);
    }
  }
  const lines: { mark: ' ' | '-' | '+'; text: string }[] = [];
  let i = 0;
  let j = 0;
  while (i < a.length || j < b.length) {
    if (i < a.length && j < b.length && a[i] === b[j]) {
      lines.push({ mark: ' ', text: a[i++]! });
      j++;
    } else if (i < a.length && (j === b.length || lcs[i + 1]![j]! >= lcs[i]![j + 1]!)) {
      lines.push({ mark: '-', text: a[i++]! });
    } else {
      lines.push({ mark: '+', text: b[j++]! });
    }
  }
  // Keep the changed lines and `context` lines around each; `…` stands for what is left out.
  const keep = lines.map(() => false);
  lines.forEach((l, k) => {
    if (l.mark === ' ') {
      return;
    }
    for (let c = Math.max(0, k - context); c <= Math.min(lines.length - 1, k + context); c++) {
      keep[c] = true;
    }
  });
  const out: string[] = [];
  let skipped = false;
  lines.forEach((l, k) => {
    if (!keep[k]) {
      if (!skipped) {
        out.push('…');
      }
      skipped = true;
      return;
    }
    skipped = false;
    out.push(l.mark + l.text);
  });
  if (!keep.some(Boolean)) {
    return '';
  }
  return out.join('\n') + '\n';
}
