import { mapFigure } from '../figures/map.ts';
import type { MapPoint, Road } from '../mapdata.ts';
import { mapDates, routeSegments } from '../mapview.ts';
import type { Row } from '../model.ts';
import { tickedRows, type Store } from '../state.ts';
import { h, on, selector } from './dom.ts';
import { figureBlock } from './figure.ts';

interface MapData {
    points: MapPoint[];
    roads: Road[];
}

let data: MapData | null = null;
let loading: Promise<void> | null = null;
let failure: string | null = null;

function load(store: Store): void {
    if (loading) return;
    const get = async <T>(name: string): Promise<T> => {
        const response = await fetch(`${import.meta.env.BASE_URL}results/${name}`);
        if (!response.ok) throw new Error(`${name}: HTTP ${response.status}`);
        return (await response.json()) as T;
    };
    loading = Promise.all([get<MapPoint[]>('map-points.json'), get<Road[]>('map-roads.json')])
        .then(([points, roads]) => {
            data = { points, roads };
        })
        .catch((error: unknown) => {
            failure = `The map data could not be loaded: ${String(error)}`;
        })
        .finally(() => store.update(() => {}));
}

function shownRows(rows: Row[], shown: [string | null, string | null]): Row[] {
    if (rows.length <= 2) return rows;
    const picked = shown.map((id, i) => rows.find((r) => r.id === id) ?? rows[i]);
    return picked[0].id === picked[1].id ? [picked[0]] : picked;
}

export function mapBlock(store: Store, refresh: () => void): HTMLElement {
    const s = store.get();
    const rows = tickedRows(s).filter((r) => (r.solution?.routes.size ?? 0) > 0);
    if (rows.length === 0) return h('div');
    if (failure) return h('p', { class: 'rv-error' }, failure);
    if (!data) {
        load(store);
        return h('p', { class: 'rv-hint' }, 'Loading the map data…');
    }
    const shown = shownRows(rows, s.map.shown);
    const dates = mapDates(shown);
    const date = s.map.date !== null && dates.includes(s.map.date) ? s.map.date : dates[0];
    const index = dates.indexOf(date);
    const go = (i: number) => {
        store.mutate((st) => (st.map.date = dates[Math.max(0, Math.min(dates.length - 1, i))]));
        refresh();
    };
    const slider = h('input', { type: 'range', min: '0', max: String(dates.length - 1), value: String(index), 'aria-label': 'Day' });
    const label = h('span', { class: 'rv-date' }, date);
    on(slider, 'input', () => (label.textContent = dates[Number(slider.value)]));
    on(slider, 'change', () => go(Number(slider.value)));
    const controls: Node[] = [
        on(h('button', { type: 'button', class: 'rv-button rv-button--small' }, '◀'), 'click', () => go(index - 1)),
        slider,
        on(h('button', { type: 'button', class: 'rv-button rv-button--small' }, '▶'), 'click', () => go(index + 1)),
        label,
    ];
    if (rows.length > 2) {
        const options = rows.map((r): [string, string] => [r.id, r.name]);
        controls.push(
            selector('Left', options, shown[0].id, (v) => {
                store.mutate((st) => (st.map.shown = [v, st.map.shown[1] ?? shown[1]?.id ?? null]));
                refresh();
            }),
            selector('Right', options, (shown[1] ?? shown[0]).id, (v) => {
                store.mutate((st) => (st.map.shown = [st.map.shown[0] ?? shown[0].id, v]));
                refresh();
            }),
        );
    }
    const byId = new Map(data.points.map((p) => [p.id, p]));
    const notices = shown.flatMap((r) => {
        const { missing } = routeSegments(r.solution!.routes.get(date) ?? [], byId);
        return missing.length > 0 ? [h('p', { class: 'rv-error' }, `${r.name}: nodes ${missing.join(', ')} are not on the map`)] : [];
    });
    const input = {
        points: data.points,
        roads: data.roads,
        panels: shown.map((r) => ({
            name: r.name,
            routes: r.solution!.routes.get(date) ?? [],
            collected: (r.solution!.schedule ?? []).filter((e) => e.date === date),
            stats: (r.solution!.routeStats ?? []).filter((e) => e.date === date),
        })),
    };
    const block = figureBlock({
        id: `map-${date}`,
        title: `Routes on ${date}`,
        figure: mapFigure(input),
        names: shown.map((r) => r.name),
        controls,
    });
    if (notices.length > 0) block.append(...notices);
    return block;
}
