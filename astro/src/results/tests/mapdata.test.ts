import { test } from 'node:test';
import assert from 'node:assert/strict';
import { mapPoints, simplifyRoads } from '../mapdata.ts';

test('points from active_points.csv', () => {
    const csv =
        'point_id;label;latitude;longitude;active;is_depot\n0;mairie;44.556359;6.43679;True;False\n117;x;44.5;6.4;False;False\n328;depot;44.55;6.49;False;True\n';
    assert.deepEqual(mapPoints(csv)[0], { id: 0, lat: 44.556359, lon: 6.43679, label: 'mairie', active: true, depot: false });
    assert.equal(mapPoints(csv)[1].active, false);
    assert.equal(mapPoints(csv)[2].depot, true);
});

const line = (coords: number[][], highway: unknown) => ({
    type: 'Feature',
    properties: { highway },
    geometry: { type: 'LineString', coordinates: coords },
});
const fc = (...features: object[]) => ({ type: 'FeatureCollection', features });

test('a straight line keeps its ends only', () => {
    const roads = simplifyRoads(fc(line([[6.4, 44.5], [6.4005, 44.5], [6.401, 44.5]], 'residential')), 5);
    assert.equal(roads[0].coords.length, 2);
    assert.equal(roads[0].major, false);
});

test('a bump above the tolerance is kept', () => {
    const roads = simplifyRoads(fc(line([[6.4, 44.5], [6.4005, 44.5001], [6.401, 44.5]], 'residential')), 5);
    assert.equal(roads[0].coords.length, 3);
});

test('coordinates are rounded and a list of classes can be major', () => {
    assert.deepEqual(simplifyRoads(fc(line([[6.123456789, 44.987654321], [6.2, 44.9]], ['residential', 'primary'])), 5)[0], {
        major: true,
        coords: [[6.12346, 44.98765], [6.2, 44.9]],
    });
});

test('features that are not lines are ignored', () => {
    const point = { type: 'Feature', properties: {}, geometry: { type: 'Point', coordinates: [6, 44] } };
    assert.equal(simplifyRoads(fc(point), 5).length, 0);
});
