import { textWidth, type FigureOptions } from './common.ts';

const SVG = 'http://www.w3.org/2000/svg';

export interface LegendEntry {
    label: string;
    colour: string;
}

function element(tag: string, attrs: Record<string, string | number>): SVGElement {
    const e = document.createElementNS(SVG, tag);
    for (const [k, v] of Object.entries(attrs)) e.setAttribute(k, String(v));
    return e;
}

function layout(entries: LegendEntry[], o: FigureOptions, width: number): { x: number; row: number }[] {
    const positions: { x: number; row: number }[] = [];
    let x = 0;
    let row = 0;
    for (const entry of entries) {
        const w = o.fontSize * 1.4 + textWidth(entry.label, o) + o.fontSize;
        if (x > 0 && x + w > width) {
            x = 0;
            row += 1;
        }
        positions.push({ x, row });
        x += w;
    }
    return positions;
}

const lineHeight = (o: FigureOptions) => o.fontSize * 1.5;
const ink = (o: FigureOptions) => (o.print ? 'black' : 'currentColor');

export function legendHeight(entries: LegendEntry[], o: FigureOptions, width = o.width): number {
    if (entries.length === 0) return 0;
    const rows = Math.max(...layout(entries, o, width).map((p) => p.row)) + 1;
    return rows * lineHeight(o) + o.fontSize * 0.5;
}

export function appendLegend(svg: SVGSVGElement, entries: LegendEntry[], o: FigureOptions, width = o.width): void {
    const group = element('g', { 'font-size': o.fontSize, fill: ink(o) });
    layout(entries, o, width).forEach((p, i) => {
        const y = p.row * lineHeight(o);
        group.append(
            element('rect', { x: p.x, y: y + o.fontSize * 0.15, width: o.fontSize, height: o.fontSize, rx: 2, fill: entries[i].colour }),
        );
        const text = element('text', { x: p.x + o.fontSize * 1.4, y: y + o.fontSize, 'text-anchor': 'start' });
        text.textContent = entries[i].label;
        group.append(text);
    });
    svg.append(group);
}

export interface Ramp {
    domain: [number, number];
    colour: (t: number) => string;
    label: string;
    format?: (value: number) => string;
}

export function rampHeight(o: FigureOptions): number {
    return o.fontSize * 3.2;
}

export function appendRamp(svg: SVGSVGElement, ramp: Ramp, o: FigureOptions): void {
    const steps = 64;
    const width = Math.min(o.fontSize * 18, o.width / 3);
    const x0 = o.width - width;
    const format = ramp.format ?? ((v: number) => String(Number(v.toPrecision(3))));
    const group = element('g', { 'font-size': o.fontSize, fill: ink(o) });
    const title = element('text', { x: x0, y: o.fontSize, 'text-anchor': 'start' });
    title.textContent = ramp.label;
    group.append(title);
    for (let i = 0; i < steps; ++i) {
        group.append(
            element('rect', {
                x: x0 + (i * width) / steps,
                y: o.fontSize * 1.3,
                width: width / steps + 0.5,
                height: o.fontSize * 0.8,
                fill: ramp.colour(i / (steps - 1)),
            }),
        );
    }
    const low = element('text', { x: x0, y: o.fontSize * 3.1, 'text-anchor': 'start' });
    low.textContent = format(ramp.domain[0]);
    const high = element('text', { x: o.width, y: o.fontSize * 3.1, 'text-anchor': 'end' });
    high.textContent = format(ramp.domain[1]);
    group.append(low, high);
    svg.append(group);
}
