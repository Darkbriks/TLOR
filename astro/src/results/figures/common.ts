export const PALETTE: readonly string[] = ['#2a78d6', '#eb6834', '#1baf7a', '#eda100', '#e87ba4', '#008300', '#6250d6', '#e34948'];
export const PALETTE_DARK: readonly string[] = ['#3987e5', '#d95926', '#199e70', '#c98500', '#d55181', '#0ca30c', '#9085e9', '#e66767'];
export const GREY = '#898781';
export const PRINT_FONT = 'Helvetica, Arial, sans-serif';

export function isDarkTheme(): boolean {
    return typeof document !== 'undefined' && document.documentElement.dataset.theme === 'dark';
}

export function colourOf(slots: ReadonlyMap<string, number>, id: string, dark = false): string {
    const slot = slots.get(id);
    return slot === undefined ? GREY : (dark ? PALETTE_DARK : PALETTE)[slot];
}

export interface FigureOptions {
    width: number;
    fontSize: number;
    print: boolean;
}

export type Figure = (options: FigureOptions) => SVGSVGElement;

export const BLUES: readonly string[] = ['#cde2fb', '#9ec5f4', '#6da7ec', '#3987e5', '#256abf', '#184f95', '#0d366b'];

export function plotStyle(o: FigureOptions): Partial<CSSStyleDeclaration> {
    return o.print
        ? { color: 'black', background: 'white', fontFamily: PRINT_FONT, fontSize: `${o.fontSize}px`, overflow: 'visible' }
        : { background: 'transparent', fontFamily: 'inherit', fontSize: `${o.fontSize}px`, overflow: 'visible' };
}

export function seriesColour(slots: ReadonlyMap<string, number>, id: string, o: FigureOptions): string {
    return colourOf(slots, id, !o.print && isDarkTheme());
}

export function textWidth(text: string, o: FigureOptions): number {
    return text.length * 0.55 * o.fontSize;
}

const SVG_NS = 'http://www.w3.org/2000/svg';
const INHERITED = ['fill', 'font-family', 'font-size', 'font-variant', 'text-anchor'];

export function composeSvg(width: number, height: number, panels: { svg: SVGSVGElement; x: number; y: number }[]): SVGSVGElement {
    const root = document.createElementNS(SVG_NS, 'svg');
    root.setAttribute('width', String(width));
    root.setAttribute('height', String(height));
    root.setAttribute('viewBox', `0 0 ${width} ${height}`);
    for (const panel of panels) {
        const group = document.createElementNS(SVG_NS, 'g');
        group.setAttribute('transform', `translate(${panel.x},${panel.y})`);
        for (const name of INHERITED) {
            const value = panel.svg.getAttribute(name);
            if (value !== null) group.setAttribute(name, value);
        }
        if (!root.hasAttribute('style')) root.setAttribute('style', panel.svg.getAttribute('style') ?? '');
        group.append(...[...panel.svg.childNodes].filter((n) => n.nodeName !== 'style'));
        root.append(group);
    }
    return root;
}

export function svgText(x: number, y: number, text: string, o: FigureOptions, anchor = 'start'): SVGTextElement {
    const t = document.createElementNS(SVG_NS, 'text');
    t.setAttribute('x', String(x));
    t.setAttribute('y', String(y));
    t.setAttribute('text-anchor', anchor);
    t.setAttribute('font-size', String(o.fontSize));
    t.setAttribute('fill', o.print ? 'black' : 'currentColor');
    t.textContent = text;
    return t;
}


export function mixRamp(t: number, stops: readonly string[]): string {
    const i = Math.max(0, Math.min(1, t)) * (stops.length - 1);
    const lo = Math.min(stops.length - 2, Math.floor(i));
    const f = i - lo;
    const parse = (c: string) => [1, 3, 5].map((k) => parseInt(c.slice(k, k + 2), 16));
    const a = parse(stops[lo]);
    const b = parse(stops[lo + 1]);
    return `#${a.map((v, k) => Math.round(v + (b[k] - v) * f).toString(16).padStart(2, '0')).join('')}`;
}

export function rampColour(t: number): string {
    return mixRamp(t, BLUES.slice(1));
}

export const utcDay = (date: string): Date => new Date(`${date}T00:00:00Z`);

export function luminance(hex: string): number {
    const [r, g, b] = [1, 3, 5].map((k) => {
        const c = parseInt(hex.slice(k, k + 2), 16) / 255;
        return c <= 0.03928 ? c / 12.92 : ((c + 0.055) / 1.055) ** 2.4;
    });
    return 0.2126 * r + 0.7152 * g + 0.0722 * b;
}

export function contrast(a: string, b: string): number {
    const [hi, lo] = [luminance(a), luminance(b)].sort((x, y) => y - x);
    return (hi + 0.05) / (lo + 0.05);
}

export function idlePointColour(dark: boolean): string {
    return dark ? '#52514e' : '#c3c2b7';
}

export function fillStops(dark: boolean): readonly string[] {
    return dark ? ['#898781', '#c3c2b7', '#f0efec'] : ['#898781', '#52514e', '#0b0b0b'];
}
