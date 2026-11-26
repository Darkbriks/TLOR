import { indicatorsTable } from '../compare.ts';
import { DAILY_QUANTITIES, type DailyKey } from '../daily.ts';
import { dailyFigure, fillFigure, trucksFigure } from '../figures/daily.ts';
import { indicatorsFigure } from '../figures/indicators.ts';
import { INDICATOR_NAMES, indicatorHeader, indicatorInfo } from '../labels.ts';
import { tickedRows, type Store } from '../state.ts';
import type { Table } from '../table.ts';
import { h, on, selector } from './dom.ts';
import { figureBlock } from './figure.ts';
import { mapBlock } from './map.ts';
import { tableBlock } from './table.ts';

function bestInRows(table: Table): Set<string> {
    const best = new Set<string>();
    table.rows.forEach((cells, r) => {
        if (!indicatorInfo(String(cells[0].raw))?.lowerIsBetter) return;
        const values = cells.slice(1).map((c) => c.raw).filter((v): v is number => typeof v === 'number');
        if (values.length < 2) return;
        const min = Math.min(...values);
        cells.forEach((c, i) => {
            if (i > 0 && c.raw === min) best.add(`${r}:${i}`);
        });
    });
    return best;
}

function indicatorPicker(store: Store): HTMLElement {
    const shown = new Set(store.get().indicators);
    const boxes = INDICATOR_NAMES.map((name) => {
        const box = h('input', { type: 'checkbox' });
        box.checked = shown.has(name);
        on(box, 'change', () =>
            store.update((s) => {
                s.indicators = INDICATOR_NAMES.filter((n) => (n === name ? box.checked : s.indicators.includes(n)));
            }),
        );
        return h('label', { class: 'rv-check' }, box, ` ${indicatorHeader(name)}`);
    });
    return h('details', { class: 'rv-picker' }, h('summary', {}, `Indicators shown (${shown.size} of ${INDICATOR_NAMES.length})`), ...boxes);
}

export function renderSolution(root: HTMLElement, store: Store): void {
    const s = store.get();
    root.replaceChildren();
    const rows = tickedRows(s);
    if (rows.length === 0) return;
    const withCall = rows.filter((r) => r.call !== null);
    const parts: Node[] = [h('h2', {}, 'Solution')];
    if (withCall.length > 0) {
        const table = indicatorsTable(withCall);
        const best = bestInRows(table);
        parts.push(
            tableBlock({ id: 'indicators', title: 'Indicators', table, cellClass: (r, c) => (best.has(`${r}:${c}`) ? 'rv-best' : null) }),
            figureBlock({
                id: 'indicators',
                title: 'Indicators side by side',
                figure: indicatorsFigure(withCall, s.slots, s.indicators),
                names: withCall.map((r) => r.name),
                controls: [indicatorPicker(store)],
            }),
        );
    }
    const withSolution = rows.filter((r) => r.solution !== null);
    if (withSolution.length < rows.length) {
        parts.push(h('p', { class: 'rv-hint' }, 'Rows without attached solution files are left out of the figures below.'));
    }
    if (withSolution.length > 0) {
        const names = withSolution.map((r) => r.name);
        const quantity = DAILY_QUANTITIES.some((q) => q.key === s.daily) ? (s.daily as DailyKey) : 'distance_m';
        const heatmap = withSolution.find((r) => r.id === s.heatmapRow) ?? withSolution[0];
        parts.push(
            figureBlock({
                id: `daily-${quantity}`,
                title: 'Day by day',
                figure: dailyFigure(withSolution, s.slots, quantity),
                names,
                controls: [
                    selector(
                        'Quantity',
                        DAILY_QUANTITIES.map((q): [string, string] => [q.key, q.unit ? `${q.label} (${q.unit})` : q.label]),
                        quantity,
                        (v) => store.update((st) => (st.daily = v)),
                    ),
                ],
            }),
            figureBlock({ id: 'fill-rate', title: 'Fill rate at collection', figure: fillFigure(withSolution, s.slots), names }),
            figureBlock({
                id: 'trucks',
                title: 'Work per truck and day',
                figure: trucksFigure(heatmap),
                names: [heatmap.name],
                controls: [
                    selector(
                        'Run',
                        withSolution.map((r): [string, string] => [r.id, r.name]),
                        heatmap.id,
                        (v) => store.update((st) => (st.heatmapRow = v)),
                    ),
                ],
            }),
        );
    }
    const map = mapBlock(store);
    if (map) parts.push(map);
    root.append(...parts);
}
