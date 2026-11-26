import { indicatorsTable } from '../compare.ts';
import { indicatorsFigure } from '../figures/indicators.ts';
import { INDICATOR_NAMES, indicatorHeader, indicatorInfo } from '../labels.ts';
import { tickedRows, type Store } from '../state.ts';
import type { Table } from '../table.ts';
import { h, on } from './dom.ts';
import { figureBlock } from './figure.ts';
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
    root.append(...parts);
}
