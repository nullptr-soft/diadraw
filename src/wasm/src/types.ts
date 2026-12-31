/**
 * The values that cross the WebAssembly boundary: the document model, operations and layout
 * geometry, in the JSON shapes the C++ core reads and writes (src/model/src/json.cpp).
 */

export type ElementId = string;
/** The id of a relationship: its name, or one made from what it connects. */
export type RelationshipId = string;
/** The id of a group. */
export type GroupId = string;
/** The id of a view: its name in the source. */
export type ViewId = string;

/** Free-form key/value properties attached to model items. */
export type Properties = Readonly<Record<string, string>>;

/**
 * Visual style, as `key: value` pairs. Known keys (see docs/dsl/freeform.md): `fill`, `stroke`,
 * `strokeWidth`, `dashed`, `rounded`, `opacity`, `fontColor`, `fontSize`, `bold`, `italic`,
 * `align`, `verticalAlign` for elements; `stroke`, `strokeWidth`, `dashed`, `startArrow`,
 * `endArrow`, `edgeStyle`, `fontColor`, `fontSize` for relationships. Unknown keys are kept.
 */
export type Style = Readonly<Record<string, string>>;

/**
 * Element kinds are open-ended so diagram-type plugins can add their own. These are the kinds the
 * first milestone renders (flowchart and C4/component).
 */
export type BuiltinElementKind =
  | 'person'
  | 'system'
  | 'container'
  | 'component'
  | 'database'
  | 'queue'
  | 'process'
  | 'decision'
  | 'start'
  | 'end'
  | 'group'
  | 'port';

/** The kind of an element: a built-in one, one the document declares, or one of a library. */
export type ElementKind = BuiltinElementKind | (string & {});

/**
 * A clause its library kind declares (`trigger message`, `condition "paid"`), as the item writes
 * it: one entry per name, its values in order. `valueKind` is absent for words.
 */
export interface Fact {
  readonly name: string;
  readonly values: readonly string[];
  /** `text` for a value in quotes; `element` for elements, as their full ids. */
  readonly valueKind?: 'text' | 'element';
}

/**
 * Something the model declares, such as a system, a class or a step of a process. Views draw it as
 * a shape.
 */
export interface Element {
  readonly id: ElementId;
  readonly kind: ElementKind;
  /** Display name; defaults to the id in the DSL when no label is given. */
  readonly name: string;
  /** Containing element, for nested elements such as containers inside a system. */
  readonly parent?: ElementId;
  /** Visual group the element belongs to (a boundary that is not itself an element). */
  readonly group?: GroupId;
  /**
   * Short classifying lines beside the name (`entity`, `Postgres`), in the order written; absent
   * when there are none. The kind's notation draws them.
   */
  readonly classifiers?: readonly string[];
  readonly description?: string;
  readonly shape?: string;
  /**
   * In a resolved view, the declared kinds an element of a declared kind comes from (the kind it
   * was written with first); `kind` is then the kind that chain comes down to.
   */
  readonly declaredKinds?: readonly string[];
  /** The file an `import` brought it from; absent for one the document declares itself. */
  readonly importedFrom?: string;
  readonly tags: readonly string[];
  /**
   * The lines of its compartments (`attribute "…"`, `slot "…"`), each compartment once, in the order
   * first written; absent when it has none. Its kind declares the compartments it draws.
   */
  readonly compartments?: readonly Compartment[];
  /** The element this one is attached to (`on …`), such as a boundary event's task. */
  readonly on?: ElementId;
  /** The groups the element belongs to without being owned by them (`in …`); absent when none. */
  readonly in?: readonly ElementId[];
  /** The named line this one is on instead (`on enrol`), such as a UML association class's. */
  readonly onRelationship?: RelationshipId;
  /** The facts its kind declares, as written; absent when none. */
  readonly facts?: readonly Fact[];
  readonly properties: Properties;
  readonly style?: Style;
}

/** One compartment's lines: `name` is the word that adds a line to it (`attribute`). */
export interface Compartment {
  readonly name: string;
  readonly lines: readonly string[];
}

/**
 * A relationship's end: an element, which may be a port (a child of kind `port`), or a named line
 * (a dependency on an association, `audit -> enrol`), with `element` then empty.
 */
export interface Endpoint {
  readonly element: ElementId;
  readonly relationship?: RelationshipId;
}

/** The facts a relationship says about one end, each left out when unsaid (a UML association end). */
export interface RelationshipEnd {
  /** The role the end's element plays (`source "order"`). */
  readonly role?: string;
  /** `multiplicity "1..*"`. */
  readonly multiplicity?: string;
  /** `navigable` (true) or `not navigable` (false). */
  readonly navigable?: boolean;
  /** `composite` or `shared`: the diamond at the whole's end. */
  readonly aggregation?: 'shared' | 'composite';
  /** `owned`: the ownership dot. */
  readonly owned?: boolean;
  /** `qualifier "id: UUID"`, in the order written. */
  readonly qualifiers?: readonly string[];
}

/** A line between two elements, or between an element and another line. */
export interface Relationship {
  readonly id: RelationshipId;
  readonly source: Endpoint;
  readonly target: Endpoint;
  readonly label?: string;
  readonly classifiers?: readonly string[];
  /** `async` (`->>`), a declared kind or a library's (`uml:inherits`): it brings the notation. */
  readonly kind?: string;
  readonly bidirectional: boolean;
  readonly tags: readonly string[];
  /** What the line says about its source and target ends (`source "order" multiplicity "1"`). */
  readonly sourceEnd?: RelationshipEnd;
  readonly targetEnd?: RelationshipEnd;
  /** The groups the line belongs to (`in …`), such as a generalization set; absent when none. */
  readonly in?: readonly ElementId[];
  /** The facts its kind (or a plain line's library) declares, as written; absent when none. */
  readonly facts?: readonly Fact[];
  readonly properties: Properties;
  readonly style?: Style;
  /** Set on relationships a view lifted from hidden descendants; never stored in a model. */
  readonly implied?: boolean;
  /** The file an `import` brought it from; absent for one the document declares itself. */
  readonly importedFrom?: string;
}

/** A named boundary around elements that is not itself part of the model's hierarchy. */
export interface Group {
  readonly id: GroupId;
  readonly name: string;
  readonly parent?: GroupId;
  /** The file an `import` brought it from; absent for one the document declares itself. */
  readonly importedFrom?: string;
}

/** The way a layout flows. */
export type Direction = 'right' | 'left' | 'down' | 'up';

/** How a view is laid out. */
export interface LayoutOptions {
  /** Layout algorithm, e.g. `layered`. Engines map names they know and reject the rest. */
  readonly algorithm: string;
  readonly direction: Direction;
  /** Minimum spacing between nodes, in px. */
  readonly spacing?: number;
}

/** The side of an element that another thing is placed on. */
export type Placement = 'below' | 'above' | 'left-of' | 'right-of';

/**
 * Layout hints record user intent from canvas drags. Layout respects them; they are stored in the
 * view (and written to text) instead of absolute coordinates.
 */
export type LayoutHint =
  | {
      readonly kind: 'pin';
      readonly element: ElementId;
      readonly placement: Placement;
      readonly reference: ElementId;
    }
  | {
      readonly kind: 'pinAt';
      readonly element: ElementId;
      readonly x: number;
      readonly y: number;
      /** Fixed size, for freeform diagrams (imported drawings keep their shapes' sizes). */
      readonly width?: number;
      readonly height?: number;
    }
  | {
      /** A fixed route for a relationship: bend points, and where it leaves and enters. */
      readonly kind: 'route';
      readonly relationship: RelationshipId;
      readonly points: readonly Point[];
      /** Exit point on the source, relative to its box (0..1 each way). */
      readonly exit?: Point;
      /** Entry point on the target, relative to its box. */
      readonly entry?: Point;
    }
  | {
      readonly kind: 'align';
      /** Element ids, or what picks elements by kind and tag, as in a view's `include`. */
      readonly elements: readonly string[];
      /** `across`: no axis written, across the flow (one layer in a layered view). */
      readonly axis: 'horizontal' | 'vertical' | 'across';
    }
  | { readonly kind: 'order'; readonly elements: readonly ElementId[] }
  /** `size a W, H`: the element's box in this view, which every layout keeps. */
  | {
      readonly kind: 'size';
      readonly element: ElementId;
      readonly width: number;
      readonly height: number;
    }
  /** `rotate a D`: the element turned D degrees clockwise about its centre. */
  | { readonly kind: 'rotate'; readonly element: ElementId; readonly degrees: number }
  /**
   * `connector "A" a -> b`: the line drawn as a pair of connectors labelled A, or as an off-page
   * connector when one end is left out of the view.
   */
  | { readonly kind: 'connector'; readonly relationship: RelationshipId; readonly label: string }
  /** `layout of a direction D`: the container's children flow this way in a layered view. */
  | { readonly kind: 'direction'; readonly element: ElementId; readonly direction: Direction }
  /** `pin a b first` or `pin a b last`: the elements in the first or the last layer of their level. */
  | {
      readonly kind: 'pinEnd';
      /** Element ids, or what picks elements by kind and tag, as in a view's `include`. */
      readonly elements: readonly string[];
      readonly end: 'first' | 'last';
    };

/**
 * How a message of a sequence diagram is drawn: a call, a call that is not waited for, or a reply.
 */
export type MessageStyle = 'sync' | 'async' | 'reply';
/**
 * The kind of a frame around steps of a sequence diagram: UML's interaction operators, and `group`
 * for a frame that is only a label.
 */
export type FrameKind =
  | 'alt'
  | 'opt'
  | 'loop'
  | 'par'
  | 'critical'
  | 'break'
  | 'group'
  | 'seq'
  | 'strict'
  | 'neg'
  | 'assert'
  | 'ignore'
  | 'consider';
/** What a message's end is when it is not a lifeline: `lost`, `found`, or `[`/`]` (a gate). */
export type MessageEnd = 'lifeline' | 'lost' | 'found' | 'gate';

/** One step of a scenario, in order from top to bottom. */
export type SequenceItem =
  | {
      readonly kind: 'message';
      /** Empty when the end is not a lifeline (`fromEnd`/`toEnd`). */
      readonly from: ElementId;
      readonly to: ElementId;
      readonly label?: string;
      readonly style: MessageStyle;
      /** Absent for a lifeline. */
      readonly fromEnd?: MessageEnd;
      readonly toEnd?: MessageEnd;
      /** `a -> new b`: the message creates `b`. */
      readonly create?: boolean;
      /** `sent = a -> b`: what time, duration and order constraints name. */
      readonly name?: string;
    }
  | { readonly kind: 'destroy'; readonly element: ElementId }
  | {
      readonly kind: 'coregion';
      readonly element: ElementId;
      readonly items: readonly SequenceItem[];
    }
  | { readonly kind: 'continuation'; readonly over: readonly ElementId[]; readonly label: string }
  | { readonly kind: 'invariant'; readonly element: ElementId; readonly text: string }
  | { readonly kind: 'time'; readonly text: string; readonly at: string }
  | { readonly kind: 'duration'; readonly text: string; readonly from: string; readonly to: string }
  | { readonly kind: 'order'; readonly before: string; readonly after: string }
  | { readonly kind: 'activate' | 'deactivate'; readonly element: ElementId }
  | {
      readonly kind: 'note';
      readonly position: 'over' | 'left' | 'right';
      readonly over: readonly ElementId[];
      readonly text: string;
    }
  | { readonly kind: 'divider'; readonly label?: string }
  | { readonly kind: 'delay'; readonly label?: string }
  | { readonly kind: 'ref'; readonly over: readonly ElementId[]; readonly label: string }
  | {
      readonly kind: 'frame';
      readonly frame: FrameKind;
      readonly sections: readonly {
        readonly label?: string;
        readonly items: readonly SequenceItem[];
      }[];
    };

/**
 * A note, free text, box, legend or arrow drawn on one view only (`note "…" right of web`,
 * `text "…" at 0, -40`, `box "PCI" around api db`, `legend below db`, `memo -> db`). Placed after layout; not
 * part of the model. A legend has no text: it lists what the view draws.
 */
export interface Decoration {
  readonly kind: 'note' | 'text' | 'box' | 'legend' | 'arrow';
  /** Optional name, unique in the view. */
  readonly name?: string;
  readonly text?: string;
  /** Beside an element of the view. */
  readonly placement?: Placement;
  readonly reference?: ElementId;
  /** A box around these elements. */
  readonly around?: readonly ElementId[];
  /** Absolute position. */
  readonly at?: Point;
  /**
   * Its size wherever it is placed, both or neither. A box `at` a point has one, a box `around`
   * elements and an arrow none.
   */
  readonly width?: number;
  readonly height?: number;
  readonly style?: Style;
  /** An arrow's ends (`memo -> db`): a decoration of the view by its name, or an element. */
  readonly from?: DecorationEnd;
  readonly to?: DecorationEnd;
}

/** One end of an arrow between decorations. */
export interface DecorationEnd {
  readonly id: string;
  /** `id` is a decoration's name in the view, not an element's id. */
  readonly decoration?: boolean;
}

/**
 * `*` selects every element in the view's scope. `kind:K`, `tag:T` and `kind:K tag:T` select the
 * elements of that scope with the kind, the tag or both (`include container tag "legacy"`).
 * Anything else is an element id: ids never hold `:`.
 */
export type Selector = '*' | `kind:${string}` | `tag:${string}` | ElementId;

/** One diagram of the model: what it shows, how it is laid out, and how it looks. */
export interface View {
  readonly id: ViewId;
  /** Diagram type, e.g. `flowchart` or `component`. Picks shapes and default layout. */
  readonly type?: string;
  /** Element whose children the view shows. Omitted for a view of the whole model. */
  readonly scope?: ElementId;
  readonly include: readonly Selector[];
  readonly exclude: readonly Selector[];
  readonly layout: LayoutOptions;
  readonly hints: readonly LayoutHint[];
  /**
   * `view … of login`: the scenario the view draws. It shows what `include` picks, or, with
   * `include` empty, every participant its steps name; `order` hints order the lifelines.
   */
  readonly scenario?: ScenarioId;
  /** Number the messages of a scenario's view. */
  readonly autonumber?: boolean;
  /** `theme dark` in the view: overrides the document's theme. */
  readonly theme?: string;
  /** `notation er:chen` in the view: draws that library's kinds the way the notation says. */
  readonly notation?: string;
  /** Notes, text and boxes of this view, in source order; omitted when there are none. */
  readonly decorations?: readonly Decoration[];
}

/** A scenario's id: its name, after the id of the element it is declared in (`shop.checkout`). */
export type ScenarioId = string;

/**
 * `login = scenario "Log in" { … }`: the steps of an interaction, in the model beside the
 * elements. A view `of` it draws them as a sequence diagram.
 */
export interface Scenario {
  readonly id: ScenarioId;
  readonly name: string;
  readonly steps: readonly SequenceItem[];
  /** The file an `import` brought it from; absent for one the document declares itself. */
  readonly importedFrom?: string;
}

/**
 * A `style` block: a look shared by every element (`style *`), every element of a kind
 * (`style container`), every item with a tag (`style tag "external"`) or every relationship
 * (`style relationship`). Inline `style "…"` on an item overrides it.
 */
export interface StyleRule {
  readonly target: 'elements' | 'relationships';
  /**
   * For elements, a kind or an element's id (or a line's name); for relationships, a relationship
   * kind (`style relationship async`). Omitted for `*` and for `relationship` alone.
   */
  readonly kind?: string;
  /** Only items with this tag. */
  readonly tag?: string;
  readonly style: Style;
  /** The file an `import` brought it from; absent for one the document declares itself. */
  readonly importedFrom?: string;
}

/**
 * A shape library a document uses: `import "aws-icons" as aws`. Shapes are then referenced as
 * `shape aws:lambda`. Resolving the library is up to the host; the model only records the use.
 */
export interface LibraryUse {
  readonly name: string;
  /** A semver range, `*` when the spec has none. */
  readonly range: string;
  readonly alias: string;
  /** The file an `import` brought it from; absent for one the document declares itself. */
  readonly importedFrom?: string;
}

/** Everything a document says, whatever view shows it. */
export interface Model {
  /** `model "Order system"`: what the model is called, as a document title. */
  readonly title?: string;
  /** `model … description "…"`: what the model is about. */
  readonly description?: string;
  readonly elements: Readonly<Record<ElementId, Element>>;
  readonly relationships: Readonly<Record<RelationshipId, Relationship>>;
  readonly groups: Readonly<Record<GroupId, Group>>;
  readonly views: Readonly<Record<ViewId, View>>;
  /** The files the document's `import` lines name, as written; absent when it has none. */
  readonly imports?: readonly string[];
  /** Libraries in `import` order (its imports' after its own); absent when the document uses none. */
  readonly libraries?: readonly LibraryUse[];
  /** Scenarios in source order; absent when there are none. */
  readonly scenarios?: readonly Scenario[];
  /** `theme dark`: the built-in theme views are drawn with; the default theme when absent. */
  readonly theme?: string;
  /** `style` blocks in document order; absent when there are none. */
  readonly styles?: readonly StyleRule[];
  /** Themes the document declares (`theme brand extends dark { … }`); absent when none. */
  readonly themes?: readonly ThemeDef[];
  /** Element kinds the document declares (`kind state = process { … }`); absent when none. */
  readonly kinds?: readonly KindDef[];
}

/** A compartment a document's kind declares with options (`compartment risk "risks" { … }`). */
export interface CompartmentDef {
  readonly name: string;
  /** Its heading; `''` takes the one it inherits away. */
  readonly title?: string;
  /** Drawn even with no lines. */
  readonly keepEmpty?: boolean;
  readonly placement?: 'corner';
}

/** `kind state = process { shape rounded fill "#fff" }`: an element kind a document declares. */
export interface KindDef {
  readonly name: string;
  /** The kind it is a kind of: built in, `alias:kind` or another declared kind. */
  readonly base?: string;
  /** What its elements draw as when they set no shape. */
  readonly shape?: string;
  /** Style keys, drawn over the theme and under the style blocks. */
  readonly style?: Style;
  /**
   * The compartments its elements draw (`compartment risk`), after its base's; one its base has
   * keeps its place there and changes the options it gives. One that is only named is its name, one
   * with options a `CompartmentDef`.
   */
  readonly compartments?: readonly (string | CompartmentDef)[];
  /** The file an `import` brought it from; absent for one the document declares itself. */
  readonly importedFrom?: string;
}

/**
 * A theme a document declares or a library ships: theme keys (`background`,
 * `fontFamily`, …) as strings, and its style rules.
 */
export interface ThemeDef {
  readonly name: string;
  /** A built-in, another declared theme or `alias:name`; `default` when absent. */
  readonly extends?: string;
  /**
   * Its style rules (`style person { … }` in the theme), the lowest layer of a drawing's look:
   * under a declared kind's look and the document's own rules. They name kinds and tags, never an
   * element or a line, and set no `shape`.
   */
  readonly rules?: readonly StyleRule[];
  /** The file an `import` brought it from; absent for one the document declares itself. */
  readonly importedFrom?: string;
  readonly [key: string]: unknown;
}

/**
 * The order of a model's items after an operation, by the ids they have then. A list that is absent
 * leaves that order as it is; another names every item once.
 */
export interface ModelOrder {
  readonly elements?: readonly ElementId[];
  readonly lines?: readonly RelationshipId[];
  readonly groups?: readonly GroupId[];
}

/**
 * Every change to a model, from the text editor or the canvas, is one of these typed operations.
 * Applying an operation checks it and returns the new model.
 */
export type Operation =
  | { readonly type: 'addElement'; readonly element: Element }
  | { readonly type: 'removeElement'; readonly id: ElementId }
  | { readonly type: 'renameElement'; readonly id: ElementId; readonly name: string }
  /**
   * Gives element `id` the id `to`, which keeps its parent (only the part after the last dot
   * changes). Its descendants and every reference follow; `relationships` and `groups` change
   * the ids derived from it at the same time (old id to new), and `name`, when given, is its name
   * afterwards. Build it with `Session.renameElement`, which works these out.
   */
  | {
      readonly type: 'changeElementId';
      readonly id: ElementId;
      readonly to: ElementId;
      readonly relationships?: readonly {
        readonly from: RelationshipId;
        readonly to: RelationshipId;
      }[];
      readonly groups?: readonly { readonly from: GroupId; readonly to: GroupId }[];
      readonly name?: string;
    }
  /**
   * Moves element `id` into `parent` (none: to the top level), keeping the last part of its id
   * (`shop.web` into `edge` is `edge.web`). Its descendants and every reference follow, as for
   * `changeElementId`; it goes in front of `before` when given, else after `after` and what is
   * in it, else after the elements of `afterGroup` (a group it was in, by its id before the
   * move), else last in its new place, and sits in `group` afterwards (none: in no group). The
   * lines declared inside it (`lines`, by their ids before the move) move in the relationships'
   * order too: after `afterLine`, else first. Build it with `Session.reparent`,
   * `Session.regroup` or `Session.reorder`.
   */
  | {
      readonly type: 'moveElement';
      readonly id: ElementId;
      readonly parent?: ElementId;
      readonly before?: ElementId;
      readonly after?: ElementId;
      readonly group?: GroupId;
      readonly relationships?: readonly {
        readonly from: RelationshipId;
        readonly to: RelationshipId;
      }[];
      readonly groups?: readonly { readonly from: GroupId; readonly to: GroupId }[];
      readonly lines?: readonly RelationshipId[];
      readonly afterLine?: RelationshipId;
      readonly afterGroup?: GroupId;
    }
  /**
   * Sets an element's kind, name, classifiers, shape, tags, description, style and properties
   * to `element`'s (an inspector's edit). Its id, parent and group must stay as they are.
   */
  | { readonly type: 'updateElement'; readonly element: Element }
  | { readonly type: 'addRelationship'; readonly relationship: Relationship }
  | { readonly type: 'removeRelationship'; readonly id: RelationshipId }
  /**
   * Moves a relationship's ends to `source` and `target`. `renames` changes relationship ids at
   * the same time (old id to new, all at once), and every `route` naming them follows: the text
   * derives unnamed ids from endpoints (`a->b`), so they change when an end moves.
   */
  | {
      readonly type: 'reconnectRelationship';
      readonly id: RelationshipId;
      readonly source: Endpoint;
      readonly target: Endpoint;
      readonly renames?: Readonly<Record<RelationshipId, RelationshipId>>;
    }
  | {
      readonly type: 'setRelationshipLabel';
      readonly id: RelationshipId;
      readonly label: string | undefined;
    }
  /**
   * Sets a relationship's label, classifiers, arrow (line and direction), tags, style and
   * properties to `relationship`'s (an inspector's edit). Its id and ends must stay as they are.
   */
  | { readonly type: 'updateRelationship'; readonly relationship: Relationship }
  /** Gives relationships new ids, all at once, and moves the views' routes along with them. */
  | {
      readonly type: 'renameRelationships';
      readonly renames: readonly { readonly from: RelationshipId; readonly to: RelationshipId }[];
    }
  | { readonly type: 'addGroup'; readonly group: Group }
  | { readonly type: 'removeGroup'; readonly id: GroupId }
  /**
   * Puts `elements`, and the groups `nested`, in a new group. They are all in one group before, or
   * in none, which is the new group's `parent`. `relationships` and `groups` change the ids the
   * text derives from the order (`Backend#2`) at the same time, old id to new; `order` is the
   * model's order afterwards. Build it with `Session.group`, which works these out.
   */
  | {
      readonly type: 'groupElements';
      readonly group: Group;
      readonly elements: readonly ElementId[];
      readonly nested?: readonly GroupId[];
      readonly relationships?: readonly {
        readonly from: RelationshipId;
        readonly to: RelationshipId;
      }[];
      readonly groups?: readonly { readonly from: GroupId; readonly to: GroupId }[];
      readonly order?: ModelOrder;
    }
  /**
   * Dissolves groups: what is in one goes to the group round it that stays, or to none. The renames
   * are as for `groupElements`. Build it with `Session.ungroup`. A move
   * that leaves groups empty sets `emptied`: the text then keeps a blank line after a comment that
   * ends what they leave.
   */
  | {
      readonly type: 'ungroup';
      readonly ids: readonly GroupId[];
      readonly emptied?: boolean;
      readonly relationships?: readonly {
        readonly from: RelationshipId;
        readonly to: RelationshipId;
      }[];
      readonly groups?: readonly { readonly from: GroupId; readonly to: GroupId }[];
    }
  /** Changes a group's name, and the ids that say it. Build it with `Session.renameGroup`. */
  | {
      readonly type: 'renameGroup';
      readonly id: GroupId;
      readonly name: string;
      readonly groups?: readonly { readonly from: GroupId; readonly to: GroupId }[];
    }
  | { readonly type: 'addView'; readonly view: View }
  | { readonly type: 'removeView'; readonly id: ViewId }
  /** Gives a view a new id; it keeps its place among the views and everything it holds. */
  | { readonly type: 'renameView'; readonly id: ViewId; readonly to: ViewId }
  /**
   * Moves a view past another in the order of the views: right after `past` when `id` comes first
   * of the two, else right in front of it.
   */
  | { readonly type: 'moveView'; readonly id: ViewId; readonly past: ViewId }
  /** Replaces everything a view says. */
  | { readonly type: 'replaceView'; readonly view: View }
  | { readonly type: 'addScenario'; readonly scenario: Scenario }
  /** Removes a scenario and the views that draw it. */
  | { readonly type: 'removeScenario'; readonly id: ScenarioId }
  /** Replaces a scenario's name and steps; its id stays. */
  | { readonly type: 'replaceScenario'; readonly scenario: Scenario }
  | { readonly type: 'setLayout'; readonly view: ViewId; readonly layout: LayoutOptions }
  /**
   * What a view shows: both of its selector lists, whole, as `View` holds them. An empty `include`
   * is written `include *`, and as no `include` in a scenario's view, which then shows its
   * participants.
   */
  | {
      readonly type: 'setSelectors';
      readonly view: ViewId;
      readonly include: readonly Selector[];
      readonly exclude: readonly Selector[];
    }
  /**
   * What a view is of: element `scope`, scenario `scenario`, or with neither the whole model. The
   * rest of the view stays, but for what it says by default: between a scenario's view and another,
   * the usual layout of the one becomes that of the other, and so does showing everything.
   */
  | {
      readonly type: 'setViewOf';
      readonly view: ViewId;
      readonly scope?: ElementId;
      readonly scenario?: ScenarioId;
    }
  /** Whether a scenario's view numbers its messages. */
  | { readonly type: 'setAutonumber'; readonly view: ViewId; readonly autonumber: boolean }
  | {
      readonly type: 'addHint';
      readonly view: ViewId;
      readonly hint: LayoutHint;
      /** Position in the view's hint list; appends when omitted. */
      readonly index?: number;
    }
  | { readonly type: 'removeHint'; readonly view: ViewId; readonly index: number }
  /** Rewrites one hint where it stands. */
  | {
      readonly type: 'replaceHint';
      readonly view: ViewId;
      readonly index: number;
      readonly hint: LayoutHint;
    }
  /** Adds a note, text, box or legend at `index` in the view's decorations; appends when omitted. */
  | {
      readonly type: 'addDecoration';
      readonly view: ViewId;
      readonly decoration: Decoration;
      readonly index?: number;
    }
  | { readonly type: 'removeDecoration'; readonly view: ViewId; readonly index: number }
  /** Rewrites one decoration where it stands; the arrows that end at it follow a new name. */
  | {
      readonly type: 'replaceDecoration';
      readonly view: ViewId;
      readonly index: number;
      readonly decoration: Decoration;
    }
  /** Adds an `import` of a library; the alias must be free. */
  | { readonly type: 'useLibrary'; readonly use: LibraryUse; readonly index?: number }
  /** Removes a library's `import`; refused while the text names something of the library. */
  | { readonly type: 'unuseLibrary'; readonly alias: string }
  /** Gives a library another alias, which must be free; the library's names follow. */
  | { readonly type: 'renameLibrary'; readonly alias: string; readonly to: string }
  /** Sets the versions of a library that will do (`^1.2`), `*` for any. */
  | { readonly type: 'setLibraryRange'; readonly alias: string; readonly range: string }
  /** Imports a file (`people.draw`), on its own and not in a batch. */
  | { readonly type: 'addImport'; readonly path: string }
  /** Removes a file's `import`, on its own; refused while the text needs what the file declares. */
  | { readonly type: 'removeImport'; readonly path: string }
  /** Adds a `style` block at `index` in `model.styles`; appends when omitted. */
  | { readonly type: 'addStyleRule'; readonly rule: StyleRule; readonly index?: number }
  | { readonly type: 'removeStyleRule'; readonly index: number }
  /** Replaces the `style` block at `index`: its selector and its keys. */
  | { readonly type: 'updateStyleRule'; readonly index: number; readonly rule: StyleRule }
  /**
   * `theme name` for the document, or for one view when `view` is set; without `theme` the
   * statement is removed.
   */
  | { readonly type: 'setTheme'; readonly view?: ViewId; readonly theme?: string }
  /** The model's title and description (`model "Shop" description "…"`); a missing one is cleared. */
  | { readonly type: 'describeModel'; readonly title?: string; readonly description?: string }
  /** `notation alias:name` in a view; without `notation` the statement is removed. */
  | { readonly type: 'setNotation'; readonly view: ViewId; readonly notation?: string }
  /** Declares a theme at `index` in `model.themes` (appends when omitted); the name must be free. */
  | { readonly type: 'addTheme'; readonly theme: ThemeDef; readonly index?: number }
  /** Removes a declared theme; what names it takes the theme it extends in its place. */
  | { readonly type: 'removeTheme'; readonly name: string }
  /** Gives a declared theme another name, which must be free; what names it follows. */
  | { readonly type: 'renameTheme'; readonly name: string; readonly to: string }
  /** Replaces a declared theme's `extends`, keys and rules; its name stays. */
  | { readonly type: 'updateTheme'; readonly theme: ThemeDef }
  /** Declares a kind at `index` in `model.kinds` (appends when omitted); the name must be free. */
  | { readonly type: 'addKind'; readonly kind: KindDef; readonly index?: number }
  /**
   * Removes a declared kind and the style rules for it; what has it, or is built on it, takes the
   * kind it is built on.
   */
  | { readonly type: 'removeKind'; readonly name: string }
  /** Gives a declared kind another name, which must be free; what names it follows. */
  | { readonly type: 'renameKind'; readonly name: string; readonly to: string }
  /** Replaces a declared kind's base, shape, look and compartments; its name stays. */
  | { readonly type: 'updateKind'; readonly kind: KindDef }
  | { readonly type: 'batch'; readonly operations: readonly Operation[] };

/** A point, in the drawing's own units. */
export interface Point {
  readonly x: number;
  readonly y: number;
}

/** A width and a height, in the drawing's own units. */
export interface Size {
  readonly width: number;
  readonly height: number;
}

/** A rectangle: its top left corner and its size. */
export interface Box extends Point, Size {}

/**
 * An alignment guide (dd::canvas::Guide), in diagram units: with `vertical`, the line x = `at`
 * from y = `from` to `to`; otherwise y = `at` from x = `from` to `to`. `marks` are where the boxes
 * it lines up meet it: both ends of an edge on it, or the middle of a box whose centre is on it.
 */
export interface Guide {
  readonly vertical: boolean;
  readonly at: number;
  readonly from: number;
  readonly to: number;
  readonly marks: readonly Point[];
}

/** How a dragged box lines up: the shift on each axis it snaps on, and the guides it then shares. */
export interface GuideSnap {
  readonly dx?: number;
  readonly dy?: number;
  readonly guides: readonly Guide[];
}

/** The path a line takes in a drawing. */
export interface EdgeRoute {
  /** Start point, bend points and end point, in absolute coordinates. */
  readonly points: readonly Point[];
  readonly label?: Box;
  /**
   * The first and the last segments are stubs the layout adds (a `perpendicular` line's), not
   * segments through bend points: editing the line's bends leaves them out.
   */
  readonly stubs?: boolean;
  /**
   * The points as the line was routed, when it was then drawn aside from lines on its track;
   * missing when `points` are as routed. Bend points are edited on these, so a drag writes the
   * bends the line was given, not where it is drawn.
   */
  readonly routed?: readonly Point[];
}

/**
 * Where the layout is told to put elements: the first or the last layer, one layer for all of
 * them, or (`release`) wherever it finds best.
 */
export type LayerCommand = 'first' | 'last' | 'same' | 'release';

/** A layer command as a menu offers it for the selected elements. */
export interface LayerChoice {
  readonly command: LayerCommand;
  /** For every element of the view with this tag, not only the selected ones. */
  readonly tag?: string;
  /** The view says so already; the command takes that back. */
  readonly on: boolean;
  /** Why it cannot be chosen; missing when it can. */
  readonly problem?: string;
}
