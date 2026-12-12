import { test } from 'node:test';
import assert from 'node:assert/strict';
import { INDICATOR_NAMES, formatIndicator, formatNs, indicatorHeader } from '../labels.ts';

test('indicators are formatted in display units', () => {
    assert.equal(INDICATOR_NAMES.length, 15);
    assert.equal(formatIndicator('distance_m', 5341260.254), '5341.3');
    assert.equal(formatIndicator('mean_fill_at_collection', 0.8668047), '86.7');
    assert.equal(formatIndicator('overtime_s', 0), '0.00');
    assert.equal(formatIndicator('routes', 72), '72');
});

test('missing and unknown indicators do not throw', () => {
    assert.equal(formatIndicator('distance_m', null), '');
    assert.equal(formatIndicator('distance_m', undefined), '');
    assert.equal(formatIndicator('future_thing', 1.5), '1.5');
    assert.equal(indicatorHeader('future_thing'), 'future_thing');
});

test('headers carry the unit', () => {
    assert.equal(indicatorHeader('overflow_kg_days'), 'Overflow (kg·days)');
    assert.equal(indicatorHeader('final_kg'), 'Left at the end (t)');
    assert.equal(indicatorHeader('routes'), 'Routes');
});

test('durations in ms or s', () => {
    assert.equal(formatNs(3530521), '3.53 ms');
    assert.equal(formatNs(2.5e9), '2.50 s');
});
