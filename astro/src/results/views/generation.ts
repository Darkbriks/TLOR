import { colourOf, isDarkTheme } from '../figures/common.ts';
import { phaseBars, phaseIcicle } from '../figures/phases.ts';
import { formatValue } from '../labels.ts';
import type { Row } from '../model.ts';
import { flattenPhases, phaseTable, type ScaleChoice } from '../phases.ts';
import { slug, tickedRows, type Store } from '../state.ts';
import type { Table } from '../table.ts';
import { h, on, selector } from './dom.ts';
import { figureBlock } from './figure.ts';
import { tableBlock } from './table.ts';

const collapsed = new Set<string>();

function swatch(colour: string): HTMLElement {
    const s = h('span', { class: 'rv-swatch' });
    s.style.background = colour;
    return s;
}

function contextCard(row: Row, colour: string): HTMLElement {
    const c = row.report!.context;
    const entries: [string, string | undefined][] = [
        ['Library', c.library_version],
        ['Commit', c.git_commit],
        ['Build', c.build_type],
        ['Compiler', c.compiler],
        ['OS', c.os],
        ['Started', c.started_at],
        ...Object.entries(c.user).map(([k, v]): [string, string] => [k, formatValue(v)]),
    ];
    const list = h('dl', { class: 'rv-context' });
    for (const [term, value] of entries) {
        if (value !== undefined && value !== '') list.append(h('dt', {}, term), h('dd', {}, value));
    }
    const debug = c.build_type !== undefined && c.build_type !== 'Release';
    return h(
        'div',
        { class: 'rv-card' },
        h('h4', {}, swatch(colour), ' ', row.name),
        debug ? h('p', { class: 'rv-warning' }, `${c.build_type} build: times are not representative.`) : null,
        list,
    );
}

function parameterTable(rows: Row[]): { table: Table; differs: Set<number> } {
    const keys = [...new Set(rows.flatMap((r) => Object.keys(r.call!.params)))].sort();
    const differs = new Set<number>();
    const body = keys.map((key, i) => {
        const values = rows.map((r) => r.call!.params[key]);
        if (values.some((v) => v !== values[0])) differs.add(i);
        return [{ text: key, raw: key }, ...values.map((v) => ({ text: formatValue(v), raw: v ?? null }))];
    });
    return {
        table: {
            columns: [
                { header: 'Parameter', csvHeader: 'parameter', align: 'l' },
                ...rows.map((r) => ({ header: r.name, csvHeader: r.name, align: 'r' as const })),
            ],
            rows: body,
        },
        differs,
    };
}

function phaseBlock(row: Row): HTMLElement {
    const call = row.call!;
    const flat = flattenPhases(call.phases, call.wall_ns);
    const key = (path: string) => `${row.id}|${path}`;
    const block = tableBlock({
        id: `phases-${slug(row.name)}`,
        title: `Phases: ${row.name}`,
        table: phaseTable(call),
        cellClass: (r, c) =>
            c === 7 && Object.entries(flat[r].node.counters).some(([n, v]) => n.startsWith('violations:') && v > 0)
                ? 'rv-violation'
                : null,
        decorate: (tr, r) => {
            const p = flat[r];
            const first = tr.cells[0];
            first.style.paddingLeft = `${0.5 + p.depth * 1.25}rem`;
            if (p.node.children.length > 0) {
                first.classList.add('rv-toggle');
                first.prepend(collapsed.has(key(p.path)) ? '▸ ' : '▾ ');
                on(first, 'click', () => {
                    if (collapsed.has(key(p.path))) collapsed.delete(key(p.path));
                    else collapsed.add(key(p.path));
                    block.replaceWith(phaseBlock(row));
                });
            }
            const hidden = [...collapsed].some((c) => {
                const [id, path] = c.split('|');
                return id === row.id && p.path.startsWith(`${path}/`);
            });
            if (hidden) tr.hidden = true;
        },
    });
    return block;
}

export function renderGeneration(root: HTMLElement, store: Store): void {
    const s = store.get();
    root.replaceChildren();
    const rows = tickedRows(s).filter((r) => r.call !== null && r.report !== null);
    if (rows.length === 0) return;
    const dark = isDarkTheme();
    const { table, differs } = parameterTable(rows);
    const scale = () =>
        selector(
            'Scale',
            [
                ['auto', 'Auto'],
                ['linear', 'Linear'],
                ['log', 'Logarithmic'],
            ],
            s.phaseScale,
            (v) => {
                store.mutate((st) => (st.phaseScale = v as ScaleChoice));
                renderGeneration(root, store);
            },
        );
    root.append(
        h('h2', {}, 'Generation'),
        h('div', { class: 'rv-cards' }, ...rows.map((r) => contextCard(r, colourOf(s.slots, r.id, dark)))),
        tableBlock({
            id: 'parameters',
            title: 'Parameters',
            table,
            cellClass: (r, c) => (c > 0 && differs.has(r) ? 'rv-differs' : null),
        }),
        rows.length >= 2
            ? figureBlock({
                  id: 'phases',
                  title: 'Time per phase',
                  figure: phaseBars(rows, s.slots, s.phaseScale),
                  names: rows.map((r) => r.name),
                  controls: [scale()],
              })
            : '',
        ...rows.flatMap((r) => [
            phaseBlock(r),
            figureBlock({
                id: 'phase-icicle',
                title: `Phase breakdown: ${r.name}`,
                figure: phaseIcicle(r.call!, s.phaseScale),
                names: [r.name],
                controls: [scale()],
            }),
        ]),
    );
}
