import { INDICATOR_NAMES, formatIndicator, formatValue, indicatorHeader } from './labels.ts';
import type { Row, Value } from './model.ts';
import type { Cell, Column, Table } from './table.ts';

export interface Varying {
    varying: string[];
    constant: [string, Value][];
}

const byText = (a: string, b: string) => (a < b ? -1 : a > b ? 1 : 0);

function varyingOf(maps: Record<string, Value>[], excluded: ReadonlySet<string>): Varying {
    const keys = [...new Set(maps.flatMap((m) => Object.keys(m)))].filter((k) => !excluded.has(k)).sort(byText);
    const result: Varying = { varying: [], constant: [] };
    for (const key of keys) {
        const first = maps[0][key];
        if (maps.every((m) => Object.hasOwn(m, key) && m[key] === first)) {
            result.constant.push([key, first]);
        } else {
            result.varying.push(key);
        }
    }
    return result;
}

export function varyingParams(rows: Row[]): Varying {
    return varyingOf(rows.flatMap((r) => (r.call ? [r.call.params] : [])), new Set());
}

export function varyingContext(rows: Row[]): Varying {
    const users = rows.flatMap((r) => (r.call && r.report ? [r.report.context.user] : []));
    return varyingOf(users, new Set(['command_line']));
}

export function sortValue(row: Row, key: string): Value {
    if (key === 'name') return row.name;
    if (key === 'method') return row.call?.method ?? null;
    if (key === 'wall_ns') return row.call?.wall_ns ?? null;
    if (key.startsWith('param:')) return row.call?.params[key.slice('param:'.length)] ?? null;
    if (key.startsWith('context:')) return row.report?.context.user[key.slice('context:'.length)] ?? null;
    return row.call?.indicators?.[key] ?? null;
}

export function sortRows(rows: Row[], key: string, ascending: boolean): Row[] {
    const direction = ascending ? 1 : -1;
    return [...rows].sort((a, b) => {
        const x = sortValue(a, key);
        const y = sortValue(b, key);
        if (x === null || y === null) return x === y ? 0 : x === null ? 1 : -1;
        if (typeof x === 'number' && typeof y === 'number') return (x - y) * direction;
        return byText(String(x), String(y)) * direction;
    });
}

export function comparisonKeys(rows: Row[]): string[] {
    return [
        'name',
        'method',
        ...varyingParams(rows).varying.map((k) => `param:${k}`),
        ...varyingContext(rows).varying.map((k) => `context:${k}`),
        'wall_ns',
        ...INDICATOR_NAMES,
    ];
}

const valueCell = (v: Value): Cell => ({ text: formatValue(v), raw: v });

function alignOf(values: Value[]): 'l' | 'r' {
    return values.every((v) => v === null || typeof v === 'number') ? 'r' : 'l';
}

export function comparisonTable(rows: Row[]): Table {
    const params = varyingParams(rows).varying;
    const context = varyingContext(rows).varying;
    const paramOf = (r: Row, k: string) => r.call?.params[k] ?? null;
    const contextOf = (r: Row, k: string) => (r.call ? (r.report?.context.user[k] ?? null) : null);
    const columns: Column[] = [
        { header: 'Run', csvHeader: 'run', align: 'l' },
        { header: 'Method', csvHeader: 'method', align: 'l' },
        ...params.map((k): Column => ({ header: k, csvHeader: k, align: alignOf(rows.map((r) => paramOf(r, k))) })),
        ...context.map((k): Column => ({ header: k, csvHeader: `user.${k}`, align: alignOf(rows.map((r) => contextOf(r, k))) })),
        { header: 'Time (ms)', csvHeader: 'wall_ns', align: 'r' },
        ...INDICATOR_NAMES.map((n): Column => ({ header: indicatorHeader(n), csvHeader: n, align: 'r' })),
    ];
    const body = rows.map((r): Cell[] => {
        const call = r.call;
        const method = call ? (call.status === 'ok' ? call.method : `${call.method} [${call.status}]`) : '';
        return [
            { text: r.name, raw: r.name },
            { text: method, raw: call?.method ?? null },
            ...params.map((k) => valueCell(paramOf(r, k))),
            ...context.map((k) => valueCell(contextOf(r, k))),
            call ? { text: (call.wall_ns / 1e6).toFixed(2), raw: call.wall_ns } : { text: '', raw: null },
            ...INDICATOR_NAMES.map((n): Cell => {
                const v = call?.indicators?.[n] ?? null;
                return { text: formatIndicator(n, v), raw: v };
            }),
        ];
    });
    return { columns, rows: body };
}
