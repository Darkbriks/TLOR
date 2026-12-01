import { test } from 'node:test';
import assert from 'node:assert/strict';
import { addFiles, createStore } from '../state.ts';
import { reportText } from './helpers.ts';

test('two loose files with the same name from two loads are both kept', () => {
    const store = createStore();
    addFiles(store, [{ path: 'report.json', text: reportText({ user: { experiment: 'a' } }) }]);
    addFiles(store, [{ path: 'report.json', text: reportText({ user: { experiment: 'b' } }) }]);
    const rows = store.get().loaded.rows;
    assert.deepEqual(rows.map((r) => r.name).sort(), ['a', 'b']);
    assert.notEqual(rows[0].id, rows[1].id);
});

test('dropping the same directory again replaces its files', () => {
    const store = createStore();
    addFiles(store, [{ path: 'runs/a/report.json', text: reportText({}) }]);
    addFiles(store, [{ path: 'runs/a/report.json', text: reportText({}) }]);
    assert.equal(store.get().loaded.rows.length, 1);
});

test('a silent change does not re-render the page', () => {
    const store = createStore();
    let renders = 0;
    store.subscribe(() => (renders += 1));
    store.mutate((s) => (s.daily = 'work_s'));
    assert.equal(store.get().daily, 'work_s');
    assert.equal(renders, 0);
});
