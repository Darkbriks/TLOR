import { test } from 'node:test';
import assert from 'node:assert/strict';
import { escapeLatex, toCsv, toLatex, type Table } from '../table.ts';

const t: Table = {
    columns: [
        { header: 'Run', csvHeader: 'run', align: 'l' },
        { header: 'Mean fill at collection (%)', csvHeader: 'mean_fill_at_collection', align: 'r' },
    ],
    rows: [
        [{ text: 't_0.80', raw: 't_0.80' }, { text: '86.7', raw: 0.8668 }],
        [{ text: 'a,b "c"', raw: 'a,b "c"' }, { text: '', raw: null }],
    ],
};

test('latex special characters are escaped', () => {
    assert.equal(
        escapeLatex('\\&%$#_{}~^'),
        '\\textbackslash{}\\&\\%\\$\\#\\_\\{\\}\\textasciitilde{}\\textasciicircum{}',
    );
    assert.equal(escapeLatex('kg·days'), 'kg$\\cdot$days');
});

test('a table becomes a booktabs tabular', () => {
    assert.equal(
        toLatex(t),
        [
            '% \\usepackage{booktabs}',
            '\\begin{tabular}{lr}',
            '\\toprule',
            'Run & Mean fill at collection (\\%) \\\\',
            '\\midrule',
            't\\_0.80 & 86.7 \\\\',
            'a,b "c" &  \\\\',
            '\\bottomrule',
            '\\end{tabular}',
            '',
        ].join('\n'),
    );
});

test('a cell can carry its own latex', () => {
    const own: Table = { columns: [{ header: 'P', csvHeader: 'p', align: 'l' }], rows: [[{ text: 'x', raw: 'x', latex: '\\quad x' }]] };
    assert.match(toLatex(own), /^\\quad x \\\\$/m);
});

test('a table becomes csv with raw values', () => {
    assert.equal(toCsv(t), 'run,mean_fill_at_collection\nt_0.80,0.8668\n"a,b ""c""",\n');
});
