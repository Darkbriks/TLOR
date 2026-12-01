import { buildRows } from './load.ts';
import type { InputFile, Loaded, Row } from './model.ts';
import type { ScaleChoice } from './phases.ts';
import { prune } from './selection.ts';

export interface ViewerState {
    files: Map<string, InputFile>;
    batches: number;
    loaded: Loaded;
    slots: Map<string, number>;
    tickError: string | null;
    sort: { key: string; ascending: boolean } | null;
    scatter: { x: string; y: string; colourBy: string | null };
    hiddenIndicators: string[];
    daily: string;
    phaseScale: ScaleChoice;
    heatmapRow: string | null;
    map: { date: string | null; shown: [string | null, string | null] };
}

export interface Store {
    get(): ViewerState;
    update(change: (s: ViewerState) => void): void;
    mutate(change: (s: ViewerState) => void): void;
    subscribe(listener: () => void): void;
}

export function createStore(): Store {
    const state: ViewerState = {
        files: new Map(),
        batches: 0,
        loaded: { rows: [], notices: [] },
        slots: new Map(),
        tickError: null,
        sort: null,
        scatter: { x: 'distance_m', y: 'overflow_kg_days', colourBy: null },
        hiddenIndicators: [],
        daily: 'distance_m',
        phaseScale: 'auto',
        heatmapRow: null,
        map: { date: null, shown: [null, null] },
    };
    const listeners: (() => void)[] = [];
    return {
        get: () => state,
        update(change) {
            change(state);
            for (const listener of listeners) listener();
        },
        mutate(change) {
            change(state);
        },
        subscribe(listener) {
            listeners.push(listener);
        },
    };
}

function rebuild(s: ViewerState): void {
    s.loaded = buildRows([...s.files.values()]);
    const ids = new Set(s.loaded.rows.map((r) => r.id));
    s.slots = prune(s.slots, ids);
    s.tickError = null;
    if (s.heatmapRow !== null && !ids.has(s.heatmapRow)) s.heatmapRow = null;
    s.map.shown = s.map.shown.map((id) => (id !== null && ids.has(id) ? id : null)) as [string | null, string | null];
}

export function addFiles(store: Store, files: InputFile[]): void {
    store.update((s) => {
        s.batches += 1;
        for (const file of files) {
            const loose = !file.path.includes('/');
            const kept = loose ? { ...file, batch: s.batches } : file;
            s.files.set(loose ? `${s.batches}:${file.path}` : file.path, kept);
        }
        rebuild(s);
    });
}

export function clearFiles(store: Store): void {
    store.update((s) => {
        s.files.clear();
        rebuild(s);
    });
}

export function tickedRows(s: ViewerState): Row[] {
    return s.loaded.rows
        .filter((r) => s.slots.has(r.id))
        .sort((a, b) => (s.slots.get(a.id) ?? 0) - (s.slots.get(b.id) ?? 0));
}

export function slug(text: string): string {
    return text
        .toLowerCase()
        .replace(/[^a-z0-9.]+/g, '-')
        .replace(/^-+|-+$/g, '');
}
