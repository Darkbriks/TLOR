import { test } from 'node:test';
import assert from 'node:assert/strict';
import { comparisonTable, sortRows, varyingContext, varyingParams } from '../compare.ts';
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
