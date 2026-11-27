import { exportFigure, fileName, type ExportFormat } from '../export/figure.ts';
import type { Figure } from '../figures/common.ts';
import { h, on } from './dom.ts';

let widthCm = 16;
let knownWidth = 0;

export interface FigureBlockOptions {
    id: string;
    title: string;
    figure: Figure;
    names: string[];
    controls?: Node[];
}

function exportControl(o: FigureBlockOptions): HTMLElement {
    const format = h('select', { 'aria-label': 'Export format' }, h('option', { value: 'pdf' }, 'PDF'), h('option', { value: 'svg' }, 'SVG'), h('option', { value: 'png' }, 'PNG'));
    const width = h('input', { type: 'number', min: '4', max: '40', step: '0.5', value: String(widthCm), 'aria-label': 'Width in centimetres' });
    on(width, 'change', () => {
        const value = Number(width.value);
        if (width.value !== '' && Number.isFinite(value) && value >= 4 && value <= 40) {
            widthCm = value;
            for (const input of document.querySelectorAll<HTMLInputElement>('.rv-width input')) input.value = String(value);
        } else {
            width.value = String(widthCm);
        }
    });
    const button = h('button', { type: 'button', class: 'rv-button rv-button--small' }, 'Export');
    on(button, 'click', () => {
        const ext = format.value as ExportFormat;
        button.disabled = true;
        void exportFigure(o.figure, ext, widthCm, fileName(o.id, o.names, ext))
            .catch((error: unknown) => {
                button.title = String(error);
                console.error(error);
            })
            .finally(() => (button.disabled = false));
    });
    return h('div', { class: 'rv-actions rv-export' }, format, h('label', { class: 'rv-width' }, width, ' cm'), button);
}

export function figureBlock(o: FigureBlockOptions): HTMLElement {
    const host = h('div', { class: 'rv-figure' });
    let lastWidth = 0;
    const draw = (width: number) => {
        if (width === 0 || width === lastWidth) return;
        lastWidth = width;
        host.replaceChildren(o.figure({ width, fontSize: 12, print: false }));
    };
    draw(knownWidth);
    new ResizeObserver(([entry]) => {
        const width = Math.floor(entry.contentRect.width);
        if (width === 0) return;
        knownWidth = width;
        requestAnimationFrame(() => draw(width));
    }).observe(host);
    return h(
        'div',
        { class: 'rv-block rv-figure-block', 'data-figure': o.id },
        h('div', { class: 'rv-block-header' }, h('h3', {}, o.title), exportControl(o)),
        o.controls && o.controls.length > 0 ? h('div', { class: 'rv-controls' }, ...o.controls) : null,
        host,
    );
}
