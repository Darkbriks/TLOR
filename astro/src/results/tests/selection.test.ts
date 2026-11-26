import { test } from 'node:test';
import assert from 'node:assert/strict';
import { prune, tick, untick } from '../selection.ts';

test('ticked rows keep their slot and at most 8 are ticked', () => {
    let slots = new Map<string, number>();
    for (const id of ['a', 'b', 'c', 'd', 'e', 'f', 'g', 'h']) slots = tick(slots, id) as Map<string, number>;
    assert.deepEqual(tick(slots, 'i'), { error: 'At most 8 rows can be ticked' });
    slots = untick(slots, 'c');
    slots = tick(slots, 'i') as Map<string, number>;
    assert.equal(slots.get('i'), 2);
    assert.equal(slots.get('d'), 3);
    assert.deepEqual([...prune(slots, new Set(['a', 'i'])).keys()].sort(), ['a', 'i']);
});
