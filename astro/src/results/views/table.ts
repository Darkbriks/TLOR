import { downloadBlob } from '../browser/files.ts';
import { toCsv, toLatex, type Table } from '../table.ts';
import { h, on } from './dom.ts';

export interface TableOptions {
    id: string;
    title: string;
    table: Table;
    onSort?: (columnIndex: number) => void;
    sorted?: { column: number; ascending: boolean } | null;
    leading?: { header: string; cell: (rowIndex: number) => Node };
    cellClass?: (rowIndex: number, columnIndex: number) => string | null;
    decorate?: (tr: HTMLTableRowElement, rowIndex: number) => void;
}

function button(label: string, action: (b: HTMLButtonElement) => void): HTMLButtonElement {
    const b = h('button', { type: 'button', class: 'rv-button rv-button--small' }, label);
    return on(b, 'click', () => action(b));
}

export function tableActions(id: string, table: Table): HTMLElement {
    const copy = button('Copy LaTeX', (b) => {
        void navigator.clipboard.writeText(toLatex(table)).then(() => {
            b.textContent = 'Copied';
            setTimeout(() => (b.textContent = 'Copy LaTeX'), 1500);
        });
    });
    const tex = button('Download .tex', () => downloadBlob(new Blob([toLatex(table)], { type: 'text/x-tex' }), `${id}.tex`));
    const csv = button('Download CSV', () => downloadBlob(new Blob([toCsv(table)], { type: 'text/csv' }), `${id}.csv`));
    return h('div', { class: 'rv-actions' }, copy, tex, csv);
}

export function tableBlock(o: TableOptions): HTMLElement {
    const head = h('tr');
    if (o.leading) head.append(h('th', {}, o.leading.header));
    o.table.columns.forEach((column, i) => {
        const arrow = o.sorted?.column === i ? (o.sorted.ascending ? ' ▲' : ' ▼') : '';
        const th = h('th', { class: column.align === 'r' ? 'rv-num' : '' }, column.header + arrow);
        if (o.onSort) {
            th.classList.add('rv-sortable');
            on(th, 'click', () => o.onSort?.(i));
        }
        head.append(th);
    });
    const body = h('tbody');
    o.table.rows.forEach((cells, r) => {
        const tr = h('tr');
        if (o.leading) tr.append(h('td', {}, o.leading.cell(r)));
        cells.forEach((cell, c) => {
            const td = h('td', {}, cell.text);
            if (o.table.columns[c].align === 'r') td.classList.add('rv-num');
            const extra = o.cellClass?.(r, c);
            if (extra) td.classList.add(extra);
            tr.append(td);
        });
        o.decorate?.(tr, r);
        body.append(tr);
    });
    return h(
        'div',
        { class: 'rv-block', id: `rv-${o.id}` },
        h('div', { class: 'rv-block-header' }, h('h3', {}, o.title), tableActions(o.id, o.table)),
        h('div', { class: 'rv-scroll' }, h('table', { class: 'rv-table' }, h('thead', {}, head), body)),
    );
}
