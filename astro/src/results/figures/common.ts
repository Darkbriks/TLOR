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
