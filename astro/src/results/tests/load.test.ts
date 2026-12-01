import { test } from 'node:test';
import assert from 'node:assert/strict';
import { buildRows, isCandidate } from '../load.ts';
import { parseRouteStatistics } from '../csv.ts';
import { fixtureFiles, reportText } from './helpers.ts';

test('a TLOR run directory gives one row with its solution', () => {
    const { rows, notices } = buildRows(fixtureFiles('runs'));
    assert.equal(rows.length, 1);
    assert.equal(rows[0].name, 'baseline');
    assert.equal(rows[0].call?.method, 'threshold+nearest_neighbour');
    assert.deepEqual(rows[0].solution?.routes.get('2023-04-15'), []);
    assert.equal(rows[0].solution?.routeStats?.length, 1);
    assert.equal(rows[0].solution?.schedule?.length, 2);
    assert.deepEqual(notices, []);
});

test('experiment names the row', () => {
    const { rows } = buildRows([{ path: 'x/report.json', text: reportText({ user: { experiment: 'nn-085' } }) }]);
    assert.equal(rows[0].name, 'nn-085');
});

test('a directory without report is a row without call', () => {
    const { rows } = buildRows([{ path: 'first/routes_2023-04-14.json', text: '[[328, 1, 328]]' }]);
    assert.equal(rows.length, 1);
    assert.equal(rows[0].name, 'first');
    assert.equal(rows[0].call, null);
    assert.deepEqual(rows[0].solution?.routes.get('2023-04-14'), [[328, 1, 328]]);
});

test('a report with two calls with indicators gives two rows and attaches nothing', () => {
    const calls = [
        { step: 'rolling', indicators: { distance_m: 1 } },
        { step: 'rolling', indicators: { distance_m: 2 } },
    ];
    const { rows, notices } = buildRows([
        { path: 'sweep/report.json', text: reportText({ calls }) },
        { path: 'sweep/routes_2023-04-14.json', text: '[]' },
    ]);
    assert.deepEqual(rows.map((r) => r.name), ['sweep #0 rolling', 'sweep #1 rolling']);
    assert.ok(rows.every((r) => r.solution === null));
    assert.equal(notices.length, 1);
    assert.match(notices[0], /^sweep: solution files not attached/);
});

test('the only call with indicators gets the solution', () => {
    const calls = [
        { step: 'schedule', indicators: null },
        { step: 'route', indicators: { distance_m: 1 } },
    ];
    const { rows, notices } = buildRows([
        { path: 's/report.json', text: reportText({ calls }) },
        { path: 's/routes_2023-04-14.json', text: '[]' },
    ]);
    assert.equal(rows[0].solution, null);
    assert.notEqual(rows[1].solution, null);
    assert.deepEqual(notices, []);
});

test('two reports in one directory attach nothing', () => {
    const { rows, notices } = buildRows([
        { path: 'a/report.json', text: reportText({}) },
        { path: 'a/other.json', text: reportText({}) },
        { path: 'a/routes_2023-04-14.json', text: '[]' },
    ]);
    assert.equal(rows.length, 2);
    assert.ok(rows.every((r) => r.solution === null));
    assert.equal(notices.length, 1);
});

test('schema version 2 is refused, the rest loads', () => {
    const { rows, notices } = buildRows([
        ...fixtureFiles('runs'),
        { path: 'old/report.json', text: reportText({ schema_version: 2 }) },
    ]);
    assert.equal(rows.length, 1);
    assert.equal(notices[0], 'old/report.json: schema version 2 is not supported (expected 1)');
});

test('invalid JSON gives a notice, other JSON is ignored', () => {
    const { rows, notices } = buildRows([
        { path: 'bad/report.json', text: '{' },
        { path: 'x/config.json', text: '{"a":1}' },
    ]);
    assert.equal(rows.length, 0);
    assert.deepEqual(notices, ['bad/report.json: not valid JSON']);
});

test('duplicate names get a suffix', () => {
    const { rows } = buildRows([
        { path: 'a/baseline/report.json', text: reportText({}) },
        { path: 'b/baseline/report.json', text: reportText({}) },
    ]);
    assert.deepEqual(rows.map((r) => r.name), ['baseline', 'baseline (2)']);
});

test('a lone report file is named after the file', () => {
    assert.equal(buildRows([{ path: 'report.json', text: reportText({}) }]).rows[0].name, 'report');
});

test('CSV with CRLF and BOM loads like LF', () => {
    const lf = 'date;route;truck;distance;duration;load_kg;points\n2023-04-14;0;0;11861.4;1301.9;198.79;2\n';
    const crlf = '\uFEFF' + lf.replaceAll('\n', '\r\n');
    assert.deepEqual(parseRouteStatistics(crlf, 'a.csv'), parseRouteStatistics(lf, 'a.csv'));
});

test('a missing column is a notice and the row still loads', () => {
    const { rows, notices } = buildRows([
        { path: 'r/report.json', text: reportText({}) },
        { path: 'r/route_statistics.csv', text: 'date;route;truck;distance;duration;points\n' },
    ]);
    assert.equal(rows.length, 1);
    assert.deepEqual(notices, ['r/route_statistics.csv: missing column load_kg']);
});

test('a failed call is a row with its status and no indicators', () => {
    const { rows } = buildRows([
        { path: 'f/report.json', text: reportText({ calls: [{ step: 'rolling', status: 'invalid_param', indicators: null }] }) },
    ]);
    assert.equal(rows[0].call?.status, 'invalid_param');
    assert.equal(rows[0].call?.indicators, null);
});

test('candidates', () => {
    assert.equal(isCandidate('runs/node_modules/x.json'), false);
    assert.equal(isCandidate('a/.git/x.json'), false);
    assert.equal(isCandidate('a/notes.txt'), false);
    assert.equal(isCandidate('a/report.json'), true);
    assert.equal(isCandidate('a/route_statistics.csv'), true);
});
