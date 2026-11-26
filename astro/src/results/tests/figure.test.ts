import { test } from 'node:test';
import assert from 'node:assert/strict';
import { cmToPt, fileName } from '../export/figure.ts';

test('centimetres to points', () => {
    assert.ok(Math.abs(cmToPt(16) - 453.5433) < 1e-3);
});

test('export file names', () => {
    assert.equal(fileName('indicators', ['baseline', 'greedy'], 'pdf'), 'indicators_baseline-vs-greedy.pdf');
    assert.equal(fileName('daily', ['T 0.80', 'a_b'], 'svg'), 'daily_t-0.80-vs-a-b.svg');
    assert.equal(fileName('map', ['a', 'b', 'c', 'd', 'e'], 'png'), 'map_a-vs-b-vs-c-and-2-more.png');
    assert.equal(fileName('phases', [], 'pdf'), 'phases.pdf');
});
