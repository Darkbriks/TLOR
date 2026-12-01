type Child = Node | string | null | undefined | false;

export function h<K extends keyof HTMLElementTagNameMap>(
    tag: K,
    attrs: Record<string, string> = {},
    ...children: Child[]
): HTMLElementTagNameMap[K] {
    const element = document.createElement(tag);
    for (const [name, value] of Object.entries(attrs)) element.setAttribute(name, value);
    for (const child of children) {
        if (child !== null && child !== undefined && child !== false) element.append(child);
    }
    return element;
}

export function on<E extends HTMLElement>(element: E, type: string, listener: (event: Event) => void): E {
    element.addEventListener(type, listener);
    return element;
}

export function swappable(make: (refresh: () => void) => HTMLElement): HTMLElement {
    let current: HTMLElement;
    const refresh = () => {
        const next = make(refresh);
        current.replaceWith(next);
        current = next;
    };
    current = make(refresh);
    return current;
}

export function selector(
    label: string,
    options: [string, string][],
    current: string,
    onChange: (value: string) => void,
): HTMLLabelElement {
    const select = h('select', {}, ...options.map(([value, text]) => h('option', { value }, text)));
    select.value = current;
    on(select, 'change', () => onChange(select.value));
    return h('label', { class: 'rv-select' }, `${label} `, select);
}
