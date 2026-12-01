import { test } from 'node:test';
import assert from 'node:assert/strict';
import {
    comparisonTable,
    indicatorNames,
    indicatorsTable,
    numericVaryingParams,
    scatterData,
    sortRows,
    varyingContext,
    varyingParams,
} from '../compare.ts';
import { rowWith } from './helpers.ts';

test('only parameters that differ are varying', () => {
    const rows = [rowWith({ a: 1, b: 2 }), rowWith({ a: 1, b: 3 }), { ...rowWith({}), call: null }];
    assert.deepEqual(varyingParams(rows), { varying: ['b'], constant: [['a', 1]] });
});

test('a parameter missing from a row is varying', () => {
    assert.deepEqual(varyingParams([rowWith({ a: 1 }), rowWith({})]).varying, ['a']);
});

test('context keys vary except the command line', () => {
    const rows = [rowWith({}, { command_line: 'x', n: 1 }), rowWith({}, { command_line: 'y', n: 2 })];
    assert.deepEqual(varyingContext(rows).varying, ['n']);
});

test('missing values sort last in both directions', () => {
    const rows = [rowWith({}, {}, { distance_m: null }), rowWith({}, {}, { distance_m: 2 }), rowWith({}, {}, { distance_m: 1 })];
    assert.deepEqual(sortRows(rows, 'distance_m', false).map((r) => r.call?.indicators?.distance_m), [2, 1, null]);
    assert.deepEqual(sortRows(rows, 'distance_m', true).map((r) => r.call?.indicators?.distance_m), [1, 2, null]);
    const noCall = { ...rowWith({}), call: null };
    assert.equal(sortRows([noCall, rows[1]], 'wall_ns', true)[1], noCall);
});

test('the comparison table shows varying parameters then the indicators', () => {
    const table = comparisonTable([rowWith({ 'schedule.threshold': 0.85 }), rowWith({ 'schedule.threshold': 0.8 })]);
    assert.deepEqual(table.columns.slice(0, 4).map((c) => c.header), ['Run', 'Method', 'schedule.threshold', 'Time (ms)']);
    assert.equal(table.columns.length, 4 + 14);
    assert.equal(table.columns[3].csvHeader, 'wall_ns');
});

test('scatter data keeps rows with both indicators and a numeric colour', () => {
    const a = rowWith({ 'schedule.threshold': 0.8, 'route.criterion': 'distance' }, {}, { distance_m: 1, routes: 2 });
    const b = rowWith({ 'schedule.threshold': 0.9, 'route.criterion': 'duration' }, {}, { distance_m: 3, routes: null });
    assert.deepEqual(numericVaryingParams([a, b]), ['schedule.threshold']);
    assert.deepEqual(
        scatterData([a, b], 'distance_m', 'routes', 'schedule.threshold').map((p) => [p.x, p.y, p.c]),
        [[1, 2, 0.8]],
    );
});

test('the indicators table has one line per indicator and one column per row', () => {
    const a = rowWith({}, {}, { distance_m: 1000 });
    const t = indicatorsTable([a, rowWith({})]);
    assert.equal(t.rows.length, 14);
    assert.equal(t.columns.length, 3);
    assert.equal(t.columns[0].csvHeader, 'indicator');
    assert.equal(t.rows[0][1].text, '1.0');
    assert.equal(t.rows[0][2].text, '');
});

test('indicators the viewer does not know are kept under their raw name', () => {
    const rows = [rowWith({}, {}, { distance_m: 1, future_indicator: 42 }), rowWith({}, {}, { distance_m: 2 })];
    assert.deepEqual(indicatorNames(rows).slice(14), ['future_indicator']);
    const table = comparisonTable(rows);
    assert.equal(table.columns.at(-1)?.header, 'future_indicator');
    assert.equal(table.rows[0].at(-1)?.text, '42');
    assert.equal(table.rows[1].at(-1)?.text, '');
    assert.equal(indicatorsTable(rows).rows.length, 15);
});
