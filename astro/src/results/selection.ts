export const MAX_TICKED = 8;

export function tick(slots: ReadonlyMap<string, number>, id: string): Map<string, number> | { error: string } {
    if (slots.has(id)) return new Map(slots);
    const used = new Set(slots.values());
    for (let slot = 0; slot < MAX_TICKED; ++slot) {
        if (!used.has(slot)) return new Map(slots).set(id, slot);
    }
    return { error: `At most ${MAX_TICKED} rows can be ticked` };
}

export function untick(slots: ReadonlyMap<string, number>, id: string): Map<string, number> {
    const next = new Map(slots);
    next.delete(id);
    return next;
}

export function prune(slots: ReadonlyMap<string, number>, ids: ReadonlySet<string>): Map<string, number> {
    return new Map([...slots].filter(([id]) => ids.has(id)));
}
