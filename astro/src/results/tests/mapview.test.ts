import { test } from 'node:test';
import assert from 'node:assert/strict';
import type { MapPoint } from '../mapdata.ts';
import { mapDates, routeSegments } from '../mapview.ts';
import { withRoutes } from './helpers.ts';

const p = (id: number): MapPoint => ({ id, lat: 44 + id / 1000, lon: 6, label: String(id), active: true, depot: id === 328 });
const points = new Map([328, 1, 2].map((i): [number, MapPoint] => [i, p(i)]));

test('unknown nodes are skipped and reported', () => {
    const r = routeSegments([[328, 1, 999, 2, 328]], points);
    assert.deepEqual(r.segments.map((s) => [s.from.id, s.to.id]), [[328, 1], [1, 2], [2, 328]]);
    assert.deepEqual(r.segments.map((s) => s.route), [0, 0, 0]);
    assert.deepEqual(r.missing, [999]);
});

test('no route gives no segment', () => {
    assert.deepEqual(routeSegments([], points), { segments: [], missing: [] });
});

test('map dates are the union of the rows route dates', () => {
    assert.deepEqual(mapDates([withRoutes(['2023-04-15', '2023-04-14']), withRoutes(['2023-04-14', '2023-04-16'])]), [
        '2023-04-14',
        '2023-04-15',
        '2023-04-16',
    ]);
});
