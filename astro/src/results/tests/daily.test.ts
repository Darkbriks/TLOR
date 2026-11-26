import { test } from 'node:test';
import assert from 'node:assert/strict';
import { dailySeries, fillValues, lowFillThreshold, truckWork } from '../daily.ts';
import { buildRows } from '../load.ts';
import { fixtureFiles } from './helpers.ts';

const row = buildRows(fixtureFiles('runs')).rows[0];
const sol = row.solution!;
const call = row.call!;

test('days come from the route files, a day with no route is zero', () => {
    const days = dailySeries(sol);
    assert.deepEqual(days.map((d) => d.date), ['2023-04-14', '2023-04-15']);
    assert.deepEqual(days[0], {
        date: '2023-04-14',
        distance_m: 11861.463000000003,
        work_s: 1301.9,
        load_kg: 198.79,
        routes: 1,
        trucks: 1,
        collections: 2,
        mean_fill: (0.25079399999999996 + 0.273016) / 2,
    });
    assert.equal(days[1].distance_m, 0);
    assert.equal(days[1].routes, 0);
    assert.equal(days[1].collections, 0);
    assert.equal(days[1].mean_fill, null);
});

test('a missing file gives null quantities', () => {
    assert.ok(dailySeries({ ...sol, routeStats: null }).every((d) => d.distance_m === null));
});

test('a row only has points on its own dates', () => {
    const late = dailySeries({ routes: new Map([['2023-05-01', []]]), routeStats: [], schedule: [] });
    assert.deepEqual(late.map((d) => d.date), ['2023-05-01']);
});

test('work per truck and day', () => {
    const stats = [
        { date: 'd', route: 0, truck: 0, distance: 1, duration: 10, load_kg: 1, points: 1 },
        { date: 'd', route: 1, truck: 0, distance: 1, duration: 5, load_kg: 1, points: 1 },
    ];
    assert.deepEqual(truckWork({ routes: new Map(), schedule: null, routeStats: stats }), [{ date: 'd', truck: 0, work_s: 15 }]);
});

test('fill values and the low-fill threshold', () => {
    assert.deepEqual(fillValues(sol), [0.25079399999999996, 0.273016]);
    assert.equal(lowFillThreshold(null), 0.5);
    assert.equal(lowFillThreshold({ ...call, params: { 'evaluation.low_fill_threshold': 0.3 } }), 0.3);
});
