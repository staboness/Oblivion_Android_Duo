// Oblivion Duo · OBUI format 1
// Editor declarations only. Use a triple-slash reference from your theme source.
// No JavaScript package or global Obui object is created.

declare namespace Obui {
  interface Manifest {
    formatVersion: 1;
    id: string;
    name: string;
  }

  type Vitals = [
    health: number, maxHealth: number,
    magicka: number, maxMagicka: number,
    fatigue: number, maxFatigue: number,
    bearingDegrees: number
  ];

  interface Charge { current: number; max: number; }

  interface HudEffect {
    name: string;
    icon: string;
    /** Whole game seconds left for a timed benefit. */
    remaining: number;
    magnitude?: number;
  }

  type Hud = { ready: false } | {
    ready: true;
    values: Vitals;
    weapon: string;
    charge?: Charge;
    effects?: HudEffect[];
    questBearings?: number[];
    /** Since 0.4, one flag per bearing. True for a door, false for a local goal. */
    questThroughDoors?: boolean[];
    spell: string;
  };

  /** 0 = weapon, 1 = spell. Empty source clears the slot. */
  type IconSlot = 0 | 1;
  type IconSource = "" | `data:image/png;base64,${string}`;

  /** Character, Inventory, Magic, Map & Quests. */
  type Section = 0 | 1 | 2 | 3;
  type Page = 1 | 2 | 3 | 4 | 5;
  /** Keyboard/mouse, Xbox, Switch, PlayStation, touch. */
  type Layout = 0 | 1 | 2 | 3 | 4;

  interface Row {
    name: string;
    detail: string;
    icon: string;
    action?: true;
    equipped?: true;
    stolen?: true;
    statusIcon?: string;
    kind?: string;
    charge?: Charge;
    // These are formatted strings. "0" and a missing field are different.
    count?: string;
    condition?: string;
    armor?: string;
    damage?: string;
    weight?: string;
    value?: string;
    power?: string;
    duration?: string;
    magicka?: string;
    // Quest log, available since 0.2. The date is also retained in detail.
    questDate?: string;
    tracked?: true;
    // Map markers only.
    objective?: true;
    player?: true;
    x?: number;
    y?: number;
    crop?: [left: number, top: number];
    tint?: [red: number, green: number, blue: number];
    angle?: number;
  }

  type Language = 'en' | 'ru' | 'de' | 'fr' | 'es' | 'it' | 'pl';
  type GameplayAction = 'activate' | 'journal' | 'readyWeapon' | 'jump' | 'grab' | 'cast' |
    'block' | 'attack' | 'sneak' | 'camera' | 'wait' | 'pause' | 'hotkey1' | 'hotkey2' | 'hotkey3' | 'hotkey4';
  type ButtonSlot = 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15;

  interface OpenJournal {
    section: Section;
    /** Since 0.4, true when gameplay continues under the journal. */
    live?: boolean;
    /** Read-only player inventory alongside a native loot window. */
    loot?: boolean;
    weight?: string;
    page: Page;
    layout: Layout;
    padLayout?: 1 | 2 | 3;
    bindings?: Record<GameplayAction, ButtonSlot>;
    generation: number;
    selected: number;
    inspected?: number; // Detail panel, -1 when closed.
    focus: number;
    rows: Row[];
    truncated?: boolean; // Native list safety limit reached; narrow the category.
    detail: string;
    map: string;
    mapRevision: number;
    mapAspect?: number;
    location: string;
    modal: number;
    travel?: boolean;
    prompt: string;
    answers: string[];
    amount?: number;
  }

  /** Android sends {} on close. Test state.section !== undefined. */
  type Journal = { section?: never } | OpenJournal;

  /** Send JSON.stringify(command) to the transferred MessagePort. */
  type Command =
    | [op: 1, section: Section, generation: number, touch: boolean]
    | [op: 2, page: Page, generation: number, touch: boolean]
    | [op: 3, rowIndex: number, generation: number, touch: boolean]
    | [op: 5 | 10, unused: 0, generation: number, touch: boolean];
}

interface Window {
  updateHud: (state: Obui.Hud) => void;
  updateDuoMapPlayer?: (delta: { movePlayer: number; x: number; y: number; angle: number }) => void;
  updateIcon: (slot: Obui.IconSlot, source: Obui.IconSource) => void;
  setDuoLanguage?: (language: Obui.Language) => void;
  renderDuoJournal?: (state: Obui.Journal) => void;
  /** Shared theme helper called by hud.js, never by Android directly. */
  updateJournalResources?: (values: Obui.Vitals) => void;
}
