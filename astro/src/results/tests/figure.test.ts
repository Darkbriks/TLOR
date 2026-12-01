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

import { contrast, fillStops, idlePointColour, luminance } from '../figures/common.ts';

test('collected points stay distinct from idle points and readable in both themes', () => {
    for (const stop of fillStops(false)) {
        assert.ok(luminance(stop) < luminance(idlePointColour(false)), `${stop} darker than idle points`);
        assert.ok(contrast(stop, '#ffffff') >= 3, `${stop} readable on white`);
    }
    for (const stop of fillStops(true)) {
        assert.ok(luminance(stop) > luminance(idlePointColour(true)), `${stop} lighter than idle points`);
        assert.ok(contrast(stop, '#1a1a19') >= 3, `${stop} readable on the dark surface`);
    }
});
