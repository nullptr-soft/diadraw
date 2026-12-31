/**
 * What an item of the drawing is, whatever it looks like: its tag, its classes, its id and the
 * element, line or decoration it is drawn for. Two items may share one (the parts of a decoration).
 */
function keyOf(item: Element): string {
  const of = ['class', 'id', 'data-id', 'data-decoration'].map((name) => item.getAttribute(name));
  return [item.localName, ...of].join(' ');
}

/**
 * Makes the children of `scene` those of `next`, a drawing of the same kind drawn aside, keeping
 * each child that `next` has alike: the browser then styles, lays out and paints only what changed.
 * `next` is used up. Text between the children is dropped.
 */
export function patchScene(scene: Element, next: Element): void {
  // Reversed, so that pop() takes the first of several with one key.
  const old = new Map<string, Element[]>();
  for (const item of [...scene.children].reverse()) {
    const key = keyOf(item);
    const alike = old.get(key);
    if (alike) {
      alike.push(item);
    } else {
      old.set(key, [item]);
    }
  }
  const items = Array.from(next.children, (item) => {
    const was = old.get(keyOf(item))?.pop();
    if (was?.isEqualNode(item)) {
      return was;
    }
    // Lines point at the arrowheads in it by id: one that stays must not go for a moment.
    if (was && item.localName === 'defs') {
      patchScene(was, item);
      return was;
    }
    return item;
  });
  const kept = new Set<Node>(items);
  for (const child of [...scene.childNodes]) {
    if (!kept.has(child)) {
      child.remove();
    }
  }
  let at = scene.firstChild;
  for (const item of items) {
    // One that goes further on (brought to the front) is taken out, not all the others moved.
    if (at && item !== at && item === at.nextSibling) {
      at.remove();
      at = item;
    }
    if (item === at) {
      at = at.nextSibling;
    } else {
      scene.insertBefore(item, at);
    }
  }
}
