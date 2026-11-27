import { test } from 'node:test';
import assert from 'node:assert/strict';
import { buildRows } from '../load.ts';
import { flattenPhases, phaseLayout, phaseTable, resolveScale, selfNs, siblingGroups, topLevelComparison } from '../phases.ts';
import type { Call, PhaseNode } from '../model.ts';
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

const phase = (name: string, total_ns: number, children: PhaseNode[] = []): PhaseNode => ({
    name,
    count: 1,
    total_ns,
    min_ns: total_ns,
    max_ns: total_ns,
    counters: {},
    children,
});
const dominated: Call = { ...call, wall_ns: 1000, phases: [phase('improve', 990), phase('route', 10)] };

test('a linear layout keeps widths proportional to time', () => {
    const cells = phaseLayout(call, 'linear');
    assert.deepEqual([cells[0].x0, cells[0].x1], [0, 1]);
    assert.equal(cells[1].name, 'schedule');
    assert.equal(cells[1].x1, 724227 / 3530521);
    const route = phaseLayout(dominated, 'linear').find((c) => c.name === 'route')!;
    assert.ok(Math.abs(route.x1 - route.x0 - 0.01) < 1e-12);
});

test('a log layout keeps a dominated phase readable', () => {
    const cells = phaseLayout(dominated, 'log');
    const improve = cells.find((c) => c.name === 'improve')!;
    const route = cells.find((c) => c.name === 'route')!;
    assert.ok(route.x1 - route.x0 >= 0.1);
    assert.ok(improve.x1 - improve.x0 > route.x1 - route.x0);
    assert.equal(improve.x1, route.x0);
    assert.ok(route.x1 <= 1 + 1e-12);
    assert.equal(route.total_ns, 10);
});

test('auto picks a log scale when one phase dwarfs another', () => {
    assert.equal(resolveScale('auto', [[990, 10]]), 'log');
    assert.equal(resolveScale('auto', [[3, 1]]), 'linear');
    assert.equal(resolveScale('auto', [[0, 5]]), 'linear');
    assert.equal(resolveScale('linear', [[990, 10]]), 'linear');
    assert.equal(resolveScale('log', [[3, 1]]), 'log');
    assert.deepEqual(siblingGroups(dominated), [[990, 10]]);
});
