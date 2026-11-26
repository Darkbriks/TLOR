import { test } from 'node:test';
import assert from 'node:assert/strict';
import { buildRows } from '../load.ts';
import { flattenPhases, phaseTable, selfNs, topLevelComparison } from '../phases.ts';
import { fixtureFiles } from './helpers.ts';

const rows = buildRows(fixtureFiles('runs')).rows;
const call = rows[0].call!;

test('phases flatten depth first with shares and means', () => {
    const flat = flattenPhases(call.phases, call.wall_ns);
    assert.equal(flat.length, 9);
    assert.equal(flat[0].path, 'schedule');
    assert.equal(flat[2].path, 'schedule/call:schedule/threshold/due_days');
    assert.equal(flat[2].depth, 2);
    assert.equal(flat[0].share, 724227 / 3530521);
    assert.equal(flat[2].mean_ns, 664475 / 63);
});

test('self time excludes the children', () => {
    assert.equal(selfNs(call.phases[1]), 1587586 - 325035);
});

test('top-level phases are matched by name across rows', () => {
    const other = { ...rows[0], id: 'o', name: 'o', call: { ...call, phases: call.phases.filter((p) => p.name !== 'check') } };
    const cmp = topLevelComparison([rows[0], other]);
    assert.equal(cmp.filter((e) => e.phase === 'check').length, 1);
    assert.equal(cmp.filter((e) => e.phase === 'schedule').length, 2);
});

test('the phase table has one line per phase', () => {
    const table = phaseTable(call);
    assert.equal(table.rows.length, 9);
    assert.equal(table.rows[2][0].latex, '\\quad\\quad due\\_days');
});
