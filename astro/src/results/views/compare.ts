import { comparisonKeys, comparisonTable, sortRows, varyingContext, varyingParams } from '../compare.ts';
import { colourOf, isDarkTheme } from '../figures/common.ts';
import { formatValue, indicatorInfo } from '../labels.ts';
import { tick, untick } from '../selection.ts';
import type { Store } from '../state.ts';
import type { Table } from '../table.ts';
import { h, on } from './dom.ts';
import { tableBlock } from './table.ts';

function bestCells(table: Table): Set<string> {
    const best = new Set<string>();
    table.columns.forEach((column, c) => {
        if (!indicatorInfo(column.csvHeader)?.lowerIsBetter) return;
        const values = table.rows.map((r) => r[c].raw).filter((v): v is number => typeof v === 'number');
        if (values.length < 2) return;
        const min = Math.min(...values);
        table.rows.forEach((r, i) => {
            if (r[c].raw === min) best.add(`${i}:${c}`);
        });
    });
    return best;
}

export function renderCompare(root: HTMLElement, store: Store): void {
    const s = store.get();
    root.replaceChildren();
    const rows = s.loaded.rows;
    if (rows.length === 0) return;
    const constants: [string, string][] = [
        ...varyingParams(rows).constant.map(([k, v]): [string, string] => [k, formatValue(v)]),
        ...varyingContext(rows).constant.map(([k, v]): [string, string] => [`user.${k}`, formatValue(v)]),
    ];
    const sorted = s.sort ? sortRows(rows, s.sort.key, s.sort.ascending) : rows;
    const keys = comparisonKeys(rows);
    const table = comparisonTable(sorted);
    const best = bestCells(table);
    const dark = isDarkTheme();
    const toggle = (id: string, checked: boolean) =>
        store.update((st) => {
            if (!checked) {
                st.slots = untick(st.slots, id);
                st.tickError = null;
                return;
            }
            const result = tick(st.slots, id);
            if (result instanceof Map) {
                st.slots = result;
                st.tickError = null;
            } else {
                st.tickError = result.error;
            }
        });
    const tickCell = (r: number) => {
        const row = sorted[r];
        const box = h('input', { type: 'checkbox', 'aria-label': `Tick ${row.name}` });
        box.checked = s.slots.has(row.id);
        on(box, 'change', () => toggle(row.id, box.checked));
        const swatch = h('span', { class: 'rv-swatch' });
        if (box.checked) swatch.style.background = colourOf(s.slots, row.id, dark);
        return h('label', { class: 'rv-tick' }, box, swatch);
    };
    const sortedColumn = s.sort ? keys.indexOf(s.sort.key) : -1;
    const sortBy = (column: number) =>
        store.update((st) => {
            const key = keys[column];
            st.sort = { key, ascending: st.sort?.key === key ? !st.sort.ascending : true };
        });
    const parts: (Node | null)[] = [
        h('h2', {}, 'Comparison'),
        constants.length > 0
            ? h('p', { class: 'rv-constants' }, 'Same in every row: ', ...constants.flatMap(([k, v], i) => [i > 0 ? ', ' : '', h('code', {}, `${k} = ${v}`)]))
            : null,
        h('p', { class: 'rv-hint' }, 'Tick up to 8 rows to see them in detail below. Click a header to sort.'),
        s.tickError ? h('p', { class: 'rv-error' }, s.tickError) : null,
        tableBlock({
            id: 'comparison',
            title: 'Runs',
            table,
            onSort: sortBy,
            sorted: sortedColumn >= 0 ? { column: sortedColumn, ascending: s.sort?.ascending ?? true } : null,
            leading: { header: '', cell: tickCell },
            cellClass: (r, c) => (best.has(`${r}:${c}`) ? 'rv-best' : null),
        }),
    ];
    root.append(...parts.filter((p): p is Node => p !== null));
}
