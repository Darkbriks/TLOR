import type { Value } from './model.ts';

export interface Column {
    header: string;
    csvHeader: string;
    align: 'l' | 'r';
}

export interface Cell {
    text: string;
    raw: Value;
    latex?: string;
}

export interface Table {
    columns: Column[];
    rows: Cell[][];
}

const LATEX: Readonly<Record<string, string>> = {
    '\\': '\\textbackslash{}',
    '&': '\\&',
    '%': '\\%',
    $: '\\$',
    '#': '\\#',
    _: '\\_',
    '{': '\\{',
    '}': '\\}',
    '~': '\\textasciitilde{}',
    '^': '\\textasciicircum{}',
    '·': '$\\cdot$',
};

export function escapeLatex(s: string): string {
    return s.replace(/[\\&%$#_{}~^·]/g, (c) => LATEX[c]);
}

export function toLatex(t: Table): string {
    const line = (cells: string[]) => `${cells.join(' & ')} \\\\`;
    return [
        '% \\usepackage{booktabs}',
        `\\begin{tabular}{${t.columns.map((c) => c.align).join('')}}`,
        '\\toprule',
        line(t.columns.map((c) => escapeLatex(c.header))),
        '\\midrule',
        ...t.rows.map((r) => line(r.map((c) => c.latex ?? escapeLatex(c.text)))),
        '\\bottomrule',
        '\\end{tabular}',
        '',
    ].join('\n');
}

function csvField(v: Value): string {
    const s = v === null ? '' : String(v);
    return /[",\n\r]/.test(s) ? `"${s.replaceAll('"', '""')}"` : s;
}

export function toCsv(t: Table): string {
    const lines = [t.columns.map((c) => csvField(c.csvHeader)), ...t.rows.map((r) => r.map((c) => csvField(c.raw)))];
    return lines.map((l) => `${l.join(',')}\n`).join('');
}
