import { readDrop, readInput } from '../browser/files.ts';
import type { InputFile } from '../model.ts';
import { addFiles, clearFiles, type Store } from '../state.ts';
import { h, on } from './dom.ts';

export function mountLoad(root: HTMLElement, store: Store): void {
    const status = h('p', { class: 'rv-status' });
    const notices = h('ul', { class: 'rv-notices' });
    const load = async (reading: Promise<InputFile[]>) => {
        status.textContent = 'Reading files…';
        addFiles(store, await reading);
    };
    const picker = (attrs: Record<string, string>, label: string) => {
        const input = h('input', { type: 'file', hidden: '', ...attrs });
        on(input, 'change', () => {
            void load(readInput(input)).then(() => (input.value = ''));
        });
        return [input, on(h('button', { type: 'button', class: 'rv-button' }, label), 'click', () => input.click())];
    };
    const zone = h(
        'div',
        { class: 'rv-drop' },
        h('p', {}, 'Drop report.json files or run directories anywhere on this page, for example the whole ', h('code', {}, 'local/runs/'), ' directory.'),
        h(
            'div',
            { class: 'rv-actions' },
            ...picker({ multiple: '', accept: '.json,.csv' }, 'Pick files'),
            ...picker({ webkitdirectory: '' }, 'Pick a directory'),
            on(h('button', { type: 'button', class: 'rv-button' }, 'Clear'), 'click', () => clearFiles(store)),
        ),
    );
    window.addEventListener('dragover', (event) => {
        event.preventDefault();
        zone.classList.add('rv-drop--over');
    });
    window.addEventListener('dragleave', (event) => {
        if (event.relatedTarget === null) zone.classList.remove('rv-drop--over');
    });
    window.addEventListener('drop', (event) => {
        event.preventDefault();
        zone.classList.remove('rv-drop--over');
        void load(readDrop(event));
    });
    root.append(zone, status, notices);
    const update = () => {
        const s = store.get();
        const rows = s.loaded.rows.length;
        status.textContent =
            rows > 0
                ? `${rows} row${rows === 1 ? '' : 's'} from ${s.files.size} file${s.files.size === 1 ? '' : 's'}. Files stay in this tab: nothing is uploaded.`
                : 'Nothing loaded yet. Files stay in this tab: nothing is uploaded.';
        notices.replaceChildren(...s.loaded.notices.map((n) => h('li', {}, n)));
    };
    store.subscribe(update);
    update();
}
