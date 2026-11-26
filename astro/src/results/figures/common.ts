export const PALETTE: readonly string[] = ['#2a78d6', '#eb6834', '#1baf7a', '#eda100', '#e87ba4', '#008300', '#6250d6', '#e34948'];
export const PALETTE_DARK: readonly string[] = ['#3987e5', '#d95926', '#199e70', '#c98500', '#d55181', '#0ca30c', '#9085e9', '#e66767'];
export const GREY = '#898781';

export function isDarkTheme(): boolean {
    return typeof document !== 'undefined' && document.documentElement.dataset.theme === 'dark';
}

export function colourOf(slots: ReadonlyMap<string, number>, id: string, dark = false): string {
    const slot = slots.get(id);
    return slot === undefined ? GREY : (dark ? PALETTE_DARK : PALETTE)[slot];
}
