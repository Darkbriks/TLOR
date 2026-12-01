import { createStore } from './state.ts';
import { renderCompare } from './views/compare.ts';
import { h } from './views/dom.ts';
import { renderGeneration } from './views/generation.ts';
import { mountLoad } from './views/load.ts';
import { renderSolution } from './views/solution.ts';

const root = document.getElementById('results-viewer');
if (root) {
    const store = createStore();
    const section = (id: string) => h('section', { class: 'rv-section', id: `rv-${id}` });
    const load = section('load');
    const compare = section('compare');
    const generation = section('generation');
    const solution = section('solution');
    root.replaceChildren(load, compare, generation, solution);
    mountLoad(load, store);
    const render = () => {
        renderCompare(compare, store);
        renderGeneration(generation, store);
        renderSolution(solution, store);
    };
    store.subscribe(render);
    new MutationObserver(() => store.update(() => {})).observe(document.documentElement, {
        attributes: true,
        attributeFilter: ['data-theme'],
    });
    render();
}
